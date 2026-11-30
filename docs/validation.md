# Validacao historica da candidata HAL

Este documento preserva resultados do desenvolvimento com VERSION=0.4.5.
A validacao final da v0.5 sera registrada nas [notas da versao](releases/v0.5.md).

## Escopo e identidade

A candidata de desenvolvimento conserva `VERSION=0.4.5`. A tag v0.4.5 e usada
como baseline separado; a publicacao v0.5 pertence a outra entrega. A validacao
se aplica ao SHA256 efetivamente testado, nunca a uma ISO futura por nome.
Mudar VERSION, binarios, dados de boot ou a ISO exige nova verificacao correspondente.

```sh
make check-release
python3 scripts/check-stability.py --seconds 600 --mode bios
```

O alvo de release compila a candidata, executa os alvos locais e as 27 suites
QEMU existentes, sem remover cenarios ou reduzir argumentos. O padrao permite
ate duas suites simultaneas. Em uma ISO ja preparada, o runner tambem aceita
`python3 scripts/check-release.py --jobs 1` e `--resume` para retomar apenas
resultados da mesma identidade, entradas e logs intactos.

O relatorio `build/stage14/archive/release-check.json` registra versao, hashes de ISO/kernel/ELF
nativos e publicos, comandos, resultados, fingerprints e hashes dos logs. As
copias publicas precisam corresponder aos artefatos nativos. O hash e conferido
novamente no encerramento. Alteracoes durante a execucao invalidam o resultado.

## Contratos de seguranca

As unidades C mantem ASan/UBSan. Os testes de HAL cobrem capacidades de CPU,
estado/restauracao de IRQ, registro/remocao de handlers, tempo, memoria, permissoes,
contextos, despacho de syscalls, dispositivos e energia. Testes de VMM/ELF e
integracao verificam NX/WP, guardas, isolamento e buffers de usuario.

O baseline dos 57 comandos preserva nomes, grupos, argumentos, caminhos e ajuda
localizada. Os testes exigem 384 vetores independentes US/ABNT2 e 766 casos de
segmentacao do conjunto Unicode 17 fixado no repositorio. PSF2, estilo, scrollback,
persistencia FAT32, geracoes de configuracao e recuperacao continuam cobertos.

```sh
make check-source-layout
make check-privileged-unit
make check-privileged
```

O checker de fonte rejeita includes privados, vazamento Limine e Assembly em
codigo compartilhado. A auditoria de objetos usa `objdump -d` sobre secoes de
codigo: instrucoes de IRQ, halt, portas, tabelas, MSRs e registradores de controle
devem pertencer a objetos `arch/`. Dados e strings nao sao tratados como codigo.
A fixture compila instrucoes reais e exige rejeicao fora da arquitetura, sem
executar instrucoes privilegiadas no host. Isso e uma verificacao especifica
das fronteiras, nao uma prova de ausencia de todas as vulnerabilidades.

## Comparacao com v0.4.5

O baseline e recompilado da tag, em worktree separado, com as mesmas ferramentas
da candidata. Ele nao e apresentado como download do binario publicado. Exemplo:

```sh
git worktree add --detach build/baseline-v045 v0.4.5
make -C build/baseline-v045 iso
python3 scripts/check-performance.py --baseline build/baseline-v045/build/nexusos.iso --baseline-commit "$(git rev-parse "v0.4.5^{commit}")"
```

Execute a comparacao sem outras VMs ou compilacoes concorrentes. O harness cria
VMs q35/TCG de uma CPU com 128 MiB, discos FAT32 descartaveis de 64 MiB e firmware
BIOS/UEFI igual para ambos. Alterna a ordem dos builds e mede tres boots novos
por firmware/build; a metrica inclui firmware, QMP e chegada ao editor.

Na primeira VM de cada par build/firmware, coleta memoria/PMM e heap inicial,
CPU ociosa por cinco segundos, tres janelas com dois processos busy e cinco
copias FAT32 de 16 KiB seguidas de sync. A digitacao fica fora do intervalo de
copia; envio de Enter, polling e renderizacao do prompt permanecem incluidos.
Os arquivos sao extraidos depois do shutdown e comparados byte a byte.

As janelas do escalonador medem cadencia de preempcao e distribuicao de CPU,
sem pretender medir ciclos por troca de contexto. Copia/sync usa I/O emulado e
cache do host; nao representa throughput bruto de um dispositivo fisico. RAM/heap
sao snapshots; as janelas e copias repetidas pertencem a uma unica VM por par.
A amostra pequena de boot nao estabelece significancia estatistica nem um SLA.

`build/stage14/archive/performance-check.json` conserva amostras, medianas, metodologia, versao
do QEMU, commit do baseline e hashes das duas ISOs. O payload pode ser alterado
por `--copy-bytes`; resultados de tamanhos diferentes nao devem ser misturados.
A coleta desta candidata usa o tamanho padrao de 16 KiB.

## Estabilidade continua: 10 a 15 minutos

O padrao usa no minimo 600 segundos continuos de carga em BIOS. Ha corte
obrigatorio em 900 segundos, incluindo preparacao e verificacoes finais. Se o
limite impedir concluir as verificacoes, o teste falha e nao autoriza commit.
A duracao das 27 suites de regressao e separada dessa janela de estabilidade.

Depois de aquecer caches, o teste registra RAM/PMM, heap e RSS do QEMU no inicio,
durante cada ciclo e ao final. Dois processos busy exercitam preempcao; alpha e
beta repetem syscalls write/sleep/ticks/exit e verificam DATA/BSS isolados.
Periodicamente, uma falta NULL de Ring 3 deve encerrar somente o filho com
status -270 e devolver o terminal funcional.

