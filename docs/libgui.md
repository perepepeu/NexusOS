# API grafica e LibGUI

LibGUI e uma biblioteca C estatica executada em modo usuario. Oferece janela,
eventos, publicacao de pixels e controles sobre o IPC e as superficies existentes.
O compositor recebe pixels dos aplicativos; nao executa callbacks da biblioteca.
O boot publicado continua no terminal. Desktop automatico e servidor grafico de
producao em modo usuario dependem das proximas etapas autorizadas.

## Executar os exemplos

No WSL, na raiz do repositorio:

```sh
make run-libgui
```

`gui-controls.elf` demonstra botoes, checkbox, slider, progresso, scrollbar,
menu e dialogo. `gui-notes.elf` permite digitar, editar por grafemas, salvar na
tela, limpar e alternar somente leitura. Salvar e uma confirmacao visual do
exemplo; nao grava arquivos. Sao executaveis diferentes, ligados separadamente,
com PIDs, filas, buffers e temas independentes.

Clique para dar foco. Tab/Shift+Tab percorrem controles habilitados; Enter/Space
ativam botoes/checkboxes. Setas e Home/End alteram sliders/scrollbars. Setas
selecionam opcoes do menu; Enter confirma e Esc fecha. Dialogos prendem o foco
ate Enter/Esc ou clique. Textboxes usam setas, Home/End, Backspace e Delete.
F12 encerra o diagnostico e restaura o terminal.

O supervisor reutiliza o diagnostico do compositor no kernel. Neste perfil,
animacoes ficam desativadas e a qualidade e baixa para priorizar testes de
interacao por software. Isso nao altera os perfis do teste do compositor nem
do boot normal. O seletor inferior ainda nao e um Dock completo.

## Contratos publicos

O header [libgui.h](../gui/include/libgui.h) define a API C 1.0,
`LG_API_VERSION=0x00010000`. `lg_init` exige versao e `sizeof(struct lg_app)`
compativeis com a biblioteca. A biblioteca e o aplicativo devem ser recompilados
com o mesmo header/toolchain; estruturas C locais nao sao mensagens serializadas.
O alvo atual e x86-64/SysV, sem carregamento dinamico ou dependencia de libc.

A ABI de sistema permanece NGP 0.1: mensagens de 64 bytes, pacotes de 88 bytes,
requisicoes de superficie de 64 bytes e syscalls INT80 18..22. Nao ha novas
syscalls. [Eventos/IPC](gui-events-ipc.md), [syscalls](syscalls.md) e
[superficies](compositor.md) descrevem os campos, permissoes e erros.

O servidor envia CREATED, FOCUS e a posicao inicial por MOVED. O novo MOVED
evita que o cliente adivinhe coordenadas. Eventos posteriores MOVED/RESIZED
atualizam a conversao de coordenadas absolutas para a area cliente. O tamanho
do canvas e fixo; o compositor existente o escala ao redimensionar a janela.
Os formatos e numeros anteriores permanecem compativeis.

O broker autentica o remetente: lifecycle usa o handle do servidor; entrada
fisica encaminhada e perdas usam remetente zero. A LibGUI verifica versao,
tamanho, flags, epoca, janela e origem. O handle do servidor e estabelecido
pelo CREATED, que somente o servidor autorizado pode emitir pelo broker.
Uma aplicacao nao envia eventos diretamente a outra.

## Memoria e ciclo de vida

`lg_init_stripes` é uma extensão opcional para clientes maiores. O chamador
fornece scratch de linhas completas, um `lg_stripes` e um callback local
determinístico. A biblioteca guarda um snapshot do contexto ao iniciar cada
frame e publica faixas sequenciais pela mesma API de superfície. Mudanças de
entrada durante o upload ficam para o próximo frame. EAGAIN/EBUSY preservam
faixa, offset e snapshot; a última faixa pode ter menos linhas.

