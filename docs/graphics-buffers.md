# Buffers e apresentacao grafica

O [motor 2D](graphics2d.md) agora possui um apresentador por software com dois
buffers e copia parcial para uma superficie de saida. Nao cria desktop, janelas,
servidor grafico, mouse ou syscalls graficas. O boot padrao e o terminal continuam
como na v0.5. A saida pode ser memoria de teste ou framebuffer RGB/BGR validado;
nenhuma GPU dedicada ou aceleracao e necessaria.

## Memoria, propriedade e ciclo de vida

API portavel em [graphics_present.h](../kernel/include/graphics_present.h),
implementacao em [graphics_present.c](../kernel/graphics_present.c). Inicializar
o apresentador com zero e nao copiar objetos vivos. A saida e emprestada e deve
ter um unico escritor; o apresentador possui exatamente dois buffers de pixels,
fornecidos pelos callbacks allocate/release. O provedor deve devolver memoria
valida, exclusiva, nao sobreposta com a saida ou com outro buffer, e mante-la
ate release. Os callbacks e seu contexto devem sobreviver a todas as chamadas.

O front e a ultima imagem apresentada. O back recebe desenho. Ambos comecam
com uma copia dos pixels da saida, preservando seu conteudo. Buffers internos
tem pitch compacto largura*4; pitch/padding da saida sao respeitados. Ao
apresentar, copiar apenas regioes dirty do back para saida e para o front antigo,
depois trocar seus papeis. O proximo back ja contem a imagem atual: uma alteracao
pequena no frame seguinte nao apaga alteracoes anteriores.

Teto: 1920x1080 e 16 MiB somados, ou o byte_budget menor passado pelo chamador.
Memoria logica = 2*largura*altura*4; nao ha terceiro buffer oculto. Erro na segunda
alocacao libera a primeira; destruir libera os dois uma unica vez. Falha/OOM nao
altera pixels da saida. Destroy retorna BUSY enquanto existir frame emprestado.

O [adaptador do kernel](../kernel/graphics_present_kernel.c) usa paginas NX/RW
registradas no PID atual via process_map_pages/process_resource_release. Reserva
pelo menos 32 MiB de paginas PMM livres antes de admitir os buffers, incluindo
arredondamento a paginas. Estatistica buffer_bytes conta pixels logicos; consumo
fisico e 2*ceil(bytes_por_buffer/4096)*4096, mais tabelas de mapas. Essas reservas
usam o alocador existente, cujo mapeamento inicial possui trechos com IRQs
mascaradas; nao e prometida inicializacao de memoria com latencia constante.
Desenho e copia de frames nao mascaram IRQs pelo apresentador.

O criador deve destruir no mesmo PID. A coleta de recursos do processo tambem
libera os mapas quando ele termina; handles/contextos C desse processo nao podem
ser reutilizados depois. Antes de liberar o objeto/contexto, parar e juntar todas
as tarefas que o usam. Isso nao implementa ainda o broker/aliases isolados de
aplicativos Ring 3 do [plano grafico](graphics-plan.md).

## Transacoes de desenho e regioes modificadas

`gfx_frame_begin` concede uma lease exclusiva e devolve canvas com clip vazio.
Antes de desenhar, `gfx_frame_region` declara a regiao modificada e estabelece
o clip correspondente. As primitivas 2D ficam limitadas a essa regiao. Para
outras regioes no mesmo frame, chamar region novamente antes de desenhar.
Coordenadas negativas/extremas sao recortadas com intermediarios de 64 bits.

```c
struct gfx_frame frame;
if (gfx_frame_begin(&presenter, &frame) == GFX_PRESENT_OK) {
    if (gfx_frame_region(&frame, (struct gfx_rect){10, 10, 80, 40})) {
        gfx_round_rect(&frame.canvas, (struct gfx_rect){10, 10, 80, 40},
                       8, 0xff272b32, true, frame.profile.antialias);
        gfx_frame_end(&frame);
    } else {
        gfx_frame_abort(&frame);
    }
}
```

End publica alteracoes pendentes, sem necessariamente apresentar naquele instante.
Varios commits antes do deadline coalescem na mesma imagem back, sem fila de
frames/alocacoes crescentes. Canvas e pixels emprestados ficam invalidos apos
end/abort; nao escrever diretamente neles, mudar seu clip fora de region ou
usar o renderer de texto ignorando esse contrato. Trata-se de API C confiavel,
nao de uma barreira de memoria contra aplicativos hostis.

