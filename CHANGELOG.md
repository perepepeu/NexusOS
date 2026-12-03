# Historico de versoes

## Em desenvolvimento

- Primeira versão do refinamento visual do desktop e Aparência, aguardando aprovação visual: fundo grafite discreto, Dock com ícones originais de 40 px, hover e indicação de foco, sem atalhos duplicados. Aparência com área de 448×400, grupos separados, controles funcionais, Aplicar e feedback de gravação em português e inglês.
- Atlas proporcional suavizado DejaVu Sans 14/20 px, com licença incluída na ISO e tokens visuais compartilhados. Publicação opcional em faixas na LibGUI congela o estado durante o upload e mantém as quotas, a ABI e o teto de 64 páginas; o terminal conserva Terminus/PSF2 e suas configurações.

- Ambiente de desktop em processo proprio, com papeis de parede geometricos originais, atalhos, barra superior, relogio pela HAL, indicador de idioma/layout e menu Nexus. Dock centralizado, arredondado e transparente, com icones, indicadores de execucao/foco, ampliacao suave, restauracao de minimizadas, lista de janelas e Alt+Tab. Paleta escura e metalica, sombras/gradientes, fontes e textos pt-BR/en-US reutilizam a infraestrutura existente.
- Informacoes e Aparencia executam em Ring 3. Preferencias de fundo, animacoes/duracao, ampliacao e idioma usam o mecanismo NEXUS.CFG/NEXUS.BAK com checksum, geracao e leitura de registros legados. Extensao IPC limitada, com aplicacao autorizada somente ao PID de Aparencia; sem novos drivers/syscalls. Menus de energia exigem confirmacao e chamam a HAL apos encerrar a sessao. Tela preservada pelo pai permite retorno seguro apos termino abrupto da tarefa; console continua mantendo historico durante a GUI.

- Validacao do desktop: oito alvos C com ASan/UBSan, build/ISO e auditoria de 146 objetos aprovados. Treze boots QEMU cobrem desktop/persistencia/termino abrupto em BIOS/UEFI, confirmacao/cancelamento de energia com eventos reais do guest, LibGUI e regressao de fontes/configuracoes/recuperacao/particoes. 36 capturas PNG conferidas, tela e mouse restaurados, RAM/heap/FDs recuperados; clientes Info/Aparencia usam 61/64 e 62/64 paginas. Resultados e hashes registrados; 36 suites configuradas, sem alegar regressao completa ou soak.

- LibGUI estatica em modo usuario com API C versionada, criacao/encerramento de janela, eventos bloqueantes, coordenadas de cliente e publicacao segura sobre a ABI 18..22 existente. Uploads limitados por chamada retomam apos backpressure sem alterar o frame em envio; callbacks desenham somente no canvas proprio. Posicao inicial MOVED fornecida pelo servidor, sem novas syscalls ou drivers.
- Controles de texto/grafemas Unicode, botoes arredondados, textboxes, paineis, checkbox, progresso, scrollbar, menus, sliders e dialogos modais. Navegacao por teclado, quatro estados e temas centralizados; exemplos Controls e Notes ligados em ELFs distintos para Ring 3, respeitando as 64 paginas por processo. make run-libgui inicia o diagnostico e F12 restaura o terminal; guias e exemplos C documentados.

- Validacao da LibGUI: seis alvos C com -O2/ASan/UBSan, exemplo C documentado compilado, build/ISO e auditoria de 144 objetos aprovados. Oito boots QEMU de LibGUI/F12, janelas e compositor em BIOS/UEFI; 46 capturas verificadas, retorno ao terminal US/ABNT2, PMM 8->8/heap 0->0. ELFs independentes usam 62/64 paginas por processo e encerram normalmente; fechamento durante upload e saida forcada validados. 35 suites configuradas, sem alegar regressao completa ou soak.

- Compositor portavel por software com fundo em gradiente, Z-order, recorte, alpha, sombras suaves, descarte de areas opacas cobertas, dirty regions e cursor por ultimo. Superficies privadas com publicacao validada pela syscall 22, quotas por PID e referencias imutaveis preservam pixels durante animacoes e encerramento inesperado; coleta apos a ultima leitura, sem ampliar mapas de usuario.
- Motor de animacoes por tempo monotono com interpolacao de posicao, dimensao e opacidade, curvas de aceleracao/desaceleracao e deformacao Genie progressiva original para abrir/fechar/minimizar/restaurar. Destinos seguem os icones reais; duracao configuravel, desativacao, cancelamento/reversao e fallback adaptativo. make run-compositor integra dois aplicativos Ring 3 que desenham seus pixels; F12 restaura o terminal. Servidor grafico de producao e desktop automatico continuam posteriores.

- Validacao do compositor: sete alvos C com ASan/UBSan, pixels exatos de alpha/recorte/oclusao, quotas, OOM, referencias, animacoes simultaneas e cancelamento aprovados. Build/ISO, checker e auditoria de 144 objetos; 12 boots QEMU de compositor/F12, janelas, IPC e syscalls/read em BIOS/UEFI, com 30 capturas e PMM 8->8/heap 0->0. FPS, latencia e CPU registrados no guia; qualidade maxima por software e lenta no QEMU e possui fallback adaptativo. 34 suites configuradas, sem alegar regressao completa ou soak.