Cada ciclo copia 4 KiB em FAT32, sincroniza, le e confere os bytes, remove o
arquivo e sincroniza novamente. Memtest e integridade de heap precisam passar.
Depois da limpeza, alocacoes, bytes ativos/mapeados do heap e paginas fisicas
alocadas precisam retornar ao baseline aquecido. Sao observadas amostras durante
a carga e apos a limpeza, sem confundir memoria ativa dos filhos com vazamento.

O relatorio compara as medianas das primeiras e ultimas tres amostras de copia
com sync e janela top. Degradacao grosseira acima de 2x o valor inicial mais
250 ms reprova o teste; esse limite e uma guarda operacional, nao um SLA.
Panics, resets inesperados, travamento do terminal, perda de isolamento ou
alteracao dos artefatos tambem reprovam. O FAT32 termina com fsck externo sem
escrita e o arquivo original e conferido byte a byte.

`build/stability-progress.json` registra andamento e a ultima amostra;
`build/stage14/archive/stability-check.json` contem inicio, amostras intermediarias, fim,
tendencias e resultado final. Progresso nao equivale a aprovacao. O teste
prolongado e BIOS; UEFI continua coberto pelas suites de release/desempenho.

A regressao limitada a uma VM pode compartilhar a janela com a estabilidade,
mantendo no maximo duas VMs. A comparacao de desempenho ocorre separadamente,
sem VMs concorrentes. Os scripts locais funcionam sem consultas da IA.

## Resultados da candidata

- VERSION: `0.4.5` (desenvolvimento HAL; publicacao v0.5 ainda pendente).
- ISO candidata SHA256: `2298766f1ae966424e1018d2c6df099107d27050109096d6f8f714835d0b148e`.
- Kernel SHA256: `2d788730094d4d0c17d2df575af219f9e310531df2897c8094089547cde1878c`.
- Baseline: tag `v0.4.5`, commit `70ace4f2b12e1d0232c87e040f8d0b95400795d9`, recompilada localmente.
- ISO baseline SHA256: `6fa27172e30d1acfaa84a7370d2fd6a9a3dbb5e9f9133068dff956212641cb48`.
- 49 alvos locais e 27 suites aprovados; 115 objetos auditados.
- Estabilidade BIOS: 615.1s, 16 ciclos; nenhum panic/reset inesperado.
- Artefatos e entradas permaneceram identicos durante a validacao.

| Medida | v0.4.5 | Candidata |
| --- | ---: | ---: |
| Boot mediano bios (s) | 4.666 | 4.945 |
| Kernel/modulos bios (bytes) | 2379776 | 2535424 |
| PMM alocadas bios (paginas) | 8 | 8 |
| Heap solicitado antes/depois bios (bytes) | 0/0 | 0/0 |
| Preempcoes/s medianas bios | 18.882 | 18.129 |
| Copia 16KiB+sync mediana bios (s) | 3.153 | 3.148 |
| Boot mediano uefi (s) | 14.131 | 14.427 |
| Kernel/modulos uefi (bytes) | 2379776 | 2535424 |
| PMM alocadas uefi (paginas) | 8 | 8 |
| Heap solicitado antes/depois uefi (bytes) | 0/0 | 0/0 |
| Preempcoes/s medianas uefi | 18.696 | 18.137 |
| Copia 16KiB+sync mediana uefi (s) | 3.156 | 3.142 |

### Metricas da estabilidade

| Medida | Inicio | Final |
| --- | ---: | ---: |
| Paginas PMM alocadas apos limpeza | 8 | 8 |
| Bytes solicitados no heap | 0 | 0 |
| Bytes mapeados no heap | 0 | 0 |
| RSS do processo QEMU (KiB) | 68368 | 78852 |
| Copia+sync (s), medianas primeiras/ultimas 3 | 1.195 | 1.344 |
| Janela top (s), medianas primeiras/ultimas 3 | 2.109 | 2.567 |

O maior numero de paginas alocadas observado nas amostras durante a carga foi 44. Depois da limpeza, todos os ciclos retornaram ao baseline de 8 paginas e zero alocacoes ativas de heap.

As medianas de copia+sync e janela top aumentaram 12,4% e 21,7%, respectivamente, durante a concorrencia com a regressao. Permaneceram abaixo da guarda operacional de 2x + 250ms; isso nao comprova desempenho identico. O RSS do QEMU aumentou aproximadamente 10 MiB; estes dados nao identificam a causa desse crescimento no processo do host.

A reserva kernel/modulos cresceu 152 KiB nesta coleta. O heap retornou ao estado
inicial. As medianas e as amostras pequenas sao descritivas; nao demonstram
significancia estatistica, custo em ciclos por troca ou throughput de disco fisico.
O tempo de boot inclui firmware. UEFI nao recebeu este teste prolongado. Os comandos,
amostras e logs completos ficam nos relatorios em build citados acima.

A regressao foi executada nesta candidata congelada. Alterar VERSION ou reconstruir
a ISO para publicacao exige validar o novo SHA; estes resultados nao antecipam
a aprovacao desse artefato futuro.

### Reconstrucao posterior da ISO

ISO atual: `76d89caa88bb1ffddc8b3731dbf8eeb9d5d52300af8d57cfb0641770ed7d2f31`. A reconstrucao ocorreu depois da
validacao completa. Os 14 arquivos de payload, incluindo kernel, programas,
firmware e catalogo de boot, sao identicos aos da imagem de controle testada
e preservada. Boot, serial e framebuffer foram revalidados em BIOS/UEFI na ISO
atual. As 27 suites **nao foram repetidas nesse novo SHA**: o relatorio completo
continua vinculado ao SHA `2298766f1ae966424e1018d2c6df099107d27050109096d6f8f714835d0b148e`. Essa
comparacao de conteudo e boot nao substitui a regressao da ISO de publicacao.
