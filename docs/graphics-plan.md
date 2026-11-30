# Planejamento do subsistema grafico v0.6

Nota de implementacao: o [compositor inicial](compositor.md) usa publicacao por
copia validada para buffers privados, em lugar dos mapas selados propostos
abaixo. Isso preserva o teto de mapas de usuario e permite testar vida das
superficies e aplicativos Ring 3 sem antecipar o servidor grafico de producao.

Auditoria e decisoes da primeira entrega da v0.6, em 2026-11-29. Referencia:
tag publicada `v0.5`, commit `74153d701b4f7d6c88cbfff8005bd6ed554b864c`.
Este documento define contratos para implementacao posterior. Nao existem ainda
servidor grafico, janelas, comandos `gui`/`exitgui` ou inicializacao grafica.
`VERSION` e o download publicado permanecem em 0.5.

O [transporte de eventos implementado](gui-events-ipc.md) documenta o perfil
NGP 0.1 de mensagens fixas, syscalls 18..21 e as partes deste rascunho ainda
reservadas a futuras etapas. O restante deste documento conserva a auditoria
e as decisoes originais de planejamento.

## Auditoria do caminho atual

| Componente e evidencia | Reutilizacao e limites encontrados |
| --- | --- |
| [BootInfo](../kernel/include/boot_info.h), [conversao Limine](../boot/limine/convert.c) | Snapshot dos metadados; ate 16 framebuffers, pixels emprestados/reservados. Preservar a propriedade do boot; nao liberar o scanout pelo PMM. |
| [Driver framebuffer](../drivers/video/framebuffer.c), [modo de video](../kernel/video.c) | Seleciona o primeiro modo RGB valido que satisfaz o minimo; registra `video0`. RGB/BGR 32 bpp, mascaras sem sobreposicao, alinhamento e pitch/overflow validados. Nao fornece troca de modo em runtime, page flip, vblank, cursor ou aceleracao GPU. |
| [Superficie e renderizador](../kernel/renderer.c), [API](../kernel/include/renderer.h) | `text_surface` descreve bytes, dimensoes, pitch e mascaras; fill recortado e glifos bitmap com escala 1..4. Nao aloca, nao possui pixels nem sincronizacao. Quarto byte nao constitui alpha: `pixel_color` so empacota RGB. Nao ha blending, sombras, curvas, transformacoes ou composicao. |
| [Console](../kernel/console.c) | Uma superficie global aponta diretamente ao framebuffer. Historico circular de 32768 eventos, UTF-8, clusters, scroll por memmove e repaint. Protecao local por IRQ; fill/scroll drenam PS/2 para evitar perda no pequeno FIFO. Nao pode disputar o framebuffer com outro escritor. `console_init` reinicializa historico/estilo: nao serve para alternar sessoes preservando estado. |
| [Fontes](../kernel/include/font.h), [Unicode](../kernel/grapheme.c) | Fonte builtin 8x16, PSF2 ate 4 MiB, glifos ate 32x64; aliases, sequencias, composicao e fallback reutilizaveis. Sem TrueType/OpenType, shaping, bidi ou CJK de largura dupla. Renderer limpa o fundo da celula; texto transparente exige API explicita futura. |
| [HAL memoria](../hal/include/hal/memory.h), [espacos](../arch/x86_64/mm/address_space_core.c) | Mapear, proteger, copiar usuario e invalidar TLB sao reutilizaveis. Backend distingue paginas proprias/emprestadas (`X86_PTE_OWN_DATA`); destruir aliases emprestados nao libera dados. Ainda faltam gestor de superficies, referencias e revogacao conjunta dos aliases. |
| [Endereco de usuario](../kernel/include/address_space.h), [ELF](../kernel/include/elf64.h) | Teto atual de **64 paginas / 256 KiB por processo**, segmentos e stack incluidos; ELF ate 1 MiB de arquivo. Uma superficie 800x600x4 ocupa 1920000 bytes. Nao basta alocar no heap: e necessario ampliar/controlar o orçamento de mapas para o servidor e clientes. |
| [Heap](../kernel/heap.c), [recursos por PID](../kernel/include/process_resources.h) | Janela virtual do heap de 64 MiB, sob demanda, com guardas/redzones. PMM/VMM e limpeza por processo sao reutilizaveis. Grandes buffers graficos devem usar paginas dedicadas com quotas, sem consumir integralmente o heap nem copiar handles vivos. |
| [Processos](../kernel/include/process.h), [ABI](../kernel/include/syscall_abi.h) | 32 processos, 64 threads; ELF Ring 3, Round Robin, bloqueio e coleta existentes. ABI INT80 v1 possui 18 syscalls (0..17), sem IPC, mmap grafico ou spawn por syscall. Lancar servidor/apps pelo supervisor do kernel inicialmente; nao presumir que apps podem lancar outros apps. |
| [Teclado](../kernel/keyboard.c), [PS/2](../kernel/include/ps2.h) | Eventos fisicos e Unicode US/ABNT2, leitura bloqueante, fila de 64 entradas. Ha somente teclado; bytes auxiliares sao descartados como unsupported. Mouse exige etapa posterior autorizada; nesta entrega nao ha novo driver. |
| [Tempo](../hal/include/hal/time.h), [build](../mk/arch/x86_64.mk) | Clock a 100 Hz e tempo monotono; sem contexto FPU/SIMD, compilacao `-mgeneral-regs-only`. Composicao e animacoes iniciais devem usar inteiros/fixed point e bloquear quando ociosas. |