- Gerenciador de janelas portavel com propriedade por endpoint/PID, oito janelas globais e quatro por processo, titulos UTF-8, bordas arredondadas, arraste, resize, botoes e minimizar/maximizar/restaurar. Geometria normal preservada, foco/Z-order, hit testing nos cantos e visual ativo/inativo; icones associados por handle e limpeza apos encerramento.
- Captura pelo compositor e encaminhamento por token fisico de uso unico permitem selecionar janelas inativas sem entregar eventos ao aplicativo errado. Titulos limitados, consultas/registro privilegiados e verificacao de vagas preservam isolamento e backpressure, sem novas syscalls ou drivers. Modo diagnostico make run-windows integra dois aplicativos Ring 3, cursor, dirty regions e retorno ao terminal; compositor de superficies e Dock completo permanecem posteriores.
- Validacao de janelas: sete alvos C com -O2/ASan/UBSan, oito direcoes de resize, cinco mil gestos hostis, quotas e isolamento aprovados; checker, build/ISO e auditoria de 140 objetos. Sete boots QEMU de janelas/F12, IPC e layouts; 14 capturas conferidas e revisao visual, limpeza de processos, retorno ao terminal US/ABNT2 e PMM 8->8/heap 0->0. Filas independentes de mouse/GUI e cancelamento de gestos em perdas reais validados. Resultados e hashes registrados; 33 suites configuradas, sem alegar regressao completa ou soak.

- Broker grafico com filas limitadas por aplicativo, mensagens NGP 0.1 de 64 bytes, handles/epocas sem reciclagem e remetente definido pelo kernel. Extensao INT80 18..21 preserva as chamadas 0..17; compositor somente por concessao do supervisor, sem envio direto entre clientes.
- Eventos de teclado Unicode, movimento, botoes, roda, foco, criacao/fechamento, resize e minimizar/maximizar/restaurar. Registros de janela validam propriedade sem antecipar o gerenciador visual. Espera por destinatario com prazo ou bloqueio infinito, wake seguro em IRQ, backpressure, agrupamento de movimentos e barreira de perda evitam polling e estados de teclas presos. Encerramento limpa filas e desperta clientes; morte do compositor invalida a sessao.
- Validacao de eventos/IPC: sete alvos C com ASan/UBSan, 384 vetores de teclado, dez mil movimentos agrupados, mil ciclos de limpeza e auditoria de 136 objetos aprovados. Dez boots QEMU de IPC, syscalls/read, apresentacao e layouts em BIOS/UEFI; dois clientes Ring 3 recebem entrada fisica durante frames fora da tela, com kill/desconexao e PMM 8->8/heap 0->0. Guias, resultados e hashes registrados; 32 suites configuradas, sem alegar regressao completa ou soak.

- Texto em superficies reutiliza Terminus, PSF2, UTF-8, grafemas e a composicao Unicode do console; medicao, nove combinacoes de alinhamento, quebra por palavra/grafema, tabulacao e recorte preservado. Mascara de base/marcas compoe alpha uma vez por pixel; entradas invalidas e trabalho excessivo de tabelas sem indice sao rejeitados antes de pintar.
- Recursos graficos com propriedade explicita e limpeza em falhas: fontes PSF2 independentes do console e BMP BI_RGB 24/32-bit pelo VFS, com limites de dimensoes, pitch, tamanho e memoria. Doze icones geometricos originais, pintura de botoes/checkbox/radio/toggle, tipografia Terminus 8x16 e oito rotulos pt-BR/en-US; guias e alvo check-graphics-resources adicionados.
- Validacao de texto/recursos: oito alvos C com ASan/UBSan, quatro novos com -O2, 766 vetores oficiais de grafemas e 2000 mutacoes BMP; checker, build/ISO e auditoria de 133 objetos aprovados. Nove boots QEMU: recursos graficos e layouts US/ABNT2 em BIOS/UEFI, mais cinco BIOS de fontes/configuracao, recuperacao e persistencia entre duas particoes. Teste grafico restaura framebuffer, console/cwd/idioma e PMM 8->8, heap 0->0, descritores 0->0. Resultados e hashes registrados; 31 suites configuradas, sem alegar regressao completa ou soak.

- Cursor por software com sete desenhos originais NexusOS: seta, texto, resize horizontal/vertical e duas diagonais, alem de espera animada. Hotspot configuravel, movimento limitado a area, botoes preservados e ocultacao/restauracao sem perder estado. Composicao acima da cena sem contaminar front/back; restauracao do fundo elimina rastros e movimentos pendentes coalescem sem esgotar dirty rectangles.
- Espera em oito fases de 100 ms respeita FPS e permite sono por deadline; cursor estatico/oculto preserva repouso por evento. Teste interativo make run-cursor restaura framebuffer e limites do mouse ao sair; nao ativa desktop, janelas ou novos comandos de GUI no boot padrao.
- Validacao do cursor: quatro alvos C com ASan/UBSan (cursor/apresentacao com -O2), bordas em 1920x1080, mil movimentos coalescidos, checker, build/ISO e auditoria de 128 objetos aprovados. Quatro boots QEMU de cursor/apresentacao em BIOS/UEFI, 38 capturas conferidas e PMM 8->8/heap 0->0, com retorno ao terminal US/ABNT2. Guia e hashes adicionados; release configurada com 30 suites, sem alegar regressao completa ou soak.
- Mouse PS/2 com IRQ12 pela HAL, sondagem/inicializacao limitadas, movimento com sinais de nove bits, tres botoes, roda negociada e catalogo mouse0. Transporte PS/2 compartilhado separa teclado/AUX, preserva configuracao e encaminha dados do outro canal durante comandos, sem leitura direta de portas no terminal.
- Fila generica de 64 eventos com posicao limitada a area visivel, snapshots de botoes, timestamps e indicacao de overflow/perda. Header, gap e erro de transporte reiniciam pacotes parciais; eventos independentes de PS/2 preparam futuros produtores USB, sem implementar USB, cursor ou janelas.
- Validacao do mouse: quatro alvos C com ASan/UBSan, 384 vetores de layout, checker de fronteiras e auditoria de 126 objetos aprovados. Doze boots QEMU de mouse/ausencia, layouts, syscalls/read e apresentacao em BIOS/UEFI; 12 eventos esperados por mouse, sem perdas/desync. Ausencia real desativa i8042 e tambem remove teclado; AUX ausente com teclado preservado e verificado em mock. Hashes distinguem ISO testada de reconstrucao posterior por make run; kernel e cenarios conservaram os bytes testados. Suite mouse acrescentada as 29 configuradas, sem alegar regressao completa.

