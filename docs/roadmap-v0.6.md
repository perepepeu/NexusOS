# NexusOS v0.6 — Interface Grafica

A versao publicada permanece [v0.5](releases/v0.5.md). A v0.6 pretende iniciar
no desktop por padrao, permitir terminal exclusivo no boot e transicoes `gui` /
`exitgui` sem reiniciar. Aplicativos graficos deverao ser processos de usuario
independentes. Toda funcionalidade existente desde a v0.0.1 deve ser preservada.

Este roteiro recebe somente as etapas enviadas e autorizadas pelo usuario.
Nao autoriza implementar dependencias antecipadamente ou iniciar outra etapa.
O [roadmap v0.5](roadmap.md) conserva o historico da versao anterior.

## Etapa 1 — Auditoria e planejamento grafico

Situacao: concluida, 12/12 itens; somente planejamento e medicao, sem GUI implementada.

- [x] Auditar o renderizador existente da v0.5
- [x] Auditar a HAL de video e o framebuffer
- [x] Identificar componentes reutilizaveis
- [x] Definir a arquitetura do subsistema grafico
- [x] Definir fronteiras entre kernel, servidor grafico e aplicativos
- [x] Definir propriedade e ciclo de vida das superficies
- [x] Definir limites de resolucao, memoria e quantidade de janelas
- [x] Registrar desempenho e consumo de memoria da v0.5 como referencia
- [x] Definir o protocolo grafico inicial
- [x] Definir requisitos de seguranca e isolamento
- [x] Planejar a inicializacao grafica automatica e o modo terminal alternativo
- [x] Documentar a identidade visual pretendida

Decisoes e evidencias: [planejamento grafico](graphics-plan.md).
Resultados medidos: [referencia v0.5 e validacao](graphics-baseline.md).

A arquitetura e os limites acima sao contratos de projeto para implementacoes
futuras, nao funcionalidades disponiveis na ISO v0.5.

## Etapa 2 — Motor grafico 2D

Situacao: concluida, 18/18 itens. Biblioteca integrada ao build; o console
conserva seu caminho existente. Nenhum servidor grafico ou janela implementado.

- [x] Abstrair superficies graficas
- [x] Validar dimensoes, pitch e formatos de pixels
- [x] Implementar desenho de pixels
- [x] Implementar desenho de linhas
- [x] Implementar retangulos preenchidos e contornos
- [x] Implementar circulos e elipses
- [x] Implementar retangulos com bordas arredondadas
- [x] Implementar regioes de recorte
- [x] Implementar copia de superficies e blitting
- [x] Implementar composicao alpha
- [x] Implementar gradientes lineares
- [x] Implementar sombras suaves
- [x] Implementar antialiasing basico de formas
- [x] Implementar redimensionamento de superficies
- [x] Implementar operacoes seguras com coordenadas negativas
- [x] Otimizar preenchimentos e copias de pixels
- [x] Impedir overflow e escritas fora dos buffers
- [x] Criar testes unitarios com verificacao exata de pixels

API, exemplos e limites: [motor 2D](graphics2d.md). Resize usa destino fornecido
pelo chamador; nao aloca/realoja memoria. Sombras usam scratch explicito;
antialiasing 4x4 em circulos, elipses e retangulos arredondados. Copias
sobrepostas com conversao/alpha sao recusadas sem escrita.

Validacao: motor, renderer, console e runtime com ASan/UBSan, checker de fontes,
build/ISO e auditoria de 117 objetos; boot, terminal/limites e ELF em BIOS/UEFI
(8 inicializacoes). Registros e hashes em
[validacao do motor](measurements/v0.6-2d-validation.json).

## Etapa 3 — Buffers e desempenho grafico

Situacao: concluida, 13/13 itens; implementacao e validacoes registradas.

