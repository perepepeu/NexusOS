# Texto, fontes e recursos graficos

O texto em superficies reutiliza Terminus, o parser PSF2, UTF-8, grafemas e a
composicao Unicode do terminal. Os recursos pertencem ao chamador; carregar
uma fonte grafica nao altera a fonte do console, o idioma ou o diretorio atual.
O desenho continua inteiramente por software.

## Tipografia e texto

`graphics_text.h` oferece `gfx_text_measure` e `gfx_text_draw`. A medicao retorna
largura, altura, linhas e grafemas desenhaveis. A fonte inicial da interface e
Terminus 8x16, ja incluida no sistema; escala 1, espacamento horizontal zero e
dois pixels entre linhas resultam em celulas 8x18. Botoes usam altura sugerida
de 28 pixels, texto claro e contraste sobre cinzas escuros. A licenca existente
esta em [fonts/terminus/OFL.txt](../fonts/terminus/OFL.txt).

```c
struct gfx_text_options options = gfx_text_defaults();
options.horizontal = GFX_TEXT_CENTER;
options.vertical = GFX_TEXT_MIDDLE;
options.wrap = GFX_TEXT_WRAP_WORD;
struct gfx_text_metrics size;
const char *label = gfx_ui_label(GFX_UI_CANCEL, LOCALE_PT_BR);
bool ok = gfx_text_draw(&frame.canvas, (struct gfx_rect){8,8,120,28},
                       gfx_ui_font(), &options, label, strlen(label), &size);
```

O contexto, a fonte e os bytes de texto sao emprestados durante a chamada.
Fontes devem ser a fonte interna ou views imutaveis produzidas por
`psf2_open`/`psf2_index`; metadados e ponteiros arbitrarios nao constituem uma
fronteira de seguranca entre processos. O protocolo e o isolamento dos futuros
aplicativos continuam sujeitos ao [plano grafico](graphics-plan.md).

Alinhamentos esquerdo/centro/direito e topo/meio/base sao independentes.
Quebra por grafema nunca separa base e marcas; quebra por palavra usa espaco
ou tabulacao, recorrendo a grafemas para palavras longas. Tabulacoes avancam
ate a proxima coluna multipla de quatro. LF, CR e CRLF encerram linhas; uma
quebra final inclui uma linha vazia. Texto vazio mede zero. A altura inclui o
espacamento final da celula. Cada grafema ocupa uma celula, como no renderer
existente; nao ha fontes proporcionais, shaping complexo ou bidi novos.

O recorte combina a caixa de texto com o clip original sem modifica-lo.
Coordenadas negativas e caixas parcialmente visiveis sao aceitas. O fundo e
opcional; as cores usam ARGB direto e composicao alpha. Base e marcas sao
unidas em uma mascara de 256 bytes antes da composicao, evitando escurecer
pixels sobrepostos. Sequencias PSF2, NFC/NFD, marcas suportadas e fallback
reutilizam `renderer_cluster_glyphs`, tambem usado pelo renderer do console.

Cada chamada aceita ate 16384 bytes e 1024 linhas. UTF-8 invalido, controles
fora de tab/CR/LF, estilos e fontes invalidos sao rejeitados antes de pintar.
UFFFD explicitamente codificado e valido. Escala 1..4, espacamentos 0..16 e
limites de superficie do [motor 2D](graphics2d.md) continuam aplicados.
Fontes com sequencias ou sem indice limitam a 64 MiB o produto entre tamanho
da tabela e contagem de consultas estimada por chamada. A estimativa conta
grafemas para sequencias e cada escalar quando nao ha indice, inclusive marcas
dentro de um unico grafema; fallbacks podem consultar novamente o glifo base.

## Propriedade de fontes e imagens

`graphics_assets.h` separa validacao/decodificacao de alocacao e leitura.
`gfx_font_open_memory` copia os bytes PSF2 e cria seu proprio indice de aliases.
`gfx_image_open_memory` decodifica BMP para uma superficie ARGB8888 compacta.
Inicialize recursos com zero; uma chamada falha nao substitui o recurso e
carregar sobre um recurso ocupado retorna erro. `gfx_font_release` e
`gfx_image_release` liberam tudo, zeram a estrutura e toleram chamadas repetidas.

As versoes `gfx_font_load` e `gfx_image_load` recebem callbacks de arquivo e
memoria. O alocador fornece blocos exclusivos alinhados a pelo menos 16 bytes.
Leituras sao limitadas a 4096 bytes, aceitam progresso parcial e verificam
EOF apos o tamanho declarado. Falhas de leitura, fechamento, OOM, truncamento
ou crescimento detectado fecham o arquivo e liberam alocacoes parciais.
Callbacks e recursos permanecem no mesmo contexto de propriedade/PID.

Os adaptadores nativos usam o VFS e o heap existentes, em contexto de tarefa:

```c
struct gfx_image_resource image = {0};
if (gfx_image_load_vfs(&image, "/mnt/wall.bmp") == GFX_ASSET_OK) {
    gfx_blit(&frame.canvas, 0, 0, &image.surface,
             (struct gfx_rect){0,0,image.surface.width,image.surface.height},
             GFX_COPY);
    gfx_image_release(&image);
}
struct gfx_font_resource font = {0};
if (gfx_font_load_vfs(&font, "/mnt/interface.psf") == GFX_ASSET_OK) {
    /* Usar &font.font nas chamadas de texto antes de liberar. */
    gfx_font_release(&font);
}
```

O arquivo e aberto somente para leitura, dimensionado e reposicionado pelo
mesmo descritor. O adaptador nao depende de FAT32: qualquer montagem VFS que
suporte essas operacoes pode fornecer recursos. Fontes conservam os limites
PSF2 existentes: arquivo de 4 MiB, 65536 glifos, dimensoes ate 32x64 e 131072
aliases. Nao se deve liberar uma fonte enquanto texto a utiliza, nem uma
imagem enquanto um blit a consulta. Uma imagem desenhada por copia pode ser
liberada depois que o blit termina; o destino conserva os pixels.

## Perfil BMP inicial

O parser proprio le inteiros little-endian sem structs empacotadas ou APIs de
outro sistema. Aceita assinatura BM, cabecalho de arquivo de 14 bytes, DIB de
40 bytes, um plano, BI_RGB sem compressao, 24 ou 32 bits por pixel. Aceita
linhas bottom-up e top-down; padding de linha e ignorado. Saida sempre opaca:
o quarto byte de BMP 32-bit BI_RGB nao e interpretado como alpha.

Limites: 2048x2048, ate 16 MiB decodificados e arquivo de ate 20 MiB. Durante
o carregamento de imagem, entrada e saida coexistem; o pico pode chegar a
36 MiB, alem das estruturas. OOM retorna erro com limpeza. Arquivos de fonte
carregados pelo VFS passam a ser a copia possuida, evitando uma segunda copia.

Dimensoes, sinal da altura, pitch alinhado, offsets, tamanho declarado e payload
sao validados antes da alocacao de pixels. Reservados e contagens de paleta
devem ser zero; `sizeImage` deve ser zero ou o tamanho exato do payload.
Paletas, compressao, bitfields, DIBs estendidos e formatos diferentes sao
rejeitados. Esses limites intencionais evitam inferir formatos ambiguos.

As referencias de formato sao
[BITMAPFILEHEADER](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-bitmapfileheader)
e [BITMAPINFOHEADER](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-bitmapinfoheader).

## Icones, controles e idiomas

`graphics_resources.h` define doze desenhos originais de 24x24: inicio, pasta,
arquivo, terminal, ajustes, fechar, confirmar, voltar, avancar, abaixo,
informacao e alerta. Sao construidos com primitivas geometricas; nenhum
recurso proprietario externo e incluido. O raster aceita ARGB/ABGR com fundo
transparente; `gfx_icon_draw` compoe sobre o destino com 2304 bytes de scratch
na pilha, sem heap ou cache permanente.

Os recursos de pintura incluem botao, checkbox, radio e toggle, com estados
hover, pressionado, desabilitado, foco visual e marcado. Cinza grafite, texto
claro e detalhes azul-acinzentados seguem a identidade proposta. Sao funcoes
de pintura; o processamento de eventos e a infraestrutura de widgets serao
tratados nas etapas autorizadas correspondentes.

Oito rotulos usam o catalogo existente pt-BR/en-US: OK, cancelar, abrir,
fechar, voltar, avancar, carregando e recursos. `gfx_ui_label` recebe o idioma
explicitamente sem alterar o idioma global. O terminal conserva suas mensagens,
fontes, layouts e configuracoes anteriores.

## Validacao e reproducao

No ambiente de build WSL/Linux, execute na raiz do projeto:

```sh
make check-graphics-resources
```

O alvo executa quatro testes C com ASan/UBSan e -O2 e dois boots QEMU, BIOS e
UEFI. Os testes conferem pixels de texto/alinhamento, composicao de marcas,
recorte/canarios, UTF-8 e fontes invalidos, limites de trabalho, BMP 24/32-bit,
orientacoes/padding, truncamentos e 2000 mutacoes de imagens. Tambem verificam
OOM, streams parciais/falhos, VFS/RAMFS real, 30 ciclos de carga/liberacao,
doze icones distintos e todas as 32 combinacoes de estado dos quatro controles.

No kernel, `selftest=graphics-resources` cria fixtures temporarias pelo VFS,
carrega fonte/imagem e pinta dois frames localizados numa viewport de 160x160.
Assercoes conferem NFC/NFD, pixels PSF2/BMP e restauracao byte a byte da tela.
Recursos, arquivos temporarios, paginas e descritores sao liberados antes de
voltar ao terminal; console, idioma e cwd sao preservados. Este autoteste e
automatico e breve, sem alterar a inicializacao padrao.

Os [resultados e hashes](measurements/v0.6-graphics-resources-validation.json)
registram os testes efetivamente executados nesta entrega e seus limites.
