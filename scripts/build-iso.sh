#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
config=${1:-boot/limine.conf}
output=${2:-build/nexusos.iso}
source_root=${3:-build/x86_64}
python3 scripts/check-elf-arch.py x86_64 "$source_root/kernel.elf" "$source_root/user/alpha.elf" "$source_root/user/beta.elf" "$source_root/user/fault.elf" "$source_root/user/busy.elf"
mkdir -p "$(dirname "$output")"

mkdir -p build
staging=$(mktemp -d build/iso-XXXXXX)
trap 'rm -rf -- "$staging"' EXIT
mkdir -p "$staging/boot/limine" "$staging/boot/programs" "$staging/EFI/BOOT"
mkdir -p "$staging/boot/licenses"
cp fonts/terminus/OFL.txt "$staging/boot/licenses/Terminus-OFL.txt"
cp unicode/LICENSE.txt "$staging/boot/licenses/Unicode-License.txt"
cp assets/fonts/LICENSE-DejaVu.txt "$staging/boot/licenses/DejaVu-License.txt"
cp "$config" "$staging/boot/limine/limine.conf"
cp "$source_root/kernel.elf" "$staging/boot/kernel.elf"
for program in gui-controls gui-notes sysinfo appearance; do
    if test -f "$source_root/user/$program.elf"; then
        python3 scripts/check-elf-arch.py x86_64 "$source_root/user/$program.elf"
        cp "$source_root/user/$program.elf" "$staging/boot/programs/"
    fi
done
cp "$source_root/user/alpha.elf" "$source_root/user/beta.elf" "$source_root/user/fault.elf" "$source_root/user/busy.elf" "$staging/boot/programs/"
if test -f "$source_root/user/ipc-probe.elf"; then
    python3 scripts/check-elf-arch.py x86_64 "$source_root/user/ipc-probe.elf"
    cp "$source_root/user/ipc-probe.elf" "$staging/boot/programs/"
fi
if test -f "$source_root/user/window-probe.elf"; then
    python3 scripts/check-elf-arch.py x86_64 "$source_root/user/window-probe.elf"
    cp "$source_root/user/window-probe.elf" "$staging/boot/programs/"
fi
if test -f "$source_root/user/compositor-probe.elf"; then
    python3 scripts/check-elf-arch.py x86_64 "$source_root/user/compositor-probe.elf"
    cp "$source_root/user/compositor-probe.elf" "$staging/boot/programs/"
fi
if test -f "$source_root/user/fsio.elf"; then
    python3 scripts/check-elf-arch.py x86_64 "$source_root/user/fsio.elf"
    cp "$source_root/user/fsio.elf" "$staging/boot/programs/"
fi
cp vendor/limine/limine-bios.sys vendor/limine/limine-bios-cd.bin \
    vendor/limine/limine-uefi-cd.bin "$staging/boot/limine/"
cp vendor/limine/BOOTX64.EFI "$staging/EFI/BOOT/"
xorriso -as mkisofs -R -r -J \
    -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 \
    -boot-info-table -hfsplus -apm-block-size 2048 \
    --efi-boot boot/limine/limine-uefi-cd.bin \
    -efi-boot-part --efi-boot-image --protective-msdos-label \
    "$staging" -o "$output"
vendor/limine/limine bios-install "$output"
