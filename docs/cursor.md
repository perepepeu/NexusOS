# Cursor grafico por software

O cursor e uma camada do [apresentador](graphics-buffers.md), desenhada depois
da cena e antes de concluir a apresentacao. Sete desenhos originais NexusOS:
seta, texto, resize horizontal/vertical, duas diagonais e espera. Todos medem
24x24 pixels, com contorno grafite, face prateada e acento azul Nexus. Nao sao
recursos copiados de macOS/Windows nem exigem GPU ou um driver de cursor nativo.

Nao ha gerenciador de janelas nesta entrega. Qualquer janela futura deve ser
composta na cena antes da camada de cursor; o teste usa regioes coloridas da
cena para verificar essa ordem. O terminal continua com seu caminho existente
e nao disputa o framebuffer com o apresentador. `VERSION` e a release continuam
0.5; GUI automatica e comandos gui/exitgui continuam para entregas posteriores.

## Estado, hotspot e entrada

API em [graphics_cursor.h](../kernel/include/graphics_cursor.h); desenhos em
[graphics_cursor.c](../kernel/graphics_cursor.c). O estado guarda posicao,
area, tres botoes, formato, visibilidade, hotspot e fase. Inicializa oculto e
centralizado. Mover ou mudar formato nao altera botoes/visibilidade. Ocultar nao
perde estado: novos movimentos e snapshots de botoes continuam sendo aceitos,
e restaurar usa a posicao e os botoes mais recentes.

x/y sao as coordenadas do **hotspot**. Origem do desenho = (x-hotspot_x,
y-hotspot_y); nao e necessario deslocar a posicao do mouse para trocar formato.
Seta usa hotspot (2,2); demais formatos usam (11,11). `gfx_cursor_hotspot` permite
0..23 em cada eixo; valores invalidos sao recusados. Mudar estilo restaura o
hotspot padrao daquele estilo, preservando posicao e botoes.

`gfx_cursor_move` limita posicao a [0,width-1]/[0,height-1], incluindo entradas
INT32_MIN/MAX. O desenho pode ultrapassar a borda e e recortado pelo motor 2D.
Nao desloca artificialmente o ponto de clique para manter o bitmap inteiro na
tela. A area deve coincidir com a superficie do apresentador.

`gfx_cursor_mouse` usa x/y e buttons completos de um mouse_event. Isso permite
reconciliar botoes apos QUEUE_LOST/SYNC_LOST; nao depende apenas de changed.
Eventos de clique continuam pertencendo ao subsistema de entrada: o cursor nao
ativa aplicativos, muda foco ou inicia drag/resize de janelas. Formatos de resize
sao indicadores disponiveis para essas politicas futuras.

## Composicao sem rastros

Front/back guardam exclusivamente a cena limpa. A apresentacao copia as regioes
dirty, restaura a antiga area do cursor a partir da cena atualizada e desenha o
cursor por alpha na saida. Nunca grava o bitmap em front/back. Uma alteracao na
cena sob o cursor fica visivel corretamente e o cursor permanece por cima.
Destruir o apresentador restaura a ultima area visivel antes de liberar buffers.

Mil movimentos antes de apresentar nao criam mil damages: o estado mantem
somente a posicao desejada e a ultima efetivamente apresentada. No maximo duas
areas de 24x24, recortadas, sao restauradas por movimento. O limite de 32 dirty
rectangles da cena nao e esgotado por esses movimentos. Movimento de ida e volta
ao mesmo estado antes de apresentar pode cancelar o trabalho pendente.

Atualizacoes e snapshots usam o mesmo guard try-only do apresentador. Durante
uma lease de desenho ou copia, devolvem BUSY; o produtor deve guardar/repetir
seu estado mais recente, sem spin e sem perder eventos de input. Mudanca apenas
de botoes nao redesenha a imagem, mas o snapshot conserva o novo estado. As
interfaces C exigem uso confiavel e propriedade exclusiva da saida; nao substituem
isolamento de memoria de futuros aplicativos Ring 3.

Nao ha alocacao de imagem por movimento. Desenhos estaticos sao codigo/dados
proprios; a rasterizacao usa um sprite ARGB temporario fixo de 2304 bytes na
stack e o blitting alpha existente. O apresentador continua com seus dois buffers
de cena, sem terceiro buffer de cursor ou save-under que possa ficar desatualizado.
`copied_pixels` inclui as copias das areas de restauracao, podendo incluir
sobreposicao com damages da cena; nao e uma contagem de pixels unicos.

