# Terminal e tipografia

Implementado apos v0.4, com a release publicada preservada.

- [x] Fonte monoespacada nativa de 8 x 16, com maiusculas e minusculas.
- [x] Cabecalhos e colunas alinhados em ps, top e outros diagnosticos.
- [x] Diretorio real preservado; leitura de caminhos longos e edicao sem wrap.

## Fonte e grade

Por padrao, o framebuffer usa Terminus 4.49.1 normal, com 1.356 glifos Unicode.
Cada celula padrao ocupa 8 x 16 pixels. Fontes PSF2 carregadas pelo VFS,
escala, espacamento e cores podem alterar a grade em execucao; consulte
[fontes e configuracoes persistentes](terminal-modern.md).
Os bitmaps originais incluem maiusculas, minusculas, acentos e cedilha.
Caracteres sem bitmap ainda usam um quadrado de substituicao. UTF-8 e mantido
na entrada, na edicao, nos arquivos e na serial.

As margens continuam com 24 pixels. Com a fonte padrao, a grade segue a resolucao real:
640 x 480 fornece 74 colunas e 27 linhas; 1024 x 768 fornece 122 x 45.
Quebra de linha, rolagem vertical, Backspace, cursor e viewport usam as
dimensoes novas. O framebuffer respeita pitch, formato RGB e limites de memoria.

O BDF original e a licenca SIL OFL 1.1 estao em [fonts/terminus](../fonts/terminus/README.md).
O build gera a tabela C localmente, sem baixar fontes ou exigir fontes instaladas
no computador. O script verifica SHA-256 e dimensoes de todos os glifos.
A ISO inclui a licenca em /boot/licenses/Terminus-OFL.txt. Ao distribuir o
kernel ELF separadamente, inclua tambem o aviso/licenca em fonts/terminus/OFL.txt.

## Tabelas

Use ps, top, threads, programs, memmap, disks, df e mount para ver as tabelas.
Os cabecalhos e dados usam o mesmo formatador:

- Numeros ficam alinhados a direita; nomes, estados e caminhos, a esquerda.
- Larguras numericas crescem para preservar PIDs, contadores e enderecos de
  64 bits. top mantem CPU%, ticks, modo e nome em colunas estaveis.
- ps mostra PID, PPID, estado, threads, ticks, status de saida, modo e nome.
- memmap preserva endereco, tamanho, codigo numerico e nome da categoria.
- df sem argumentos lista capacidade/livres em bytes e marca estimativas;
  df CAMINHO mantem o diagnostico detalhado de um volume.
- Campos textuais extensos terminam com reticencias; o corte respeita grafemas UTF-8.
  A coluna textual flexivel e ajustada a largura da tela. Valores numericos
  nao sao abreviados; valores excepcionalmente largos podem exigir mais
  colunas que uma tela muito estreita.
- Uma linha e emitida de uma vez na serial e no framebuffer. Caracteres de
  controle em nomes sao substituidos, evitando quebrar a estrutura da tabela.

## Prompt e caminhos longos

Um caminho curto continua aparecendo inteiro:

```text
nexus:/> cd /tmp
nexus:/tmp> mkdir documentos
nexus:/tmp> cd documentos
nexus:/tmp/documentos> pwd
/tmp/documentos
```

Em caminhos extensos, o prompt conserva o primeiro componente e os ultimos
diretorios completos que couberem, por exemplo nexus:/tmp/.../documentos>.
Se o proprio nome final for longo demais, ele e abreviado no meio, preservando
inicio e final. A abreviacao respeita fronteiras de grafemas UTF-8 e ocupa no maximo metade
da largura de edicao, deixando espaco para digitar.

Essa representacao e apenas visual. pwd e a resolucao de caminhos relativos
usam o caminho completo. clear, historico, diagnosticos, troca de layout e
execucao de um programa filho preservam o cwd do terminal. Um cd que falha
tambem conserva o diretorio. cd .. sobe um nivel; cd / volta a raiz.
Nao ha persistencia automatica do cwd entre boots.

O framebuffer usa sua grade real para rolar a linha editavel horizontalmente.
A serial usa no maximo 80 colunas, ou a largura menor do framebuffer. O prompt
e compartilhado; cada viewport mostra a porcao da linha ao redor do cursor,
sem partir um caractere multibyte ou alterar o comando armazenado. O limite
continua em 127 bytes UTF-8; use pwd para consultar um cwd maior que essa linha.

## Validacao

```sh
make check-console-unit
make check-table-unit
make check-terminal-view-unit
make check-terminal-ui
make check-diagnostics
make check-terminal
make check-keyboard-layouts
```

As unidades usam ASan/UBSan. Verificam 8 x 16, maiusculas/minusculas, cedilha,
pitch/guardas/rolagem/cursor, alinhamento Unicode, inteiros de 64 bits,
abreviacao por componentes e limites do viewport sem cortar UTF-8.

check-terminal-ui roda QEMU BIOS 640 x 480 e UEFI 1024 x 768, com um disco
descartavel. Confere as posicoes das colunas em processos sob carga, threads,
programas, memoria, montagens e discos; verifica df, cwd profundo apos varios
comandos, falha de cd, execucao de ELF filho e retorno ao diretorio anterior.
Digita e edita uma linha maior que o viewport e verifica o comando integral.
Cada redraw serial deve caber em uma linha e ser UTF-8 valido.

Relatorio: build/terminal-ui-results.json. Capturas para revisao visual:
build/terminal-typography-{bios,uefi}.png e build/terminal-paths-{bios,uefi}.png.
Os testes de diagnostico/processos/memoria, video e teclado UTF-8 continuam
disponiveis; check-release inclui as novas unidades e a suite terminal-ui.

Fonte: [projeto Terminus](https://terminus-font.sourceforge.net/).
