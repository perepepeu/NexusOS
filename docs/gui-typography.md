# Tipografia da interface gráfica

Desktop e Aparência usam DejaVu Sans proporcional, em máscaras alpha de 8 bits.
O atlas contém ASCII e Latin-1 imprimíveis (191 glifos por tamanho), a 14 e
20 px, com altura de linha 18 e 24 px. São 52.797 bytes de cobertura e 6.112
de metadados: **58.909 bytes constantes**, sem heap ou cache mutável.

O recurso é derivado da fonte em `assets/fonts/DejaVuSans.ttf`, com SHA256
`ae7b7855e115a5966d8b1b3f80f254ccc117ec86f9965e202ee2940453837280`.
A [licença do projeto DejaVu](https://dejavu-fonts.github.io/License.html)
permite sua distribuição com os avisos; a cópia acompanha o repositório e
`boot/licenses/DejaVu-License.txt` na ISO. Os ícones do Dock são desenhos
originais do NexusOS, definidos em `gui/desktop.c`.

## Build e regeneração

O build normal usa somente Python padrão: `scripts/build-ui-font.py` verifica
o hash da fonte e transforma o atlas versionado em `build/include/ui_atlas.inc`.
Isso evita exigir FreeType/Pillow para compilar o sistema. Para rasterizar
novamente no host com Pillow instalado:

```sh
python3 scripts/build-ui-font.py --rasterize
make iso
make check-ui-style-unit
```

O atlas versionado foi produzido com Pillow 12.0.0. Regenerações em outra
versão do rasterizador devem ser conferidas visualmente e por testes. O TTF
fica no repositório como fonte do recurso; não é interpretado nem carregado
pelo kernel ou pelos aplicativos no sistema em execução.

## Contratos e limites

`ui_text` recorta a caixa ao clip existente e compõe cobertura sobre o fundo.
Medição e desenho usam os mesmos avanços em 1/64 px. Marcas latinas decomponíveis
reutilizam a composição Unicode existente; caracteres fora do atlas usam o
fallback builtin. Não há shaping complexo, kerning entre pares, fonte em negrito
ou rasterização em tamanhos arbitrários neste checkpoint. O atlas não promete
cobertura completa do Unicode; texto e edição legados continuam no caminho
existente da LibGUI.

As configurações Terminus/PSF2, escala, cores e grafemas do terminal não são
alteradas. Os exemplos Controles, Notas e Informações conservam seu renderizador
anterior até aprovação visual. O atlas é ligado somente ao cliente que o usa;
adicioná-lo ao arquivo estático não o inclui nos demais executáveis.

Os tokens em `gui/include/ui_style.h` centralizam paleta, espaçamento básico
de 4 px e tamanhos tipográficos. O sistema mantém composição em software,
transparência controlada, recorte e um teto de 30 FPS.
