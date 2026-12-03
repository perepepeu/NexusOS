# Eventos graficos e IPC local

O broker grafico fornece filas por aplicativo, identidades verificadas pelo
kernel e espera bloqueante com prazo. Ele reutiliza processos, a HAL de tempo,
validacao de memoria de usuario e o escalonador existentes. O transporte e
funcional entre processos Ring 3 e um compositor autorizado pelo supervisor.
O boot normal continua no terminal, sem iniciar uma sessao grafica.

O [gerenciador de janelas](window-manager.md) acrescenta captura pelo servidor,
encaminhamento por token de uso unico, titulos e icones. Seu guia documenta
os opcodes 38/39, 48..52 e 269, preservando o transporte abaixo.

## Fronteiras e propriedade

Somente codigo do supervisor no kernel chama `gui_ipc_start(pid)` para conceder
a funcao de compositor a um processo vivo. Nao existe syscall para adquirir
esse privilegio. Nome de executavel, PID informado em mensagem e conhecimento
de um identificador nao concedem acesso.

Cada aplicativo abre um endpoint por PID. Ha 16 clientes, alem do compositor.
Cada cliente tem uma fila de 64 pedidos para o compositor e outra de 64 eventos
recebidos. O compositor recebe pedidos em round robin entre clientes; avisos
de desconexao alternam com pedidos para evitar monopolio por abertura/fechamento.
Nao existe envio direto entre aplicativos. O remetente no envelope e colocado
pelo kernel: endpoint do cliente para pedidos, endpoint do compositor para
eventos de controle e zero para entrada fisica/avisos internos.

O broker registra identificadores de janela para validar os eventos: oito
globais, quatro por cliente. Esses registros nao criam superficies, decoracoes
ou janelas visiveis. O gerenciador usa esses registros como identidades;
composicao de superficies permanece para etapas posteriores. O servidor decide
quando aceitar pedidos e emitir os eventos correspondentes.

Identificadores positivos nunca sao reciclados, mesmo apos fechar a sessao.
Cada nova sessao incrementa sua epoca. A tabela associa handles a proprietarios;
um numero antigo ou pertencente a outro PID nao permite ler, enviar ou fechar
filas. Mensagens antigas tambem falham pela epoca. O esgotamento do contador
retorna erro em vez de reciclar identificadores.

## Formato NGP 0.1 implementado

O perfil inicial de eventos usa mensagens fixas de 64 bytes, little-endian,
sem ponteiros. O cabecalho de 40 bytes conserva os offsets do
[planejamento grafico](graphics-plan.md). O limite de 4096 bytes do rascunho
e um teto futuro; mensagens maiores e os opcodes de superficies nao estao
implementados por este transporte inicial.

| Offset | Campo | Regra |
| --- | --- | --- |
| 0 / 2 | u16 major / minor | 0 / 1 |
| 4 / 6 | u16 opcode / flags | Opcode conhecido; pedido=0, evento=2 |
| 8 / 12 | u32 bytes / reservado | 64 / 0 |
| 16 | u64 request_id | Positivo e crescente por endpoint em pedidos; zero em eventos |
| 24 | u64 epoch | Epoca atual obtida ao abrir a conexao |
| 32 | u64 object | Handle da janela; zero no pedido/evento de criacao |
| 40 | seis i32 data | Payload especifico; campos nao usados devem ser zero |

O envelope `gui_packet` tem 88 bytes: u64 sender, sequence e timestamp_ns,
seguidos da mensagem. A sequencia identifica a insercao/substituicao no broker,
nao e uma promessa de numeros contiguos na recepcao. Agrupamento de movimentos
e avisos fora da fila podem criar lacunas ou mudar a ordem numerica observada.
Avisos sinteticos podem ter timestamp zero; tempo nao e controlado pelo cliente.

`gui_ipc_abi.h` define os tipos compartilhados. C e usuario usam os mesmos
campos de largura fixa e assertions de tamanho. As mensagens sao copiadas
inteiramente para memoria do kernel antes da validacao e do enfileiramento.
Pedidos repetidos ou fora da ordem crescente sao rejeitados; uma falha por fila
cheia nao consome o ID, permitindo repetir o mesmo pedido depois.

## Pedidos e eventos

| Pedido do cliente | Evento do compositor | Payload |
| --- | --- | --- |
| CREATE (32) | CREATED (261) | width,height; o broker atribui o handle no evento |
| CLOSE (33) | CLOSED (262) | Zero; CLOSED remove o registro apos enfileirar com sucesso |
| RESIZE (34) | RESIZED (263) | width,height positivos, ate 1920x1080 |
| MINIMIZE (35) | MINIMIZED (264) | Zero |
| MAXIMIZE (36) | MAXIMIZED (265) | Zero |
| RESTORE (37) | RESTORED (266) | Zero |