- Apresentacao por software com dois buffers coerentes, leases exclusivas por tarefa, dirty rectangles agrupados transitivamente e copia parcial para a saida. Regioes vazias nao redesenham; limite fixo de regioes evita alocacoes crescentes, e OOM libera alocacoes parciais.
- Limite configuravel de FPS, metricas monotonas de renderizacao/apresentacao/frame e perfis HIGH/MEDIUM/LOW com reducao automatica apos frames lentos consecutivos. Espera por evento no kernel elimina polling ocioso e evita perda de wakeup; deadlines usam o sono existente do escalonador. Sem GPU dedicada, novos drivers ou ativacao do desktop.
- Validacao de buffers: seis alvos C com ASan/UBSan, checker de fronteiras, kernel/ISO e auditoria de 120 objetos aprovados; dez boots QEMU de apresentacao, escalonador, terminal e ELF em BIOS/UEFI. Teste grafico apresentou tres frames por firmware com 24576 bytes de buffers, PMM 8->8 e heap 0->0 apos nove ciclos. Renderizacao maxima da carga de 16 elipses AA: 190 ms em cada firmware; copias abaixo da resolucao de 10 ms aparecem como zero. Guia e registro de hashes adicionados; release configurada com 28 suites, sem atribuir regressao completa ou soak a esta entrega.

- Motor 2D por CPU com superficies RGB/BGR/ARGB/ABGR validadas, pixels, linhas, contornos, circulos/elipses, cantos arredondados, recorte, blitting, source-over, gradientes, box blur de sombras, antialiasing 4x4 de formas e resize nearest neighbor em destino fornecido. Coordenadas negativas/extremas e produtos de tamanhos validados; sem alocacoes ocultas, FPU/SIMD ou novos drivers.
- Ponte com superficies do renderer de texto existente, spans opacos em blocos e copias por linha com memmove para sobreposicao compativel. Testes exatos de pixels com -O2/ASan/UBSan, canarios/padding, alias/scratch invalido e 2500 combinacoes de coordenadas hostis; novo alvo check-graphics2d-unit integrado a check-release.
- Validacao: motor, renderer, console e runtime aprovados com ASan/UBSan; checker de fronteiras, kernel/ISO e auditoria de 117 objetos aprovados. Boot, terminal/limites e ELF passaram em BIOS/UEFI (8 inicializacoes); detalhes, limites e hashes no guia do motor 2D. VERSION e download publicado permanecem 0.5; sem iniciar o desktop automaticamente.

- Planejamento grafico da v0.6: auditoria do renderizador/framebuffer, arquitetura com broker no kernel e compositor/aplicativos em modo usuario, protocolo inicial, propriedade de superficies, quotas, seguranca, boot/retorno ao terminal e identidade visual documentados. Dependencias incluem mapas de usuario maiores e IPC; GUI e novos comandos ainda nao implementados.
- Referencia medida na ISO publicada v0.5: seis boots BIOS/UEFI, RAM/heap, CPU ociosa, clear, escalonamento e copias FAT32; coletor reproduzivel e dados brutos publicados no guia grafico. Quatro alvos locais C com ASan/UBSan e checker de fronteiras aprovados; kernel, ABI, drivers, boot e VERSION permanecem intactos.

## 0.5 - 2026-11-29

- HAL para CPU, IRQs, tempo, memoria, contexto e energia; BootInfo e mecanismos nativos separados dos consumidores genericos.
- Catalogo de dispositivos e comando devices com detalhes e erros traduzidos; 57 comandos e subsistemas existentes preservados.
- Build x86-64 isolado, toolchain/linkers selecionados e validacao de ELF; guias de arquitetura, drivers, ABI, limites e futuros portes.
- ISO final aprovada: 49 alvos locais, 27 suites QEMU e 633.9s de estabilidade continua; SHA256 e resultados nas notas da versao.

### Registros anteriores do desenvolvimento

Os registros abaixo preservam as evidencias historicas das candidatas; seus
SHAs, versoes e validacoes parciais nao sao atribuidos a ISO final acima.

- Documentacao consolidada de arquitetura, contratos HAL, desenvolvimento de drivers, ABI e limites; candidata VERSION=0.5 preparada para validacao e publicacao com hash final.

- ISO reconstruida depois da regressao: 14 arquivos de payload identicos a imagem de controle preservada e boot BIOS/UEFI revalidado. A execucao das 27 suites continua vinculada ao SHA anterior; hashes e limites registrados no guia.
- Validacao concluida: 49 alvos locais, auditoria de 115 objetos e todas as 27 suites QEMU aprovados na ISO candidata; estabilidade BIOS de 615.1 segundos com 16 ciclos positivos de memtest/heap. Comparacao com a tag v0.4.5 concluida em 12 boots BIOS/UEFI; hashes e limites da medicao registrados no guia. VERSION permanece 0.4.5; a ISO de publicacao exige validacao correspondente.
- Auditoria do codigo de maquina dos objetos do kernel confirma isolamento de instrucoes privilegiadas em arch, com testes que compilam e inspecionam opcodes sem executa-los no host.
- Regressao preserva as 27 suites e permite limitar concorrencia a uma ou duas VMs; checkpoints incluem identidade de artefatos e hash dos logs antes de reutilizar resultados. Codigo e dados de teclado/Unicode exigem os 384 vetores e 766 casos oficiais.
- Comparacao reproduzivel com a tag v0.4.5 mede inicializacao, RAM/heap, cadencia/fairness do escalonador e copia FAT32 com sync. Estabilidade prolongada confirma memtest e integridade do heap em cada ciclo, verificando tambem a identidade dos artefatos.

