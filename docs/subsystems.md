# Preservacao dos subsistemas genericos

## Contratos e verificacoes

A separacao da HAL conserva as interfaces publicas de arquivos, executaveis,
entrada, texto e configuracoes. O comando abaixo executa 19 alvos unitarios,
o checker de fronteiras e 11 suites QEMU, com no maximo duas VMs simultaneas:

```sh
make check-subsystems
```

As suites usam BIOS/UEFI. A verificacao ELF usa `--quick`, com 128 MiB por modo;
nao substitui testes em outras quantidades de memoria nem a release completa.
Discos de escrita sao descartaveis e pertencem aos testes.

| Contrato preservado | Evidencia local | Suite QEMU |
| --- | --- | --- |
| VFS e RAMFS | vfs, ramfs, bootfs | vfs, ramfs |
| FAT32 leitura/escrita | fat32, fat32-write | fat32, fat32-write |
| Persistencia e recuperacao de arquivos | fat32-write | fat32-write, fs-integration |
| Montagens, descritores e caminhos | vfs | vfs, fs-integration |
| Execucao de ELF pelo VFS | elf, address-space | elf, fs-integration |
| 57 comandos documentados | shell e baseline de compatibilidade | terminal-modern, devices |
| Ajuda individual e autocompletar | shell, completion | terminal-modern, devices |
| Layouts US e ABNT2 | keyboard com vetores independentes, utf8 | keyboard-layouts |
| Unicode e grafemas | utf8, grapheme, table | keyboard-layouts, terminal-modern |
| Terminus e carregamento PSF2 | renderer, console | terminal-settings, terminal-ui |
| Renderizador reutilizavel | renderer, console | terminal-settings, terminal-ui |
| Cores, escala, espacamento e scrollback | renderer, settings, terminal-view, terminal-prompt | terminal-settings, terminal-modern, terminal-ui |
| pt-BR e en-US | shell, settings | terminal-modern, terminal-settings, devices |
| Configuracoes persistentes e geracao anterior | settings | terminal-settings |
| Fronteiras genericas | check-source-layout | Execucao pelos mesmos consumidores |

Os nomes locais da tabela correspondem a alvos `check-NOME-unit`, exceto o
checker. Esses testes cobrem falhas, limites, rollback e recuperacao, alem dos
fluxos normais; suas assercoes existentes continuam ativas.

## Comandos e metadados

`locales/commands.tsv` continua sendo a fonte do registro e da ajuda. O baseline
em `tests/fixtures/commands-v0.5.txt` e um contrato de compatibilidade: preserva
os 57 nomes e seus grupos, minimo/maximo de argumentos e indicacao de caminhos.
O teste de shell tambem exige descricao, sintaxe e exemplo nos dois idiomas.

O baseline evita que a remocao acidental de um comando passe despercebida quando
um teste percorre apenas o registro atual. Ele permite novos comandos; mudancas
intencionais nos contratos existentes exigem revisao do baseline e dos testes.
A ajuda e a conclusao continuam usando o registro unico, sem outra tabela no
produto. `devices` continua consultando somente metadados do catalogo existente.

## Fronteiras e identidade

O checker existente rejeita includes privados x86, instrucoes de CPU em codigo
compartilhado e vazamento de tipos Limine. A protecao dos subsistemas tambem
rejeita chamadas diretas de portas e MMIO nos arquivos de VFS, RAMFS, bootfs,
FAT32, fontes, PSF2, texto, renderizacao, configuracoes, shell e dispositivos.
Aliases publicos de preservacao de IRQ continuam permitidos.

O VFS e o runtime FAT32 usam contratos publicos de arquivos, blocos e HAL.
Calendario FAT32 usa a interface de calendario; carregamento de fontes usa VFS;
renderizacao recebe superfices genericas; ELF conserva seu backend nativo
isolado. A verificacao nao implica suporte a outra CPU ou sincronizacao SMP.

Antes das suites, o runner captura SHA256 da ISO, kernel e todos os ELF de
usuario existentes, incluindo as versoes canonicas em `build/x86_64/` e suas copias, alem de uma assinatura das fontes, testes, scripts, dados
de idioma/fontes/Unicode e configuracao de compilacao, incluindo `mk/*.mk` e suas subpastas. Ao final, exige identidade
inalterada. Alterar essas entradas durante o teste invalida o resultado.

`build/subsystems-check.json` registra comandos, resultados e logs por suite.
O relatorio anterior e removido antes da execucao para evitar confundir builds.
Falha de suite ou mudanca de identidade termina com erro e permanece no relatorio.
A execucao completa de release continua disponivel por `make check-release`;
este conjunto por assunto nao declara aprovacao das 27 suites de release.

## Guias

- [VFS](vfs.md), [RAMFS](ramfs.md), [FAT32](fat32.md) e [escrita FAT32](fat32-write.md).
- [Arquivos, processos e ELF](fs-integration.md) e [API/ABI](syscall-elf-boundary.md).
- [Terminal e configuracoes](terminal-modern.md), [dispositivos](devices.md) e [organizacao das fontes](source-layout.md).