FOCUS (260) contem booleano em data[0]. Somente o compositor o emite para uma
janela registrada do destinatario. Existe um foco global: primeiro retire o
foco antigo, depois conceda o novo; tentar focar outra janela simultaneamente
retorna EBUSY. O servidor deve retirar o foco ao minimizar ou fechar conforme
sua politica. Fechar a janela focada ou encerrar seu dono remove o foco no
broker. A perda de foco cancela composicao de tecla morta pendente.

Os eventos de entrada sao produzidos exclusivamente pelo kernel e encaminhados
ao aplicativo da janela focada. Nem clientes nem compositor podem fabrica-los
usando SEND. Teclado usa o decoder, layouts US/ABNT2 e Unicode existentes:

| Evento | data[0..5] |
| --- | --- |
| KEY (256) | keycode fisico, acao logica, modificadores, escalar Unicode, escalar extra de fallback, pressed |
| MOVE (257) | x,y,dx,dy,botoes,flags de entrada |
| BUTTON (258) | x,y,botoes atuais,botoes alterados,0,flags |
| SCROLL (259) | x,y,roda,botoes atuais,0,flags |

Posicoes sao absolutas na area do mouse existente; x cresce para direita, y
para baixo e roda positiva para baixo. Os tres botoes e flags conservam o
contrato de [mouse](mouse.md). Converter coordenadas para o interior da janela
e politica futura do servidor. Sem foco grafico, o caminho do teclado para
terminal/sys_read permanece o existente. Com foco, novas teclas vao para a fila
grafica, evitando que outro aplicativo as leia pela entrada textual do terminal.
O mouse continua alimentando seu estado/fila existentes e tambem o broker.

## Filas cheias, perda e limpeza

SEND nunca espera por espaco. Fila cheia retorna EAGAIN, sem aplicar criacao,
fechamento ou mudanca de foco. O consumidor pode atender outros eventos e
repetir o pedido em uma proxima iteracao; nao deve girar em busy waiting.
Os seis inteiros de payload e todos os campos reservados sao validados antes
de alterar estado. Um cliente nao pode usar o objeto de outro aplicativo.

Movimentos consecutivos da mesma janela ocupam uma entrada: a posicao mais
recente prevalece, deltas sao somados com saturacao e flags sao preservadas.
Cliques, roda, teclas e ciclo de vida nao sao agrupados. Se a fila nao puder
aceitar entrada fisica, o broker contabiliza a perda e entrega LOST (267).
Ele conserva os eventos ja aceitos e posiciona o aviso depois daqueles que
precediam a ultima perda, antes das transicoes posteriores. Assim o aplicativo
pode limpar teclas/botoes presumidos no ponto correto, sem recriar uma tecla
presa ao processar key-downs antigos. Eventos de ciclo de vida nao sao descartados.
Novos eventos de mouse trazem snapshots de posicao/botoes para ressincronizacao.

DISCONNECTED (268), com o handle encerrado em object, avisa o compositor.
Ha uma fila fixa adicional de 64 avisos internos. Se ela lotar sob abertura e
fechamento repetidos, LOST sinaliza que o servidor deve descartar seu modelo
da sessao e fecha-la com seguranca; nao deve presumir que recebeu todas as
desconexoes. Contadores de perdas saturam em vez de fazer overflow.

O coletor de processos remove filas e registros de janela apos exit, kill ou
falha, zera seus slots e desperta os interessados. Morte/fechamento do compositor
invalida todos os endpoints da sessao e desperta RECV bloqueante: ENOTCONN sem
sessao, ou EACCES para o handle antigo se outra sessao ja foi iniciada. Os
aplicativos continuam processos independentes. Fechamento de um cliente
invalida seu handle e desperta suas outras threads. Contadores de espera sao
permanentes, separados dos slots, evitando referencias a objetos liberados.

O broker ocupa aproximadamente 189 KiB de BSS fixa, incluindo filas e
metadados; esse custo existe no kernel mesmo com a GUI desligada. Nao ha
alocacao sob flood nem crescimento com numero de mensagens. Fechar um endpoint
libera seus slots/logica de propriedade e apaga o conteudo; a reserva estatica
e reutilizada. Os buffers do teste de animacao sao contabilizados separadamente.

## Syscalls e espera

As chamadas 0..17 da ABI v1 conservam numeros e comportamento. A extensao usa
INT80 existente, os mesmos tres argumentos e resultado negativo -errno:

| Numero | Chamada | Argumentos |
| --- | --- | --- |
| 18 | GUI_OPEN | gui_connection*, tamanho=16 |
| 19 | GUI_SEND | endpoint, gui_message*, tamanho=64 |
| 20 | GUI_RECEIVE | endpoint, gui_packet*, timeout_ms |
| 21 | GUI_CLOSE | endpoint |

