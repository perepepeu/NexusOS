# Teclado, layouts e UTF-8

Implementado apos a release v0.4. A versao publicada permanece inalterada.

- [x] Layout US e layout brasileiro ABNT2, selecionaveis no terminal.
- [x] Decodificacao fisica PS/2 separada das tabelas de layout.
- [x] Cedilha, Shift, Caps Lock, Alt direito como AltGr e teclas mortas.
- [x] Codificacao UTF-8, edicao por grafema e saida multibyte.
- [x] Teclado numerico, Num Lock e quatro niveis ABNT2.
- [x] Preferencia persistente e marcas combinantes arbitrarias.

## Selecionar o teclado

```text
nexus:/> keymap
Layout atual: US
Disponiveis: us, abnt2. Use keymap us ou keymap abnt2.
nexus:/> keymap abnt2
OK: Layout selecionado: ABNT2
nexus:/> echo ação, café, açúcar
ação, café, açúcar
nexus:/> keymap us
OK: Layout selecionado: US
```

A selecao vale imediatamente para novas teclas. Sem configuracao salva o boot
comeca em US. `config save /mnt/NEXUS.CFG` seleciona um FAT32 montado e habilita
a persistencia automatica do layout e das demais preferencias. Veja o
[guia de configuracoes](terminal-modern.md). Selecao invalida preserva
o layout atual. sysinfo tambem mostra o layout. US e o layout americano comum,
com aspas/acentos literais; nao e US International.

O comando precisa corresponder ao teclado fisico. No ABNT2, a tecla junto ao L
produz c-cedilha; a tecla extra junto ao Shift esquerdo produz barra invertida,
e a tecla extra junto ao Shift direito produz / e ?. Em teclados US sem essa
tecla extra, AltGr+Q produz / e AltGr+W produz ?.

## Acentos e modificadores

| Tecla ABNT2 | Resultado |
| --- | --- |
| Cedilha | ç; Shift ou Caps produz Ç; Shift+Caps volta a ç |
| Agudo, depois vogal | á é í ó ú, com variantes maiusculas |
| Shift+agudo, depois vogal | à è ì ò ù |
| Til, depois a/o/n | ã õ ñ |
| Shift+til, depois vogal | â ê î ô û |
| Shift+6, depois vogal | ä ë ï ö ü |
| Acento, depois Space | Acento literal |
| Mesmo acento duas vezes | Acento literal, sem composicao pendente |
| Acento, depois letra sem composicao | Preserva ambos, por exemplo ~x |
| Backspace apos acento pendente | Cancela somente o acento |
| AltGr+2 / AltGr+3 | ² / ³ |
| AltGr+[ / AltGr+] | ª / º |
| Shift+AltGr+2 | ½ |

AltGr e o Alt direito; Alt esquerdo continua modificador de atalhos. Ctrl+Alt
nao e um substituto de AltGr. Shift e Caps combinam apenas para letras; Caps
nao altera numeros, pontuacao ou simbolos AltGr, mas altera pares de letras
minusculas/maiusculas do terceiro e quarto niveis. Ctrl, Alt esquerdo, Escape,
Enter, Tab e navegacao cancelam uma composicao pendente. Ctrl+C/U tambem
cancelam a composicao e a linha no terminal. As quatro camadas do ABNT2 seguem
br(abnt2)/latin(basic) do xkeyboard-config 2.41. A composicao usa os pares canonicos
Unicode 17. O teclado numerico alterna numeros/navegacao com Num Lock e Shift,
com separador decimal virgula no ABNT2 e ponto no US. Isso nao adiciona outras
variantes XKB, como US International.

## Contrato de texto e edicao

O driver enfileira eventos fisicos com press/release, keycode e modificadores.
O tradutor de layout produz um ou dois valores escalares Unicode, sem chamar
o console durante IRQ1. Uma composicao nao suportada produz acento+caractere;
o terminal insere o par completo ou recusa o evento completo se nao couber.
Pause/Print Screen nao introduzem modificadores falsos. A fila continua
limitada a 63 eventos, com contador de descartes; overflow cancela o acento
pendente. Os testes incluem as duas teclas adicionais do ABNT2 e seu break.

O terminal armazena UTF-8 e mantem indices de bytes em fronteiras de grafemas.
Left/Right, Backspace e Delete avancam/removem um grafema completo; Home/End,
insercao no meio, rascunho e historico preservam a sequencia. A posicao do cursor
na serial e no framebuffer conta grafemas, em vez de bytes. O limite e
**127 bytes por linha**, incluindo o comando, sem contar o NUL; um caractere
que ultrapasse o limite e recusado inteiro. Tab completa comandos e caminhos.

Os caminhos e arquivos RAMFS podem conter UTF-8 dentro dos limites de bytes
do VFS. Isso nao adiciona criacao de LFN ao FAT32: o backend FAT continua
criando apenas nomes ASCII 8.3.

read(0) entrega um fluxo de bytes UTF-8, sem eco ou edicao automatica. Uma
leitura de tamanho 1 pode devolver parte de uma sequencia; os bytes restantes
sao preservados para as proximas leituras. O retorno mede bytes, como write.
Ctrl/Alt esquerdo e eventos de release nao viram texto. O teclado e compartilhado:
execute aplicativos interativos em primeiro plano, com o terminal aguardando.
O sysdemo le um byte por chamada e mostra a linha inteira recebida em Ring 3.
Ele tambem demonstra write com cada byte de uma sequencia UTF-8 em chamada separada.

O console decodifica UTF-8 mesmo quando dividido entre escritas, rejeita
overlongs, surrogates e valores maiores que U+10FFFF, e substitui sequencias
invalidas sem engolir o caractere ASCII seguinte. A fonte interna possui
minusculas, acentos latinos/cedilha e simbolos comuns. Unicode sem bitmap,
como emoji, aparece como um quadrado na tela; os bytes originais permanecem
na serial e nos arquivos. A edicao usa grafemas estendidos Unicode 17, incluindo
multiplas marcas combinantes. Fontes PSF2, sequencias e sobreposicao de marcas
estao descritas no [guia do renderizador](terminal-modern.md). Nao ha shaping
OpenType, texto bidirecional ou largura dupla de CJK. Acentos do teclado usam
caracteres precompostos quando existe um par canonico.

## Validar no WSL

```sh
make check-keyboard-unit
make check-grapheme-unit
make check-terminal-modern
make check-terminal-settings
make check-utf8-unit
make check-console-unit
make check-keyboard-layouts
make check-keyboard
make check-terminal
make check-syscalls
```

As unidades rodam com ASan/UBSan; o teste UTF-8 percorre todos os valores
escalares Unicode e cobre prefixos incompletos e entradas invalidas. O teste
de framebuffer compara cedilha inteira/fragmentada, distingue c de ç, confere
o cursor por celula e verifica guardas/padding em tela estreita.

check-keyboard-layouts inicia BIOS e UEFI e injeta teclas fisicas pelo QMP.
Confere US/ABNT2, AltGr/Shift+AltGr, cedilha, maiusculas, acentos, fallback,
Space/repeticao/cancelamento, insercao/remocao multibyte, historico/rascunho,
cwd e arquivos com nomes UTF-8, limite no meio de uma sequencia, Ring 3 com
read de um byte e write fragmentado, e retorno ao US. Relatorio e logs ficam
em build/keyboard-layouts-*. O check-release inclui essa suite e as unidades.

Referencia de mapeamento: tabelas locais br(abnt2) do xkeyboard-config no WSL,
e [documentacao oficial XKB](https://xkeyboard-config.freedesktop.org/doc/enhancing/).
