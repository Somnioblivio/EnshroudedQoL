"""Inspect InventoryTransaction methods and disassemble key transfer/deposit/refill/area-deposit functions."""
import bisect
import struct
import subprocess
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


def rva_to_off(rva: int, sections):
    for s in sections:
        if s["vaddr"] <= rva < s["vaddr"] + max(s["vsize"], s["rsize"]):
            off = rva - s["vaddr"] + s["roff"]
            if off < s["roff"] + s["rsize"]:
                return off
    return None


def parse_pdata_full(data: bytes, sections):
    """Return list of (start_rva, end_rva, is_chained, parent_start_rva)."""
    pdata = next(s for s in sections if s["name"] == ".pdata")
    base = pdata["roff"]
    entries = []
    for i in range(pdata["vsize"] // 12):
        b, e, u = struct.unpack_from("<III", data, base + i * 12)
        if b == 0 and e == 0:
            break
        uoff = rva_to_off(u, sections)
        chained = False
        parent = b
        if uoff is not None:
            ver_flags = data[uoff]
            flags = ver_flags >> 3
            if flags & 4:  # UNW_FLAG_CHAININFO
                chained = True
                code_cnt = data[uoff + 2]
                # Unwind codes are 2 bytes each, rounded up to even count
                codes_bytes = ((code_cnt + 1) & ~1) * 2
                parent = struct.unpack_from("<I", data, uoff + 4 + codes_bytes)[0]
        entries.append((b, e, chained, parent))
    return entries


def find_callees(text: bytes, text_va: int, start_rva: int, end_rva: int):
    lo = start_rva - text_va
    hi = end_rva - text_va
    callees = []
    for i in range(lo, hi - 5):
        if text[i] == 0xE8:
            disp = struct.unpack_from("<i", text, i + 1)[0]
            dst = text_va + i + 5 + disp
            if text_va <= dst < text_va + len(text):
                callees.append(dst)
    return sorted(set(callees))


def find_callers_map(text: bytes, text_va: int, targets: set[int]):
    res = {t: [] for t in targets}
    n = len(text)
    for i in range(n - 5):
        if text[i] == 0xE8:
            disp = struct.unpack_from("<i", text, i + 1)[0]
            dst = text_va + i + 5 + disp
            if dst in res:
                res[dst].append(text_va + i)
    return res


def disasm(va_start: int, va_end: int, out_file: Path):
    cmd = [
        str(DUMPBIN),
        "/NOLOGO",
        "/DISASM:BYTES",
        f"/RANGE:0x{va_start:X},0x{va_end:X}",
        str(EXE_PATH),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True, check=True)
    out_file.write_text(res.stdout, encoding="utf-8")
    print(f"  wrote {out_file.name} ({len(res.stdout.splitlines())} lines)")


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    data = EXE_PATH.read_bytes()
    image_base, sections = parse_pe(data)
    text = next(s for s in sections if s["name"] == ".text")
    text_bytes = data[text["roff"] : text["roff"] + text["rsize"]]
    entries = parse_pdata_full(data, sections)

    # Group chained pdata entries into real top-level functions!
    root_funcs: dict[int, list[tuple[int, int]]] = {}
    for b, e, chained, parent in entries:
        root = parent if chained else b
        root_funcs.setdefault(root, []).append((b, e))

    # Build quick lookup from any rva -> root func
    starts = [x[0] for x in entries]

    def rva_to_root(rva: int):
        idx = bisect.bisect_right(starts, rva) - 1
        if idx >= 0 and entries[idx][0] <= rva < entries[idx][1]:
            return entries[idx][3] if entries[idx][2] else entries[idx][0]
        return None

    print("=== TOP-LEVEL FUNCTIONS IN 0x140402000..0x14041F000 (inventory subsystem) ===")
    inv_roots = [r for r in sorted(root_funcs.keys()) if 0x402000 <= r <= 0x41F500]
    callers = find_callers_map(text_bytes, text["vaddr"], set(inv_roots))
    for r in inv_roots:
        chunks = root_funcs[r]
        total_sz = sum(e - b for b, e in chunks)
        end_max = max(e for _, e in chunks)
        cs = callers[r]
        # Only print substantial functions (>= 0x80 bytes) or heavily called ones
        if total_sz >= 0x100 or len(cs) >= 8:
            caller_roots = sorted({rva_to_root(c) for c in cs if rva_to_root(c) is not None})
            c_preview = ", ".join(f"0x{image_base+x:x}" for x in caller_roots[:5])
            print(
                f"  FUN_{image_base+r:x} .. 0x{image_base+end_max:x} (sz=0x{total_sz:x}, chunks={len(chunks)}, callers={len(cs)}: {c_preview})"
            )

    # Also find ALL functions calling our known UI action strings ("RefillStacks", "DepositStacks", "allowDepositStacksRow", etc.)
    print("\n=== CHECKING SPECIFIC CANDIDATES & DISASSEMBLING ===")
    # Check what root function owns 0x4034b0 (sortInventory), 0x4029df (transfer), 0x4188ef (areaDeposit)
    for rva, label in [
        (0x4029DF, "transfer_cand"),
        (0x4034B0, "sortInventory"),
        (0x407920, "sortItemCollections"),
        (0x40D6FD, "inv_40d6fd"),
        (0x40E7E7, "inv_40e7e7"),
        (0x40F5E0, "inv_40f5e0"),
        (0x4188EF, "areaDeposit_4188ef"),
    ]:
        root = rva_to_root(rva)
        chunks = root_funcs.get(root, [])
        cs = callers.get(root, []) if root in callers else find_callers_map(text_bytes, text["vaddr"], {root})[root]
        c_roots = sorted({rva_to_root(c) for c in cs if rva_to_root(c) is not None})
        print(f"  {label:22s}: rva=0x{image_base+rva:x} -> root=0x{image_base+root:x} chunks={[(hex(image_base+b), hex(image_base+e)) for b,e in chunks]}")
        print(f"      called by ({len(cs)}): {[hex(image_base+x) for x in c_roots[:10]]}")

    # Disassemble the top targets!
    to_dump = [
        (rva_to_root(0x4029DF), "transfer_item.asm"),
        (rva_to_root(0x4034B0), "sort_inventory_full.asm"),
        (rva_to_root(0x4188EF), "area_deposit.asm"),
        (rva_to_root(0x40D6FD), "inv_40d6fd.asm"),
        (rva_to_root(0x40E7E7), "inv_40e7e7.asm"),
        (rva_to_root(0x40F5E0), "inv_40f5e0.asm"),
    ]
    for root, fname in to_dump:
        chunks = root_funcs[root]
        lo = min(b for b, _ in chunks)
        hi = max(e for _, e in chunks)
        # Cap huge functions at 0x2000 bytes just in case
        hi = min(hi, lo + 0x2000)
        disasm(image_base + lo, image_base + hi, OUT_DIR / fname)


if __name__ == "__main__":
    main()