Os testes atuais de [renderer](../tests/renderer_test.c) exercitam superficies
com padding/canarios, recorte, Unicode, escalas e fontes hostis. Console cobre
selecao RGB/BGR, modo invalido e copia dos metadados. Isso valida primitivas
existentes, nao um compositor nem o isolamento de futuros buffers compartilhados.

## Arquitetura e fronteiras

```mermaid
flowchart TB
    A[Aplicativos ELF em Ring 3] --> L[Biblioteca cliente: widgets, texto e pixels]
    L --> B[Broker grafico no kernel: handles, filas, paginas e quotas]
    S[Servidor grafico ELF em Ring 3: compositor, janelas, barra e Dock] --> B
    B --> D[Display: posse exclusiva e copia de regioes validadas]
    D --> F[Driver framebuffer existente / BootInfo]
    K[Entrada no kernel: teclado e escape de emergencia] --> B
    T[Console e terminal preservados] --> D
```

O kernel implementara mecanismos pequenos: sessao, endpoint IPC local, handles
por PID, buffers paginados, filas bloqueantes, validacao e concessao exclusiva
de display/input. Nao implementara politica de janelas, widgets, Dock, sombras
ou animacoes. Somente o supervisor podera conceder a capability de compositor;
nome de executavel ou PID informado no pacote nao concede privilegio.

O servidor sera um processo usuario independente, responsavel por composicao
software, decoracoes, foco, z-order e shell grafico. Aplicativos independentes
tambem serao ELF Ring 3, cada qual com endereco e falhas isolados. Biblioteca
cliente reutilizara os algoritmos portaveis de texto/renderizacao, sem ligar
console, portas ou estruturas privadas do kernel ao programa de usuario.

O compositor nao recebera o endereco fisico nem um mapa de usuario do framebuffer.
Um servico de display no kernel copiara regioes de um frame selado, validando
pitch, mascaras, limites e a sessao proprietaria. Nao ha DMA/GPU nesta proposta.
Sem vblank/page flip, ausencia de tearing nao pode ser prometida. Copias grandes
serao fatiadas com IRQs habilitadas e pontos de preempcao seguros; nao reutilizar
a exclusao de IRQ do repaint do console para um frame completo.

Console e servidor terao **um unico dono do display por vez**. Logs continuarao
na serial e no historico do terminal; escrita de processos em stdout nao pintara
por cima do desktop. Preservar historico, cwd, configuracoes, fontes e processos
na troca requer separar modelo de console e destino de pintura em etapa futura.
O terminal grafico reutilizara shell/VFS/texto; uma imagem estatica de terminal
nao satisfaz esse requisito.

## Propriedade e ciclo de vida

Pixels do scanout pertencem ao firmware/boot e permanecem reservados. Pixels de
superficies pertencerao ao broker: paginas zeradas alocadas pelo PMM, com referencias
explicitas de objeto, mapas e frame em composicao. Aplicativos possuem handles
revogaveis, nunca frames fisicos. Metadados de janela pertencem ao servidor.