- [x] Implementar double buffering
- [x] Implementar apresentacao do backbuffer
- [x] Implementar dirty rectangles
- [x] Agrupar regioes modificadas
- [x] Evitar redesenho integral desnecessario
- [x] Definir frequencia maxima de atualizacao
- [x] Evitar busy waiting durante o repouso
- [x] Sincronizar alteracoes nas superficies
- [x] Medir tempo de renderizacao dos frames
- [x] Validar consumo e liberacao dos buffers
- [x] Implementar limitacao de FPS
- [x] Permitir reducao de qualidade grafica em maquinas lentas
- [x] Preservar renderizacao por software sem GPU dedicada

Contratos, perfis e limites: [buffers e apresentacao](graphics-buffers.md).
Dois buffers logicos de ate 16 MiB, superficie de saida emprestada e um unico
dono por lease. Regioes sao declaradas antes de desenhar, definindo o clip do
motor 2D. Apresentacao/espera nao implementam servidor grafico ou novos drivers.

Validacao: seis alvos C com ASan/UBSan, checker de fontes, build/ISO e auditoria
de 120 objetos; dez inicializacoes QEMU de apresentacao, escalonador, terminal
e ELF em BIOS/UEFI. No teste grafico, PMM 8->8 paginas e heap 0->0 apos os
ciclos; cada firmware apresentou tres frames com 24576 bytes de buffers.
Metricas, comandos e hashes estao no
[registro de validacao](measurements/v0.6-buffers-validation.json).

## Etapa 4 — Driver de mouse

Situacao: concluida, 15/15 itens; implementacao e validacoes registradas.

- [x] Separar transporte PS/2 compartilhado com teclado
- [x] Detectar disponibilidade do mouse
- [x] Inicializar mouse PS/2 com timeouts
- [x] Registrar interrupcao IRQ12 pela HAL
- [x] Decodificar pacotes de movimento
- [x] Tratar deslocamentos positivos e negativos
- [x] Tratar overflow e perda de sincronizacao dos pacotes
- [x] Implementar botoes esquerdo, direito e central
- [x] Implementar rolagem quando suportada pelo dispositivo
- [x] Criar fila de eventos do mouse
- [x] Limitar coordenadas a area visivel
- [x] Integrar mouse ao catalogo de dispositivos
- [x] Preservar teclado e layouts existentes
- [x] Preparar interface para futuros drivers USB
- [x] Testar movimentacao, cliques e ausencia de mouse no QEMU

Transporte, eventos, limites e reproducao: [mouse PS/2](mouse.md).
Ausencia real no QEMU desativa i8042, removendo tambem o teclado; falha apenas
de AUX com teclado preservado e coberta separadamente pelos testes de protocolo.
Nao ha driver USB nem cursor grafico implementado nesta entrega.

Validacao: quatro alvos C com ASan/UBSan, 384 vetores de layout, checker e
auditoria de 126 objetos; 12 boots QEMU de mouse/ausencia, layouts, syscalls/read
e apresentacao em BIOS/UEFI. Cada mouse presente gerou 12 eventos esperados,
sem perdas ou desync. [Registro de hashes e limites](measurements/v0.6-mouse-validation.json).

## Etapa 5 — Cursor grafico

Situacao: concluida, 11/11 itens; implementacao e validacoes registradas.

- [x] Criar cursor de seta com identidade visual propria
- [x] Implementar movimentacao do cursor
- [x] Preservar posicao e estado dos botoes
- [x] Implementar hotspot do cursor
- [x] Desenhar cursor acima das janelas
- [x] Evitar rastros durante movimentacao
- [x] Criar cursor de texto
- [x] Criar cursores de redimensionamento
- [x] Criar cursor de espera
- [x] Permitir ocultar e restaurar cursor
- [x] Validar bordas da tela e movimentacao rapida

O [cursor por software](cursor.md) e composto depois da cena, preparando a ordem
acima de futuras janelas sem implementar seu gerenciador. Sete desenhos proprios
de 24x24, hotspot e snapshots de botoes; buffers de cena permanecem limpos.

Validacao: quatro alvos C com ASan/UBSan, bordas em 1920x1080, mil movimentos
coalescidos, build/ISO, checker e auditoria de 128 objetos. Quatro boots QEMU
de cursor/apresentacao em BIOS/UEFI; 38 capturas de viewport conferidas, memoria
recuperada e terminal US/ABNT2 preservado. Veja os
[resultados e hashes](measurements/v0.6-cursor-validation.json).

