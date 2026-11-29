# Dispositivos e drivers

## Interfaces e disponibilidade

`hal/device.h` define erros comuns e um catalogo de metadados com ate 32 entradas.
Cada entrada copia um nome de ate 23 bytes e tem ID estavel, classe, barramento,
estado e erro. O catalogo pode ser usado antes do heap; nao aloca memoria.
Registro duplicado ou sem capacidade retorna ID zero. Drivers novos retornam
`HAL_DEVICE_NO_SPACE` se nao conseguem registrar sua instancia.

| Estado | Significado |
| --- | --- |
| uninitialized | Registrado, ainda sem tentativa de inicializacao. |
| initializing | Inicializacao ou reinicializacao em andamento. |
| ready | Inicializado; cada operacao ainda pode retornar seu proprio erro. |
| unavailable | Ausente ou formato/funcao nao suportado. |
| failed | Falha de inicializacao ou isolamento apos erro fatal de canal. |

Uma nova tentativa passa por initializing; failed nao vira ready diretamente.
Snapshots preservam o estado local de IRQs. IDs e nomes nao sao handles de
userspace. Nao ha remocao, hotplug ou sincronizacao SMP. O catalogo identifica
instancias; operacoes continuam nas interfaces de cada classe, como `block_ops`,
eventos de teclado, modo de video e transmissao serial.

Os erros comuns sao OK, argumento, intervalo, somente leitura, nao suportado,
ausente, timeout, I/O, ocupado, offline, contexto invalido, dados invalidos e falta
de capacidade. Os valores de `block_error` permanecem os anteriores e agora sao
aliases explicitos dos erros comuns. Resultados parciais e registradores de
diagnostico ATA continuam presentes em `block_result`.

O boot registra serial0, video0, storage, discos ATA encontrados e keyboard0.
Os logs mostram os estados reais. Storage ready indica que a descoberta encontrou
discos; um disco pode posteriormente ficar failed quando seu canal e isolado.
Um controlador AHCI sem ATA PIO utilizavel nao e anunciado como disco suportado.

## Portas, MMIO e PCI

`hal/io.h` continua abstraindo portas de 8/16/32 bits. As instrucoes ficam no
backend x86-64. O protocolo ATA conserva callbacks injetaveis; testes PS/2, UART
e PCI substituem as operacoes de porta sem executar instrucoes privilegiadas.

`hal/mmio.h` opera em uma regiao virtual ja mapeada, com tamanho e atributos de
cache apropriados fornecidos pelo chamador. Leituras/escritas de 8/16/32 bits
validam limites, overflow e alinhamento natural antes de tocar a regiao. A saida
de leitura nao muda em falha. O backend usa acessos volatile e barreiras da HAL;
o LAPIC utiliza essa interface com o mapeamento PCD/PWT existente.

Essa API nao cria mapas fisicos, nao transforma RAM comum em memoria de dispositivo
e nao garante conclusao de escritas postadas no barramento. Readback, endianidade,
RMW e sequencias de registradores pertencem ao protocolo. Nao se deve usar atomics
de RAM como operacoes em registradores MMIO. Acesso de 64 bits precisa de contrato
especifico antes de ser acrescentado.

A plataforma PC enumera PCI em `platform/pc/pci_core.c`: limites de bus/slot/funcao,
multifuncao e ausencia sao tratados fora do ATA. O backend CF8/CFC serializa pares
de configuracao com IRQs locais mascaradas e rejeita argumentos invalidos sem I/O.
Habilitar I/O escreve somente os 16 bits de command, preservando status W1C.
O leitor injetavel permite testar a enumeracao sem hardware. ECAM e configuracao
PCI estendida nao foram implementados.

## Armazenamento, entrada e serial

ATA PIO permanece em `drivers/storage`: identifica IDE nas funcoes descobertas,
valida BARs de portas e conserva LBA28/48, setores 512/4096, flush e transferencias
parciais. A interface [de bloco](storage.md) conserva nomes, capacidade, limites,
callbacks e catalogo existentes. Falhas fatais isolam o canal e atualizam o estado
dos discos ligados a ele; operacoes posteriores continuam retornando offline.
PIO sincronico exige IRQs habilitadas para ticks e nao pode rodar em handler.

`drivers/keyboard/ps2.c` faz somente o protocolo fisico: comandos, ACK/resend,
configuracao e leitura das portas 60/64. `kernel/keyboard.c` cuida da IRQ, fila,
bloqueio/despertar e entrega de eventos/bytes. Scancodes, layouts US/ABNT2,
composicao e Unicode permanecem nos modulos genericos existentes. Bytes auxiliares
sao descartados, e erros de paridade limpam o estado parcial do decoder.

UART 16550 conserva COM1, 115200 8N1, polling e conversao LF para CRLF. A nova
inicializacao retorna erro comum e registra ausencia quando LSR le 0xff.
`serial_write_checked` informa timeout e quantidade de bytes de origem enviados;
o LF conta somente depois de enviar CR e LF. O catalogo ready nao garante que
uma transferencia nunca fique ocupada. Os wrappers de log antigos continuam
best effort, inclusive em panic e antes da inicializacao completa dos subsistemas.

## Video independente do boot

`drivers/video/framebuffer.c` seleciona e valida um framebuffer do BootInfo,
considerando dimensoes minimas, pitch, overflow, bpp e mascaras. A saida e um
`video_mode` generico com `text_surface`; somente esse adaptador conhece os
descritores de video do boot. A selecao conserva a ordem dos candidatos.

O console valida e copia o modo, sem guardar ponteiro para metadados do boot.
O payload continua emprestado e reservado. RGB/BGR de 32 bits, pitch com padding,
fontes, grafemas, cursores e scrollback permanecem. Sem modo adequado, a saida
continua na serial; nao ha driver GPU, aceleracao ou troca dinamica de monitor.

## Extensoes futuras

Classes e barramentos classificam dispositivos; identificar USB no enum nao
implementa descoberta ou transporte. USB exigira controlador, enumeracao,
transferencias e uma adaptacao HID para os eventos de entrada existentes.
NVMe pode fornecer `block_ops`, mas ainda exige BARs/MMIO apropriados, filas,
DMA, coerencia, enderecamento, IRQs e tratamento de timeouts/reset.

Hotplug e SMP exigirao referencia/posse de instancias, sincronizacao por dispositivo,
cancelamento de operacoes, teardown de IRQ/DMA e invalidacao segura de handles.
Nenhum dispositivo USB, NVMe ou GPU ficticio e registrado no boot atual.

## Verificacao

```sh
make check-device-unit check-mmio-unit check-pci-unit
make check-ps2-unit check-serial-unit check-console-unit
make check-storage
make check-keyboard-layouts
make check-terminal-ui
```

As unidades novas usam ASan/UBSan com otimizacao para validar estados, IRQs,
limites/canarios MMIO, PCI command/status, ACK/resend e transmissoes UART parciais.
Os testes de console continuam cobrindo framebuffer e tambem validam selecao e
copia do modo. QEMU verifica estados no boot, discos presentes/ausentes/falhos,
persistencia, layouts, leitura bloqueante e renderizacao. A release conserva suas
26 suites e inclui os novos alvos unitarios; a regressao final completa permanece
para a verificacao da ISO final.