- Compilacao seleciona fontes, flags e plataforma por ARCH, com x86_64 como padrao e toolchain GCC separada. i686 permanece restrito ao probe de compilador; arquiteturas e toolchains nao implementadas recebem erro explicito.
- Objetos e dependencias isolados em build/x86_64, com nomes derivados dos caminhos das fontes. Kernel, programas e ISO canonicos ficam no mesmo diretorio; copias publicas preservam os caminhos usados por QEMU, GDB e testes.
- Linker scripts movidos para os backends x86-64 com layouts preservados; NASM incorpora os binarios nativos selecionados. Configuracao de compilacao registrada por build, recompilando ao mudar ferramentas ou flags; validacao ELF recusa entradas incompatíveis antes do link.
- Teste de build real em diretorio isolado cobre compilacao incremental, troca de flags, objeto i686, exports antigos e ELF invalido. Requisitos de ARM64/RISC-V documentados, sem implementar novos portes.
- Validacao: 48 alvos locais e nove suites QEMU aprovados: boot, GDB, energia, dispositivos, usuario, syscalls, ELF, escalonador e integracao de arquivos em BIOS/UEFI; probes de toolchain x86_64/i686 e isolamento verificados. Artefatos nativos e copias publicas identicos e estaveis durante os testes. As 27 suites de release permanecem configuradas; regressao final completa pendente.

- Alvo check-subsystems reune testes locais e 11 suites QEMU de arquivos, ELF, terminal, configuracoes, layouts e dispositivos, limitando a execucao a duas VMs e verificando a identidade de entradas, ISO e executaveis.
- Contrato de compatibilidade dos 57 comandos preserva nomes, grupos, limites de argumentos, completamento de caminhos e metadados de ajuda em pt-BR/en-US. Novos comandos podem ser acrescentados sem remover o conjunto preservado.
- Checker de fronteiras rejeita chamadas diretas a portas e MMIO nos subsistemas de arquivos, texto e configuracoes; matriz de verificacao e guia de uso adicionados.
- Validacao: 47 alvos locais e 11 suites QEMU de subsistemas aprovados em BIOS/UEFI, com ELF em modo rapido; arquivos, persistencia/recuperacao, ajuda dos 57 comandos, layouts, Unicode, PSF2, configuracoes e dispositivos preservados. Checker validado tambem com chamadas de hardware rejeitadas em fixture isolada. Entradas e artefatos permaneceram identicos; a regressao completa das 27 suites de release continua pendente.

- Comando devices lista ID, nome, classe, barramento e estado do catalogo existente; devices ID mostra detalhes completos, codigo e descricao do ultimo erro registrado.
- Campos, classes, barramentos, estados, erros e ajuda traduzidos em pt-BR/en-US; IDs decimais positivos validados, com mensagens para catalogo vazio e ID inexistente. Registro central ampliado para 57 comandos, preservando ajuda e autocompletar.
- Roadmap atualizado com a consulta de dispositivos entre energia e preservacao dos subsistemas. Consulta somente de leitura, sem novos drivers ou sondagem de hardware; guia de uso e suite devices acrescentados.
- Validacao: cinco alvos unitarios com ASan/UBSan e checker de fronteiras aprovados; quatro cenarios QEMU de devices em BIOS/UEFI, com e sem disco, e regressao terminal-modern em modo rapido no BIOS, incluindo ajuda dos 57 comandos nos dois idiomas. Release configurada com 27 suites; regressao completa ainda pendente.

- Interfaces HAL de reboot e shutdown com capacidades, fontes e erros explicitos; politica de sincronizacao de volumes e exclusao de preempcao separada dos mecanismos de hardware.
- Desligamento ACPI S5 isolado na plataforma PC e reset ACPI/PS2 no backend x86-64, preservando comandos, mensagens, BIOS/UEFI e terminal ativo quando S5 esta indisponivel.
- Reentrada e chamadas com IRQs desabilitadas recusadas; operacoes que retornam restauram preempcao. Repouso e parada da CPU permanecem nas interfaces existentes da HAL, com contratos documentados.
- Testes com I/O injetado para PM1a/PM1b, SCI, timeouts e fallbacks; checker impede acesso direto aos mecanismos pela politica e pelo gateway genericos.
- Validacao: 46 alvos locais e 11 suites QEMU aprovados, incluindo oito combinacoes de energia BIOS/UEFI, 28 cenarios basicos, sync e persistencia FAT32, processos, syscalls, escalonador, interrupcoes, tempo e GDB. As 26 suites de release foram preservadas; a regressao completa da ISO final continua pendente.

- Catalogo generico de dispositivos com IDs estaveis, estados e erros comuns; disponibilidade de serial, video, teclado e armazenamento registrada no boot.
- Acesso MMIO de 8/16/32 bits com limites, alinhamento e barreiras, utilizado pelo LAPIC. Portas e enumeracao PCI isoladas nos backends, preservando os bits de status PCI.
- Protocolo fisico PS/2 separado da fila de entrada, scancodes, layouts e Unicode. Console recebe um modo generico copiado pelo adaptador de framebuffer, preservando RGB/BGR e fallback serial.
- ATA PIO preserva a interface de bloco, atualizando o estado dos discos apos isolamento do canal. UART mantem 115200 8N1 e oferece transmissao com erro e progresso explicitos.
- Contratos de drivers, limites e requisitos futuros de USB/NVMe documentados, sem implementar novos transportes ou dispositivos.
- Validacao: 43 alvos locais e 13 suites QEMU aprovados, incluindo PCI/MMIO, estados, falhas ATA, persistencia, layouts US/ABNT2, Unicode, video e fallback serial em BIOS/UEFI. A regressao completa da ISO final continua pendente.

