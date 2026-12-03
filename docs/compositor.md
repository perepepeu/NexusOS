# Compositor e animacoes

O [desktop](desktop.md) reutiliza este motor em um processo proprio, com
callback de fundo portavel e overlay de barra/Dock/menus. O comportamento
padrao do compositor e dos diagnosticos anteriores permanece disponivel.

O compositor portavel em `gui/` combina fundo, janelas e pixels de aplicativos
por software, reutilizando motor 2D, fontes, gerenciador e apresentador.
O cursor e a ultima camada. O boot permanece no terminal; desktop automatico,
`gui` e `exitgui` dependem das proximas etapas autorizadas.

## Experimentar

```sh
make run-compositor
```

Dois processos Ring 3 desenham seus buffers, textos pt-BR/en-US e barras de
progresso. Clique para dar foco; `a` publica outro frame. Botoes permitem fechar,
minimizar e maximizar; arraste move/redimensiona. Icones inferiores restauram
janelas associadas. F6 alterna Genie/simples/instantaneo, F7 liga/desliga
animacoes, F8 alterna 1000/250 ms, F9 encerra o segundo aplicativo e F12 sai.

Este supervisor de diagnostico no kernel exercita bibliotecas portaveis e
aplicativos independentes em 640x480. Servidor grafico de producao em modo
usuario e Dock completo continuam posteriores. A saida restaura o terminal,
seu framebuffer e limites do mouse.

## Superficies e isolamento

Cada superficie pertence a um PID e a uma janela registrada. A syscall 22
`GUI_SURFACE` cria, recebe pixels, publica e destroi. A requisicao de 64 bytes
esta em `gui_surface_abi.h`; chamadas 0..21 permanecem compativeis. Veja
[syscalls](syscalls.md) e [IPC](gui-events-ipc.md).

O cliente envia ARGB8888 em blocos sequenciais de ate 4096 bytes, alinhados em
quatro bytes. Publicar exige frame completo e troca front/back sem outra copia.
`EBUSY` significa front adquirido pelo compositor; `EAGAIN`, backpressure do
broker. O cliente pode dormir e tentar novamente. Somente o kernel emite
`GUI_EVENT_SURFACE` (270), com handle, geracao e dimensoes, para o servidor.

O rascunho previa mapas compartilhados selados. Esta implementacao inicial
usa copia validada para buffers privados do servico: nao conserva ponteiros
de usuario nem amplia o limite de mapas dos processos. O aplicativo nao pode
modificar um front adquirido. O provider separa transporte e composicao.

Limites: 16 superficies, 64 tokens internos de referencia/leitura, 32 MiB de
buffers totais, 16 MiB por proprietario e 8 MiB por buffer, ate 1920x1080.
Cada superficie tem dois buffers. O adaptador preserva 32 MiB livres de RAM e
usa arena privada de 32 MiB a 4 GiB da base da janela virtual de servico.
Esses buffers nao sao mapeados em Ring 3.

Criacao desabilita preempcao com IRQs ativas; metadados/copia usam regioes
criticas limitadas a um bloco. PID atual e broker validam propriedade, tamanhos,
ponteiros e campos reservados. Ids/tokens nao sao reciclados durante a sessao.
Encerramento aposenta superficies e impede novas escritas; referencias/vistas
mantem o front vivo durante a animacao de fechar. O coletor libera paginas
apos a ultima referencia/leitura, fora de IRQ, inclusive na tarefa ociosa.
Tokens de consumidores mortos tambem sao invalidados.

## Composicao e animacoes

O fundo usa gradiente escuro original. Janelas seguem Z-order, recorte na tela,
alpha source-over, cantos arredondados e sombras suaves quando estaticas.
Uma janela opaca pode evitar desenho de outra inteiramente coberta em seu
interior; sobreposicoes parciais preservam composicao exata.

Ha um scratch ARGB do tamanho da saida, fornecido pelo chamador, e 16 nos
incluindo janelas em fechamento. Ate 32 dirty rectangles agrupam posicoes
antigas/novas. Sem alteracoes nao ha redesenho; movimento isolado do cursor
atualiza somente o overlay. Leases e vistas imutaveis sincronizam desenho.

O motor usa tempo monotono em nanossegundos, inteiros Q16 e curvas linear,
acelerada, desacelerada e smoothstep. Interpola posicao, dimensoes e opacidade
com duracao 0..5000 ms; recuos do relogio sao limitados ao ultimo instante.
O efeito Genie deforma progressivamente linhas/colunas em direcao ao retangulo
real do icone, acima/abaixo/aos lados. Abertura/restauracao invertem o colapso;
fechar/minimizar aproximam a superficie do Dock. Nao usa recursos proprietarios.
Destino que intersecta a janela no eixo da deformacao usa transformacao afim.

Restauracao durante minimizacao parte do colapso corrente. Mudar o destino
durante o movimento retoma a pose corrente com efeito simples. Cancelar ou
desativar resolve o estado final e libera vistas. Frentes adquiridas durante
animacoes permanecem imutaveis ate sua conclusao.

A politica adaptativa reduz Genie para simples e depois instantaneo apos tres
frames lentos consecutivos por nivel (mais de 33,3 ms). O apresentador limita
a 30 FPS; espera por eventos/prazos evita busy waiting. Testes fixam qualidade
para verificar o efeito completo. Renderizacao continua sem GPU dedicada.

## Validacao e metricas

```sh
make check-compositor-unit
make check-compositor
```

O teste C verifica pixels exatos, alpha, curvas/malha em quatro direcoes,
propriedade, OOM, morte de produtor/consumidor, referencias, animacoes simultaneas,
reversao, dirty idle e fallback com ASan/UBSan. QEMU exercita aplicativos reais,
publicacao, sobreposicao, Genie/inverso, configuracao, encerramento inesperado
e retorno ao terminal em BIOS/UEFI, com capturas e hashes.

Metricas incluem renderizacao, latencia de entrada, FPS da sessao/animacoes e
ticks de CPU do supervisor/atividade total. O relogio de 100 Hz quantiza tempos
em 10 ms: valores caracterizam o guest de diagnostico, nao hardware fisico.
Nao ha sincronizacao vertical de hardware. Testes executados, hashes e limites:
[registro de validacao](measurements/v0.6-compositor-validation.json).

## Resultados medidos

BIOS: 28 frames, FPS da sessao 0.93,
cadencia durante animacoes 2.43 FPS, renderizacao maxima
1750 ms e latencia maxima 1140 ms. CPU do supervisor
51.9% e atividade total 52.5% dos ticks da sessao.

UEFI: 30 frames, FPS da sessao 1.59,
cadencia durante animacoes 2.59 FPS, renderizacao maxima
860 ms e latencia maxima 720 ms. CPU do supervisor
67.2% e atividade total 68.2% dos ticks da sessao.

Essas execucoes mantiveram Genie e qualidade maxima fixos: ainda nao atingem
animacao suave no QEMU testado. O preview padrao habilita a reducao adaptativa.
A regressao executou 12 boots e sete alvos C, com 30 capturas, saida F12 durante
animacao e PMM 8->8/heap 0->0. Nao foi executada a regressao completa de 34
suites nem teste prolongado de estabilidade.
