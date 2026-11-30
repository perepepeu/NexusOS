# Motor grafico 2D

O motor e uma biblioteca C de rasterizacao por CPU, compilada no kernel e
independente de hardware, console, syscalls e alocador. API em
[graphics2d.h](../kernel/include/graphics2d.h), implementacao em
[graphics2d.c](../kernel/graphics2d.c). Ainda nao ha desktop, janelas, IPC
grafico ou comandos `gui`/`exitgui`. O [driver de mouse](mouse.md) e independente
do motor. `VERSION` e a release continuam 0.5.

## Superficies, propriedade e formatos

`gfx_surface` descreve memoria **emprestada**: pixels, capacidade em bytes,
largura, altura, pitch e formato. Quem fornece o buffer deve garantir seu tempo
de vida, acesso valido pela CPU, metadados fora dos pixels e exclusao entre
escritores. A biblioteca nao aloca, libera, mapeia nem prova a acessibilidade
de um endereco arbitrario. Isso sera responsabilidade do broker proposto no
[planejamento grafico](graphics-plan.md).

Dimensoes validas: 1..8192 por eixo. Pitch >= largura*4; padding e ponteiros
sem alinhamento sao aceitos. Capacidade deve cobrir **pitch*altura**, incluindo
padding da ultima linha. Produto e intervalo de enderecos nao podem transbordar
`size_t`/`uintptr_t`. Os limites do futuro desktop (ate 1920x1080 e quotas por
sessao) sao mais restritos; o teto do rasterizador nao autoriza alocar ate ele.

| Formato | Bytes consecutivos de cada pixel | Alpha |
| --- | --- | --- |
| GFX_XRGB8888 | B,G,R,X | Lido como 255; X ignorado |
| GFX_XBGR8888 | R,G,B,X | Lido como 255; X ignorado |
| GFX_ARGB8888 | B,G,R,A | Straight alpha, 0..255 |
| GFX_ABGR8888 | R,G,B,A | Straight alpha, 0..255 |

Cores da API sao `0xAARRGGBB`, independentes do formato de armazenamento e sem
premultiplicacao. Acessos usam bytes/copia, nao casts desalinhados. Escrita de
cor em XRGB/XBGR coloca X=0; copia bruta preserva o X do buffer fonte. Os
formatos nao representam automaticamente qualquer mascara fornecida pelo boot.

`gfx_surface_from_text` e uma ponte opcional, em
[graphics2d_text.c](../kernel/graphics2d_text.c): reutiliza a validacao do
renderizador existente e aceita mascaras RGB/BGR de oito bits completas. Copia
o descritor, mantendo o mesmo buffer e sua propriedade. Fontes, PSF2 e Unicode
continuam no renderizador de texto, sem duplicacao. Mascaras diferentes continuam
suportadas pelo caminho antigo do console; a ponte retorna false para elas.
Texto antigo pinta fundo de celula e nao aplica o clip de `gfx_context`:
chamadores devem usar superficie de texto delimitada, nao supor recorte herdado.

## Coordenadas, recorte e primitivas

Retangulos usam x/y `int32_t` e largura/altura `uint32_t` ate 8192. Extensao
zero e uma operacao vazia. Intervalos sao semiabertos: [x,x+largura),
[y,y+altura). Somas usam 64 bits antes de recortar; coordenadas negativas e
INT32_MIN/MAX nao sao convertidas diretamente em offsets de memoria.

`gfx_context_init` valida e copia a superficie, com clip inicial completo.
`gfx_set_clip` substitui o clip por um retangulo absoluto intersectado com a
superficie; nao acumula clips e aceita regiao vazia. Todas as escritas respeitam
esse clip. `gfx_get_pixel` le somente coordenadas validas da superficie, sem
consultar contexto. Contextos podem ser copiados para guardar/restaurar clips;
nao possuem pixels nem precisam ser destruidos.

| Operacao | Contrato |
| --- | --- |
| gfx_put_pixel / gfx_get_pixel | Desenho source-over / leitura em cor canonica |
| gfx_clear | Substitui pixels do clip, inclusive alpha zero; nao altera padding |
| gfx_fill_rect / gfx_rect_outline | Preenchimento ou contorno interno de um pixel, cantos escritos uma unica vez |
| gfx_line | Segmento inclusivo, Cohen-Sutherland inteiro antes de Bresenham; quantidade de passos limitada ao clip |
| gfx_ellipse | Elipse inscrita no retangulo, preenchida ou contorno interno de um pixel |
| gfx_circle | Centro no centro do pixel (cx,cy), raio 0..4095 em pixels; raio zero desenha um pixel |
| gfx_round_rect | Raio recortado a metade do menor lado; preenchimento ou contorno interno de um pixel |
| gfx_gradient | Interpolacao linear horizontal/vertical, RGBA straight, extremos inclusivos; eixo de um pixel usa cor inicial |

Primitivas desenham source-over. Alpha 0 nao muda o destino; alpha 255 substitui.
A composicao calcula alpha de saida e RGB straight com arredondamento ao inteiro
mais proximo; XRGB atua como destino opaco. Gradientes e blending trabalham nos
valores de oito bits, sem conversao gamma/linear-light ou gerenciamento de cor.

Circulos, elipses e retangulos arredondados aceitam antialiasing 4x4: dezesseis
amostras fixas por pixel geram cobertura, multiplicada pelo alpha da cor antes
de compor. Sem float, FPU ou SIMD. Linhas/retangulos retos nao recebem AA nesta
versao. Linhas sao recortadas antes da rasterizacao; arredondamento nos extremos
pode diferir de rasterizar uma linha infinita e depois cortar seus pixels.