- BootInfo generico com mapa, framebuffer, modulos, cmdline, enderecos e firmware; metadados Limine convertidos em snapshot do kernel, com limites e posse documentados.
- Kernel, console, PMM, catalogo ELF, bootfs e energia consomem descritores genericos. Tipos/cabecalhos do protocolo removidos dos consumidores e bloqueados pelo checker.
- Descoberta ACPI PC separada em parser com leitura limitada e testes de RSDP/RSDT/XSDT/FADT/DSDT, checksums, S5 e fallbacks, sem executar I/O.
- Inicializacao de tabelas/politica/roteamento da CPU separada da configuracao PIC/PIT na plataforma; ordem de habilitacao das IRQs e comportamento de energia mantidos.
- Interface opaca para futuro Device Tree preparada sem parsing ou novo porte. Ausencia de respostas e firmware desconhecido cobertos por testes, preservando boot BIOS/UEFI.
- Trinta e oito alvos do host e 13 suites QEMU aprovados: 28 cenarios basicos, memoria/PMM com 128, 512 e 5120 MiB, modulos, ACPI/shutdown/reboot/fallback, IRQs, ELF e VFS em BIOS/UEFI. As 26 suites de release foram preservadas; regressao final completa pendente.

- Dispatcher generico recebe numero, tres argumentos de 64 bits e resultado com sinal; conversao de registradores e transporte INT80 isolados no backend x86-64 do kernel e de usuario.
- Numeracao 0..17, estruturas e comportamento da ABI v1 preservados; servicos usam diretamente a HAL para validacao e copia de buffers de usuario.
- Parser ELF64 little-endian decodifica campos explicitamente e produz permissoes HAL; validacao de e_machine, OSABI e e_flags delegada ao backend de executaveis.
- Layout inicial SysV AMD64 isolado, mantendo argc/argv/auxv, alinhamento, entrada, BSS, W^X, guardas e rollback. Execucao de ELF pelo VFS preservada.
- Testes de roteamento/retorno das 18 syscalls com ASan/UBSan, rejeicao de maquinas estrangeiras e limites da pilha/argv; documentadas as fronteiras entre API publica e ABI.
- Trinta e seis alvos do host e 12 suites QEMU aprovados; syscalls e ELF validados com 128, 512 e 5120 MiB em BIOS/UEFI, incluindo buffers, registradores, VFS, persistencia e recuperacao. Release conserva 26 suites; regressao completa final pendente.

- Runtime de processos movido para o kernel generico, separado do Round Robin puro e do mecanismo fisico x86-64; PCB/TCB, PID/TID, estados e APIs preservados.
- Contexto de execucao opaco no TCB, criacao do frame inicial pela HAL e salvamento/restauracao nativos isolados; pilhas com guardas e rollback de OOM.
- Preparacao de pilha e contexto de usuario pela HAL, com Ring 0/Ring 3, TSS, INT80, seletores e validacao de retorno privados no backend.
- Bloqueio, despertar, join, espera, suspensao, preempcao apos EOI e limpeza de memoria/descritores mantidos; falhas recebidas pelo runtime como informacoes genericas.
- Autotestes nativos separados do runtime e teste unitario de contexto com ASan/UBSan; requisitos futuros de FPU/SIMD e SMP documentados.
- Trinta e cinco alvos do host e 12 suites QEMU aprovados; preempcao validada com 128, 512 e 5120 MiB em BIOS/UEFI, incluindo GPRs/RFLAGS, guardas, Ring 3, syscalls, ELF, arquivos e NMI. As 26 suites de release foram preservadas; regressao final completa pendente.

- PMM consome regioes genericas; tipos Limine ficam no adaptador de boot e estruturas PML4/PDPT/PD/PT ficam em header privado x86-64.
- HAL de paginas, permissoes READ/WRITE/EXECUTE/USER, consultas, mapeamento, protecao, desmapeamento, TLB e espacos de enderecamento opacos.
- Criacao/destruicao e ativacao de contextos sem expor raiz ou mascara ao loader; destruicao de contexto ativo recusada e rollback em falta de memoria.
- Posse explicita de frames alocados e emprestados: unmap transfere o dado ao chamador, protect conserva a posse e destroy libera apenas dados possuidos e tabelas privadas.
- Politica generica de page fault preserva encerramento de processos e panic no kernel; NX, Write Protect, isolamento, guardas e redzones mantidos.
- Heap, recursos e ELF usam a HAL; geometria de paginas selecionada pela arquitetura. Suite memory-hal adicionada como 26a suite de release.
- Trinta e quatro alvos do host e 13 suites QEMU aprovados, incluindo PMM com 5 GiB em BIOS/UEFI, NX/WP, guardas, processos, ELF, arquivos e NMI. A regressao completa da v0.5 continua pendente.

- PIT separado do PIC, com configuracao de frequencia e registro da fonte periodica pela HAL.
- Ticks fisicos separados do relogio logico de 100 Hz, tempo monotono em nanossegundos, conversoes com tratamento de overflow e espera de bootstrap/energia.
- Uptime, sleep, syscall de ticks, top, preempcao e timeouts ATA usam a unidade logica; fonte atual preservada em PIT de 100 Hz e divisor 11931.
- Calendario generico com validacao gregoriana; CMOS separado da conversao de timestamps FAT32, mantendo BCD/binario, 12/24 horas e fallback quando indisponivel.
- Identificacao da fonte em sched/sysinfo obtida pela HAL, com saida preservada em pt-BR/en-US.
- Oito alvos do host e nove suites QEMU aprovados, incluindo tempo, ATA, FAT32 e energia em BIOS/UEFI. Suite de release ampliada para 25 suites; a regressao completa desta versao ainda esta pendente.

- GDT/TSS/IDT, estado de interrupcoes, roteamento LAPIC e controlador PIC separados em modulos proprios.
- Registro/remocao de handlers, mascaramento, reconhecimento de IRQs espurias e EOI mediados pela HAL; preempcao continua depois do EOI.
- Informacoes genericas de falha com frame nativo privado; preservados panic, diagnostico de registradores e encerramento de processos com falhas em Ring 3.
- Double Fault e NMI mantem pilhas IST dedicadas, com validacao do frame e tratamento fatal de falhas criticas.
- Nove alvos do host e nove suites QEMU aprovados, incluindo NMI real via QMP em BIOS/UEFI. NMI adicionada como 24a suite de release.