Cada superficie tera dois buffers com mesmo tamanho e pitch: back escrevivel
pelo cliente, front imutavel e somente leitura para o compositor. No primeiro
uso ambos sao zerados. COMMIT sela o back, retira o mapa escrevivel e entrega
numero de sequencia. A troca dos papeis ocorre somente quando o servidor libera
a leitura do front anterior. Entao o antigo front vira back, com permissao de
escrita devolvida ao cliente por BUFFER_RELEASED. Sem buffer livre, EBUSY;
nao sobrescrever front em uso, nem criar uma fila de frames sem limite.

Mapas graficos terao faixa virtual dedicada, NX, sem colidir com ELF/stack;
handles incluem geracao e epoca de sessao. Alterar permissoes exige invalidacao
dos aliases/TLB. Esse protocolo de posse depende de extensao testada do gestor
de mapas: o limite de 64 paginas permanece intacto nesta etapa.

Fluxo: CREATE -> mapas/back livre -> desenho -> COMMIT -> front selado ->
composicao -> BUFFER_RELEASED -> novo desenho. DESTROY impede novos commits,
revoga mapas e espera referencias de frames antes de zerar/liberar paginas.
Nao bloquear indefinidamente o coletor de processos: retirar o objeto das
tabelas e terminar a liberacao pelo broker quando a ultima referencia cair.

Resize aloca um par novo sob a mesma quota, recebe CONFIGURE_ACK e so apos
aceitacao aposenta o par anterior; OOM conserva a janela e tamanho anteriores.
Minimizar conserva superficies contabilizadas; destruir/fechar libera-as.
Morte do cliente revoga handles e remove suas janelas. Morte do servidor revoga
display/input, invalida a epoca, retira seus mapas e encerra a sessao grafica;
nao mata aplicativos arbitrariamente. Eles recebem desconexao, podem continuar
sem GUI e precisam criar novos handles numa futura sessao.

## Limites e orcamento inicial proposto

Sao tetos de projeto, nao capacidades ja implementadas nem metas de desempenho
aprovadas. MiB = 1048576 bytes; buffers arredondados a paginas de 4096 bytes.

| Recurso | Limite inicial |
| --- | --- |
| Display | RGB 32 bpp; alvo 1024x768, minimo 800x600, teto 1920x1080; aceitar somente modo do boot validado. Fora da faixa, terminal; sem modeset runtime. |
| Janelas | 8 por sessao, 4 por cliente; barra/Dock nao consomem slots de janelas de apps, mas consomem memoria da sessao. |
| Superficie | Dimensoes positivas ate a resolucao aceita; pitch = width*4 no protocolo; 8 MiB por buffer, 16 MiB por par, 16 MiB por cliente. |
| Superficies globais | 32 MiB para todos os pares; 16 objetos no maximo (inclui pares de resize ainda vivos). Contar antes de alocar. |
| Composicao do desktop | Dois buffers ate 16 MiB somados; memoria em paginas, separada do heap. |
| Caches/fontes/wallpaper/scratch | 8 MiB globais, com descarte de caches; sem bitmaps ocultos fora da quota. |
| Metadados, filas e tabelas de mapas | Ate 8 MiB; total incremental GUI ate 64 MiB, sem incluir o scanout reservado do firmware, explicitado nas metricas. |
| Admissao | Manter pelo menos 32 MiB de paginas livres no convidado; usar apenas min(64 MiB, livres-32 MiB). Se nao couber o conjunto minimo, permanecer no terminal. |
| Mapas de usuario futuros | Manter o teto ELF/stack de 64 paginas; admitir adicionalmente ate 4096 paginas graficas por cliente e 12288 para o compositor (48 MiB, cobrindo ate 16 MiB de fronts, 16 MiB de desktop e caches sob quota). Alias conta no limite virtual por processo; pagina fisica conta uma vez na quota global. |
| Filas | 64 requisicoes/eventos por endpoint, mensagem ate 4096 bytes, 16 endpoints de clientes; sem alocar sob flood. |
| Retangulos | Ate 32 damages por commit, recortados sem overflow; unificar em bounding box se necessario. |
| Texto | Titulos UTF-8 ate 128 bytes incluindo NUL, validados; sem caminhos ou ponteiros em titulos. |

Exemplo: 1024x768x4 = 3145728 bytes (3 MiB); par de desktop = 6 MiB.
800x600x4 = 1920000 bytes, arredondados a 1921024 por buffer. Oito pares
desse tamanho usam 30736384 bytes (~29,31 MiB), dentro dos 32 MiB, mas resize
simultaneo pode ser recusado. 1920x1080x4 arredonda a 8294400 bytes; par usa
16588800 bytes. O teto de 8 janelas **nao garante** oito janelas maximais:
quota global e reserva livre prevalecem. Nenhuma alocacao grafica pode esgotar
PMM, heap ou recursos do terminal para satisfazer uma decoracao.

