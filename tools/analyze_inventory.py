"""Read-only ECS metadata + callgraph + targeted dumpbin disassembly for enshrouded.exe."""
import bisect
import re
import struct
import subprocess
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE_PATH = ROOT / "enshrouded.exe"
OUT_DIR = ROOT / "tools" / "out"
DUMPBIN = Path(
    r"C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\dumpbin.exe"
)


def parse_pe(data: bytes):
    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    num_sec = struct.unpack_from("<H", data, e_lfanew + 6)[0]
    opt_size = struct.unpack_from("<H", data, e_lfanew + 20)[0]
    opt_off = e_lfanew + 24
    image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]
    sec_off = opt_off + opt_size
    sections = []
    for i in range(num_sec):
        o = sec_off + i * 40
        name = data[o : o + 8].rstrip(b"\x00").decode("ascii", errors="replace")
        vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", data, o + 8)
        sections.append({"name": name, "vsize": vsize, "vaddr": vaddr, "rsize": rsize, "roff": roff})
    return image_base, sections


def parse_pdata(data: bytes, sections):
    pdata = next(s for s in sections if s["name"] == ".pdata")
    starts, ends = [], []
    base = pdata["roff"]
    for i in range(pdata["vsize"] // 12):
        b, e, _ = struct.unpack_from("<III", data, base + i * 12)
        if b == 0 and e == 0:
            break
        starts.append(b)
        ends.append(e)
    return starts, ends


def enclosing(rva: int, starts, ends):
    idx = bisect.bisect_right(starts, rva) - 1
    if idx >= 0 and starts[idx] <= rva < ends[idx]:
        return starts[idx], ends[idx]
    return None


def find_hash_algo():
    """Verify what hash turns 'keen::ecs::InventoryEmptyState' into 0x37c4cfe7."""
    s = b"keen::ecs::InventoryEmptyState"
    target = 0x37C4CFE7
    # FNV-1a 32
    h = 0x811C9DC5
    for b in s:
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    # CRC32
    c = zlib.crc32(s) & 0xFFFFFFFF
    # DJB2
    d = 5381
    for b in s:
        d = ((d << 5) + d + b) & 0xFFFFFFFF
    # FNV-1 32
    h1 = 0x811C9DC5
    for b in s:
        h1 = ((h1 * 0x01000193) ^ b) & 0xFFFFFFFF
    print(f"Hash check for 'keen::ecs::InventoryEmptyState' (target=0x{target:08X}):")
    print(f"  FNV1a=0x{h:08X} FNV1=0x{h1:08X} CRC32=0x{c:08X} ~CRC32=0x{(c ^ 0xFFFFFFFF):08X} DJB2=0x{d:08X}")


def find_callers(text: bytes, text_va: int, target_rvas: set[int], starts, ends):
    """Find E8 rel32 call instructions targeting any RVA in target_rvas."""
    res = {t: [] for t in target_rvas}
    n = len(text)
    for i in range(n - 5):
        if text[i] == 0xE8:
            disp = struct.unpack_from("<i", text, i + 1)[0]
            dst = text_va + i + 5 + disp
            if dst in res:
                caller = enclosing(text_va + i, starts, ends)
                res[dst].append((text_va + i, caller))
    return res


def find_imm32_refs(text: bytes, text_va: int, target_imms: dict[str, int], starts, ends):
    """Find 32-bit immediate values (e.g. component type hashes) in .text."""
    out = {}
    for name, val in target_imms.items():
        needle = struct.pack("<I", val)
        hits = []
        pos = 0
        while True:
            idx = text.find(needle, pos)
            if idx == -1:
                break
            rva = text_va + idx
            fn = enclosing(rva, starts, ends)
            hits.append((rva, fn))
            pos = idx + 1
        out[name] = hits
    return out


def dump_nearby_strings(data: bytes, rdata: dict, image_base: int, needle: bytes, window: int = 1024):
    """Print null-terminated ASCII strings near a reflection type name in .rdata."""
    rdata_bytes = data[rdata["roff"] : rdata["roff"] + rdata["rsize"]]
    idx = rdata_bytes.find(needle)
    if idx == -1:
        print(f"  [NOT FOUND] {needle.decode()}")
        return
    lo = max(0, idx - window)
    hi = min(len(rdata_bytes), idx + window)
    chunk = rdata_bytes[lo:hi]
    print(f"\n--- .rdata strings around {needle.decode()} (0x{image_base + rdata['vaddr'] + idx:X}) ---")
    for m in re.finditer(rb"[\x20-\x7e]{3,120}\x00", chunk):
        rva = rdata["vaddr"] + lo + m.start()
        s = m.group(0)[:-1].decode("ascii")
        print(f"  0x{image_base + rva:X}: {s}")


def disasm_range(va_start: int, va_end: int, out_file: Path):
    cmd = [
        str(DUMPBIN),
        "/NOLOGO",
        "/DISASM:BYTES",
        f"/RANGE:0x{va_start:X},0x{va_end:X}",
        str(EXE_PATH),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True, check=True)
    out_file.write_text(res.stdout, encoding="utf-8")
    print(f"Wrote {out_file.name} ({len(res.stdout.splitlines())} lines)")


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    data = EXE_PATH.read_bytes()
    image_base, sections = parse_pe(data)
    starts, ends = parse_pdata(data, sections)
    text = next(s for s in sections if s["name"] == ".text")
    rdata = next(s for s in sections if s["name"] == ".rdata")
    text_bytes = data[text["roff"] : text["roff"] + text["rsize"]]

    find_hash_algo()

    # Check hash in .rdata near keen::ecs::InventoryEmptyState to see if the hash is stored right beside the name!
    rdata_bytes = data[rdata["roff"] : rdata["roff"] + rdata["rsize"]]
    h_bytes = struct.pack("<I", 0x37C4CFE7)
    h_hits = []
    pos = 0
    while True:
        idx = rdata_bytes.find(h_bytes, pos)
        if idx == -1:
            break
        h_hits.append(rdata["vaddr"] + idx)
        pos = idx + 1
    print(f"\n0x37C4CFE7 (InventoryEmptyState hash) in .rdata: {[hex(image_base + r) for r in h_hits[:10]]}")

    # Inspect .rdata strings around key ECS reflection entries
    for sym in [
        b"keen::ecs::Inventory\x00",
        b"keen::ecs::InventoryLink\x00",
        b"keen::ecs::TransferItemToInventoryFlag\x00",
        b"keen::ecs::TransferItemToInventoryEvent\x00",
        b"keen::ecs::InventoryTransferAction\x00",
        b"keen::ecs::SortInventoryAction\x00",
        b"keen::ecs::AreaDepositEvent\x00",
        b"keen::ecs::UiAutomaticTransferEvent\x00",
    ]:
        dump_nearby_strings(data, rdata, image_base, sym, window=700)

    # Find callers of sortInventory (0x4034b0), doItemSlot (0xc0f870), renderItemSlotBackground (0xd930b0)
    targets = {0x4034B0, 0x403428, 0xC0F870, 0xC1056B, 0xD930B0}
    callers = find_callers(text_bytes, text["vaddr"], targets, starts, ends)
    print("\n=== DIRECT CALLERS ===")
    for t, cs in sorted(callers.items()):
        print(f"  Calls to 0x{image_base + t:X} ({len(cs)}):")
        for call_rva, fn in cs[:20]:
            fn_str = f"FUN_{image_base + fn[0]:x} (size 0x{fn[1]-fn[0]:x})" if fn else "unknown"
            print(f"      at 0x{image_base + call_rva:X} inside {fn_str}")

    # Disassemble sortInventory and doItemSlot
    disasm_range(image_base + 0x403428, image_base + 0x403D83, OUT_DIR / "sortInventory.asm")
    disasm_range(image_base + 0xC0F870, image_base + 0xC10700, OUT_DIR / "doItemSlot.asm")
    disasm_range(image_base + 0xD930B0, image_base + 0xD93340, OUT_DIR / "renderItemSlotBackground.asm")


if __name__ == "__main__":
    main()
