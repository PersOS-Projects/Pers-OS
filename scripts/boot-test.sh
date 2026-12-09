#!/usr/bin/env bash
set -euo pipefail
iso=${1:?Usage: scripts/boot-test.sh image.iso [log-dir] [bios|uefi]}
[[ -f $iso ]] || { echo "ISO not found: $iso" >&2; exit 1; }
iso=$(realpath "$iso")
logs=${2:-boot-logs}
mkdir -p "$logs"
logs=$(realpath "$logs")
mode=${3:-bios}
firmware=()
case "$mode" in
    bios) ;;
    uefi)
        code=${OVMF_CODE:-/usr/share/OVMF/OVMF_CODE_4M.fd}
        vars=${OVMF_VARS:-/usr/share/OVMF/OVMF_VARS_4M.fd}
        [[ -r $code && -r $vars ]] || { echo 'Set OVMF_CODE and OVMF_VARS to your local non-Secure-Boot firmware files.' >&2; exit 1; }
        cp "$vars" "$logs/OVMF_VARS.fd"
        firmware=(-machine q35 -drive "if=pflash,format=raw,readonly=on,file=$code" -drive "if=pflash,format=raw,file=$logs/OVMF_VARS.fd")
        ;;
    *) echo "Invalid firmware mode: $mode" >&2; exit 2 ;;
esac
accel=(-accel tcg,thread=multi)
[[ ! -r /dev/kvm || ! -w /dev/kvm ]] || accel=(-accel kvm)
: > "$logs/serial.log"
qemu-system-x86_64 "${accel[@]}" "${firmware[@]}" -m 4096 -smp 2 \
    -boot order=d -cdrom "$iso" -vga virtio -display none -monitor none \
    -serial "file:$logs/serial.log" -smbios type=1,product=Pers-ISO-CI \
    -nic none -no-reboot > "$logs/qemu.log" 2>&1 &
vm=$!
trap 'kill "$vm" 2>/dev/null || true; wait "$vm" 2>/dev/null || true' EXIT
for _ in $(seq 1 240); do
    if [[ -f $logs/serial.log ]]; then
        if grep -q '^PERS_BOOT_PASS' "$logs/serial.log"; then
            cat "$logs/serial.log"
            grep -q "^PERS_BOOT_MODE=$mode" "$logs/serial.log" || { echo "Guest boot mode did not match $mode" >&2; exit 1; }
            exit 0
        fi
        if grep -q '^PERS_BOOT_FAIL' "$logs/serial.log"; then
            cat "$logs/serial.log"
            exit 1
        fi
    fi
    kill -0 "$vm" 2>/dev/null || break
    sleep 3
done
echo 'Live boot did not pass within 12 minutes.' >&2
tail -n 100 "$logs/serial.log" "$logs/qemu.log" 2>/dev/null || true
exit 1