Renderizar somente regioes danificadas; sem polling ativo nem redesenho de tela
ociosa. Alvo inicial de animacao: 30 fps, intervalo de 40 ms (25 fps) quando
limitado ao tick de 10 ms; 60 fps so apos temporizacao/medicao adequadas.
Nao alegar 30 fps exatos com sleep arredondado a ticks. Orçamento por frame:
33 ms desejados; carga acima dele por tres frames reduz efeitos/cadencia; acima
de 66 ms por tres frames desativa temporariamente a deformacao. Sempre garantir
o estado final e processar entrada entre frames. Medir CPU/memoria novamente
nas etapas funcionais antes de ampliar limites.

## Protocolo grafico inicial NGP 0.1 (rascunho de contrato)

Transporte local mediado por kernel, formato little-endian independente de
padding de C. Nao e protocolo de rede. Nova extensao INT80 sera acrescentada
apos a syscall 17, sem renumerar a ABI v1; numeros definitivos so na etapa
autorizada de implementacao. O broker copiara e validara a mensagem inteira
antes de agir. Sem ponteiros persistentes de usuario em mensagens.

Cabecalho fixo de 40 bytes: `u16 major` em 0, `u16 minor` em 2,
`u16 opcode` em 4, `u16 flags` em 6, `u32 bytes_totais` em 8,
`u32 reservado=0` em 12, `u64 request_id` em 16, `u64 session_epoch` em 24,
`u64 object_handle` em 32. Major=0, minor=1; comprimento 40..4096,
flags conhecidas apenas REQUEST=0, REPLY=1, EVENT=2. Respostas carregam
`i32 status` (0 ou -errno) e `u32 reservado=0` antes do payload especifico.
Eventos usam request_id=0; pedidos usam ID positivo unico entre os pendentes.
PID/endpoint remetente vem do kernel, nunca de campo controlado pelo cliente.

| Opcode de pedido | Payload e resultado |
| --- | --- |
| 1 HELLO | Sem payload, epoch/handle zero; resposta negocia 0.1 e devolve epoch, limites e perfil. Major desconhecido falha sem criar objetos. |
| 2 CREATE_SURFACE | u32 width,height,format,reserved; format=1 XRGB8888 opaco em memoria little-endian (bytes B,G,R,0); resposta handle, pitch, bytes e VA do back no espaco do proprio chamador. |
| 3 DESTROY_SURFACE | Handle no cabecalho; sem payload. Rejeitar handle estranho/antigo; destruir uma vez. |
| 4 COMMIT | u64 sequence, u32 count,reserved, seguido por count retangulos i32 x,y / u32 w,h; count 1..32; selo/troca controlados pelo broker. Resposta confirma aceitacao, nao apresentacao. |
| 5 CREATE_WINDOW | Handle da superficie, u32 title_bytes,reserved e titulo UTF-8 terminado em NUL; resposta handle de janela, tamanho e configure serial inicial. |
| 6 DESTROY_WINDOW | Handle de janela; sem payload. Fecha a janela, referencia da superficie e animacao; nao encerra o processo automaticamente. |
| 7 SET_TITLE | u32 title_bytes,reserved e titulo UTF-8; limite de 128 bytes inclui NUL. |
| 8 REQUEST_STATE | u32 estado,reserved: 0 normal, 1 minimizada, 2 fechar; servidor valida e aplica politica. Cliente nao altera foco/z-order diretamente. |
| 9 CONFIGURE_ACK | u64 configure_serial, u64 surface_handle do novo par; resize so e aplicado se ambos pertencem ao cliente e ao pedido. |

Mapeamento do back e retornos com VA sao resultados do kernel para aquele PID,
nao enderecos encaminhados ao servidor. Operacoes separadas do broker fornecerao
CONNECT, SEND, RECV (bloqueio/timeout), CLOSE e mapas selados. Servicos exclusivos
do compositor incluem adquirir/liberar leitura de front, receber entrada,
enviar CONFIGURE/estado e apresentar o desktop. Exigir capability por operacao,
nao confiar somente na validacao dos pedidos de clientes.

