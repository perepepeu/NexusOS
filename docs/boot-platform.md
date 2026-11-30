# BootInfo e plataforma PC

## Contrato de entrada

`kernel/include/boot_info.h` define o contrato generico. `boot_prepare` e a
entrada do backend selecionado; publica uma unica instancia por `boot_info_install`.
`boot_get_info` e `boot_option` consultam essa instancia. Nenhuma estrutura Limine
e exposta ao kernel, HAL, drivers, plataforma ou backend de CPU atuais.

O adaptador em `boot/limine` mantem requests e revisao do protocolo e converte
respostas por `boot_limine_convert`. A conversao pura e testavel sem iniciar uma
CPU virtual. O kernel recebe descritores contiguos, sem arrays de ponteiros para
estruturas do bootloader.

| Dado | Contrato |
| --- | --- |
| Identificacao | Nome do protocolo, bootloader e versao; strings copiadas. |
| Cmdline | String copiada, ate 4095 bytes mais NUL; tokens separados por espaco/tab. |
| Memoria | Base, comprimento, classe e atributos; ate 1024 regioes validas. |
| Video | Ate 16 descritores com endereco, dimensoes, pitch, bpp e mascaras RGB. |
| Modulos | Ate 64 descritores, nome/path copiados e dados reservados emprestados. |
| Enderecos | Disponibilidade explicita de direct map e bases fisica/virtual do kernel. |
| Firmware | BIOS/UEFI32/UEFI64/desconhecido, RSDP fisico e referencia opaca a Device Tree. |

Strings de metadados usam buffers de 256 bytes incluindo NUL. Identificacao ou
cmdline grande demais e recusada; nomes/paths de modulo que seriam necessarios
e nao cabem tornam o descritor invalido. Nao se usa um prefixo truncado como nome
valido. Path longo que nao e usado, porque ha um nome valido, nao invalida o modulo.
Video e modulos indicam truncamento explicitamente. O catalogo ELF conserva seus
limites de oito programas e inspecao dos 32 primeiros modulos.

O snapshot possui seus metadados e copia campos antes de publicar. Bytes de
modulos, framebuffer e eventual DT permanecem emprestados: o kernel nao pode
reclamar essas regioes enquanto forem usadas. O boot atual nao implementa uma
fase de reclamacao de memoria do bootloader. A copia de metadados nao libera
payloads nem cria novas paginas utilizaveis.

## Mapa generico

`memory_detect` valida o mapa convertido antes de PMM e descoberta de firmware:
ordem, limites, overflow e sobreposicao com memoria utilizavel/reclamavel.
Respostas ausentes, contagens excessivas e entradas nulas sao representadas
para preservar os erros anteriores; nenhum consumidor pode iterar um mapa antes
de valida-lo. Contagem acima do limite e sinalizada sem copiar alem do buffer.

Classes definem a politica; `source_type` e apenas diagnostico numerico para
preservar a exibicao do mapa. `MEMORY_REGION_FIRMWARE_MAPPED` distingue reservas
que o provedor garante mapeadas. O PMM continua usando somente memoria utilizavel,
sem interpretar tipos do Limine. Uniao de regioes, exclusao da pagina zero,
contagens acima de 4 GiB e nomes apresentados no terminal foram preservados.

## CPU e plataforma

`interrupts_init` prepara tabelas, politica da CPU e roteamento local x86-64,
mantendo IRQs desabilitadas. `platform_early_init`, em `platform/pc/boot.c`,
configura o PIC, registra a fonte PIT pela HAL e habilita IRQs somente ao final.
O callback de ticks pertence ao kernel generico. A ordem observavel, o periodo,
as pilhas de excecao e o EOI antes de preempcao permanecem.

Descoberta ACPI fica em `platform/pc/acpi.c`. Recebe RSDP fisico e callback de
leitura limitado, valida assinaturas, checksums e tamanhos e percorre RSDT/XSDT,
FADT e DSDT para reset/S5. O leitor do runtime autoriza apenas intervalos ACPI,
NVS ou reservas marcadas como mapeadas, sem overflow ou lacunas. Tabelas comuns
tem limite de 1 MiB, e o RSDP estendido, 4096 bytes.

O resultado e um conjunto de valores copiados. `platform/pc/power.c` executa a
politica de energia existente, incluindo sincronizacao VFS, portas suportadas,
fallback PS/2 e falha controlada quando S5 nao esta disponivel. O parser puro
nao executa I/O de energia. Nao foi adicionado um interpretador AML geral.

## Ausencias e futuros backends

Foram preservados os codigos fatais: revisao do protocolo (1), identificacao
ausente (2), enderecos obrigatorios (4) e mapa invalido/ausente (6). Sem video
valido, usa serial; sem modulos, o volume de boot fica vazio. Sem cmdline, nao ha
opcoes. Sem identificacao de firmware, o tipo e desconhecido; RSDP continua sendo
uma informacao independente. Sem ACPI suportado, shutdown fica indisponivel e
reboot pode usar o fallback existente. A execucao de S5 e reset fica separada
da descoberta, com capacidades e erros na [HAL de energia](hal-power.md).

A referencia DT e opaca; `device_tree_bytes` permanece zero porque nenhum blob
foi validado. Um futuro backend devera validar endereco/tamanho/formato antes
de interpretar propriedades, e fornecer a inicializacao da sua plataforma.
Isso prepara a interface sem implementar Device Tree, outra CPU, SMP ou outro
bootloader. O adaptador de framebuffer converte os descritores de boot para um
modo de video generico consumido pelo console; veja [Dispositivos](devices.md).

## Verificacao

`check-boot-info-unit` e `check-platform-acpi-unit` usam ASan/UBSan com
otimizacao, cobrindo snapshot, limites, ausencia, firmware, tokens, DT opaco,
checksums, intervalos, RSDT/XSDT e fallbacks. Os testes existentes de memoria,
PMM, console e bootfs conservam sua cobertura; fixtures Limine ficam nos testes
do adaptador, sem contaminar a implementacao generica.

O checker rejeita tipos/constantes e includes Limine nos diretorios genericos.
`check-basics.py` preserva seus casos e acrescenta firmware ausente. O boot real
exige o marcador BootInfo e a identificacao BIOS/UEFI correta. A configuracao de release possui 27 suites e inclui os alvos unitarios de
BootInfo e ACPI. Os resultados finais ficam nas [notas da v0.5](releases/v0.5.md).
