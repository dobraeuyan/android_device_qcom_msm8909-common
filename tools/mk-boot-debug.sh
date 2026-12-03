#!/usr/bin/env bash
set -euo pipefail

TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
DEVICE="${1:-}"
PERMISSIVE=0

if [ -z "$DEVICE" ]; then
    echo "Usage: $0 <device> [--permissive]" >&2
    exit 1
fi

if [ "${2:-}" = "--permissive" ]; then
    PERMISSIVE=1
fi

OUT="$TOP/out/target/product/$DEVICE"
BOOT_IMG="$OUT/boot.img"
RAMDISK_IMG="$OUT/ramdisk.img"
KERNEL_IMG="$OUT/kernel"
DT_IMG="$OUT/dt.img"
SEPOLICY_CIL="$OUT/debug_ramdisk/userdebug_plat_sepolicy.cil"
MKBOOTFS="$TOP/out/host/linux-x86/bin/mkbootfs"
MKBOOTIMG="$TOP/out/host/linux-x86/bin/mkbootimg"
OUT_IMG="$OUT/boot-debug.img"

for f in "$BOOT_IMG" "$RAMDISK_IMG" "$KERNEL_IMG" "$SEPOLICY_CIL" "$MKBOOTFS" "$MKBOOTIMG"; do
    if [ ! -f "$f" ]; then
        echo "Missing required file: $f" >&2
        exit 1
    fi
done

eval "$(python3 - "$BOOT_IMG" <<'PY'
import shlex, struct, sys
with open(sys.argv[1], "rb") as f:
    hdr = f.read(1632)
magic, ksize, kaddr, rsize, raddr, ssize, saddr, taddr, psize, dt_size, os_ver = struct.unpack("<8s10I", hdr[:48])
assert magic == b"ANDROID!", "Invalid boot.img header"
base = kaddr - 0x00008000
name = hdr[48:64].split(b"\0", 1)[0].decode()
cmdline = (hdr[64:576].split(b"\0", 1)[0] + hdr[608:1632].split(b"\0", 1)[0]).decode()
ver = os_ver >> 11
a = (ver >> 14) & 0x7f
b = (ver >> 7) & 0x7f
c = ver & 0x7f
patch = os_ver & 0x7ff
year = 2000 + (patch >> 4)
month = patch & 0xf
print(f"BASE={hex(base)}")
print(f"KOFF={hex(kaddr - base)}")
print(f"ROFF={hex(raddr - base)}")
print(f"TOFF={hex(taddr - base)}")
print(f"PSIZE={psize}")
print(f"DTSIZE={dt_size}")
print(f"BOARD={shlex.quote(name)}")
print(f"CMDLINE={shlex.quote(cmdline)}")
print(f"OSVER={shlex.quote(f'{a}.{b}.{c}')}")
print(f"OSPATCH={shlex.quote(f'{year:04d}-{month:02d}')}")
PY
)"

TMPDIR="$(mktemp -d)"
trap 'rm -rf "$TMPDIR"' EXIT

mkdir -p "$TMPDIR/ramdisk"
(cd "$TMPDIR/ramdisk" && gzip -dc "$RAMDISK_IMG" | cpio -idmu 2>/dev/null)

: > "$TMPDIR/ramdisk/force_debuggable"
cat <<'EOF' > "$TMPDIR/ramdisk/adb_debug.prop"
ro.secure=0
ro.debuggable=1
ro.adb.secure=0
ro.force.debuggable=1
persist.sys.usb.config=adb
sys.usb.config=adb
EOF
cp "$SEPOLICY_CIL" "$TMPDIR/ramdisk/userdebug_plat_sepolicy.cil"

"$MKBOOTFS" "$TMPDIR/ramdisk" | gzip -n -9 > "$TMPDIR/ramdisk-debug.img"

NEW_CMDLINE="$CMDLINE"
case " $NEW_CMDLINE " in
    *" androidboot.verifiedbootstate="*) ;;
    *) NEW_CMDLINE="$NEW_CMDLINE androidboot.verifiedbootstate=orange" ;;
esac
if [ "$PERMISSIVE" -eq 1 ]; then
    case " $NEW_CMDLINE " in
        *" androidboot.selinux="*) ;;
        *) NEW_CMDLINE="$NEW_CMDLINE androidboot.selinux=permissive" ;;
    esac
fi

ARGS=(
    --kernel "$KERNEL_IMG"
    --ramdisk "$TMPDIR/ramdisk-debug.img"
    --cmdline "$NEW_CMDLINE"
    --base "$BASE"
    --pagesize "$PSIZE"
    --kernel_offset "$KOFF"
    --ramdisk_offset "$ROFF"
    --tags_offset "$TOFF"
    --board "$BOARD"
    --os_version "$OSVER"
    --os_patch_level "$OSPATCH"
    -o "$OUT_IMG"
)

if [ "$DTSIZE" -gt 0 ] && [ -f "$DT_IMG" ]; then
    ARGS+=(--dt "$DT_IMG")
fi

"$MKBOOTIMG" "${ARGS[@]}"
ls -lh "$OUT_IMG"