## Etapa 6 — Fontes, texto e recursos graficos

Situacao: concluida, 14/14 itens; implementacao e validacoes registradas.

- [x] Reutilizar fontes Terminus e PSF2
- [x] Reutilizar UTF-8 e grafemas Unicode
- [x] Implementar renderizacao de texto em superficies
- [x] Implementar medicao de largura e altura
- [x] Implementar alinhamento horizontal e vertical
- [x] Implementar quebra e recorte de texto
- [x] Preservar marcas combinantes suportadas
- [x] Implementar carregamento de imagens BMP pelo VFS
- [x] Validar formatos, tamanhos e limites das imagens
- [x] Criar biblioteca inicial de icones originais
- [x] Criar recursos graficos para botoes e controles
- [x] Selecionar tipografia legivel para a interface
- [x] Preservar internacionalizacao pt-BR/en-US
- [x] Testar textos, fontes e imagens invalidos

O [guia de texto e recursos](graphics-resources.md) descreve APIs, limites,
propriedade, Terminus 8x16, perfil BMP e controles de pintura. O console e a
interface compartilham composicao de glifos; recursos VFS nao alteram fonte,
idioma ou cwd do terminal. Doze icones originais e oito rotulos traduzidos.

Validacao: oito alvos C com ASan/UBSan, 766 vetores Unicode, 2000 mutacoes BMP,
checker, build/ISO e auditoria de 133 objetos. Nove boots QEMU: recursos e layouts
em BIOS/UEFI, fontes/configuracao e recuperacao em BIOS, incluindo duas particoes.
PMM 8->8 paginas, heap 0->0 e descritores 0->0 no autoteste grafico. Veja os
[resultados e hashes](measurements/v0.6-graphics-resources-validation.json).

## Etapa 7 — Sistema de eventos e comunicacao IPC

Situacao: concluida, 15/15 itens; implementacao e validacoes registradas.

- [x] Definir formato dos eventos graficos
- [x] Implementar eventos de teclado
- [x] Implementar eventos de movimento, clique e rolagem
- [x] Implementar eventos de foco
- [x] Implementar eventos de criacao e fechamento de janela
- [x] Implementar eventos de redimensionamento
- [x] Implementar eventos de minimizar, maximizar e restaurar
- [x] Criar filas de eventos por aplicativo ou janela
- [x] Implementar espera bloqueante por eventos
- [x] Implementar comunicacao IPC minima para a GUI
- [x] Validar mensagens, tamanhos e permissoes
- [x] Tratar filas cheias e perda de eventos
- [x] Evitar envio indevido de eventos entre aplicativos
- [x] Liberar filas apos encerramento do processo
- [x] Preservar responsividade durante animacoes

O [guia de eventos e IPC](gui-events-ipc.md) descreve o perfil NGP 0.1,
syscalls 18..21, filas por PID, propriedade, foco e limpeza. Registros de
janela validam os eventos; o gerenciador visual nao e antecipado. O teste
integra dois aplicativos Ring 3, entrada fisica e composicao fora da tela.

Validacao: sete alvos C com ASan/UBSan, 384 vetores de teclado, dez mil
movimentos agrupados, mil ciclos de limpeza, checker, build/ISO e auditoria
de 136 objetos. Dez boots QEMU em BIOS/UEFI: IPC, syscalls/read, apresentacao
e layouts. No teste IPC, PMM 8->8 e heap 0->0 apos kill/desconexao; os dois
clientes atenderam entrada durante frames fora da tela. Veja os
[resultados e hashes](measurements/v0.6-gui-ipc-validation.json).

## Etapa 8 — Gerenciador de janelas

Situacao: concluida, 20/20 itens; implementacao e validacoes registradas.

