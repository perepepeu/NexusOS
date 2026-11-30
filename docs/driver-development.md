# Desenvolvimento de drivers

## Fronteira e ciclo de vida

Um driver implementa um protocolo e publica operacoes da sua classe. O catalogo
HAL contem metadados, nao substitui `block_ops`, eventos de entrada ou modo de
video. Descoberta PCI pertence a plataforma; operacoes de CPU pertencem a arch.
Nao acrescente includes privados nem registradores nativos ao kernel generico.

`hal/device.h` limita o catalogo a 32 registros, nomes de ate 23 bytes e IDs
nao nulos estaveis durante o boot. Nomes sao copiados; IDs zero significam falha
de registro. O contexto de callbacks e buffers precisa viver enquanto for usado.
Exemplo de registro, sem introduzir hardware ou transporte:

```c
hal_device_id id = hal_device_register("example0", HAL_DEVICE_OTHER,
                                      HAL_DEVICE_PLATFORM);
if (!id) return HAL_DEVICE_NO_SPACE;
if (!hal_device_set_state(id, HAL_DEVICE_INITIALIZING, HAL_DEVICE_OK))
    return HAL_DEVICE_BUSY;
/* Depois de validar e inicializar o mecanismo real: */
hal_device_set_state(id, HAL_DEVICE_READY, HAL_DEVICE_OK);
```

O exemplo exige `#include <hal/device.h>` e deve ser adaptado a funcao do driver.
Nao marque READY sem inicializacao real. Ausencia ou operacao nao suportada deve
terminar em UNAVAILABLE com erro; falha de inicializacao ou isolamento fatal em
FAILED. Uma nova tentativa passa por INITIALIZING; FAILED nao vira READY direto.
Antes de registrar outra instancia, trate duplicatas e capacidade esgotada.

## Erros, contexto e I/O

Use erros HAL comuns e conserve progresso de transferencias parciais. Nao
converta timeout ou falha de flush em sucesso. Separe disponibilidade do driver
da possibilidade de uma operacao individual falhar. `devices` e `devices ID`
mostram apenas os metadados e o ultimo erro registrado, sem historico completo.

Polling deve ser limitado. Use unidades de tempo da HAL e respeite contexto:
ATA PIO sincrono exige IRQs habilitadas; callbacks de IRQ nao podem dormir,
ceder CPU ou habilitar interrupcoes. `hal_irq_register` nao desmascara a linha;
remocao confere handler/contexto e mascara antes de desanexar. O contexto precisa
continuar valido ate a remocao. NMI tem restricoes adicionais no guia de IRQ.

Portas usam `hal/io.h`; MMIO usa regioes validas com limites, alinhamento e
barreiras. A interface MMIO nao cria mapeamento fisico nem garante conclusao de
escritas postadas: cache, endianidade, readback e sequencias pertencem ao protocolo.
Nunca trate portas x86 como MMIO equivalente para simular um futuro porte.

Estado de IRQ e preservado pelos snapshots do catalogo. Isso nao fornece lock
SMP, hotplug ou posse por referencia. Nao exponha ponteiros de boot ou registradores
privados como API de usuario. A interface publica deve expressar operacoes e erros.

## Integrar e verificar

1. Coloque o protocolo em `drivers/CLASSE`, a descoberta em `platform/` e o mecanismo
   de CPU em `arch/`, quando necessario.
2. Selecione as fontes apropriadas no manifesto do backend e mantenha objetos por
   caminho; documente dependencias, propriedade dos buffers e requisitos de IRQ.
3. Injete operacoes de I/O para testes do host. Teste ausencia, timeout, estados,
   limites, dados invalidos, progresso parcial e recuperacao, sem executar I/O
   privilegiado no host.
4. Verifique fonte e codigo de maquina com `make check-source-layout` e
   `make check-privileged`; preserve os testes de classes e de integracao.
5. Execute testes QEMU em BIOS/UEFI com discos descartaveis e falhas controladas.
   Confira `devices`, terminal apos falha e recursos liberados.

Interfaces atuais: [Dispositivos](devices.md), [Armazenamento](storage.md),
[IRQ](hal-interrupts.md), [Memoria](hal-memory.md) e [Energia](hal-power.md).
USB e NVMe exigem controladores, filas/transferencias e politica de recursos reais;
a existencia dos enums de barramento nao fornece esses drivers.
