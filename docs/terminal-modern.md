# Terminal, fontes e internacionalização

O terminal usa um registro único de 57 comandos em `locales/commands.tsv`.
`help COMANDO` e `COMANDO --help` consultam a mesma descrição, sintaxe e exemplo.
As opções específicas ficam em `locales/options.tsv`. A ajuda é processada antes
de executar o comando, inclusive em comandos como `shutdown` e `rm`.

## Uso

```text
help font
help devices
devices
devices 1
font --help
keymap abnt2
lang en-US
lang pt-BR
font info
font load /mnt/TERM.PSF
font size 2
font spacing 1 2
color dcebf5 101820
scroll up
scroll end
config show
```

`Tab` completa comandos e caminhos. Quando há várias correspondências, insere
o prefixo comum e lista até 32 alternativas. Diretórios terminam em `/`.
Arquivos com espaços são escapados automaticamente. A conclusão também funciona
no meio da linha e dentro de aspas ainda abertas, preservando os argumentos à direita.

Aspas simples e duplas agrupam argumentos. Fora das aspas, `\` escapa o próximo
caractere. Dentro de aspas duplas, escapa `"` e `\`. `--` encerra o processamento
de opções, e `--help` entre aspas é um argumento literal. Não há expansão de
variáveis, globbing, pipes nem execução de scripts.

```text
mkdir "/tmp/meus documentos"
write '/tmp/meus documentos/nota' "ação e café, com  dois espaços"
cat /tmp/meus\ documentos/nota
echo -- --help
```

Argumentos separados são unidos por um espaço em `echo`, `write` e `append`.
Para preservar espaços internos ou finais, use aspas. Linhas continuam limitadas
a 127 bytes UTF-8 e 16 argumentos, incluindo o nome do comando. Um erro de análise
cancela a execução inteira. O histórico de comandos mantém oito entradas.

O scrollback é independente do histórico de comandos: guarda 32.768 eventos
Unicode e descarta as linhas mais antigas quando enche. `Shift+PageUp` e
`Shift+PageDown` navegam 12 linhas. A próxima tecla de edição retorna ao texto
atual. `clear` e `scroll clear` descartam o histórico visual, preservando o diretório.

## Persistência em FAT32

`make run` inicia sem disco de dados. Para experimentar a persistência em uma
imagem nova, execute no WSL, a partir da pasta do projeto (requer `dosfstools`):

```sh
make iso
python3 - <<'PY'
from pathlib import Path
import subprocess
disk = Path("build/preferences-demo.raw")
with disk.open("xb") as image:
    image.truncate(64 * 1024 * 1024)
subprocess.run(["mkfs.fat", "-F", "32", str(disk)], check=True)
PY
qemu-system-x86_64 -machine q35 -accel tcg -m 256M -boot d -net none \
  -cdrom build/nexusos.iso -display gtk -serial mon:stdio \
  -device piix3-ide,id=storageide \
  -drive file=build/preferences-demo.raw,if=none,id=settings,format=raw \
  -device ide-hd,drive=settings,bus=storageide.0,unit=0
```

O script recusa sobrescrever uma imagem existente. Nas próximas inicializações,
execute apenas o comando QEMU, conservando o mesmo `.raw`. Para testar uma fonte,
copie um arquivo PSF2 para a imagem enquanto o QEMU estiver fechado, por exemplo
`mcopy -i build/preferences-demo.raw /caminho/fonte.psf ::/TERM.PSF`.

O primeiro salvamento exige um FAT32 existente, consistente e montado para escrita:

```text
disks
mountfatrw ata0 /mnt
config save /mnt/NEXUS.CFG
keymap abnt2
lang en-US
sync
shutdown
```

Use o disco correto mostrado por `disks`. Esses comandos não criam nem formatam
volumes. Em disco particionado, forneça os limites ao montar:
`mountfatrw DISCO DIRETORIO LBA SETORES`.

O arquivo fica obrigatoriamente na raiz do FAT32. `config save /mnt` também é
aceito. Após esse primeiro salvamento, alterações de idioma, layout, cores,
fonte, escala e espaçamento são salvas automaticamente no mesmo volume. Ele pode
estar desmontado: o sistema o monta temporariamente em `/cfg` e o desmonta ao
terminar. Volumes ocupados, somente leitura ou com erro podem impedir a gravação.
Nesse caso a alteração permanece ativa em RAM e o terminal avisa sobre a falha.
`config show` indica a persistência, alterações pendentes e a geração atual.

No boot, a procura é somente leitura, em FAT32 de disco inteiro e partições
primárias MBR do tipo 0x0b/0x0c. GPT, partições estendidas e outros sistemas de
arquivos não participam dessa procura. O primeiro volume com configuração válida
é selecionado. Sem configuração válida, os padrões são US, pt-BR e Terminus 8×16.

