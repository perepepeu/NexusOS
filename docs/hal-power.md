# Energia e repouso da CPU

## Uso e politica

No terminal, `reboot` e `shutdown` aceitam somente o nome do comando. O primeiro
usa o reset ACPI de I/O, quando disponivel, e depois tenta o controlador PS/2.
O segundo solicita ACPI S5. Sem suporte, o terminal informa o erro e continua
funcionando. As mensagens existentes em pt-BR/en-US foram preservadas.

`kernel/power.c` implementa `power_reboot_result` e `power_shutdown_result`:
exige contexto de tarefa com IRQs habilitadas, impede reentrada, suspende a
preempcao e chama `vfs_sync_all` antes da HAL. Falhas de sync sao avisadas e a
tentativa continua, como antes; VFS_CONTEXT permanece sem aviso. Portanto uma
falha de sync pode deixar dados pendentes, mesmo quando a maquina desliga.

Se o mecanismo retornar, a preempcao e liberada e a exclusao de reentrada e
restaurada. As fachadas booleanas `power_reboot`/`power_shutdown` continuam
compativeis com o terminal. Uma operacao fisica bem-sucedida normalmente nao
retorna; um backend que retorna OK e aceito pelo contrato, mas isso nao e
usado para declarar sucesso nos testes de maquina.

## Contrato HAL

`hal/power.h` oferece consultas por snapshot e operacoes genericas. Antes da
instalacao, `hal_power_info` preenche um snapshot zerado. Depois, informa
`ready`, capacidades `reboot`/`shutdown` e os nomes das fontes. Os ponteiros de
fontes e o contexto pertencem ao backend e precisam viver por todo o boot.
A capacidade indica mecanismo configurado, sem garantir resposta do firmware.

`hal_power_backend_install` copia o descritor uma vez, valida callbacks e
fontes das capacidades anunciadas e preserva o estado de IRQ. O gateway em
`kernel/hal_power.c` tambem preserva IRQs e recusa reentrada. O callback de
operacao so e chamado se a capacidade estiver disponivel; a notificacao de
ausencia serve apenas para diagnostico. Nao ha hotplug nem sincronizacao SMP.

| Retorno | Significado |
| --- | --- |
| `HAL_DEVICE_UNSUPPORTED` | Backend ou mecanismo ausente; S5 sem suporte ou sem como habilitar SCI. |
| `HAL_DEVICE_CONTEXT` | IRQs desabilitadas; nenhuma sincronizacao ou operacao fisica iniciada. |
| `HAL_DEVICE_BUSY` | Outra chamada esta em andamento, incluindo reentrada durante sync. |
| `HAL_DEVICE_TIMEOUT` | SCI nao habilitou em 100 ticks ou controlador PS/2 permaneceu ocupado. |
| `HAL_DEVICE_IO` | Escritas e espera terminaram, mas firmware nao executou reset/desligamento. |
| `HAL_DEVICE_ARGUMENT` / `HAL_DEVICE_BAD_DATA` | Operacoes injetadas incompletas ou configuracao S5 invalida. |

As chamadas diretas `hal_power_reboot`/`hal_power_shutdown` nao sincronizam
arquivos. Consumidores do sistema devem usar a politica de `power.h`.

## Implementacoes e limites

- `platform/pc/power.c`: mapa limitado de firmware, descoberta ACPI, instalacao
  do backend e adaptacao de portas, espera e diagnosticos.
- `platform/pc/power_s5.c`: habilitacao SCI, timeout e escrita SLP_TYP/SLP_EN
  em PM1a/PM1b, usando operacoes injetadas de `hal/machine_io.h`.
- `arch/x86_64/reset.c`: reset de firmware seguido do comando PS/2 0xfe,
  polling limitado e espera de resposta, tambem com I/O injetavel.
- `platform/pc/acpi.c` e `acpi_s5.c`: descoberta e extracao dos dados, sem
  executar o desligamento. Veja [BootInfo e plataforma](boot-platform.md).

As esperas conservam ticks logicos de 100 Hz. O provedor e inicializado depois
do temporizador, antes do terminal. A drenagem serial e os limites de polling
continuam limitados; os mecanismos nao dependem de um interpretador AML geral.

## Repouso

O repouso permanece em `hal/cpu.h`, implementado por `arch/x86_64/cpu.c`:

| Interface | Estado de IRQ |
| --- | --- |
| `hal_wait_interrupt` | Entrada com IRQs habilitadas; espera a proxima interrupcao. |
| `hal_enable_and_wait` | Habilita IRQs e espera atomicamente. |
| `hal_idle_wait` | Scheduler entra com IRQs mascaradas; habilita/espera e retorna mascarado. |
| `hal_cpu_halt` | Parada fatal sem retorno, com IRQs mascaradas. |

O scheduler, o teclado e a espera de tempo continuam usando essas interfaces.
As instrucoes HLT/STI/CLI ficam na arquitetura. S5 desliga a maquina; nao existe
suspensao ACPI S3, hibernacao, selecao de estados profundos ou inicializacao SMP.
Veja [CPU e sincronizacao](hal-cpu.md) e [Tempo](hal-time.md).

## Verificacao

```sh
make check-hal-power-unit check-power-machine-unit check-power-policy-unit
make check-power
make check-basics check-time check-scheduler
```

Os tres novos alvos locais usam ASan/UBSan e I/O simulado. Cobrem capacidade,
instalacao unica, contexto, reentrada, sync antes do hardware, erros de sync,
restauracao de preempcao, sequencias de portas, PM1b opcional, SCI e timeouts.
Nenhum teste local executa uma instrucao de desligamento no host.

`check-power.py` testa oito combinacoes: shutdown, reboot ACPI, reboot PS/2 e
S5 indisponivel em BIOS/UEFI. Confirma capacidades HAL e eventos QMP originados
pelo guest; nao usa comandos do monitor para resetar/desligar. Confere segundo
boot, terminal apos falha e rejeicao de argumentos. Logs e eventos ficam em
`build/power-*`. O conjunto completo de release continua sendo uma verificacao
separada; resultados executados ficam no [CHANGELOG](../CHANGELOG.md).
