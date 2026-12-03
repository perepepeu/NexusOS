# Refinamento visual do desktop

## Auditoria de 2026-12-02

Ponto de partida: `ee64d8d`, árvore limpa. Os contratos de `d8c3984`
(LibGUI) e `7270c2e` (compositor) continuam presentes. Esta primeira entrega
é um checkpoint de desktop e Aparência; o roteiro oficial não é alterado.

A build foi iniciada no QEMU q35/TCG, com 128 MiB. As capturas anteriores
mostram Terminus 8×16 na GUI, quatro atalhos repetidos no Dock, uma faixa
larga dominando o fundo e Aparência sem separação entre grupos. Seu canvas
216×136 ocupa 117.504 bytes; o ELF tem 104.187 bytes de texto, 123.576 de BSS
e usa 62 páginas contando as quatro páginas de stack. Aumentar simplesmente
o canvas ultrapassaria o limite de 64 páginas.

Foram examinados o plano gráfico, a referência v0.5, as fronteiras HAL,
o compositor, o gerenciador de janelas, LibGUI, desktop, configuração e seus
testes. As decisões do código atual prevalecem sobre propostas antigas:
superfícies privadas publicadas por cópia, sem mapeamento do framebuffer no
usuário; desktop ainda privilegiado; aplicativos separados em Ring 3;
NGP 0.1, quotas, espera bloqueante, Genie e console preservado.

## Direção e plano

O desktop terá fundo grafite com detalhe metálico discreto, barra enxuta e
Dock como lançador principal. Os aplicativos continuam no menu Nexus. O
estado ativo e o hover serão diferentes, com indicadores de execução reais.

Aparência terá canvas 448×400, título e descrição, grupos Papel de parede,
Dock e Animações, idioma identificável e Aplicar no rodapé. Controles serão
os já suportados pelo protocolo, com feedback de gravação em português e inglês.

Os tokens compartilhados usam fundo `#0B0D10`, janela `#191C21`, controle
`#292D33`, texto `#E8ECF2`, secundário `#9CA3AF`, borda `#383E46` e destaque
metálico `#69717D`. Espaçamentos seguem múltiplos de quatro; texto alinhado
à esquerda, títulos maiores e ações com foco visível.

## Tipografia e orçamento

Avaliação prévia com DejaVu Sans licenciada, rasterização Pillow/FreeType,
191 caracteres ASCII/Latin-1: máscaras de cobertura de 8 bits ocupam
17.408 bytes a 14 px, 22.331 a 16 px e 41.778 a 22 px, antes dos metadados.
A opção inicial é atlas estático 14/20 px, gerado no host e convertido em
C no build. Não há parser TTF/OTF nem alocação de cache no sistema. A licença
e a fonte original acompanham os recursos. O terminal mantém seu caminho
Terminus/PSF2, Unicode e configurações.

Para caber nas 64 páginas, a nova Aparência renderiza faixas pequenas em
memória do usuário, congelando o estado de cada publicação. O serviço existente
recebe as mesmas cópias sequenciais e só apresenta após commit completo.
O buffer completo continua privado no serviço, sujeito às mesmas quotas.
A extensão da LibGUI é opcional: os exemplos anteriores conservam o canvas
completo. Não muda syscalls, mensagens, permissões ou limite de processos.

## Limites desta entrega

Somente desktop e Aparência recebem a nova direção. Os demais aplicativos,
componentes, wallpapers, otimizações amplas e a regressão final da 11.5
aguardam aprovação visual. Mantém-se o teto de 30 FPS; blur em tempo real,
escala fracionária e 60 FPS não são pré-requisitos deste checkpoint.

As capturas e medições desta entrega serão registradas junto aos testes
efetivamente executados. Aprovação visual pertence ao responsável pelo projeto.