- Interfaces HAL de identificacao, capacidades, inicializacao e espera/parada da CPU, com a politica de privilegios existente preservada.
- Tipos de endereco fisico/virtual, atomics lock-free de 32/64 bits, barreiras e spinlocks, incluindo variantes com preservacao do estado de IRQ.
- Acesso a CPUID, CR0/CR2/CR3/CR4, MSRs e TLB centralizado no backend x86-64.
- Identidade logica e contratos preparados para evolucao, mantendo uma CPU e sem implementar SMP ou contexto FPU/SIMD.
- Oito alvos do host e oito suites QEMU aprovados; testes de concorrencia no host e autoteste real da HAL em BIOS/UEFI.

- Separacao de arquitetura x86-64, plataforma PC, drivers, boot Limine e interfaces publicas da HAL.
- Assembly e frame de interrupcao isolados da parte generica; requests de boot, acesso PCI e despacho da ABI extraidos para seus modulos.
- Checagem de dependencias impede includes privados x86-64 e instrucoes de CPU inline nos diretorios compartilhados.
- Unicode, fontes, internacionalizacao, caminhos dos artefatos e ABI de usuario preservados.
- Trinta alvos do host e dez suites QEMU aprovados, incluindo boot, GDB, interrupcoes, memoria, processos e arquivos.

- Mapeamento das dependencias de CPU, plataforma e boot; referencia de memoria/desempenho da v0.4.5 e regressao inicial de 23 suites QEMU aprovadas antes da reorganizacao.

## 0.4.5 - 2026-11-28

- Preferências de layout, idioma, fonte, escala, espaçamento e cores persistidas em FAT32, com gerações alternadas, checksum e recuperação pela cópia anterior.
- Segmentação por grafemas Unicode 17.0 e marcas combinantes arbitrárias na edição, tabelas e renderização.
- Fontes PSF2 pelo VFS, aliases e sequências Unicode, escala 1–4, espaçamento configurável e renderizador RGB reutilizável pela GUI.
- Scrollback de 32.768 eventos, paleta configurável no framebuffer e serial e restauração das cores no boot.
- Autocompletar comandos e caminhos, nomes com espaços, argumentos com aspas e escapes, opções --help e --.
- Registro único de 56 comandos com descrição, sintaxe, opções e exemplos em pt-BR/en-US. Idioma em execução e fallback inglês.
- Quatro níveis ABNT2, teclado numérico/Num Lock, 384 vetores independentes dos layouts e 766 casos oficiais de grafemas.
- Regressão de release ampliada para 23 suítes QEMU, incluindo persistência, PSF2, ajuda, idiomas, duas partições MBR e compatibilidade com comandos anteriores.

- Fonte Terminus 4.49.1 em 8x16 nativo, com 1356 glifos, licenca na ISO e geracao local com SHA-256 fixado.
- Tabelas de ps/top/threads/programs/memmap/disks/df/mount com alinhamento UTF-8 e campos numericos completos.
- Prompt preserva inicio/final de caminhos longos, sem alterar cwd; viewport de edicao tambem na serial, com validacao de navegacao e capturas BIOS/UEFI.
- Scancodes PS/2 separados dos layouts US/ABNT2, selecao com keymap, cedilha, AltGr, Shift/Caps e composicao de teclas mortas com cancelamento/fallback.
- Entrada e saida UTF-8, cursor/remocao/insercao por caractere, historico e caminhos multibyte, fonte com minusculas/acentos e read de bytes sem perda de sequencias.
- Unidades ASan/UBSan para todos os escalares Unicode, mapeamentos e framebuffer, mais fluxo real em QEMU BIOS/UEFI e Ring 3.

## 0.4 - 2026-11-28

- Terminal mostra o cwd no prompt, orienta o uso de / nos caminhos e identifica diretorios vazios; prompts longos preservam espaco para editar no framebuffer.
- Syscalls open/close/seek/stat/mkdir/unlink/readdir e read/write em arquivos; chdir/getcwd/sync, ponteiros validados, modos de acesso e descritores por PID liberados em exit/kill/excecao.
- Carregamento de ELF64 diretamente pelo VFS e `run CAMINHO`, incluindo arquivos FAT32 fragmentados; rollback de arquivos invalidos e buffers temporarios.
- Comandos touch/cp/df e listagem de montagens; copia entre volumes e protecao contra copiar sobre o proprio arquivo.
- Testes reais em Ring 3 sobre RAMFS e FAT32: concorrencia, append, cleanup, comandos, persistencia e leitura externa por mtools/fsck.fat, em BIOS/UEFI.
- Corte forcado de QEMU durante gravacao, recusa de RW no volume dirty, leitura preservada e retorno a RW apos reparo externo com fsck.fat; sem journal ou reparo automatico no kernel.

- FAT32 gravavel opt-in com `mountfatrw`: alocacao/liberacao, FATs espelhadas/ativa, FSInfo, arquivos/diretorios, append, truncate, rename/move, exclusao e sync/flush.
- VFS ganhou rename/remove/resize/sync, protecao de referencias/montagens e comandos `mv`, `rm`, `rmdir`, `truncate`, `sync`; reboot/shutdown sincronizam volumes.
- Escrita FAT32 usa preflight de capacidade, metadados preparados em RAM, ordenacao de gravacao e bloqueio apos falha de I/O; LFN e atributo somente leitura sao respeitados nas mutacoes.
- Testes de escrita/persistencia/disco cheio/falhas em QEMU BIOS/UEFI, com validacao externa por mtools/fsck.fat e testes unitarios de falhas e limites.