OPEN retorna handle/epoca pelo buffer e zero como resultado. RECEIVE recebe
exatamente um envelope. Timeout zero consulta sem bloquear; 1..60000 ms dorme
ate evento ou prazo; UINT64_MAX espera indefinidamente. O prazo usa tick de
10 ms com arredondamento e um tick extra. As filas possuem contadores de evento
por destinatario; sequencia/verificacao/bloqueio sao atomicos em relacao ao IRQ,
impedindo wakeup perdido. IRQ apenas enfileira e deixa tarefas prontas; nunca
renderiza, dorme ou troca contexto. Prazo e sinal competem pelo mesmo bloqueio.

Erros principais: EINVAL=22 (formato/tamanho/prazo), EFAULT=14 (memoria),
EACCES=13 (dono/capability), EAGAIN=11 (vazio/cheio), ENOTCONN=107 (sem sessao),
ETIMEDOUT=110, ENOSPC=28 (quotas) e EBUSY=16 (foco concorrente).
Buffers sao verificados integralmente com permissoes de usuario antes de
consumir eventos. A copia final revalida o destino. O modelo atual continua
com uma thread de usuario por PID e sem syscalls que alterem os mapas durante
a espera; nao ha memoria compartilhada nem ponteiros persistentes.

Wrappers freestanding estao em `user/include/gui_ipc.h`:

```c
struct gui_connection c;
if (gui_open(&c) == 0) {
    struct gui_message create = {.minor=1, .opcode=GUI_REQUEST_CREATE,
        .bytes=64, .request_id=1, .epoch=c.epoch, .data={640,480}};
    if (gui_send(c.handle, &create) == 0) {
        struct gui_packet event;
        gui_receive(c.handle, &event, 1000);
    }
    gui_close(c.handle);
}
```

Um loop de animacao pode drenar um lote limitado de eventos, renderizar um frame
e chamar RECEIVE com o tempo restante ate o proximo frame. Se nao houver animacao,
use espera infinita. O broker nao executa efeitos ou politica de janelas dentro
do IRQ ou da secao critica. O [apresentador](graphics-buffers.md) conserva seus
limites de FPS, perfis e bloqueio existentes.

## Validacao reproduzivel

No ambiente WSL/Linux, execute na raiz: `make check-gui-ipc`.
O alvo compila testes C com ASan/UBSan e inicializa QEMU BIOS/UEFI. Dois ELFs
independentes em Ring 3 usam as syscalls reais; QMP injeta teclado, movimento,
clique e roda em cada janela focada. O supervisor do teste atende 14 pedidos
e outra thread compoe frames 64x48 fora da tela em paralelo, respeitando o
limite de FPS. Isso verifica a infraestrutura de eventos durante renderizacao,
sem alegar um desktop ou o efeito Genio implementado.

Testes cobrem permissoes, buffers invalidos/RO, tamanhos, epoca, replay, filas
cheias, barreira de perda, deltas extremos, dez mil movimentos agrupados, mil
teardowns, quotas, justica entre clientes, bloqueio/prazo com wraparound de ticks,
kill de cliente bloqueado e morte do compositor. Ao terminar, terminal US/ABNT2,
idiomas e integridade do heap sao exercitados. Resultados, comandos e hashes
estao no [registro de validacao](measurements/v0.6-gui-ipc-validation.json).

## Publicacao de pixels

O [compositor](compositor.md) acrescenta `GUI_EVENT_SURFACE` (270), emitido
exclusivamente pelo kernel para o servidor autorizado. `object` identifica a
janela; data[0..1] contem handle uint64, data[2..3] geracao uint64 e data[4..5]
largura/altura. Handle zero indica retirada explicita. Avisos antigos podem ser
ignorados se a janela/superficie ja foi aposentada. CREATE/WRITE/COMMIT/DESTROY
usam a syscall 22 com copia validada; nao permitem envio direto entre clientes.

## Clientes LibGUI

A [LibGUI](libgui.md) encapsula esses contratos em modo usuario. Ao criar uma
janela, o gerenciador envia MOVED depois de CREATED/FOCUS, com a origem real;
clientes anteriores podem ignorar o evento. O servidor verifica antecipadamente
as tres vagas necessarias no endpoint novo (quatro ao trocar foco dentro do
mesmo endpoint). Lifecycle identifica o handle do servidor no pacote; entrada
fisica roteada e LOST usam remetente zero. A biblioteca valida essas origens,
epoca e janela e preserva o frame local durante upload/publicacao pendente.

O [desktop](desktop.md) acrescenta REQUEST_DESKTOP (40) e EVENT_DESKTOP (271)
para preferencias e dados resumidos da HAL/sistema. O broker valida formato,
janela e origem; o desktop concede APPLY apenas ao PID de Aparencia criado
por ele. Nenhuma mensagem confere capacidade de energia a um aplicativo.
