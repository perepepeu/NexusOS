# Gerenciador de janelas

O modelo, a pintura de decoracoes e a integracao IPC ficam separados em `gui/`.
Sao C freestanding, sem portas, syscalls diretas ou alocacoes ocultas. O chamador
fornece transporte e superficie. O mesmo modelo e compilado e executado em Ring 3.

O modo diagnostico integra esse codigo ao kernel, ao apresentador e a dois
aplicativos ELF independentes. O boot normal continua no terminal. O compositor
definitivo, superficies compartilhadas dos aplicativos, desktop, Dock completo
e animacoes permanecem para as proximas etapas autorizadas.

## Experimentar

Na raiz do projeto, pelo ambiente de build WSL/Linux:

```sh
make run-windows
```

A viewport de teste tem 640x480. As janelas Terminal e Arquivos pertencem a
processos Ring 3; sao aplicativos de teste, ainda sem shell ou navegador de
arquivos no interior. Cada aplicativo recebe eventos reais e muda seu proprio
titulo ao receber `a`. A tecla `q` solicita fechar a janela focada.

- Arraste o titulo para mover; bordas e cantos redimensionam.
- Os tres botoes fecham, minimizam e maximizam/restauram.
- Clique numa janela inativa para foca-la e traze-la a frente.
- O seletor inferior restaura/foca a janela pelo icone associado.
- F9 encerra somente o segundo aplicativo de teste, verificando limpeza.
- F12 sai; ha retorno automatico apos aproximadamente um minuto.

Ao sair, o supervisor encerra somente os processos que criou, libera os buffers,
restaura a viewport byte a byte e devolve limites do mouse e entrada ao terminal.
O seletor inferior e um consumidor diagnostico da associacao do Dock, sem
antecipar o Dock completo. Os tons grafite/cinza, icones e controles sao originais.

## Modelo, propriedade e limites

`wm_window` guarda handle, endpoint, PID verificado, retangulo atual, geometria
normal salva, estado, estado anterior a minimizacao, icone e titulo UTF-8.
O broker atribui handles positivos sem reciclagem. O PID vem do kernel; um
campo enviado pelo cliente nao concede identidade. Operacoes do modelo validam
o endpoint dono; ator zero e autoridade privada do servidor, nunca de clientes.

Limites: oito janelas globais, quatro por processo, minimo de 160x100, area de
trabalho dentro de 1920x1080. No teste, a area e 640x432, reservando 48 pixels
para seletores. Posicoes e dimensoes sao limitadas para manter a janela inteira
visivel; deslocamentos usam int64, inclusive com coordenadas negativas/extremas.
Titulos sao copiados, ate 127 bytes mais NUL; UTF-8 invalido, controles e entradas
truncadas nao substituem o titulo anterior.

Criacao recusa duplicatas, donos invalidos e quotas esgotadas. Destruicao zera
o slot, retira a janela da ordem Z e cancela seu arraste. O modelo tem tamanho
fixo, sem pixels ou heap por janela. A superficie e a sincronizacao pertencem
ao chamador; `wm_content` identifica a area interna para o futuro compositor.

## Estado, foco e gestos

NORMAL, MINIMIZED e MAXIMIZED conservam a geometria normal. Mover/redimensionar
atualiza essa geometria. Maximizar usa a area de trabalho; restaurar recupera
tamanho e posicao. Minimizar uma janela maximizada conserva esse estado:
restaura-la volta primeiro a maximizada; outra restauracao recupera a normal.

Minimizadas ficam fora da pintura e do hit testing. Minimizar ou fechar a ativa
escolhe a janela visivel mais alta; focar/restaurar traz a janela a frente.
Hit testing percorre Z-order ao contrario, exclui cantos transparentes e distingue
conteudo, titulo, botoes e oito direcoes de resize. Gestos mantem captura ate
soltar; soltar fora de um botao nao o ativa. Arraste/resize usam a ancora inicial.
Maximizadas nao sao arrastadas/redimensionadas; o botao permite restauracao.

Decoracoes ativas/inativas possuem preenchimento, borda e texto diferentes.
Titulos sao recortados na barra. O painter reutiliza [texto Unicode](graphics-resources.md)
e [primitivas 2D](graphics2d.md), sem acessar memoria de outro processo.

## Dock e encerramento

`wm_dock_entries` fornece window/PID/endpoint/icone, minimizacao e foco. O handle
permanece ao mover ou restaurar; Z-order nao altera a associacao. O aplicativo
pode escolher um dos doze icones somente para sua janela. Um futuro Dock pode
agrupar por processo e restaurar por handle, sem depender de indices reutilizados.