Abort descarta **todas** as alteracoes pendentes desde a ultima apresentacao:
restaura somente as regioes sujas do front para o back. Nao preserva commits
anteriores ainda nao apresentados. Desenho sem regiao nao modifica pixels pelas
primitivas e nao gera frame na saida. Declarar uma regiao e conservador: o motor
nao compara pixels para detectar se o chamador desenhou a mesma cor.

Regioes sobrepostas ou adjacentes sao agrupadas transitivamente por bounding
box, incluindo contato em bordas/cantos. Ate 32 regioes disjuntas; exceder esse
limite gera uma unica regiao completa, em vez de perder alteracoes ou alocar.
Sem regioes, present devolve IDLE sem copiar/redesenhar pixels. Memoria de dirty
rectangles e fixa no objeto; mesclar pode copiar alguns pixels intactos entre
regioes, preservando a imagem correta.

## Sincronizacao e repouso

Um CAS try-only protege o estado e a lease inteira, sem spin loop. Present,
configure, snapshot e destroy retornam BUSY quando outra tarefa desenha/copia.
Generation e identidade da tarefa rejeitam frame antigo ou conclusao por outra
tarefa. O apresentador nao mantem IRQs desabilitadas e nao dorme com esse guard
adquirido. Nao abandonar uma lease nem matar sua thread antes de end/abort.

O kernel tem contador de evento com check/block atomico sob exclusao local de
IRQ, usando PROCESS_BLOCK_EVENT. Notify acorda somente waiters daquele evento.
Notificacao entre observar a sequencia e bloquear e detectada, impedindo perda
de wakeup. Waiters nao sao acordados periodicamente pelo tick para procurar
trabalho. Contador e modulo 2^64; o objeto deve existir enquanto houver waiters.
O contrato segue a arquitetura atual de uma CPU, sem prometer SMP.

`gfx_present_kernel_wait` bloqueia por evento quando IDLE e usa process_sleep
quando existe deadline de FPS pendente. O snapshot de sequencia precede a
consulta ao apresentador, e commits notificam depois de soltar o guard.
Sem conteudo dirty nao ha thread grafica/polling criada automaticamente. Um
consumidor futuro pode fazer present -> wait, dormindo ao aguardar trabalho;
em BUSY, deve ceder/dormir em vez de repetir CAS num loop ativo.

Parar um consumidor exige publicar o estado de parada, notificar changed e fazer
join antes de liberar seu contexto. Nenhuma espera deve manter a lease do frame.
Eventos sao mecanismos internos do kernel, nao IPC grafico ou novos numeros ABI.

## FPS e reducao de qualidade

Core: max_fps configuravel entre 1 e 60, valor invalido recusado. Inicializador
do kernel aceita 1..30; o padrao usado no teste e 30. Configure de baixo nivel
continua permitindo ate 60, mas o relogio atual de 100 Hz nao garante essa taxa.
Periodo = ceil(1 segundo / FPS efetivo). Present antecipado devolve DEFERRED e
tempo restante, sem copiar ou descartar os pixels pendentes. O adaptador dorme
o numero de ticks arredondado para cima. A 30 FPS, espera de 33,334 ms pode
virar 40 ms (25 FPS); e um teto, nunca uma promessa de cadencia exata.

O deadline e relativo ao inicio da ultima apresentacao, sem acumular frames
atrasados para apresentar em rajada. Ociosidade nao gera catch-up. So e possivel
reduzir a qualidade a partir de tempos observados; nao existe detecao magica de
potencia de GPU/CPU nem novo driver de video.

| Perfil | AA de formas | Transparencia sugerida | Blur de sombra maximo | Teto de FPS |
| --- | --- | --- | --- | --- |
| HIGH | Sim | Sim | 16 | min(configurado,60) |
| MEDIUM | Nao | Sim | 4 | min(configurado,20) |
| LOW | Nao | Nao | 0: omitir sombra | min(configurado,10) |

O perfil e entregue no frame para o produtor configurar as primitivas, como no
exemplo. Limite de FPS e aplicado pelo core; AA, transparencia e sombra sao
opcoes do produtor, nao filtros que alteram silenciosamente os pixels ja
desenhados. Ao mudar a aparencia de uma cena existente, o produtor deve redesenhar
suas regioes. Os testes conferem a mudanca real de pixels ao consumir o perfil.

