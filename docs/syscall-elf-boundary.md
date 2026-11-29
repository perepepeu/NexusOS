# API, ABI e executaveis

## Fronteiras da etapa 8

| Parte | Responsabilidade |
| --- | --- |
| `kernel/syscall_dispatch.c` | Seleciona servicos usando numero e argumentos genericos. |
| `kernel/syscall.c`, `kernel/syscall_fs.c` | Implementam operacoes e validam buffers pela HAL de memoria. |
| `arch/x86_64/syscall_dispatch.c` | Converte RAX/RDI/RSI/RDX em requisicao; grava somente RAX no retorno. |
| `arch/x86_64/context.c` | Valida origem, frame e retorno, controla IRQs e chama o dispatcher. |
| `user/include/syscall.h` | API C de usuario, sem instrucoes de CPU. |
| `user/arch/x86_64/include/arch/syscall_transport.h` | Transporte INT80, constraints/clobbers e probes nativos dos wrappers. |
| `kernel/elf64.c` | Leitura do formato, limites, segmentos, permissoes e construcao transacional do espaco. |
| `arch/x86_64/executable.c` | Compatibilidade de arquitetura e layout da pilha inicial SysV AMD64. |

`syscall_request` e `syscall_result` sao estruturas internas do kernel, com
numero, tres argumentos de 64 bits e resultado com sinal. Nao sao estruturas de
wire nem copiadas do usuario. Cada entrada tem sua requisicao na pilha da thread,
inclusive durante bloqueio e preempcao. O backend decodifica depois de validar
CPL3/frame/RSP0 e antes de habilitar IRQs. O dispatcher nao recebe registradores.
Resultados negativos conservam os bits de RAX; outros GPRs e flags validas sao
restaurados pelos stubs. `seek` conserva o offset com sinal, e `exit` interpreta
os 32 bits inferiores. Numero desconhecido retorna ENOSYS; requisicao interna
nula retorna EINVAL.

## API publica e ABI

A API C expressa operacoes com tipos e ponteiros da linguagem. A ABI define como
um binario solicita essas operacoes: instrucao, registradores, layouts, numeros,
erros, alinhamento e retorno. As assinaturas C do usuario e dos servicos internos
do kernel sao interfaces distintas.

A ABI v1 permanece x86-64: INT 0x80, numero/resultado em RAX e argumentos em
RDI/RSI/RDX. As 18 chamadas de 0 a 17, erros, stat/dirent e limites continuam em
`syscall_abi.h`, compartilhado com a geracao NASM. `SYSCALL` nao e uma segunda
entrada. Nao ha novas chamadas nem mudanca de versao da ABI.

O header publico seleciona um transporte de usuario separado do include privado
do kernel. `make check-source-layout` rejeita instrucoes inline nos headers
publicos de usuario. Um futuro porte precisara fornecer transporte, validacao de
formato, entrada e ABI de stack; reutilizar a API C nao implica compatibilidade
binaria com ELF AMD64 nem implementa outro porte. Probes nativos permanecem x86.

## Copia e efeitos observaveis

Os servicos usam `hal_memory_user_check/copy`: intervalo integral validado antes
da copia, USER efetivo em todos os niveis e WRITE para destinos. Overflow, metade
de kernel, paginas ausentes e buffers RO continuam recusados. A copia confiavel
do loader pode preencher paginas RX antes da ativacao, sem permitir ao usuario
escrever em codigo.

Foram preservados a ordem fd/tamanho/ponteiro, comprimento zero, limite de I/O de
4096 bytes, leituras curtas, espera por teclado e revalidacao no copyout apos
bloqueio. Caminhos NUL sao copiados antes de operacoes VFS; buffers invalidos nao
acionam truncamento nem consomem dados de arquivo. Descritores e mapas seguem o
ciclo de vida do processo, incluindo kill durante espera.

## ELF e inicializacao arquitetural

O parser suporta ELF64 little-endian ET_EXEC e decodifica bytes por offsets,
sem depender do alinhamento ou da endianness do host. Verifica versoes, tamanhos,
tabelas, overflow, recursos nao implementados, PT_LOAD, alinhamento, sobreposicoes,
W^X e entrada em bytes executaveis do arquivo. Sections nao comandam os mapas.

`hal_executable_supported` recebe fatos do formato; o backend exige ELFCLASS64,
little-endian, SYSV/ABI 0, EM_X86_64 (62) e e_flags zero. i386, AArch64, RISC-V e
maquinas com bytes invertidos sao recusados antes de criar o espaco de usuario
ou consumir PID. O caminho VFS ainda precisa ler a imagem em um buffer temporario,
liberado tambem em falha. Continua sem PT_INTERP, PT_DYNAMIC, TLS, relocacao
dinamica ou stack executavel.

O plano usa permissoes HAL. O loader aloca paginas zeradas para segmentos e
stack, copia o arquivo e preserva BSS/guardas. Delega somente o layout inicial a
`hal_executable_stack_initialize`, que nao aloca frames e verifica a stack
RW/USER completa antes de escrever. Falhas destroem o espaco inativo.

O layout permanece argc=1, argv[0]=nome de ate 63 bytes, terminador argv, envp
vazio e auxv AT_PAGESZ/AT_ENTRY/AT_NULL, com SP alinhado a 16 bytes. Entrada e
transicao usam o contexto da etapa 7; `_start` continua em Assembly de usuario
e chama C segundo SysV. Imagens planas preservam SP e argumento anteriores.
ELF pelo VFS usa o mesmo parser/backend dos modulos de boot, com cleanup completo.

## Verificacao

`make check-syscall-dispatch-unit` usa ASan/UBSan com otimizacao: 18 chamadas,
todos os bits dos argumentos, seek negativo, resultados negativos, ENOSYS e
preservacao dos demais registros. `make check-elf-unit` conserva OOM, isolamento,
BSS, guardas e 10.000 mutacoes; acrescenta maquinas estrangeiras, permissoes HAL
e limites da stack/argv.

`check-syscalls`, `check-elf`, `check-fs-syscalls` e `check-fs-integration`
verificam essas fronteiras na CPU/VFS. Marcadores HAL ABI e HAL executavel sao
exigidos sem retirar criterios anteriores. A release conserva 26 suites e recebe
o novo teste unitario; a regressao final completa permanece para sua etapa.
