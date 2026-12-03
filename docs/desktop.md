# Desktop NexusOS

O ambiente de desktop possui processo proprio, barra superior, papel de parede,
menu Nexus e Dock centralizado. Reutiliza o gerenciador de janelas,
compositor, cursor, renderizador, fontes, HAL e LibGUI existentes. Informacoes do
sistema e Aparencia sao aplicativos independentes em Ring 3.

## Iniciar e sair

No WSL, na raiz do projeto:

```sh
make run-desktop
```

Clique no Dock ou no menu Nexus para abrir Informacoes, Aparencia,
Controles ou Notas. Uma nova ativacao de um aplicativo em execucao traz sua janela
para frente; se minimizada, restaura seu tamanho e estado. Indicadores no Dock
mostram os processos em execucao e o aplicativo ativo.

Alt+Tab e Alt+Shift+Tab percorrem as janelas, incluindo minimizadas. A barra
superior oferece a lista de janelas abertas. Ctrl+Esc abre o menu Nexus;
setas/Enter/Esc navegam nos menus. F12 ou Nexus > Terminal encerram a sessao.
Desligar e Reiniciar exigem confirmacao, encerram a sessao, sincronizam arquivos
pelo mecanismo de energia existente e chamam a HAL.

O boot normal permanece no terminal. Este alvo prepara uma entrada explicita
`desktop=on`; nao implementa a politica de boot grafico automatico nem os comandos
`gui`/`exitgui`, que dependem de outra etapa autorizada.

## Processo e fronteiras

PID 1 cria e aguarda o processo `desktop`, responsavel por composicao, janelas,
menus, entrada global e lancamento dos quatro aplicativos conhecidos. Neste
perfil o processo do desktop e privilegiado e executa codigo de kernel. Os
aplicativos sao ELFs em modo usuario, ligados a [LibGUI](libgui.md), com espacos,
filas e superficies distintos. Ainda nao e o servidor grafico de producao em
modo usuario proposto no [planejamento](graphics-plan.md).

A politica/pintura portavel fica em `gui/desktop.c`; `kernel/desktop.c` integra
processos, apresentacao, HAL e configuracoes. Os aplicativos acessam dados
resumidos por mensagens, sem ponteiros de kernel, acesso ao framebuffer ou
novos privilegios de energia. Nao ha novos drivers ou base de outro sistema.

O desktop recebe uma concessao de servidor do broker. Somente o PID do
aplicativo Aparencia lancado por ele pode aplicar preferencias; titulo, icone
e PID informados pelo cliente nao conferem essa permissao. As janelas e seus
PIDs reais sao verificados pelo gerenciador/broker.

## Identidade visual

A paleta usa preto, cinza-escuro e tons metalicos, com destaque cinza claro.
O desktop e Aparência usam um [atlas proporcional suavizado](gui-typography.md),
medidas em múltiplos de quatro pixels e tokens compartilhados. Os demais
aplicativos e as decorações de janela conservam a tipografia anterior neste
[checkpoint de avaliação](visual-refinement.md). Menus e
Dock possuem sombras suaves; o Dock usa alpha fixo controlado, sem copiar
recursos graficos proprietarios.

Nexus usa fundo grafite com uma curva metálica discreta. Orbit e Strata ainda
conservam seus gradientes e faixas originais, até aprovação da direção visual.
O Dock é o lançador principal; os mesmos aplicativos continuam no menu Nexus,
sem atalhos repetidos no desktop. Ícones originais de 40 px têm estados de
hover e foco distintos. A ampliação de 40 até 52 pixels usa interpolação de 120 ms,
com vizinhos reagindo a proximidade do ponteiro. Pode ser desativada.

O compositor recebe o fundo antes das janelas e a barra/Dock/menus como overlay;
o cursor continua por ultimo. As animacoes de janela recebem o retangulo real
do icone do Dock. Mudancas de menus, relogio e ampliacao invalidam apenas suas
regioes; alterar o papel de parede invalida a tela. O apresentador continua
limitado a 30 FPS e adapta a qualidade em maquinas lentas.

O relogio le `hal_calendar_read`; sem calendario valido mostra `--:--`. A hora e
a do RTC/firmware, sem conversao de fuso. O indicador mostra idioma e layout de
teclado. Textos do desktop, Informacoes e Aparencia mudam entre pt-BR e en-US.

## Aplicativos e preferencias

Informacoes mostra versao publicada com GUI em desenvolvimento, memoria
gerenciada pelo PMM, memoria livre, quantidade de processos, uptime, PID do
desktop e relogio RTC. Consulta dados aproximadamente uma vez por segundo,
usando o contador monotono existente e espera bloqueante.

Aparência usa área cliente de 448×400, com grupos identificados, Aplicar no
rodapé e feedback legível de alterações pendentes, gravação e resultado.
Renderização em faixas mantém pixels locais limitados a 28 KiB. Permite escolher papel de parede, idioma, animacoes, duracao e
ampliacao do Dock. Duracoes predefinidas sao 100/250/500/1000 ms; um valor ja
configurado diferente e preservado pela opcao Atual. Aplicar informa se a
gravacao foi concluida. Durante a operacao os controles ficam desabilitados;
backpressure provoca tentativa posterior, sem gravacoes redundantes de valores
ja persistidos. Em falha de armazenamento a aparencia ainda funciona na sessao,
com aviso de que nao foi salva.

