# Mouse e transporte PS/2 compartilhado

O desenvolvimento da v0.6 acrescenta o driver mouse0 ao catalogo e a leitura
de movimento, tres botoes e roda vertical. O terminal permanece funcional,
sem interpretar eventos como interacao com janelas. O [cursor](cursor.md) consome
esses eventos separadamente no apresentador. Nenhum
driver USB ou servidor grafico e implementado nesta entrega. A versao publicada
e o download do topo do README continuam 0.5.

## Transporte e inicializacao

[controller.c](../drivers/ps2/controller.c) concentra portas 0x60/0x64,
esperas, configuracao, envio D4 ao AUX e leitura/despacho dos bytes. O teclado
mantem seu [protocolo](../drivers/keyboard/ps2.c), decodificador de scancodes,
layout e fila existentes; o mouse tem [protocolo](../drivers/mouse/ps2.c) e
[decodificador](../drivers/mouse/ps2_decode.c) separados. Kernel, terminal e
fila generica nao leem as portas diretamente.

IRQ1, IRQ12 e o hook de polling do console usam o mesmo despacho. O bit AUX
do status escolhe o receptor; teclado nao descarta mais bytes do mouse. Durante
ACK/replies, bytes do outro canal sao encaminhados ao receptor correto. Paridade
e timeout de transmissao do controlador sao encaminhados como erro daquele canal.
Receivers nao alocam, desenham, registram logs, habilitam IRQs ou trocam contexto.
Acordar leitores do teclado apenas os coloca na fila pronta, com IRQs ainda
mascaradas; o processamento de texto US/ABNT2 continua o mesmo.

O controlador e configurado uma vez. A inicializacao do mouse preserva traducao,
clock e habilitacao de IRQ1 do teclado. Ao aguardar a resposta nao-AUX do teste
de interface, pausa temporariamente o clock do teclado, drena teclas em transito
para sua fila e restaura o clock. Comandos de mouse nao reinicializam o teclado.

Fluxo de mouse: testar interface AUX, habilitar seu clock, parar streaming,
reset/ACK/BAT/ID, defaults, negociar roda, escala 1:1, modo stream, habilitar
relatorios e IRQ do controlador. ACK=FA, RESEND=FE com ate tres tentativas;
FC/FD falham. Esperas possuem limite de 1000000 polls por byte/operacao e respostas
inesperadas tambem sao limitadas. Nao ha loop infinito: falta de ACK na primeira
sondagem de dispositivo e registrada como ausente, demais erros preservam seu
codigo. Esse timeout e um limite de iteracoes, **nao milissegundos garantidos**;
o tick nao progride enquanto IRQs estao mascaradas no bootstrap.

Roda e negociada pelas taxas 200/100/80 e consulta de ID. Dispositivo que conserva
ID 0 usa tres bytes e continua sem roda. ID 3 usa quatro bytes e roda assinada;
ID 4 tambem e reconhecido pelo decodificador, com roda vertical no nibble baixo.
Nao e negociado suporte a botoes extras ou roda horizontal nesta entrega.
ID desconhecido, BAT invalido, erro de I/O ou ausencia deixam IRQ12 mascarada
e desabilitam somente AUX, mantendo o canal do teclado.

A HAL registra IRQ12 e controla mascara/EOI; o PIC existente cuida da cascata.
[mouse.c](../kernel/mouse.c) registra mouse0 como Entrada/Plataforma, com os
estados e erros existentes traduzidos pelo comando devices. Registro pronto
nao significa hotplug ou recuperacao automatica de hardware desconectado.

## Pacotes, sinais e sincronizacao

Primeiro byte exige bit 3. Bits de sinal do header estendem X/Y para nove bits:
o byte de dados sozinho nao e um int8. X positivo vai para direita; Y PS/2 e
invertido para coordenada de tela, positiva para baixo. Os tres bits baixos
indicam esquerdo, direito e central, inclusive pressionamentos simultaneos.

Overflow de um eixo descarta seu delta, conserva o outro eixo, botoes e roda
validos e marca OVERFLOW/SYNC_LOST. Paridade/erro de transporte descarta pacote
parcial. Header invalido e intervalo acima de 10 ticks (100 ms) entre bytes
parciais reiniciam a montagem; proximo pacote completo leva SYNC_LOST. Bytes
de movimento podem conter bit 3 e nao sao tratados cegamente como novo header.
Estatisticas registram perda de sincronizacao e overflow.

PS/2 nao tem delimitador/checksum por pacote. Uma perda arbitraria de byte pode
ser ambigua ate surgir header invalido, erro ou intervalo; nao se promete detectar
toda perda nem reconstruir deslocamentos perdidos. O parser nao ultrapassa seus
tres/quatro bytes e nao reaproveita uma roda como novo pacote de movimento.

## Fila generica e futuros transportes

