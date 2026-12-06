"""Offline verifier: checks every AOB pattern in C++ source against local enshrouded.exe."""
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE_PATH = ROOT / "enshrouded.exe"


def load_text_section(data: bytes):
    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    num_sec = struct.unpack_from("<H", data, e_lfanew + 6)[0]
    opt_size = struct.unpack_from("<H", data, e_lfanew + 20)[0]
    opt_off = e_lfanew + 24
    image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]
    sec_off = opt_off + opt_size
    for i in range(num_sec):
        o = sec_off + i * 40
        name = data[o : o + 8].rstrip(b"\x00").decode("ascii", errors="replace")
        if name == ".text":
            vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", data, o + 8)
            return image_base, vaddr, data[roff : roff + rsize]
    raise RuntimeError(".text section not found")


def find_pattern(buf: bytes, pat: str) -> list[int]:
    parts = [b"." if t == "??" else re.escape(bytes([int(t, 16)])) for t in pat.split()]
    rx = re.compile(b"".join(parts), re.DOTALL)
    return [m.start() for m in rx.finditer(buf)]


def extract_cpp_patterns(cpp_path: Path) -> list[tuple[str, str]]:
    src = cpp_path.read_text(encoding="utf-8")
    # Match constexpr const char* kPat... = "..." "..." ;
    results = []
    for m in re.finditer(r'constexpr\s+const\s+char\*\s+(k\w+)\s*=\s*((?:"[^"]*"\s*)+);', src):
        name = m.group(1)
        if "Pat" not in name and "Pattern" not in name:
            continue
        joined = " ".join(re.findall(r'"([^"]*)"', m.group(2)))
        results.append((name, " ".join(joined.split())))
    return results


def main():
    data = EXE_PATH.read_bytes()
    image_base, text_va, text = load_text_section(data)

    files = [
        ROOT / "core" / "ecs.cpp",
        ROOT / "modules" / "slot_lock" / "game_inventory.cpp",
    ]

    # Separate top-level .text patterns vs function-scoped call-site patterns
    fn_addrs: dict[str, int] = {}
    all_ok = True

    for f in files:
        print(f"\n=== Verifying {f.relative_to(ROOT)} ===")
        for name, pat in extract_cpp_patterns(f):
            # Function-scoped patterns are verified within their parent function below
            if name.startswith("kPatCall") or name.startswith("kPatSortTake") or name.startswith("kPatSortPut"):
                continue
            hits = find_pattern(text, pat)
            ok = len(hits) == 1
            all_ok &= ok
            va_str = hex(image_base + text_va + hits[0]) if hits else "NONE"
            status = "OK" if ok else f"FAIL ({len(hits)} hits)"
            print(f"  [{status:14s}] {name:32s} -> {va_str}")
            if ok:
                fn_addrs[name] = hits[0]

    # Verify function-scoped sub-patterns in game_inventory.cpp
    gi_pats = dict(extract_cpp_patterns(ROOT / "modules" / "slot_lock" / "game_inventory.cpp"))
    scoped_checks = [
        ("kPatSortTakeCall",              "kPatSortInventory",     0xB00, 20),
        ("kPatSortPutSlotKeyCall",        "kPatSortInventory",     0xB00, 20),
        ("kPatCallSortRollback",          "kPatSortInventory",     0xB00, 7),
        ("kPatCallSortCommit",            "kPatSortInventory",     0xB00, 7),
        ("kPatCallGetPlayerEquipInDeposit", "kPatDepositOrRefill", 0x200, 6),
        ("kPatCallIsSlotProtDeposit",     "kPatDepositOrRefill",   0x500, 6),
        ("kPatCallTxInsertOverflow",      "kPatDepositOrRefill",   0x780, 20),
        ("kPatCallIsSlotProtTransferAll", "kPatTransferAll",       0x380, 6),
        ("kPatCallGetTransferAmount",     "kPatTransferAll",       0x550, 7),
        ("kPatCallTransferStackToInv",    "kPatTransferAll",       0x550, 5),
        ("kPatCallFindSpecialSlot",       "kPatAddItemToInventory", 0x350, 7),
    ]
    print("\n=== Verifying function-scoped call-site patterns ===")
    for pat_name, parent_name, span, call_off in scoped_checks:
        if parent_name not in fn_addrs:
            print(f"  [SKIP] {pat_name} (parent missing)")
            all_ok = False
            continue
        start = fn_addrs[parent_name]
        sub = text[start : start + span]
        hits = find_pattern(sub, gi_pats[pat_name])
        ok = len(hits) == 1
        target_str = "NONE"
        if ok:
            call_pos = start + hits[0] + call_off
            if text[call_pos] == 0xE8:
                disp = struct.unpack_from("<i", text, call_pos + 1)[0]
                target_va = image_base + text_va + call_pos + 5 + disp
                target_str = f"call@0x{image_base+text_va+call_pos:x} -> 0x{target_va:x}"
            else:
                ok = False
                target_str = f"NOT E8 (byte=0x{text[call_pos]:02X})"
        all_ok &= ok
        status = "OK" if ok else f"FAIL ({len(hits)} hits)"
        print(f"  [{status:14s}] {pat_name:32s} -> {target_str}")

    # Verify non-call sub-patterns (e.g. kPatCallUiItemRegistryRef inside doItemSlotMainContent)
    if "kPatCallUiItemRegistryRef" in gi_pats and "kPatDoItemSlotMainContent" in fn_addrs:
        start = fn_addrs["kPatDoItemSlotMainContent"]
        hits = find_pattern(text[start : start + 0x600], gi_pats["kPatCallUiItemRegistryRef"])
        ok = len(hits) == 1
        all_ok &= ok
        va_str = hex(image_base + text_va + start + hits[0]) if ok else "NONE"
        status = "OK" if ok else f"FAIL ({len(hits)} hits)"
        print(f"  [{status:14s}] {'kPatCallUiItemRegistryRef':32s} -> {va_str}")

    if not all_ok:
        print("\n[FAILED] One or more patterns did not verify uniquely!")
        sys.exit(1)
    print("\n[PASS] ALL patterns and call-site targets verified 100% uniquely!")


if __name__ == "__main__":
    main()