Nesse modo `width/height` representam a área lógica; `canvas` descreve somente
o scratch realmente disponível. `lg_paint` recusa esse contexto; o callback
recebe o clip local e a coordenada Y da faixa. `lg_on_draw` pertence ao modo
de canvas completo. Não se deve guardar ponteiros para o snapshot. Aplicativos
anteriores continuam usando `lg_init`, sem modificar o protocolo NGP 0.1.
A biblioteca e seus clientes devem ser recompilados juntos, como antes.

Inicialize um contexto e uma janela por processo neste perfil inicial. O
chamador fornece contexto e canvas ARGB8888; mantenha ambos vivos ate shutdown.
A biblioteca nao aloca heap. Sao ate 32 controles com ids locais nao nulos,
strings UTF-8 de ate 127 bytes mais NUL e menus com ate oito opcoes visiveis.
Use os metodos publicos para alterar controles; os campos do contexto sao
estado interno consultavel, nao uma interface para mutacao direta.

`lg_open` abre o endpoint, pede a janela, recebe a geometria, define titulo e
cria a superficie. Falhas fecham o endpoint e retiram a janela. `lg_request_close`
e assincrono: continue recebendo ate LG_CLOSE. `lg_shutdown` retira superficie
e endpoint, inclusive quando o servidor ja fechou a janela; e idempotente.
Nao reinicialize nem copie um contexto ativo. A API e de uma thread, sem
reentrada por callbacks; buffers nao podem ser alterados por outra thread.

Os exemplos usam canvas 216x144, com 124416 bytes por aplicativo. O verificador
conta PT_LOAD e as quatro paginas de stack e exige o limite existente de 64
paginas, sem ampliar o espaco de usuario. Outras dimensoes exigem armazenamento
e orcamento suficientes; o limite geometrico da API e 1918x1051 de area cliente.

## Redesenho e superficies

`lg_invalidate` solicita redesenho. `lg_present` pinta o canvas e envia no maximo
oito blocos de 4096 bytes por chamada. Retorna geracao positiva ao publicar,
zero quando ocioso ou erro negativo. EAGAIN/EBUSY preservam offset e pixels
para retomada; receba eventos ou durma antes da proxima tentativa. Nao repita
upload desde zero. Mudancas durante um envio marcam um proximo frame, sem
reescrever o buffer que esta sendo enviado.

O servidor pode fechar a janela enquanto ha um upload em andamento. Nesse caso,
EACCES/ENOTCONN ao publicar indicam retirada da superficie: interrompa o loop e
execute `lg_shutdown`, mesmo se LG_CLOSE ainda estiver na fila.

`lg_next` recebe com prazo ou `GUI_IPC_WAIT_FOREVER`; nao usa busy waiting.
Use prazo curto durante upload e espera infinita quando ocioso. Perda de entrada,
foco e minimizacao cancelam captura/hover/menu; o widget nao fica pressionado.
O kernel continua validando cada copia e a propriedade PID/janela da superficie.
Referencias do compositor preservam frentes durante animacoes e morte do dono.

`lg_on_draw` registra um callback para desenho proprio com `gfx_context` limitado
ao canvas cliente. Ele roda depois dos controles, antes de menus/dialogos. A
vista e emprestada apenas durante o callback; nao a retenha, reentre a LibGUI
nem tente acessar framebuffer ou buffers de outro processo. `lg_paint` oferece
somente pintura local e recusa executar durante um upload pendente.

## Controles e temas

| Tipo | Comportamento |
| --- | --- |
| LG_LABEL | Texto Terminus/PSF2 e UTF-8 com recorte |
| LG_PANEL | Fundo arredondado e titulo; controles usam coordenadas absolutas no canvas |
| LG_BUTTON | Clique/Enter/Space geram LG_ACTIVATE |
| LG_TEXTBOX | Linha editavel, cursor por grafemas, rolagem horizontal e limite UTF-8 |
| LG_CHECKBOX | Alterna valor e gera LG_CHANGE |
| LG_PROGRESS | Visualiza valor entre zero e maximum |
| LG_SCROLLBAR | Arraste vertical, roda e teclado; LG_CHANGE para o aplicativo |
| LG_SLIDER | Arraste horizontal e teclado, valor limitado |
| LG_MENU | Opcoes separadas por newline, popup acima/abaixo, mouse e teclado |
| LG_DIALOG | Sobreposicao modal de notificacao, foco preso e restaurado ao fechar |