Eventos: BUFFER_RELEASED(handle,sequence,new_back_va), CONFIGURE(janela,
serial,width,height), INPUT(janela,keycode,modifiers,scalar,pressed),
FOCUS(janela,bool), WINDOW_STATE(janela,estado), CLOSE_REQUEST(janela),
FRAME_DONE(sequence,timestamp_monotono) e SESSION_LOST(epoch). Mouse tera
schema separado quando o driver correspondente for autorizado; nunca inventar
movimento a partir do teclado como se fosse suporte de hardware.

Sem fila ilimitada: SEND cheio devolve EBUSY; estado pendente de buffer/fechamento
permanece consultavel e nao e descartado. Coalescer apenas movimento/estado
substituivel; saturacao de entrada nao pode perder silenciosamente key-up:
emitir ressincronizacao e limpar teclas/modificadores. Poll/receive bloqueiam
com timeout, acordados por evento real. Cliente lento nao bloqueia os demais.
Cancelar requisicoes pendentes ao desconectar, sem chamar de volta ponteiros
de usuario. Compatibilidade 0.x exige negociacao exata ate congelar a versao 1.

## Seguranca, isolamento e falhas

- Kernel valida comprimento exato por opcode, enums, UTF-8, sequencia, geracao,
  dono/epoch, quotas e cada soma/produto antes de copiar, mapear ou alocar.
  Reservados/flags desconhecidos sao erro; vetores nao podem ultrapassar 4096 bytes.
- Dados NX, codigo RX, nunca W+X; paginas zeradas antes de mapear e ao reusar
  entre donos. Nenhum cliente pode ler superficies de outro PID ou o desktop.
  Apenas compositor com capability le fronts, e nenhum processo mapeia scanout.
- Commit retira todas as escritas do buffer antes de torna-lo legivel pelo
  compositor. Double free, alias remanescente, handle ABA, TOCTOU em mapas,
  morte durante COMMIT/resize e liberacao com frame ativo exigem testes adversariais.
- Entrada e foco seguem um unico dono; atalho de emergencia e tratado no kernel
  antes da fila do servidor. Flood, janela fora da tela, titulo malformado ou
  cliente travado nao podem impedir o retorno ao terminal.
- Sem desenho, alocacao ou teardown pesado em IRQ/NMI; filas pequenas em IRQ,
  trabalho em contexto de tarefa, bloqueios sem manter IRQ desabilitada.
- Falha de aplicativo termina/isola somente esse processo e seus recursos.
  Falha do compositor revoga a sessao e retorna ao terminal se memoria/escalonador
  estiverem integros. Panic/corrupcao de kernel permanece fatal; nao simular recuperacao.

## Boot, terminal alternativo e retorno

Estados planejados: TERMINAL_READY -> GUI_STARTING -> GUI_ACTIVE ->
GUI_STOPPING -> TERMINAL_READY. Falha antes de GUI_ACTIVE libera toda alocacao
parcial; display continua com o console ate o primeiro frame completo validado.

Inicializar BootInfo, serial, video, memoria, VFS, multitarefa e teclado antes
de decidir a sessao. Durante janela visivel de 2 segundos, **F2** selecionara
terminal exclusivo para aquele boot; sem tecla, tentar GUI automaticamente.
Uma entrada alternativa explicita no menu Limine e `ui=terminal` serao caminhos
de recuperacao quando PS/2 nao permitir selecionar F2 a tempo. `ui=terminal`
prevalece sobre GUI automatica e selftests existentes continuam selecionando
seu caminho sem ativar desktop acidentalmente.

`gui` no terminal iniciara nova sessao sem reboot, validando video, memoria,
capability e primeiro frame em ate 5 segundos; instancia ativa retorna EBUSY.
Falta de framebuffer compativel, recursos, servidor ou handshake retorna erro
legivel e conserva o terminal. Sem teclado funcional, nao assumir que a serial
ja aceita comandos: na v0.5 ela e saida; manter diagnostico serial e oferecer
opcao do bootloader, sem prometer shell serial novo nesta entrega.