`NEXUS.CFG` e `NEXUS.BAK` alternam gerações, validadas por checksum FNV-1a.
Fontes externas têm cópias `NEXUS0.PSF`/`NEXUS1.PSF`, com checksum próprio.
Os dados da fonte são sincronizados antes do registro de configuração. Um registro
ou fonte danificado permite tentar a outra geração. Isso reduz a exposição a uma
gravação incompleta, mas não transforma FAT32 em um sistema com journal nem garante
recuperação de qualquer corrupção ou perda de energia.

`config load /mnt/NEXUS.CFG` carrega a melhor geração válida do volume montado.
`config reset` restaura os padrões e os persiste se houver um volume selecionado.
Arquivos de configuração inválidos não são executados como comandos.

## Unicode, teclado e fontes

O decodificador de scancodes permanece separado do layout. US e ABNT2 incluem
Shift, Caps Lock, Ctrl, Alt e teclado numérico com Num Lock. No ABNT2, AltGr e
Shift+AltGr acessam o terceiro e quarto níveis, incluindo cedilha e teclas mortas.
Composição de teclas mortas usa os pares canônicos do Unicode, com saída literal
quando não existe composição. Trocar o layout cancela uma composição pendente.

Entrada, movimentação do cursor, remoção, tabelas e viewport usam grafemas
estendidos Unicode 17.0, em vez de contar bytes ou apenas caracteres isolados.
Uma base com múltiplas marcas combinantes é editada como uma unidade. A segmentação
passa os 766 casos oficiais de `GraphemeBreakTest.txt`, incluindo regras de emoji,
indicadores regionais e conjunções índicas.

O carregador PSF2 aceita versão 0, tabela Unicode opcional, aliases e sequências.
Valida cabeçalhos, bitmaps e UTF-8 antes de substituir a fonte ativa. Limites:
4 MiB por arquivo, 65.536 glifos, 131.072 aliases, largura 1–32 e altura 1–64 pixels.
Escala inteira de 1 a 4 e espaçamento horizontal/vertical de 0 a 16 pixels.
Uma configuração que não cabe no framebuffer ou usa cores iguais é rejeitada.
O tamanho é alterado por escala de bitmap, sem rasterização vetorial.

O renderizador aceita uma superfície RGB de 32 bits e pode ser reutilizado por
uma GUI sem depender do console, VFS, heap ou interrupções. Respeita pitch, máscaras
RGB e recorte. Usa sequências da fonte, composição canônica e sobreposição de marcas.
Sem glifo pré-composto, preserva a base e sobrepõe as marcas disponíveis. Glifos
ausentes recebem um indicador. A cobertura visual depende da fonte: não há shaping
OpenType, algoritmo bidirecional ou promessa de tipografia completa para todos os
escritos. Não há limite específico de duas marcas combinantes por grafema.

## Traduções

`locales/pt-BR.json` e `locales/en-US.json` guardam mensagens identificadas por
enumeração gerada. O build valida IDs, formatos e metadados dos comandos. Mensagens
ausentes em pt-BR usam en-US. Um idioma inválido preserva o idioma ativo.

Ajuda, erros do VFS/ELF/FAT32, configurações e diagnósticos do terminal são traduzidos
em execução. Nomes de comandos, caminhos, estados de processo e códigos técnicos
permanecem estáveis. Logs emitidos antes de carregar a configuração de disco usam
o idioma padrão do boot. O conteúdo dos arquivos e a saída dos aplicativos não são
traduzidos automaticamente.

## Validação

```sh
make check-shell-unit check-completion-unit check-settings-unit
make check-keyboard-unit check-grapheme-unit check-renderer-unit
make check-console-unit check-table-unit check-terminal-view-unit
make check-terminal-modern
make check-devices
make check-terminal-settings
make check-release
```

Os testes unitários usam AddressSanitizer e UndefinedBehaviorSanitizer. Os vetores
do teclado foram obtidos independentemente do driver a partir de xkeyboard-config
2.41, usando libxkbcommon 1.6.0. Os dados Unicode oficiais estão fixados por SHA256.

Os testes QEMU usam discos temporários próprios. Verificam ajuda dos 57 comandos
nos dois idiomas, conclusão de caminhos com espaços, edição e aspas, scrollback,
troca de idioma/layout, PSF2 inválido, recarga de fonte sem vazamento, cores e escala,
persistência após reboot, recusa de escrita em volume somente leitura sem alterar
o disco, recuperação da geração anterior e identidade de duas partições MBR.

`make check-release` reúne 27 suítes, incluindo terminal, dispositivos, fundamentos
e GDB, com no máximo duas VMs simultâneas. O resultado fica em `build/release-check.json`, associado
ao SHA256 da ISO efetivamente testada. Capturas de framebuffer ficam em
`build/terminal-modern-{bios,uefi}.ppm` e `build/terminal-font-{bios,uefi}.ppm`.

Fontes de referência: [Unicode UAX #29](https://www.unicode.org/reports/tr29/tr29-47.html),
[formato PSF](https://kbd-project.org/docs/font-formats/font-formats-1.html) e
[xkeyboard-config](https://gitlab.freedesktop.org/xkeyboard-config/xkeyboard-config).