Exit, kill e falhas passam pela limpeza do broker. DISCONNECTED retira todas
as janelas daquele endpoint, cancela captura e remove suas entradas do seletor.
Outros processos continuam independentes. CLOSED fecha uma janela, sem matar
processos alheios. Slots e titulos sao zerados ou reinicializados antes de reuso.

## Extensoes do IPC

NGP 0.1 conserva mensagens de 64 bytes e syscalls 18..21. Novos opcodes:

| Opcode | Operacao | Contrato |
| --- | --- | --- |
| 38 | REQUEST_TITLE_CHUNK | data[0]=offset, data[1]=0..16 bytes, texto nos 16 bytes de data[2..5]; resto zero. |
| 39 | REQUEST_ICON | data[0]=icone 0..11, resto zero. |
| 48 | SERVER_CAPTURE | No endpoint do compositor, object=0, data[0]=0/1. |
| 49 | SERVER_ROUTE | object=janela focada, data[0..1]=token fisico de 64 bits, resto zero. |
| 50 | SERVER_IDENTIFY | object=endpoint do cliente; retorna PID positivo verificado. |
| 51 | SERVER_ALLOCATE | object=endpoint, data[0..1]=dimensoes; enfileira CREATED e retorna handle positivo. |
| 52 | SERVER_CAPACITY | object=endpoint; retorna vagas na fila de eventos. |
| 269 | EVENT_MOVED | object=janela, data[0..1]=x,y, resto zero. |

Titulos sao montados em offsets sequenciais limitados por janela. Um fragmento
de tamanho zero confirma o total em offset; somente entao o UTF-8 completo e
validado e publicado. Offset zero com texto reinicia a montagem. IDs crescentes,
epoca e dono continuam validados. SEND confirma entrada na fila, nao aplicacao
da politica; `wm_service_packet` devolve erros de processamento ao servidor.

SERVER_* exige o PID do compositor concedido pelo supervisor. Com captura,
entrada chega ao servidor mesmo sem foco: ele faz hit testing, muda foco e
encaminha conteudo. O token vale uma vez, ate o proximo RECEIVE do servidor.
O kernel conserva bytes/timestamp originais; nao aceita eventos fabricados.
O destino deve ser a janela focada e viva. Clientes comuns nao capturam entrada,
consultam PIDs ou manipulam janelas alheias. Sem captura, o caminho anterior
do IPC/teclado permanece preservado.

`wm_service` prepara um modelo provisório e confere vagas antes das notificacoes.
Uso serializado por uma tarefa do servidor, com captura ativa: IRQ nao preenche
filas de clientes durante a verificacao. Fila cheia retorna EAGAIN sem alterar
o modelo. Se um cliente morrer entre chamadas, revogacao impede envio indevido
e DISCONNECTED reconcilia o modelo. LOST de entrada cancela o gesto e espera
o botao ser solto antes de admitir outro arraste; erros de transporte seguem a
mesma regra. Overflow da fila legada do mouse nao e confundido com perda da
fila independente da GUI, que possui sua propria contabilizacao. LOST de
notificacoes usa data[1]=1, descarta o modelo e exige fechar a sessao com seguranca.
Alternar captura cancela composicao de tecla morta entre GUI e terminal.

## Validacao

```sh
make check-windows
```

Testes C usam -O2/ASan/UBSan: pixels/canarios, cinco mil gestos hostis, quotas,
Unicode, restauracao, foco, cantos, permissoes, tokens, filas cheias e perda de
entrada/desconexao. O modelo tambem roda nos ELFs, sem ampliar o teto de usuario.

QEMU BIOS/UEFI exercita dois aplicativos, gestos por QMP, botoes, icones, titulo
alterado somente pelo aplicativo focado e retirada de janelas de processo morto.
Capturas verificam pixels internos, ausencia de rastros e cores de foco. Outro
boot testa F12 com duas janelas vivas. O diagnostico reutiliza dirty regions;
mover so o cursor usa overlay, sem redesenhar o fundo. Espera bloqueante com
prazo de um segundo verifica somente a duracao maxima do diagnostico.

[Resultados e hashes](measurements/v0.6-windows-validation.json) registram o que
foi executado. Sem alegacao de benchmark de FPS/latencia, compositor de superficies
compartilhadas ou desktop completo.

O [compositor de superficies](compositor.md) agora integra esses contratos
a pixels publicados por aplicativos em `make run-compositor`. O registro acima
conserva os resultados do teste original; o novo guia documenta animacoes,
vida das superficies e metricas correspondentes.

Clientes [LibGUI](libgui.md) recebem a origem inicial por MOVED depois da criacao
e foco. A reserva de capacidade inclui esse evento e preserva a entrega para
aplicativos antigos. O modelo continua sem depender de controles ou temas.