- [x] Definir identificadores e estruturas de janela
- [x] Associar janelas aos processos proprietarios
- [x] Implementar criacao e destruicao de janelas
- [x] Implementar titulos e bordas arredondadas
- [x] Implementar movimentacao por arraste
- [x] Implementar redimensionamento
- [x] Implementar minimizar
- [x] Implementar maximizar
- [x] Implementar restaurar tamanho e posicao
- [x] Implementar botao de fechamento
- [x] Implementar botao de minimizar
- [x] Implementar botao de maximizar
- [x] Implementar foco de teclado
- [x] Implementar ordenacao Z-order
- [x] Implementar hit testing
- [x] Implementar limites e dimensoes minimas
- [x] Implementar diferenciacao visual entre janelas ativas e inativas
- [x] Associar janelas aos respectivos icones do Dock
- [x] Liberar automaticamente janelas de processos encerrados
- [x] Impedir manipulacao nao autorizada de janelas alheias

O [gerenciador portavel](window-manager.md) separa modelo, decoracoes e IPC.
O diagnostico oferece janelas funcionais de dois processos Ring 3, com seletor
dos icones associados e retorno ao terminal; compositor e Dock completo nao
sao antecipados. O mesmo modelo e validado no host e executado em modo usuario.

Validacao: sete alvos C com -O2/ASan/UBSan, oito direcoes de resize, cinco mil
gestos hostis, quotas, permissoes e recuperacao de entrada; checker, build/ISO
e auditoria de 140 objetos. Sete boots QEMU de janelas, F12, IPC e layouts;
14 capturas com pixels conferidos, revisao visual e PMM 8->8/heap 0->0.
Veja os [resultados e hashes](measurements/v0.6-windows-validation.json).

## Etapa 9 — Compositor grafico e animacoes

Situacao: concluida, 27/27 itens; implementacao e validacoes registradas.

- [x] Implementar composicao de superficies
- [x] Desenhar fundo do desktop
- [x] Compor janelas em ordem de profundidade
- [x] Tratar sobreposicao parcial e total
- [x] Recortar janelas aos limites da tela
- [x] Integrar transparencia e sombras
- [x] Compor cursor por ultimo
- [x] Redesenhar somente areas afetadas
- [x] Sincronizar apresentacao e alteracoes de superficies
- [x] Impedir acesso a superficies ja liberadas
- [x] Tratar encerramento inesperado de aplicativos
- [x] Criar motor de animacoes baseado em tempo monotono
- [x] Implementar interpolacao de posicao, dimensao e opacidade
- [x] Implementar curvas de aceleracao e desaceleracao
- [x] Implementar deformacao progressiva de superficies para o efeito Genie
- [x] Implementar efeito Genie ao abrir janelas
- [x] Implementar efeito Genie ao fechar janelas
- [x] Implementar efeito Genie ao minimizar janelas em direcao ao Dock
- [x] Implementar efeito Genie inverso ao restaurar janelas
- [x] Adaptar animacoes a posicao real dos icones do Dock
- [x] Permitir configurar a duracao das animacoes
- [x] Permitir desativar todas as animacoes
- [x] Implementar fallback para animacoes simplificadas
- [x] Tratar cancelamento e interrupcao de animacoes
- [x] Garantir liberacao segura de superficies apos animacoes
- [x] Medir latencia, FPS e consumo de CPU
- [x] Testar multiplas janelas e animacoes simultaneas

O [guia do compositor](compositor.md) descreve composicao portavel, publicacao
de pixels Ring 3 por copia validada, quotas, referencias imutaveis e Genie com
destinos reais. O supervisor diagnostico permanece no kernel; servidor de
producao, desktop automatico e Dock completo continuam posteriores.

Validacao: sete alvos C com ASan/UBSan, build/ISO e auditoria de 144 objetos;
12 boots QEMU de compositor/F12, janelas, IPC e syscalls/read, 30 capturas
e memoria restaurada. FPS, CPU e latencia medidos, com limites documentados.
Veja os [resultados e hashes](measurements/v0.6-compositor-validation.json).

## Etapa 10 — API grafica e LibGUI

Situacao: concluida, 22/22 itens; implementacao e validacoes registradas.