`exitgui` sera comando do terminal e acao equivalente no desktop, solicitando
encerramento seguro. **Ctrl+Alt+F1** sera escape reconhecido no kernel, mesmo
com servidor travado. Parar novos commits/input, cancelar animacoes, revogar
capabilities/mapas, soltar fronts, coletar servidor e repintar o console
preservado. Apps recebem SESSION_LOST; operacoes VFS/processos continuam validas.
Servidor enviara heartbeat a cada segundo mesmo quando ocioso, por espera
temporizada bloqueante. Sem progresso por 5 segundos de tick, tentar revogacao;
watchdog depende de IRQ/escalonador saudaveis. Nao prometer escape de deadlock
de kernel nem forcar escrita em disco em contexto inseguro.

## Identidade visual e interacao

Inspiracao na leveza de janelas e Dock do macOS, com desenho original NexusOS,
sem importar codigo, wallpaper, icones, fontes ou efeitos proprietarios.
Usar somente ativos proprios ou livres com origem/licenca registrada.

| Elemento | Direcao inicial |
| --- | --- |
| Paleta | Fundo #101216, superficies #1B1E23, elevacao #272B32, metal #727983; texto #E8EBEF, secundario #B8BEC7; acento Nexus #80B8D9. Contraste sera validado nos componentes reais. |
| Janelas | Raio 12 px, controles 8 px, sombra curta suave com cache limitado; distincao de foco por borda/acento, nao so sombra. |
| Transparencia | Reservada a barra/Dock, alpha global moderado; fallback opaco sem blur caro. Clientes inicialmente XRGB opaco; transparencias/decoracoes compostas pelo servidor. |
| Layout | Barra superior 28 px: identidade, app ativo, memoria/tempo quando disponiveis; Dock inferior ate 64 px com indicadores de execucao/foco. Margens em multiplos de 4/8 px; area util exclui barra/Dock. |
| Icones | Geometria simples original em grade 24/32 px, formas coerentes e rotulos/foco por teclado; nao depender so da cor. |
| Tipografia | Reusar Terminus/PSF2/Unicode para a primeira versao funcional, com tamanho/espacamento legiveis; nova fonte proporcional depende de etapa e licenca proprias. |
| Wallpaper | Gradiente escuro com faixas metalicas discretas gerado por codigo original, cache sob quota; fundo solido quando necessario. |

Abrir/restaurar parte do item do Dock; minimizar/fechar converge para ele.
Efeito inspirado no Genio sera deformacao de uma malha em fixed point sobre
snapshot imutavel, ancorada ao retangulo do item. Fechamento mantem referencia
do snapshot so ate terminar a animacao; nao acessa memoria do app encerrado.
Sem item valido (Dock indisponivel), usar fade/escala simples ou transicao imediata.

Duracao proposta configuravel **0..600 ms**, padrao 240 ms, opcao global
`animations=off` equivalente a 0; ativacao futura por configuracao validada,
sem alterar agora o parser existente. Curva suave consistente, entrada continua
responsiva, redirecionamento para estado final em operacao oposta, uma animacao
de deformacao ativa por vez, nunca acumular snapshots sem quota. Reducao de
movimento desliga deformacao, sombras/transparencia possuem fallback economico.

## Validacao e dependencias para entregas futuras

Antes do servidor: testar ampliacao controlada de mapas/quotas e limpeza,
aliases emprestados, broker com mensagens hostis, filas bloqueantes, sessao e
arbitragem console/display. Depois: duas apps ELF independentes, foco/entrada,
danos, clipping/blending, resize/OOM, morte de cliente/servidor e retorno seguro.
Mouse, bibliotecas/widgets e efeito Genio dependem desses fundamentos e de
autorizacao nas respectivas etapas enviadas pelo usuario.

Repetir a [referencia v0.5](graphics-baseline.md) nas mesmas condicoes; coletar
RAM/heap/paginas graficas separadamente, CPU ociosa e ativa, latencia de entrada,
tempo de composicao/presentacao e p50/p95 dos frames. Critério futuro: zero
paginas/handles perdidos apos repeticoes, nenhum panic/falha de isolamento;
CPU ociosa sem busy loop e degradacao documentada, nunca escondida por animacao.
Preservar as suites e contratos de terminal, VFS/FAT32, ELF, Unicode, configuracoes,
energia e dispositivos; regressao funcional completa sera necessaria quando
codigo executavel mudar, sem atribuir a esta auditoria testes nao executados.

Resultados desta entrega e comandos realmente executados ficam na
[referencia e validacao](graphics-baseline.md). O checklist autorizado esta no
[roadmap v0.6](roadmap-v0.6.md); nenhuma etapa seguinte foi iniciada.
