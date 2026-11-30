# Referencia grafica da v0.5 e validacao da auditoria

Medicao executada em 2026-11-29 (America/Bahia); os timestamps brutos estao em
UTC. Referencia: tag `v0.5`, commit
`74153d701b4f7d6c88cbfff8005bd6ed554b864c`, ISO publicada sem reconstrucao.

SHA256 da ISO:
`28b0de7433bd764f98328e7075a28129a1e4343377822976e8c9f2cbeddbd514`.

## Metodo e resultados

QEMU 8.2.2, q35/TCG, uma vCPU, RAM configurada em 128 MiB, execucao no WSL
Ubuntu-24.04. Tres boots independentes por firmware, seis ao todo, sem VMs
concorrentes. BIOS e UEFI/OVMF usam a mesma ISO; esta medicao nao altera o padrao
de 256 MiB dos comandos de execucao normais do projeto.

O primeiro boot de cada firmware executa o workload existente de desempenho:
cinco segundos de idle, dois processos `busy` e tres janelas de escalonamento,
cinco copias FAT32 de 16 KiB com sync e verificacao dos bytes pelo host, cinco
`clear` e coleta de heap/PMM apos limpeza. Discos FAT32 de 64 MiB descartaveis;
nenhum disco do usuario e acessado. A ISO e conferida por SHA antes e depois
de cada boot. Os [dados brutos](measurements/v0.5-graphics-baseline.json)
preservam as amostras, metadados do framebuffer e os resultados de memoria.

| Grandeza | BIOS | UEFI |
| --- | --- | --- |
| Boot ate prompt, amostras (s) | 5,075 / 4,722 / 4,728 | 11,818 / 12,382 / 13,775 |
| Boot mediano (s) | 4,728 | 12,382 |
| Framebuffer | 1280x800, pitch 5120, 32 bpp | 1280x800, pitch 5120, 32 bpp |
| Bytes de scanout (pitch x altura) | 4096000 | 4096000 |
| Kernel + modulos (bytes) | 2535424 | 2535424 |
| Paginas PMM totais / livres no inicio | 31340 / 31331 | 18827 / 18818 |
| Paginas PMM alocadas antes / apos limpeza | 8 / 8 | 8 / 8 |
| Paginas de metadados PMM | 1 | 1 |
| Heap solicitado / mapeado, antes e depois (bytes) | 0 / 0 | 0 / 0 |
| Alocacoes / arenas de heap, antes e depois | 0 / 0 | 0 / 0 |
| CPU ociosa do processo QEMU (% de uma CPU host) | 2,800 | 2,800 |
| `clear`, mediana de 5 comandos (ms) | 40,028 | 40,217 |
| Copia 16 KiB + sync, mediana de 5 (s) | 3,143 | 3,168 |
| Preempcoes/s nas 3 janelas | 19,755 / 17,903 / 18,666 | 18,383 / 16,982 / 18,397 |
| CPU dos dois `busy` nas 3 janelas | 52,3% / 47,6% | 52,3% / 47,6% |
| RSS QEMU ao final (KiB host) | 68088 | 201652 |

As 8 paginas alocadas nao representam a RAM total usada pelo sistema: PMM conta
seu proprio pool; kernel/modulos, firmware, framebuffer e reservas sao categorias
distintas. RAM configurada nao equivale ao pool disponivel (UEFI reserva mais).
Heap zerado nao significa kernel sem dados estaticos ou paginas de processo.
RSS do QEMU mede memoria do host e pode exceder a RAM configurada no convidado.

Boot inclui firmware/QMP e observacao do prompt. `clear` inclui serial, redraw,
espera de injecao de Enter (~35 ms no harness) e polling (~30 ms); nao isola
o custo de fill nem mede FPS/latencia pura do renderizador. Copias usam I/O
emulado e cache, nao throughput fisico. Preempcoes/s nao sao custo em ciclos
de context switch; percentuais de `busy` sao medidos dentro do convidado.

Host compartilhado sem isolamento de CPU/caches; compilacoes breves dos testes
locais ocorreram durante a coleta. Nao tratar diferencas pequenas como regressao
ou garantir precisao de benchmark dedicado. Para comparacoes futuras, repetir
o protocolo e relatar carga do host, firmware, resolucao e amostras. Nao foram
medidos nesta entrega alpha, Genio, desempenho de compositor ou latencia de mouse,
pois esses recursos ainda nao existem.

## Reproducao

Preservar a ISO de download com o hash acima; nao executar `make iso` sobre ela
antes de repetir a medicao. No ambiente WSL configurado para o projeto:

```sh
python3 scripts/measure-graphics-baseline.py \
  --iso build/release/v0.5/NexusOS-0.5-x86_64.iso \
  --sha256 28b0de7433bd764f98328e7075a28129a1e4343377822976e8c9f2cbeddbd514 \
  --source-commit 74153d701b4f7d6c88cbfff8005bd6ed554b864c
```

O argumento de commit registra a procedencia da ISO; nao recompila nem prova
sozinho a correspondencia entre fonte e binario. Nesta coleta, foi usada a copia
congelada da release, cujo upload foi previamente conferido por download/SHA256.
O coletor reaproveita `check-performance.py` e `terminal-vm.py`, exige QEMU,
OVMF, mkfs.fat e mcopy e salva JSON/progresso em `build/v0.6-audit/`.
Logs seriais ficam em `build/graphics-baseline-{0,1,2}-{bios,uefi}.log`.
Nao usa a antiga comparacao v0.4.5 como se fosse resultado da v0.5 final.

## Verificacoes executadas nesta entrega

```sh
make -j2 check-renderer-unit check-console-unit check-device-unit \
  check-address-space-unit check-source-layout
```

Quatro alvos locais C passaram com ASan/UBSan: fontes/renderizacao e clipping;
framebuffer RGB/BGR, padding e metadados; estados/erros de dispositivos;
espacos privados, permissoes, limites, OOM e destruicao. O checker de fronteiras
tambem passou. A coleta das seis VMs concluiu com heap integro, limpeza de
processos e conteudo FAT32 conferido. Nenhum codigo do kernel, ABI, driver,
configuracao de boot, `VERSION` ou binario foi alterado nesta entrega.

Sintaxe Python, links locais Markdown e `git diff --check` foram conferidos.
As 27 suites completas e o teste de estabilidade da release v0.5 sao evidencia
[historica da publicacao](releases/v0.5.md), nao foram reexecutados por esta
auditoria. Nao ha alegacao de validacao funcional da GUI nesta etapa.

O [planejamento grafico](graphics-plan.md) registra arquitetura, dependencias,
protocolo inicial e riscos encontrados. A proxima implementacao depende do
checklist e da autorizacao do usuario.