- FAT32 somente leitura integrado ao VFS: BPB, geometria, FSInfo, FAT ativa, nomes 8.3, alias de LFN e leitura fragmentada com deteccao de cadeias invalidas/circulares; comandos `mountfat` e `fatinfo`.
- Testes FAT32 com ASan/UBSan, imagens mtools e QEMU BIOS/UEFI; volume em LBA nao zero, corrupcao e verificacao de imagem/contadores sem escrita.

- RAMFS importa arquivos imutaveis da memoria de boot sem o limite de 4 KiB dos arquivos gravaveis; modulos Limine montados em `/boot/modules`, com validacao de nomes, duplicatas, limites e fallback quando ausentes.
- Testes de inicializacao RAMFS em BIOS/UEFI com comparacao integral dos modulos, tamanho/hash, protecao de escrita e verificacao de descritores.

- VFS generico e RAMFS: caminhos absolutos/relativos, ./.., montagem/desmontagem segura, descritores e cwd por PID, offsets e append serializados entre threads/processos.
- Testes VFS com sanitizers e seis cenarios BIOS/UEFI: concorrencia, exit/kill, limites, comandos do terminal e verificacao de referencias/paginas apos desmontar.

- Driver ATA PIO com descoberta PCI IDE, IDENTIFY, LBA28/LBA48, leitura/escrita, flush e timeout; comando `disks`.
- Testes de armazenamento em discos descartaveis: BIOS/UEFI, multiplos discos, LBA alto, persistencia e erros de I/O com blkdebug.

- Camada generica de blocos com geometria, LBA/buffers validados, flush e progresso parcial.

- Runtime freestanding completo para memoria/strings e panic com todos os GPRs/CS/SS.
- Framebuffer com limites explicitos, formatos RGB sem mascaras sobrepostas e testes de padding/rolagem.
- GDB real em BIOS/UEFI, stack ABI e probes de inicializacao DATA/BSS.
- Testes de resolucoes, respostas Limine ausentes, mascaras/IRQs espurias, timer/idle e teclado/historico.
- Reboots repetidos na mesma VM e harness de soak com duracao real, sem simular uma hora.

## 0.3 - 2026-11-28

- Build 0.3 e alvo check-release com suites ASan/UBSan/QEMU e verificacao SHA-256 da ISO.

- Diagnostico de ps/kill/run/top com dois ELFs CPU-bound e recuperacao apos page fault.
- Tres ciclos de app com falha, sobrevivente, nova execucao e kill com PMM/VMM/heap/PCB/TCB restaurados.
- Modulos busy/fault para experimentar CPU e encerramento seguro no terminal.

- top basico: amostra de CPU por PID durante um segundo, ordenada por uso, incluindo Idle.
- Percentuais sem overflow, PID independente de slot e testes ASan/UBSan do monitor.

- Validacao QEMU de dois ELFs simultaneos com CR3/frames/argv independentes e limpeza integral.
- Nove probes ELF na CPU verificam RX/RO/NX, memoria do kernel, pagina zero e guardas.
- Rejeicao sem consumir PID, rollback da pilha kernel e teste dos comandos run/wait.

- Criacao de processos ELF com CR3 proprio, entry do arquivo e stack inicial em CPL3.
- Modulos Limine alpha/beta na ISO, tres PT_LOAD por programa e dados/BSS independentes.
- Comandos programs, run NOME e elfdemo para executar dois programas em conjunto.

- Nucleo ELF64 estatico com validacao de PT_LOAD, intervalos, alinhamentos, entry e W^X.
- Paginas privadas RX/RO/RW-NX, BSS zerada, stack/argv/auxv e rollback integral em OOM.
- Testes ASan/UBSan de arquivos hostis e 10000 mutacoes deterministicas.

- read bloqueante no PS/2 com copyout RW, leituras curtas e erros sem consumir entrada.
- Erro ENODEV antes de inicializar o teclado; teste de kill enquanto espera entrada.
- Comando sysdemo executa programa C interativo em Ring 3; testes com teclas pelo QMP.
- Teste de spawnuser aguarda a mensagem completa antes de capturar o PID da serial.

- Dispatcher INT80 preemptivel em contexto de tarefa; exit/getpid/yield e sleep em milissegundos.
- write com stdout/stderr, copia segura, tamanho limitado e saida binaria na serial.
- Programa C freestanding em CPL3 testa erros, buffers, sono bloqueante e GPRs/flags.

- ABI v1 das syscalls em cabecalho compartilhado com programas C e constantes NASM geradas.
- Validacao integral de buffers USER, permissoes de escrita, limites e overflow antes da copia.

- Excecoes em CPL3 encerram somente o PID culpado; CPL0 e falhas criticas continuam fatais.
- 26 probes reais de protecao, incluindo kernel/HHDM, RX/NX, I/O, Ring 0 e pilha invalida.
- Validacao de seletores, RIP/RSP e flags antes do retorno a Ring 3, apos EOI nas IRQs.
- Isolamento entre PIDs, paginas zeradas e recursos restaurados apos exit/fault.

- Execucao real em Ring 3 por IRETQ, entrada INT80 e troca de CR3 por processo.
- Chamadas exit/yield/getpid/gettid/ticks; comando spawnuser e exibicao R0/R3 em ps.
- Teste de dois processos no mesmo endereco virtual com dados distintos e limpeza integral.

- Espacos privados de quatro niveis, paginas USER/RX/RW-NX e metade alta supervisor compartilhada.
- Construcao limitada, copia pelo loader, rollback OOM e destruicao de espacos inativos.

- Segmentos de codigo/dados Ring 3 na GDT e RSP0 do TSS atualizado por thread.

