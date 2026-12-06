"""Read-only PE inspector for local enshrouded.exe analysis."""
import re
import struct
import sys
from pathlib import Path

EXE_PATH = Path(__file__).resolve().parent.parent / "enshrouded.exe"


def rva_to_offset(rva: int, sections: list[dict]) -> int | None:
    for s in sections:
        vstart = s["vaddr"]
        vsize = max(s["vsize"], s["rsize"])
        if vstart <= rva < vstart + vsize:
            off = rva - vstart + s["roff"]
            if off < s["roff"] + s["rsize"]:
                return off
    return None


def read_cstr(data: bytes, off: int) -> str:
    end = data.find(b"\x00", off)
    if end == -1:
        end = len(data)
    return data[off:end].decode("ascii", errors="replace")


def parse_pe(data: bytes):
    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    sig, machine, num_sec, timestamp = struct.unpack_from("<4sHHI", data, e_lfanew)
    assert sig == b"PE\x00\x00", f"Bad PE signature: {sig!r}"
    opt_size = struct.unpack_from("<H", data, e_lfanew + 20)[0]
    opt_off = e_lfanew + 24
    magic = struct.unpack_from("<H", data, opt_off)[0]
    assert magic == 0x20B, f"Not PE32+ (x64): {hex(magic)}"
    image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]
    size_of_image = struct.unpack_from("<I", data, opt_off + 56)[0]
    num_rvas = struct.unpack_from("<I", data, opt_off + 108)[0]
    dd_off = opt_off + 112
    data_dirs = []
    for i in range(num_rvas):
        rva, sz = struct.unpack_from("<II", data, dd_off + i * 8)
        data_dirs.append((rva, sz))

    sec_off = opt_off + opt_size
    sections = []
    for i in range(num_sec):
        o = sec_off + i * 40
        name = data[o : o + 8].rstrip(b"\x00").decode("ascii", errors="replace")
        vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", data, o + 8)
        chars = struct.unpack_from("<I", data, o + 36)[0]
        sections.append(
            {
                "name": name,
                "vsize": vsize,
                "vaddr": vaddr,
                "rsize": rsize,
                "roff": roff,
                "chars": chars,
            }
        )
    return {
        "timestamp": timestamp,
        "image_base": image_base,
        "size_of_image": size_of_image,
        "data_dirs": data_dirs,
        "sections": sections,
    }


def parse_imports(data: bytes, pe: dict) -> dict[str, list[str]]:
    imp_rva, imp_sz = pe["data_dirs"][1]
    if not imp_rva:
        return {}
    sections = pe["sections"]
    off = rva_to_offset(imp_rva, sections)
    imports = {}
    while off is not None:
        orig_first, ts, fwd, name_rva, first_thunk = struct.unpack_from("<IIIII", data, off)
        if orig_first == 0 and name_rva == 0:
            break
        dll_off = rva_to_offset(name_rva, sections)
        dll_name = read_cstr(data, dll_off) if dll_off is not None else "?"
        thunk_rva = orig_first if orig_first else first_thunk
        thunk_off = rva_to_offset(thunk_rva, sections)
        funcs = []
        if thunk_off is not None:
            while True:
                val = struct.unpack_from("<Q", data, thunk_off)[0]
                if val == 0:
                    break
                if val & (1 << 63):
                    funcs.append(f"ORDINAL#{val & 0xFFFF}")
                else:
                    hint_off = rva_to_offset(val & 0x7FFFFFFF, sections)
                    if hint_off is not None:
                        funcs.append(read_cstr(data, hint_off + 2))
                thunk_off += 8
        imports[dll_name] = funcs
        off += 20
    return imports


def parse_delay_imports(data: bytes, pe: dict) -> dict[str, list[str]]:
    if len(pe["data_dirs"]) <= 13:
        return {}
    rva, sz = pe["data_dirs"][13]
    if not rva:
        return {}
    sections = pe["sections"]
    off = rva_to_offset(rva, sections)
    imports = {}
    while off is not None:
        attrs, name_rva, hmod, iat, int_rva, bound, unload, ts = struct.unpack_from("<IIIIIIII", data, off)
        if name_rva == 0:
            break
        dll_off = rva_to_offset(name_rva, sections)
        dll_name = read_cstr(data, dll_off) if dll_off is not None else "?"
        imports[dll_name] = []
        off += 32
    return imports