[mouse.h](../kernel/include/mouse.h) define sample/event sem portas ou formato
PS/2. [mouse_core.c](../kernel/mouse_core.c) recebe deltas relativos, botoes,
roda e timestamp, mantem posicao absoluta e produz eventos com sequence,
x/y, dx/dy, wheel, buttons, changed e flags. Um futuro produtor USB podera usar
o mesmo sample e o nucleo de fila; nao ha descoberta USB, multi-pointer, ABI
de usuario ou transporte USB implementado.

Bounds vao de 1 a INT32_MAX por eixo; o boot usa a area do framebuffer valido
ou 1x1 quando nao ha modo utilizavel. Soma posicao+delta usa 64 bits e limita
x a [0,width-1], y a [0,height-1]. Eventos conservam os deltas relativos originais,
mesmo quando a posicao satura. Bounds podem mudar por mouse_set_bounds, gerando
evento BOUNDS_CHANGED e limitando a posicao atual. Inicializacao posiciona no
centro. Roda positiva representa rolagem para baixo.

Fila fixa de 64 eventos, sem heap/alocacao em IRQ. Se cheia, descarta os eventos
pendentes, conta quantos perdeu e publica o estado mais recente com QUEUE_LOST.
Todo evento contem snapshot completo de botoes: consumidor deve reconciliar
esse snapshot em perda, em vez de depender apenas de changed. Assim a liberacao
mais recente nao e descartada por uma fila cheia. Movimentos/rolagens perdidos
nao podem ser recuperados; os flags tornam a perda explicita.

mouse_read e nao bloqueante e preserva IRQs; mouse_snapshot le estatisticas e
mouse_set_bounds atualiza area/posicao sob exclusao local. O nucleo generico
exige serializacao pelo chamador; runtime segue a arquitetura atual de uma CPU.
Nao ha consumidor grafico ou loop de polling de mouse criado no boot normal.
Futura espera/bloqueio do servidor grafico deve integrar a notificacao de input
em contexto apropriado, sem chamar o notificador de eventos de tarefa a partir
da IRQ. O driver apenas enfileira, sem chamar aplicativos ou desenhar cursor.

## Verificacoes

```sh
make check-ps2-unit check-mouse-unit check-keyboard-unit check-console-unit
make check-source-layout
make iso check-privileged
python3 scripts/check-mouse.py
python3 scripts/check-keyboard-layouts.py
python3 scripts/check-kernel.py --syscalls --quick
python3 scripts/check-graphics-present.py
```

Testes locais com ASan/UBSan cobrem ACK/RESEND e limite de tentativas, multiplexacao,
preservacao do teclado quando AUX nao responde, configuracao, 3/4 bytes, sinais
de nove bits, overflow, gaps, erros de transporte, botoes/roda, coordenadas extremas
e fila cheia com release. Cada cenario de controlador simulado inicia em processo
host separado, preservando o contrato de inicializacao unica do controlador.

QEMU envia eventos relativos e cliques reais por QMP. O selftest de boot dedicado
limita temporariamente bounds a 64x48, registra eventos fora da IRQ e termina por
F12; restaura a area original antes de entrar no terminal. O teste verifica IRQ12,
movimento nos dois sentidos, saturacao, down/up dos tres botoes, roda nos dois
sentidos, catalogo em pt-BR/en-US e digitacao acentuada em ABNT2, em BIOS/UEFI.
O polling com sleep do coletor de diagnostico so existe sob selftest=mouse.

Ausencia real usa q35,i8042=off e confirma catalogo unavailable/erro=5 e kernel
ativo, sem panic. Esse modelo tambem remove teclado PS/2: nao se afirma que haja
terminal interativo sem ele. Ausencia somente de AUX com teclado preservado e
testada no mock de protocolo, pois o i8042 padrao do QEMU 8.2.2 cria os dois
dispositivos juntos. Nenhum resultado de mock e apresentado como hardware ausente.

Comandos executados, resultados e hashes ficam no
[registro de validacao](measurements/v0.6-mouse-validation.json). A suite mouse
entra no check-release, agora com 29 suites configuradas; isso nao significa
que a regressao completa ou o soak foram executados nesta entrega.

Resultado desta entrega: quatro alvos C com ASan/UBSan, 384 vetores de layout,
checker de fronteiras e auditoria de 126 objetos aprovados. Doze boots QEMU:
mouse/ausencia, layouts, syscalls/read e apresentacao grafica em BIOS/UEFI.
Cada caso com mouse registrou 12 eventos esperados, 24 IRQs e zero perdas/desync.
Um make run interativo reconstruiu a ISO base depois dos testes; seu novo hash
e registrado separadamente, sem transferir aprovacao da imagem anterior. O
kernel e as imagens dos cenarios conservaram os hashes testados.

Referencias de compatibilidade consultadas: [emulacao PS/2 do QEMU 8.2.2](https://github.com/qemu/qemu/blob/v8.2.2/hw/input/ps2.c),
[composicao do i8042](https://github.com/qemu/qemu/blob/v8.2.2/hw/input/pckbd.c)
e [eventos QMP](https://www.qemu.org/docs/master/interop/qemu-qmp-ref.html#command-input-send-event).
Codigo proprio do NexusOS; sem importar outro kernel ou recursos graficos.