## Copia, alpha e redimensionamento

`gfx_blit` recebe origem, retangulo de origem e posicao no destino. Recorta
origem e destino mantendo correspondencia dos offsets; regiao fora da tela nao
provoca leitura da origem. GFX_COPY substitui inclusive alpha, GFX_SOURCE_OVER
compoe. Formatos diferentes sao convertidos em cor canonica.

GFX_COPY com mesmo formato usa `memmove` por linha. Em buffers sobrepostos,
exige pitch identico e escolhe a ordem das linhas pelo endereco, cobrindo
scroll horizontal/vertical e deslocamentos diagonais. Sobreposicao e detectada
conservadoramente em todo o armazenamento da superficie (padding incluido).
Sobreposicao com conversao, pitches diferentes ou source-over retorna false
**antes** de escrever. Use superficie temporaria independente para esses casos;
o motor nao aloca uma escondida.

`gfx_resize(destino, origem)` redimensiona para as dimensoes de uma superficie
destino ja fornecida pelo chamador, por nearest neighbor e sem blend. Suporta
ampliacao, reducao, conversao de formato e clip do destino; nunca modifica o
descritor ou realoca o buffer original. Origem/destino sobrepostos sao recusados.
Realloc, reservas/quota e ciclo de vida de superficies permanecem fora do motor.

## Sombras e eficiencia

`gfx_shadow` produz mascara de um retangulo arredondado deslocado, aplica filtro
box separavel horizontal/vertical e compoe a cor. Blur 0..64 pixels; trata-se
de sombra suave por box blur, sem alegacao de kernel gaussiano. A mascara usa
centros de pixels, com cantos suavizados pelo blur. O chamador fornece duas
matrizes de bytes, dimensionadas por `gfx_shadow_scratch`; nao ha heap/cache
interno. Scratch insuficiente, intervalo invalido ou sobreposicao com destino
falham sem alterar pixels. Scratch nao deve sobrepor os metadados do chamador.

O tamanho considera apenas a sombra visivel mais halo de blur. O halo preserva
o resultado nas bordas do clip: cortar o desenho nao altera a intensidade dos
pixels restantes. Para regiao vazia a consulta devolve zero e desenhar e no-op;
zero tambem sinaliza parametros invalidos na consulta. `gfx_shadow` distingue
invalidos (false) de operacoes vazias (true).

Fill opaco/clear empacota a cor uma vez por span e copia blocos de quatro pixels;
blit compativel copia linhas, sem conversao individual. Blur usa somas deslizantes,
O(area), sem loop proporcional ao quadrado do raio por pixel. Recorte antecede
loops de formas; linhas extremas sao recortadas antes de iterar. Essas sao
otimizacoes de algoritmo, sem promessa de FPS ou ganho medido de desempenho.
Nao executar desenho grande em IRQ/NMI ou com IRQs desabilitadas; o motor nao
possui scheduler, bloqueios ou pontos de preempcao proprios.

## Exemplo

```c
uint8_t pixels[64 * 48 * 4];
struct gfx_surface surface = {
    pixels, sizeof pixels, 64, 48, 64 * 4, GFX_ARGB8888
};
struct gfx_context canvas;
if (gfx_context_init(&canvas, &surface)) {
    gfx_clear(&canvas, 0xff101216);
    gfx_round_rect(&canvas, (struct gfx_rect){4, 4, 56, 40},
                   8, 0xff272b32, true, true);
    gfx_line(&canvas, -10, 24, 63, 24, 0x8080b8d9);
}
```

Retorno true significa parametros aceitos, inclusive operacoes completamente
fora do clip; false indica argumento/contexto/alias invalido. Chamadores devem
verificar retornos ao criar superfícies e ao usar scratch ou buffers externos.

## Testes e verificacao

```sh
make check-graphics2d-unit
make check-renderer-unit check-console-unit check-runtime-unit check-source-layout
make iso check-privileged
python3 scripts/check-kernel.py
python3 scripts/check-kernel.py --terminal --quick
python3 scripts/check-kernel.py --elf --quick
```

O novo alvo local integra `check-release` e usa GCC -O2 com ASan/UBSan.
[graphics2d_test.c](../tests/graphics2d_test.c) confere valores exatos de pixels
e bytes nos quatro formatos, source-over opaco/translucido, linhas em varios
octantes, circulos/elipses/contornos, cantos arredondados, cobertura AA, extremos
de gradientes, sombras com intensidades conhecidas, ampliacao/reducao e conversao.
Copia sobreposta usa um snapshot independente como oraculo para deslocamentos
positivos/negativos. Compara formas recortadas com o resultado integral, testa
scratch insuficiente/alias, formatos e comprimentos invalidos, padding/canarios,
2500 combinacoes de coordenadas hostis e a ponte com fonte builtin existente.

Validacao desta entrega: quatro alvos C (motor, renderer, console e runtime)
passaram com ASan/UBSan; checker de fontes e auditoria de 117 objetos passaram.
Kernel/ISO compilados; boot normal, terminal, limites do terminal e ELF passaram
em BIOS/UEFI, oito inicializacoes ao todo. O
[registro de validacao](measurements/v0.6-2d-validation.json) identifica fontes,
artefatos, comandos e hashes dos logs. A regressao completa das 27 suites e o
teste prolongado de estabilidade nao foram reexecutados nesta entrega.

As alteracoes e os resultados tambem sao registrados no CHANGELOG.
A referencia de desempenho da v0.5 permanece [separada](graphics-baseline.md);
nenhuma medicao da GUI ou nova release e atribuida a estes testes.