- Round Robin preemptivo com fila FIFO e quantum de 5 ticks/50 ms no PIT de 100 Hz.
- Troca apos EOI, preservando GPRs, pilha e RFLAGS pelo frame IRQ/IRETQ.
- Suspensao/retomada de threads e adiamento aninhado de preempcao.
- Protecao de estruturas, logs, console, serial e sequencias de energia.
- Testes sem yield em Assembly, flags, concorrencia de memoria e filas com ASan/UBSan.

- Processo Idle PID/TID 0, com PCB/TCB e pilha protegida permanentes.
- Idle so executa sem trabalho pronto; teclado bloqueia leitores e os acorda por IRQ1.
- Baseline de memoria inclui os recursos permanentes do Idle e e validado nas suites.

- Recursos associados ao PID: heap automatico, blocos fisicos, mapas virtuais e destrutores.
- Limpeza de grupos apos sair da CPU, transferencia de posse e rollback quando o registro enche.

- PCBs separados de TCBs, PIDs/TIDs independentes e multiplas threads por processo.
- Criacao/join/exit de threads, deteccao de ciclos de join e encerramento de grupos.
- Comando threads; ps agrega estado e contadores do processo.

- Estados canonicos READY/RUNNING/BLOCKED/TERMINATED e motivo separado de bloqueio.
- Transicoes de bloqueio validadas, com despertar somente pelo evento correspondente.

- Gerenciador de processos do kernel com PID, pai e estados de execucao.
- Pilhas RW/NX de 16 KiB com guardas e base de troca de contexto SysV.
- Sono pelo PIT, exit/wait, adocao de orfaos, kill e liberacao de pilhas fora da CPU.
- Comandos ps, spawn, kill PID e wait PID; terminal cede CPU ao aguardar teclado.
- Testes de estados/PIDs com ASan/UBSan e contexto/guardas/limpeza em BIOS/UEFI.

## 0.2 - 2026-11-27

- Total agregado de RAM identificada, com uniao de intervalos e exclusao de MMIO.
- Comandos meminfo (alias de memory) e memtest (teste limitado de PMM/VMM/heap).
- Testes de repeticao do memtest, limpeza e limite virtual do heap.

- Diagnostico de page fault com tipo de acesso, causa, bits da CPU e regiao.
- Guardas ausentes antes/depois das arenas e redzones por bloco no heap.
- Auditoria de metadados, veneno de blocos livres e panic 10 para corrupcao.
- Comando heap verifica integridade; dez falhas reais testadas em BIOS/UEFI.

- Heap do kernel com kmalloc/kcalloc/krealloc/kfree e alinhamento de 16 bytes.
- Arenas sob demanda em paginas RW/NX, divisao/fusao e devolucao ao PMM/VMM.
- Rollback de mapeamentos parciais, verificacao de overflow e comando heap.
- Testes ASan/UBSan, estresse e validacao BIOS/UEFI de 128 MiB a 5 GiB.

- VMM de quatro niveis com PML4 propria, janela privada e mapas do boot preservados.
- APIs de map/unmap/protect/translate, aliases e integracao com o PMM.
- NX, CR0.WP, invalidacao de TLB e rollback de tabelas em falta de memoria.
- Comando vmm e testes de page faults reais por ausencia, escrita e execucao NX.

- Alocador fisico de paginas de 4 KiB com bitmap compacto e metadados protegidos.
- Alocacao individual, pagina zerada e blocos contiguos com alinhamento.
- Liberacao validada, contadores atuais e comando pmm no terminal.
- Testes de esgotamento, reutilizacao, reservas e escrita em RAM acima de 4 GiB.

- Deteccao e copia do mapa fisico Limine, com validacao e contagem em 64 bits.
- Comandos memory/memmap e resumo da RAM utilizavel em sysinfo e no boot.
- Contagem de paginas completas, maior bloco utilizavel e categorias reservadas.
- Testes de mapas invalidos e de RAM de 128 MiB a 5 GiB em BIOS/UEFI.

- Corrigida a execucao interativa no QEMU para permitir reboot sem fechar a VM.

## 0.1 - 2026-11-26

- Comandos reboot e shutdown com reset ACPI/PS2 e desligamento ACPI S5.
- Validacao das tabelas ACPI e leitor limitado de pacotes AML constantes.
- Testes de eventos reais de energia em BIOS/UEFI, fallback e ACPI ausente.

- Terminal com comandos help, clear, echo, version, uptime, sysinfo e history.
- Editor com cursor, insercao, historico de oito entradas e atalhos Ctrl.
- Rolagem vertical do console e horizontal da linha de entrada.
- Testes de comandos e limites pelo teclado virtual em BIOS e UEFI.

- Driver PS/2 por IRQ1, fila de eventos, modificadores e traducao ASCII US.
- Demonstracao de entrada com eco, Backspace, Tab e envio de linhas por Enter.
- Testes de teclado com injecao de teclas pelo QMP em BIOS e UEFI.

- GDT propria, TSS e pilhas IST para double fault e NMI.
- IDT de 256 vetores, stubs Assembly e diagnostico de excecoes da CPU.
- PIC remapeado, PIT a 100 Hz e encaminhamento ExtINT pelo LAPIC.
- Espera com interrupcoes ativas e contador de ticks.
- Autotestes de tabelas, retorno de INT3, registros e falhas reais em BIOS/UEFI.

## 0.0.1 - 2026-11-26

Primeira versao do NexusOS.

- Ambiente de compilacao C e Assembly no Ubuntu/WSL.
- Kernel inicial x86_64, com entrada Assembly e codigo C freestanding.
- Boot com Limine em BIOS e UEFI, testado no QEMU.
- Console no framebuffer e saida serial.
- Logs com niveis, modulo e sequencia.
- Panic com codigo, arquivo e linha, alem de assertions do kernel.
- Testes de boot, logs, erros recuperaveis, panic e assert em BIOS e UEFI.

Ainda sem shell, teclado, gerenciamento de memoria ou handlers de excecoes
da CPU. Ao concluir a inicializacao, o kernel aguarda com a CPU parada.