def find_pattern(buf: bytes, pat: str) -> list[int]:
    tokens = pat.split()
    regex_parts = []
    for t in tokens:
        if t == "??":
            regex_parts.append(b".")
        else:
            regex_parts.append(re.escape(bytes([int(t, 16)])))
    rx = re.compile(b"".join(regex_parts), re.DOTALL)
    return [m.start() for m in rx.finditer(buf)]


def main():
    data = EXE_PATH.read_bytes()
    pe = parse_pe(data)
    print(f"File: {EXE_PATH.name} ({len(data):,} bytes)")
    print(f"Timestamp: 0x{pe['timestamp']:08X}  ImageBase: 0x{pe['image_base']:X}  SizeOfImage: 0x{pe['size_of_image']:X}")
    print("\n=== SECTIONS ===")
    for s in pe["sections"]:
        print(
            f"  {s['name']:8s} VA=0x{s['vaddr']:08X} VSize=0x{s['vsize']:08X} "
            f"Raw=0x{s['roff']:08X} RSize=0x{s['rsize']:08X} Chars=0x{s['chars']:08X}"
        )

    imports = parse_imports(data, pe)
    delay = parse_delay_imports(data, pe)
    print(f"\n=== IMPORTED DLLS ({len(imports)}) ===")
    for dll, funcs in sorted(imports.items(), key=lambda kv: kv[0].lower()):
        print(f"  {dll:30s} ({len(funcs)} imports)")
        if dll.lower() in {
            "version.dll",
            "dinput8.dll",
            "dbghelp.dll",
            "winmm.dll",
            "winhttp.dll",
            "dwmapi.dll",
            "dxgi.dll",
            "xinput1_4.dll",
            "xinput1_3.dll",
            "iphlpapi.dll",
            "ws2_32.dll",
            "vulkan-1.dll",
        }:
            for fn in funcs:
                print(f"      - {fn}")
    if delay:
        print(f"\n=== DELAY-LOADED DLLS ({len(delay)}) ===")
        for dll in sorted(delay.keys(), key=str.lower):
            print(f"  {dll}")

    # Check cross-base-storage patterns in .text
    text_sec = next(s for s in pe["sections"] if s["name"] == ".text")
    text_bytes = data[text_sec["roff"] : text_sec["roff"] + text_sec["rsize"]]
    print("\n=== REFERENCE PATTERN CHECK (cross-base-storage) ===")
    ref_patterns = {
        "STOCK_FUNCTION": "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 20 57 48 83 EC 40 49 8B F9 49 8B E8 48 8B F2 48 8B D9 4D 85 C0",
        "COMPONENT_FUNCTION": "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8D BA ?? ?? ?? ?? 44 89 44 24 40 48 8B F1 48 8D 54 24 40 48 8B 0F 41 8B D9 48 81 C1 88 00 00 00",
    }
    for name, pat in ref_patterns.items():
        hits = find_pattern(text_bytes, pat)
        rvas = [hex(pe["image_base"] + text_sec["vaddr"] + h) for h in hits]
        print(f"  {name:22s}: {len(hits)} match(es) {rvas}")

    # Extract interesting ASCII strings from .rdata
    rdata = next(s for s in pe["sections"] if s["name"] == ".rdata")
    rdata_bytes = data[rdata["roff"] : rdata["roff"] + rdata["rsize"]]
    strings = [m.group(0).decode("ascii") for m in re.finditer(rb"[\x20-\x7e]{6,160}", rdata_bytes)]
    print(f"\n=== .rdata ASCII strings total: {len(strings):,} ===")

    # Print keen::ecs / inventory / sort / stack / refill / slot related strings
    keywords = [
        "SortInventory",
        "QuickStack",
        "Deposit",
        "Refill",
        "AutomaticTransfer",
        "InventoryComponent",
        "InventoryEmptyState",
        "ContainerComponent",
        "SlotLock",
        "LockSlot",
        "ItemSlot",
        "Hotbar",
        "Backpack",
        "MagicChest",
        "CraftingStation",
        "ProductionStation",
        "TransferItem",
        "SwapItem",
        "MoveItem",
        "DragDrop",
    ]
    print("\n=== TARGETED KEYWORD STRING HITS ===")
    for kw in keywords:
        rx = re.compile(re.escape(kw), re.IGNORECASE)
        hits = [s for s in strings if rx.search(s)]
        print(f"  [{kw}] -> {len(hits)} hits")
        for h in hits[:12]:
            print(f"      {h}")


if __name__ == "__main__":
    main()