- [x] Definir ABI grafica e contratos publicos
- [x] Implementar criacao de janelas pelo modo usuario
- [x] Implementar encerramento de janelas
- [x] Implementar acesso controlado as superficies
- [x] Implementar solicitacao de redesenho
- [x] Implementar obtencao de eventos
- [x] Implementar biblioteca LibGUI
- [x] Implementar componentes basicos de texto
- [x] Implementar botoes arredondados
- [x] Implementar caixas de texto
- [x] Implementar paineis
- [x] Implementar caixas de selecao
- [x] Implementar barras de progresso
- [x] Implementar barras de rolagem
- [x] Implementar menus suspensos
- [x] Implementar sliders
- [x] Implementar caixas de dialogo basicas
- [x] Implementar navegacao por teclado
- [x] Implementar estados normal, hover, pressionado e desabilitado
- [x] Implementar sistema centralizado de temas
- [x] Documentar API e exemplos em C
- [x] Executar pelo menos dois aplicativos graficos independentes em Ring 3

O [guia da LibGUI](libgui.md) documenta a API C, ABI preservada, propriedade,
limites, upload retomavel, controles, temas e exemplos completos. A biblioteca
roda em Ring 3; o supervisor grafico de diagnostico continua no kernel.
Nao ha servidor de producao ou desktop automatico nesta entrega.

Validacao: seis alvos C com ASan/UBSan, exemplo C compilado, build/ISO e
auditoria de 144 objetos. Oito boots QEMU de LibGUI/F12, janelas e compositor;
46 capturas, dois ELFs distintos em 62/64 paginas, PMM 8->8/heap 0->0 e retorno
ao terminal US/ABNT2. Veja os [resultados e hashes](measurements/v0.6-libgui-validation.json).

## Etapa 11 — Ambiente de desktop e identidade visual

Situacao: concluida, 27/27 itens; implementacao e validacoes registradas.

- [x] Criar processo responsavel pelo desktop
- [x] Implementar papel de parede original
- [x] Implementar icones de aplicativos
- [x] Implementar barra superior
- [x] Implementar relogio integrado a HAL
- [x] Implementar indicador de idioma
- [x] Implementar menu principal Nexus
- [x] Implementar menu de desligamento e reinicializacao
- [x] Implementar Dock inferior centralizado
- [x] Implementar bordas arredondadas no Dock
- [x] Implementar transparencia controlada do Dock
- [x] Implementar icones de aplicativos no Dock
- [x] Implementar indicador de aplicativos em execucao
- [x] Implementar destaque do aplicativo ativo
- [x] Implementar ampliacao suave dos icones ao passar o mouse
- [x] Implementar acesso as janelas minimizadas pelo Dock
- [x] Implementar lista de janelas abertas
- [x] Implementar alternancia de aplicativos
- [x] Implementar atalhos de teclado para alternar janelas
- [x] Implementar tema predominantemente preto e cinza metalico
- [x] Implementar sombras suaves e gradientes discretos
- [x] Padronizar cores, tipografia, espacamentos e bordas
- [x] Integrar textos em portugues e ingles
- [x] Implementar aplicativo de informacoes do sistema
- [x] Implementar configuracoes graficas basicas
- [x] Permitir configurar papel de parede e animacoes
- [x] Persistir preferencias visuais utilizando o sistema existente

O [guia do desktop](desktop.md) descreve o processo, identidade, aplicativos
Ring 3, preferencias e retorno ao terminal. O processo compositor permanece
privilegiado; boot grafico automatico e servidor de producao em modo usuario
nao sao antecipados por este perfil explicito.

Validacao: oito alvos C com ASan/UBSan, build/ISO e auditoria de 146 objetos.
Treze boots QEMU de desktop/persistencia/recuperacao, energia, LibGUI e
configuracoes legadas; 36 capturas PNG, recursos recuperados e clientes
Ring 3 dentro das 64 paginas. Veja os [resultados e hashes](measurements/v0.6-desktop-validation.json).

Nenhuma etapa seguinte foi autorizada. Aguardar novo checklist e autorizacao.