Scrollbars emitem valores; o aplicativo vincula esses valores ao seu modelo de
conteudo. O painel nao adiciona layout automatico ou hierarquia de controles.
Os dialogos iniciais sao notificacoes, sem seletores de arquivos ou formularios.

`lg_enable`, `lg_show`, `lg_focus`, `lg_text` e `lg_value` alteram estado e
invalidam a pintura. Desabilitados nao recebem foco/ativacao. `lg_state` informa
normal, hover, pressionado e desabilitado. `lg_dialog` mostra/retira o modal.

`lg_theme_dark` concentra cores e raio; `lg_set_theme` aplica outra paleta ao
contexto inteiro. Fundos/cores do tema sao opacos e o raio e limitado a 16.
O exemplo Notes muda apenas o destaque. Fontes, grafemas, desenhos de formas e
identidade escura reutilizam os componentes anteriores, sem assets proprietarios.

## Exemplo C

```c
#include <libgui.h>
#include <syscall_abi.h>
static struct lg_app app;
static unsigned char pixels[216 * 144 * 4];

/* Chamado de elf_main; o entrypoint e startup seguem os exemplos do repositorio. */
int interface(void) {
    if (!lg_init(&app, LG_API_VERSION, sizeof app, lg_native_transport(),
                 0, pixels, sizeof pixels, 216, 144)) return 1;
    if (!lg_add(&app, 1, LG_BUTTON, (struct gfx_rect){12, 24, 120, 28},
                "Continuar")) return 2;
    if (lg_open(&app, "Meu aplicativo")) return 3;
    while (!app.closed) {
        int64_t result = lg_present(&app);
        if (result == -USER_EACCES || result == -USER_ENOTCONN) break;
        if (result < 0 && result != -USER_EAGAIN && result != -USER_EBUSY) break;
        struct lg_event event;
        result = lg_next(&app, app.publishing || (app.dirty && !app.hidden) ? 10 :
                         GUI_IPC_WAIT_FOREVER, &event);
        if (result == -USER_ETIMEDOUT || result == -USER_EAGAIN) continue;
        if (result) break;
        if (event.type == LG_ACTIVATE && event.widget == 1)
            (void)lg_request_close(&app);
    }
    return lg_shutdown(&app) ? 4 : 0;
}
```

A biblioteca gerada fica em `build/x86_64/user/libgui.a`; ligue entrypoint, objeto do aplicativo
e depois o archive, usando as flags e o linker script do Makefile. Exemplos
completos: [Controls](../user/gui_controls.c), [Notes](../user/gui_notes.c) e
[loop de eventos](../user/include/libgui_example.h).

## Validacao

```sh
make check-libgui-unit
make check-libgui
```

Os testes C verificam pixels exatos dos estados, temas, texto/grafemas, foco,
menus, dialogos, coordenadas hostis, origem de eventos, falhas e retomada de
uploads. O QEMU usa dois executaveis Ring 3 diferentes, com mouse/teclado reais
por QMP, captura de pixels e retorno ao terminal em BIOS/UEFI. Os titulos de
confirmacao dos exemplos sao enviados depois do frame correspondente publicado.

Resultados executados, hashes e limites estao no
[registro de validacao](measurements/v0.6-libgui-validation.json).

Na validacao registrada, seis alvos C com ASan/UBSan, o exemplo C documentado
e oito boots QEMU foram aprovados; 46 capturas foram conferidas. Os dois
exemplos usam 62/64 paginas e encerraram com status zero nos cenarios normais.
F12 durante atividade tambem restaurou PMM 8->8 e heap 0->0. A auditoria
verificou 144 objetos. A regressao completa das 35 suites e o soak nao foram
executados nesta entrega.