A persistencia reutiliza [configuracoes do terminal](terminal-modern.md):
NEXUS.CFG/NEXUS.BAK, geracao, checksum e escolha do ultimo registro valido.
Arquivos legados sem chaves visuais recebem os padroes. Quando os valores
visuais sao os padroes, a codificacao antiga e mantida. Valores diferentes
incluem o grupo completo:

```text
desktop_wallpaper=2
desktop_animations=0
desktop_duration=500
desktop_magnify=0
```

O grupo parcial, valores fora dos limites, duplicatas e checksum incorreto sao
rejeitados. Leitores antigos que rejeitam chaves extras nao interpretam esses
registros estendidos; a compatibilidade de leitura de arquivos legados e
garantida pelo codigo atual.

Para persistir, use o disco FAT32 ja associado ao mecanismo de configuracao.
Se ainda nao houver associacao, no terminal com o disco de testes conectado:

```sh
mountfatrw ata0 /mnt
config save /mnt/NEXUS.CFG
umount /mnt
```

Inicie o desktop com o mesmo disco conectado ao QEMU. Por exemplo, usando um
arquivo de disco ja existente no WSL:

```sh
make run-desktop QEMUFLAGS='-machine q35 -accel tcg -m 256M -boot d -net none -device piix3-ide,id=desktopide -drive file=/caminho/disco.raw,if=none,id=desktopdisk,format=raw -device ide-hd,drive=desktopdisk,bus=desktopide.0,unit=0'
```

O desktop nao escolhe um disco arbitrario para gravar uma configuracao nova.
Sem volume associado, Aplicar avisa que a alteracao nao foi salva. Configuracoes
de fonte, cores e layout do terminal continuam no mesmo registro e sao preservadas.

## Extensao IPC

NGP 0.1 mantem mensagens de 64 bytes e syscalls 18..22. A extensao acrescenta
GUI_REQUEST_DESKTOP=40 e GUI_EVENT_DESKTOP=271. `object` e a janela do cliente.
QUERY usa data[0]=0 e demais campos zero. APPLY usa data[0]=1 e, nesta ordem,
papel de parede 0..2, animacoes 0/1, duracao 0..5000, ampliacao 0/1 e idioma 0/1.

O evento identifica em data[0] preferencias (0), informacoes (1), calendario (2)
ou resultado (3). Preferencias usam a mesma ordem de APPLY. Informacoes contem
MiB totais/livres, numero de processos, uptime em segundos e PID do desktop.
Calendario contem hora/minuto/segundo, validade e idioma. Resultado contem
erro de persistencia, indicador de aplicacao em memoria e tres zeros.
Pedidos/eventos invalidos e acesso a janela alheia sao rejeitados pelo broker;
a permissao adicional para APPLY e verificada pelo processo do desktop.

Clientes sem esta extensao continuam funcionando. A fila e verificada antes de
responder; consultas sao repetiveis e Aparencia repete uma aplicacao sem resposta
apos espera, sem manter um frame mutavel durante upload.

## Encerramento e limites

O processo pai conserva a copia da tela original. Encerramento normal libera
janelas, referencias, filas, buffers e processos da sessao antes de restaurar
tela e limites do mouse. O termino abrupto da tarefa tambem permite ao pai
encerrar os filhos adotados e restaurar a tela. Isso nao constitui isolamento
de falhas de codigo de kernel: um kernel panic continua fatal.

A saida do console e preservada no historico enquanto a GUI possui a tela;
o desenho fica suspenso e e retomado ao sair. Logs fatais retomam a exibicao
do console. A suspensao nao altera a saida serial nem a funcionalidade do terminal.

O perfil suporta 640x480 ate 1920x1080, reserva 32 MiB livres de RAM e valida
o orcamento de quatro buffers de tela antes de iniciar. Usa renderizacao por
CPU, sem garantia de sincronizacao vertical. Os clientes continuam limitados
as 64 paginas existentes; nao ha instalador de aplicativos ou descoberta
automatica de novos itens do Dock.

## Validacao

```sh
make check-desktop-unit
make check-desktop
python3 scripts/check-desktop.py --power-only
```

Os testes usam discos FAT32 descartaveis, dois firmwares, aplicativos Ring 3,
capturas, troca de idioma, menus/Dock/atalhos, gravacao e releitura de preferencias,
cancelamento/confirmacao de energia e termino abrupto da tarefa por F11 apenas
no perfil de selftest. F11 nao e um comando do desktop normal. Os resultados
efetivamente executados, hashes e limites estao no
[registro de validacao](measurements/v0.6-desktop-validation.json).

Na validacao registrada, oito alvos C e treze boots QEMU foram aprovados, com
36 capturas PNG conferidas. As preferencias sobreviveram a boots BIOS/UEFI;
termino abrupto restaurou tela e limites do mouse, com RAM, heap e FDs
recuperados. Desligamento BIOS e reset UEFI geraram eventos reais do guest
apos cancelamento/confirmacao dos menus. Info usa 61 e Aparencia 62 paginas
incluindo stack, preservando o limite de 64. A regressao legada tambem verificou
fontes PSF2, layouts, checksum/backup e duas particoes.
