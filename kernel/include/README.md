# Limine protocol

O header oficial fica em `boot/limine/include/boot/limine.h`, mantido com sua
licenca 0BSD original. Inclua-o como `<boot/limine.h>` quando precisar do
adaptador legado de boot; interfaces novas devem evitar tipos do protocolo.
Fonte fixada no commit `877c2d4c50e170575f8b8e7fbf7b8fa89b1dc157`:
https://github.com/Limine-Bootloader/limine-protocol/blob/877c2d4c50e170575f8b8e7fbf7b8fa89b1dc157/include/limine.h

O kernel usa a revisao base 6 do protocolo, suportada pelo Limine 12.11.1.

Os headers privados x86-64 ficam em `arch/x86_64/include/arch/` e nao podem
ser incluidos por codigo generico. Veja `docs/source-layout.md`.
