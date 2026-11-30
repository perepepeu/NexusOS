# HAL de memoria fisica e virtual

## Fronteiras e geometria

`hal/page.h` fornece tamanho, alinhamento e limite de enderecos de usuario
selecionados pela arquitetura. O backend atual usa paginas base de 4 KiB,
alinhamento de 4 KiB e espaco de usuario abaixo de `1ull << 47`.
`hal/memory.h` define permissoes, consultas, contexto e ciclo de vida dos espacos.

O PMM continua generico: consome `memory_region_at` e classes de memoria, sem
tipos Limine, CR3 ou entradas de pagina. Na etapa 9, o adaptador passou a converter
o mapa em [BootInfo](boot-platform.md); o kernel valida somente regioes genericas.
`memory.h` publica apenas a visao generica e os contadores de memoria.

PML4/PDPT/PD/PT, flags de PTE, mascara fisica, callbacks de walk e estado do
mapper ficam no backend `arch/x86_64/mm` e no header privado `arch/paging.h`.
`hal_memory_geometry` informa a configuracao ativa, inclusive NX e Write Protect.
Os acessos a CR3 continuam exclusivamente no backend privado da arquitetura.

## Permissoes e mapeamentos

As permissoes publicas sao READ, WRITE, EXECUTE e USER. READ e obrigatorio;
o backend x86 nao promete paginas presentes ilegíveis. WRITE+EXECUTE e recusado.
Operacoes na janela gerenciada do kernel recusam USER; operacoes em espacos de
usuario exigem USER. Os flags publicos nao sao bits de PTE.

`hal_memory_map/alloc/unmap/protect/query` operam na janela gerenciada do kernel.
Mapear usa um frame ja alocado no PMM; nao e uma API de MMIO arbitrario.
Consultar tambem interpreta mapeamentos herdados, inclusive huge pages, sem
alterar as permissoes que o boot forneceu. Mapas novos usam paginas base.

`hal_memory_space_map/alloc/unmap/protect/query` operam em espacos privados de
usuario. O limite atual continua em 64 paginas mapeadas. Mapas superiores do
kernel sao herdados como supervisor; a metade baixa nao herda mapas de identidade.
Consultas podem diagnosticar a metade superior, mas alteracoes ficam restritas
ao intervalo de usuario. A janela e as estruturas compartilhadas do kernel
seguem o ciclo de vida existente, com inicializacao anterior aos processos.

`hal_memory_invalidate` e `hal_memory_flush` encapsulam a TLB da CPU atual.
O backend invalida entradas antes de reutilizar frames e faz flush antes de
liberar tabelas removidas. LA57 e PCID continuam recusados. Nao ha SMP nem
TLB shootdown; essas interfaces nao sao sincronizacao entre CPUs.

## Posse e ciclo de vida

`struct address_space` e um handle opaco, alinhado, com armazenamento fixo.
Inicialize com zero antes de criar e nao copie handles ativos. O backend
verifica tamanho/alinhamento em compilacao e usa o atributo de alias do GCC
ao interpretar o armazenamento. Nao ha alocacao extra de metadados para o handle.
Use `hal_memory_space_ready/stats/id` para consultar estado; o ID e opaco.

`hal_memory_space_create` cria um espaco inativo com o contexto do kernel.
`hal_memory_space_activate(NULL)` seleciona o kernel; outros handles precisam
estar prontos. `hal_memory_space_destroy` consulta o CR3 real e recusa destruir
o espaco ativo. Falhas de construcao desfazem tabelas e dados adquiridos.

- `alloc` transfere o frame novo ao espaco. A destruicao libera os frames
  possuidos e suas tabelas privadas.
- `map` empresta um frame. O chamador conserva sua posse e deve mante-lo vivo
  ate todos os aliases serem removidos; a destruicao nao libera esse dado.
- `unmap` devolve o frame ao chamador e libera tabelas privadas que ficaram
  vazias. Nao libera o dado; o chamador deve contabilizar/liberar o frame.
- `protect` preserva a posse do dado enquanto muda as permissoes.

`hal/memory_backend.h` permite injetar um provedor de frames zerados e acesso
a bytes fisicos em testes ou no loader confiavel. Nao expoe formato de tabelas.
O caminho `create_with/destroy_with` exige um token ativo correto fornecido pelo
chamador; o caminho normal do kernel verifica a CPU. Chamadores garantem a vida
util do handle e do provedor. As operacoes preservam IRQs no contrato de uma CPU.

## Loader, copias e falhas

O loader ELF recebe um contexto generico; nao acessa raiz, mascara ou campos
privados do espaco. A copia confiavel pode preencher paginas RX antes da
ativacao. Copias de syscall usam `hal_memory_user_check/copy`: validacao integral
antes do primeiro byte, USER em todos os niveis e WRITE obrigatorio no copyout.
Comprimento zero conserva a semantica existente. Nenhuma dessas APIs permite
ao usuario fornecer handles, provedores ou mapas diretamente.

`hal_memory_page_fault_dispatch` encaminha apenas page faults de usuario nao
criticos para o encerramento do processo. Endereco zero pode ser uma falha
valida. Falhas de kernel, NMI/Double Fault/Machine Check e falhas sem informacao
valida continuam fatais. Nao foi implementada paginacao sob demanda nem retomada
silenciosa apos uma violacao de protecao.

As fachadas `vmm.h` e `address_space.h` preservam as operacoes anteriores;
novos consumidores usam a HAL. Heap e recursos de processos usam a interface
publica, mantendo guardas, redzones, veneno de blocos livres e verificacao de
integridade. Limites de I/O de 4096 bytes continuam limites da ABI/arquivos;
nao foram confundidos com geometria de paginas.

## Validacao

`make check-hal-memory-unit` usa ASan/UBSan com otimizacao: handles opacos,
OOM transacional, permissoes, protect/unmap, aliases emprestados, preservacao
da posse, preflight de buffers e politica de page fault. Os testes privados
de VMM e espacos continuam cobrindo tabelas e frames acima de 4 GiB.

`make check-vmm` inclui autoteste real da HAL: aliases, protecao, ativacao,
recusa de destruir contexto ativo e retorno integral dos contadores PMM/VMM.
As suites de PMM, heap/access, processos, syscalls, ELF e diagnosticos exercitam
as protecoes na CPU e a limpeza apos falhas. `memory-hal` integra as 27 suites de release. Uma selecao de suites nao
equivale a executar toda a regressao; veja as [notas da v0.5](releases/v0.5.md).