Com adaptive=true, tres apresentacoes consecutivas cujo trabalho de frame exceda
o periodo atual reduzem HIGH -> MEDIUM -> LOW. Nao sobe automaticamente nem
oscila a cada frame. Configure permite escolher qualidade e desativar adaptacao;
nao acrescenta opcoes ao parser de configuracoes do terminal nesta entrega.

## Metricas e testes

Snapshot fornece commits, apresentacoes, chamadas IDLE/DEFERRED, merges, pixels
copiados para a saida, bytes logicos de buffers, qualidade/FPS efetivo e tempos
de renderizacao/apresentacao/frame (ultimo e maximo). Pixels copiados nao conta
duas vezes a copia interna de coerencia dos buffers. Renderizacao mede a lease
por tempo monotono; frame soma o trabalho dos commits pendentes e a copia da
apresentacao, excluindo espera por FPS/ociosidade. Inclui preempcoes durante o
trabalho, nao mede ciclos exclusivos da CPU.

HAL atual possui resolucao de 10 ms. Duracoes abaixo dela podem resultar em
zero; nao representam custo nulo nem FPS infinito. Overflow de deadline retorna
CLOCK antes de apresentar; anomalia de relogio durante trabalho e contabilizada
e a duracao e limitada a zero para evitar underflow.

```sh
make check-graphics-present-unit check-process-event-unit
make check-processes-unit check-scheduler-unit check-graphics2d-unit check-console-unit
make check-source-layout
make iso check-privileged
python3 scripts/check-graphics-present.py
python3 scripts/check-kernel.py --scheduler --quick
python3 scripts/check-kernel.py --terminal --quick
python3 scripts/check-kernel.py --elf --quick
```

Testes locais usam -O2 e ASan/UBSan para novos componentes: pixels exatos,
coerencia entre swaps, merges transitivos/overflow, abort, deadline exato,
mudanca de qualidade, tarefas pthread concorrentes, geracao/identidade, OOM na
primeira/segunda alocacao, guardas/padding e 100 ciclos de criacao/destruicao.
O teste de eventos cobre seletividade, broadcast, ausencia de wake por ticks,
notificacoes repetidas, fila pronta e waiter encerrado.
Deadlines exatos e adaptacao por tres frames lentos usam relogio simulado nos
testes locais; as medidas abaixo sao coletadas no kernel com o relogio da HAL.

O [teste QEMU](../scripts/check-graphics-present.py) usa selftest dedicado de
boot em BIOS/UEFI, antes de iniciar terminal/apps. Empresta viewport 64x48 do
framebuffer real, guarda/restaura os bytes originais e confere restauracao,
apresenta tres frames (3074 pixels de saida, em vez de tres telas inteiras),
bloqueia o consumidor ate um produtor acorda-lo e testa sinal anterior ao wait.
Confere igualdade de PMM/heap/recursos apos nove ciclos de vida. Um snapshot
temporario de restauracao e exclusivo do teste, nao um terceiro buffer do core.

| Medida observada (uma inicializacao por firmware) | BIOS | UEFI |
| --- | --- | --- |
| Frames / pixels enviados a saida | 3 / 3074 | 3 / 3074 |
| Dois buffers de 64x48 (bytes logicos) | 24576 | 24576 |
| Renderizacao maxima, carga de 16 elipses AA | 190 ms | 190 ms |
| Trabalho total maximo de um frame | 190 ms | 190 ms |
| Copia maxima observada pelo relogio | 0 (abaixo de 10 ms) | 0 (abaixo de 10 ms) |
| Paginas PMM antes/depois | 8 / 8 | 8 / 8 |
| Heap solicitado antes/depois (bytes) | 0 / 0 | 0 / 0 |

Metricas reais e hashes ficam no [registro de validacao](measurements/v0.6-buffers-validation.json).
O workload de renderizacao e 16 elipses AA no primeiro frame; nao representa
um desktop completo. Nao ha vblank/page flip: double buffering por copia reduz
redesenho e estabiliza o conteudo, mas nao garante ausencia de tearing. Nenhuma
regressao completa das 28 suites ou soak prolongado e atribuida a esta entrega.
