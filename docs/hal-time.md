# Temporizadores, tempo monotônico e calendário

## Interfaces e unidades

- `hal/time.h`: ticks lógicos, nanosegundos monotônicos, conversões e espera
  de bootstrap/energia. `HAL_TIME_HZ` é **100**, preservando a unidade de
  deadlines, sleep, contabilidade de CPU e syscall de ticks da v0.4.5.
- `hal/timer.h`: fonte periódica, configuração de frequência, callback por
  tick lógico e snapshot da fonte/contadores. IRQ física não é tick lógico.
- `hal/calendar.h`: calendário validado, independente do relógio monotônico.
- `timer.h`: compatibilidade com `timer_ticks` e `timer_wait`; ambos usam tempo
  lógico. O kernel passou a consultar a HAL diretamente para os contadores.

`kernel/time_core.c` é o contador puro, testável sem hardware. Ele acumula
frações inteiras para converter IRQs físicas em 100 ticks lógicos/s e em
nanosegundos, sem multiplicar o total de IRQs por um bilhão. Por exemplo,
200 IRQs/s produzem um tick lógico a cada duas IRQs; 3 IRQs/s produzem 33,
33 e 34 ticks ao longo de um segundo. O callback recebe cada tick lógico,
inclusive quando uma IRQ representa vários ticks.

Contadores de ticks têm wrap unsigned; cálculos de intervalos usam subtração
modular. Nanosegundos saturam em `UINT64_MAX`, evitando retrocesso no overflow.
As conversões de milissegundos arredondam para cima; a conversão para
milissegundos satura em overflow. Snapshots são serializados com save/restore
de IRQs no contrato atual de uma CPU; não são APIs para NMI nem sincronização SMP.

## Fonte periódica e PIT

`hal_timer_start` é uma operação única de boot com IRQs da CPU desabilitadas.
Valida a fonte, registra seu handler, mascara a linha, configura o dispositivo,
inicializa o contador e só então desmascara. Falhas tentam remover o handler
e mantêm o relógio indisponível; o boot trata falha como fatal. Nome/contexto
da fonte têm vida útil de kernel. Reconfiguração após o início é rejeitada,
preservando continuidade e unidade dos deadlines existentes.

O backend PC é `drivers/timer/pit.c`, selecionado por `platform_timer_source`.
Ele programa canal 0, modo 3, nas portas 0x40/0x43. A frequência solicitada
é convertida no divisor do oscilador de 1193182 Hz; divisores inválidos são
recusados antes de escrever. A frequência informada é a parte inteira de
1193182/divisor. Não há calibração de oscilador ou correção sub-Hz nesta etapa.

O boot solicita **100 Hz**, mantendo divisor **11931**, o mesmo da v0.4.5.
Na configuração atual, uma IRQ física corresponde a um tick lógico de 10 ms.
Os testes também exercitam fontes com frequências diferentes, sem mudar a
unidade lógica ou a ABI. O contador monotônico representa o tempo derivado
dessas IRQs, não um relógio externo de precisão.

O PIC não programa mais o PIT nem abre IRQ0 por conta própria: termina com
todas as linhas mascaradas. O handler da fonte é registrado pela HAL. O callback
avança o relógio e chama `process_on_tick`; o backend de CPU só tenta preemptar
depois do despacho genérico e, portanto, depois do EOI. A detecção da IRQ do
temporizador usa a fonte instalada, sem assumir linha 0 no despacho da CPU.

## Consumidores

`SCHEDULER_TICK_HZ` substitui a constante vinculada ao PIT. Round Robin mantém
quantum de cinco ticks (50 ms). A syscall de sleep preserva arredondamento para
cima e um tick extra para a fração já transcorrida; sleep zero continua yield.
`top` amostra um segundo lógico. `uptime` usa nanosegundos monotônicos e mantém
a apresentação em centésimos de segundo. `sched` e `sysinfo` obtêm nome e
frequência da fonte, preservando a saída atual em português e inglês.

ATA recebe ticks lógicos pela interface injetável; timeouts de 1/3/5 segundos
não dependem da frequência física do PIT. `hal_time_wait_ticks` é uma espera
HLT para bootstrap/energia, exigindo IRQs habilitadas quando positiva. Recusa
esperar com IRQs mascaradas em vez de bloquear indefinidamente. Não substitui
o sleep bloqueante de tarefas do escalonador.

## RTC e FAT32

`drivers/rtc/cmos.c` implementa `hal_calendar_read`: leitura CMOS estável com
tentativas limitadas, detecção de atualização em curso, BCD/binário, modos de
12/24 horas e preservação de IF. `kernel/calendar.c` valida calendário
gregoriano e anos bissextos. Na ausência de um século utilizável no registro
0x32, o backend mantém o fallback para 2000 usado anteriormente.

O calendário não define timezone e não altera o contador monotônico. Leitura
inválida/indisponível retorna false sem modificar a saída. O backend atual
interpreta anos 1900–2199; a validação genérica aceita anos 1–9999.

`kernel/fat32_clock.c` converte o calendário para FAT, incluindo intervalo
1980–2107 e resolução de dois segundos. Falha de RTC deixa os valores padrão
do filesystem intactos. O driver CMOS não inclui mais headers ou estruturas FAT.

## Validação

`make check-hal-time-unit` usa ASan/UBSan para testar taxas físicas distintas,
frações, saturação, wrap, conversões, rollback de inicialização, IRQ mascarada,
divisor PIT, BCD/binário, estabilidade do RTC e fallback/limites FAT.
`make check-time` mede avanço de uptime e a espera de um segundo em BIOS/UEFI,
além da descrição da fonte nos dois idiomas. `check-interrupts` inclui autoteste
do relógio real. As suítes de scheduler, syscalls, ATA, FAT32 e energia validam
os consumidores. A configuracao de release inclui tempo entre suas 27 suites. Uma execucao
parcial nao equivale a regressao completa; veja as [notas da v0.5](releases/v0.5.md).