## Espera animada e repouso

O formato de espera possui oito fases, a cada 100 ms. Query/present atualizam
a fase pelo tempo monotono e respeitam o limite global de FPS. Ociosidade com
cursor estatico/oculto continua IDLE; espera visivel fornece deadline, permitindo
que gfx_present_kernel_wait durma pelo escalonador, sem busy waiting nem uma
nova thread global. Fases atrasadas sao puladas em vez de enfileiradas.

A animacao de espera e apenas um indicador; nao e o efeito de janelas Genio,
nem implementa janelas ou o restante das animacoes da v0.6. Sem vblank/page flip,
nao se promete ausencia de tearing durante uma copia observada no meio do frame.
O controle de movimento, clipping e restauracao evita rastros persistentes.

## Uso

```c
struct gfx_cursor cursor;
if (gfx_present_cursor_snapshot(&presenter, &cursor) == GFX_PRESENT_OK) {
    gfx_cursor_mouse(&cursor, &event);
    gfx_cursor_style(&cursor, GFX_CURSOR_ARROW);
    gfx_cursor_show(&cursor, true);
    if (gfx_present_cursor_update(&presenter, &cursor) == GFX_PRESENT_OK) {
        /* Apresentar ou acordar o consumidor; DEFERRED usa o deadline de FPS. */
    }
}
```

Snapshot/update sao atomicos individualmente. Um dono de politica deve coordenar
read-modify-write entre produtores; nao escrever em campos privados do apresentador
ou diretamente na sua saida. Rotina de IRQ so enfileira mouse; esse uso ocorre em
contexto de tarefa, sem desenho/alocacao na IRQ12.

## Testes e visualizacao

```sh
make check-cursor-unit
make check-graphics-present-unit check-graphics2d-unit check-console-unit
make check-source-layout
make iso check-privileged
python3 scripts/check-cursor.py
python3 scripts/check-graphics-present.py
```

Quatro alvos C com ASan/UBSan passaram, incluindo o novo cursor com -O2.
Testes exatos de cores/transparencia, quatro formatos de pixels, hotspots,
preservacao de botoes, hide/restore, cena alterada sob o cursor, buffers sem
contaminacao, mil movimentos coalescidos e destruicao. Todos os sete formatos
passaram nas quatro bordas de uma superficie 1920x1080; restauracao final confere
todos os bytes da imagem, alem de guardas/padding nas superficies pequenas.

QEMU BIOS/UEFI passou em quatro inicializacoes: cursor e regressao da apresentacao.
O teste do cursor usa viewport 64x48 do framebuffer real, injeta movimento/botoes
PS/2 e controles de formato e compara 19 capturas por firmware com um oraculo de
pixels de cena+sprite. O atlas do oraculo e gerado pelo mesmo rasterizador
compilado no host, cujas amostras conhecidas sao verificadas pelos testes locais.
O kernel tambem confere a imagem completa do viewport apos cada apresentacao.

Captura de espera animada pode corresponder a qualquer uma das oito fases
validas, pois o relogio continua avancando entre telemetria e screenshot. Se a
copia for observada no meio de uma fase, o teste tenta outra captura, com limite.
Nao sao medicoes de latencia ou uma alegacao de apresentacao atomica por hardware.

Nos dois firmwares, PMM voltou de 8 para 8 paginas e heap de 0 para 0. Teste
restaura os pixels originais, limites do mouse e recursos, depois confere terminal
e digitacao US/ABNT2. Resultados, capturas e hashes estao no
[registro de validacao](measurements/v0.6-cursor-validation.json).

Para experimentar a implementacao no QEMU, sem iniciar um desktop:

```sh
make run-cursor
```

O modo diagnostico fica em um viewport 64x48 no canto superior esquerdo. Mouse
move o cursor; 1..7 escolhem seta/texto/resizes/espera, h oculta, r restaura,
k usa hotspot (0,0), d restaura hotspot padrao, u altera a regiao da cena sob
o cursor, F12 retorna ao terminal. Ha retorno automatico apos 30 segundos.
O coletor desse selftest dorme um tick entre consultas e existe somente sob
selftest=cursor; nao e um worker grafico permanente do boot normal.

A suite cursor integra check-release, agora com 30 suites configuradas. A
regressao completa e o soak prolongado nao foram reexecutados nesta entrega.
