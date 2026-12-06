"""Read-only target mapper for enshrouded.exe using .pdata + RIP-relative xrefs."""
import bisect
import re
import struct
import winreg
from pathlib import Path

EXE_PATH = Path(__file__).resolve().parent.parent / "enshrouded.exe"


def parse_pe(data: bytes):
    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    num_sec = struct.unpack_from("<H", data, e_lfanew + 6)[0]
    opt_size = struct.unpack_from("<H", data, e_lfanew + 20)[0]
    opt_off = e_lfanew + 24
    image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]
    num_rvas = struct.unpack_from("<I", data, opt_off + 108)[0]
    data_dirs = [struct.unpack_from("<II", data, opt_off + 112 + i * 8) for i in range(num_rvas)]
    sec_off = opt_off + opt_size
    sections = []
    for i in range(num_sec):
        o = sec_off + i * 40
        name = data[o : o + 8].rstrip(b"\x00").decode("ascii", errors="replace")
        vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", data, o + 8)
        sections.append({"name": name, "vsize": vsize, "vaddr": vaddr, "rsize": rsize, "roff": roff})
    return image_base, data_dirs, sections


def rva_to_off(rva: int, sections: list[dict]) -> int | None:
    for s in sections:
        if s["vaddr"] <= rva < s["vaddr"] + max(s["vsize"], s["rsize"]):
            off = rva - s["vaddr"] + s["roff"]
            if off < s["roff"] + s["rsize"]:
                return off
    return None


def read_cstr(data: bytes, off: int) -> str:
    end = data.find(b"\x00", off)
    return data[off:end].decode("ascii", errors="replace")


def parse_imports(data: bytes, data_dirs, sections):
    imp_rva, _ = data_dirs[1]
    off = rva_to_off(imp_rva, sections)
    res = {}
    while off is not None:
        orig, _, _, name_rva, ft = struct.unpack_from("<IIIII", data, off)
        if orig == 0 and name_rva == 0:
            break
        dll = read_cstr(data, rva_to_off(name_rva, sections))
        toff = rva_to_off(orig or ft, sections)
        funcs = []
        while toff is not None:
            v = struct.unpack_from("<Q", data, toff)[0]
            if v == 0:
                break
            if v & (1 << 63):
                funcs.append(f"ORD#{v & 0xFFFF}")
            else:
                funcs.append(read_cstr(data, rva_to_off(v & 0x7FFFFFFF, sections) + 2))
            toff += 8
        res[dll] = funcs
        off += 20
    return res


def parse_pdata(data: bytes, sections):
    pdata = next(s for s in sections if s["name"] == ".pdata")
    starts, ends = [], []
    base = pdata["roff"]
    count = pdata["vsize"] // 12
    for i in range(count):
        b, e, _ = struct.unpack_from("<III", data, base + i * 12)
        if b == 0 and e == 0:
            break
        starts.append(b)
        ends.append(e)
    return starts, ends


def find_enclosing_func(rva: int, starts: list[int], ends: list[int]):
    idx = bisect.bisect_right(starts, rva) - 1
    if idx >= 0 and starts[idx] <= rva < ends[idx]:
        return starts[idx], ends[idx]
    return None


def get_known_dlls() -> set[str]:
    known = set()
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SYSTEM\CurrentControlSet\Control\Session Manager\KnownDLLs") as k:
            i = 0
            while True:
                try:
                    _, val, _ = winreg.EnumValue(k, i)
                    if isinstance(val, str):
                        known.add(val.lower())
                    i += 1
                except OSError:
                    break
    except OSError:
        pass
    return known


def find_rip_lea_xrefs(text: bytes, text_va: int, target_rvas: set[int]) -> dict[int, list[int]]:
    """Find x64 `lea r64, [rip + disp32]` (48/4C 8D modrm disp32) pointing to any target_rva."""
    hits: dict[int, list[int]] = {r: [] for r in target_rvas}
    n = len(text)
    i = 0
    while i < n - 7:
        b0 = text[i]
        if (b0 == 0x48 or b0 == 0x4C) and text[i + 1] == 0x8D:
            modrm = text[i + 2]
            if (modrm & 0xC7) == 0x05:  # mod=00, rm=101 -> [rip + disp32]
                disp = struct.unpack_from("<i", text, i + 3)[0]
                target = text_va + i + 7 + disp
                if target in hits:
                    hits[target].append(text_va + i)
                i += 7
                continue
        i += 1
    return hits


def main():
    data = EXE_PATH.read_bytes()
    image_base, data_dirs, sections = parse_pe(data)
    imports = parse_imports(data, data_dirs, sections)
    known = get_known_dlls()

    print("=== PROXY DLL CANDIDATE CHECK ===")
    for dll in sorted(imports.keys(), key=str.lower):
        in_known = dll.lower() in known
        if not in_known or dll.lower() in {"powrprof.dll", "bcrypt.dll", "dinput8.dll", "dbghelp.dll", "comdlg32.dll"}:
            print(f"  {dll:20s} KnownDLL={str(in_known):5s} imports({len(imports[dll])}): {imports[dll][:6]}")

    rdata = next(s for s in sections if s["name"] == ".rdata")
    rdata_bytes = data[rdata["roff"] : rdata["roff"] + rdata["rsize"]]

    # Check if version.dll appears anywhere in .rdata (ASCII or UTF-16LE)
    ver_ascii = [m.start() for m in re.finditer(rb"version\.dll", rdata_bytes, re.IGNORECASE)]
    ver_utf16 = [m.start() for m in re.finditer(rb"v\x00e\x00r\x00s\x00i\x00o\x00n\x00\.\x00d\x00l\x00l\x00", rdata_bytes, re.IGNORECASE)]
    print(f"  'version.dll' string refs in .rdata: ascii={len(ver_ascii)}, utf16={len(ver_utf16)}")

    # Extract all null-terminated ASCII strings with their RVAs from .rdata
    all_strs: list[tuple[int, str]] = []
    for m in re.finditer(rb"[\x20-\x7e]{4,180}\x00", rdata_bytes):
        rva = rdata["vaddr"] + m.start()
        s = m.group(0)[:-1].decode("ascii")
        all_strs.append((rva, s))

    print("\n=== KEEN ECS INVENTORY / CONTAINER / DEPOSIT / REFILL / SORT TYPES ===")
    ecs_rx = re.compile(
        r"^keen::ecs::.*(Inventory|Container|Item|Stack|Deposit|Refill|Sort|Actionbar|Backpack|Chest|Storage|Slot|Transfer|Drag|Hover|Loot|Stash)",
        re.IGNORECASE,
    )
    ecs_hits = [(rva, s) for rva, s in all_strs if ecs_rx.search(s)]
    for rva, s in ecs_hits[:120]:
        print(f"  0x{image_base + rva:X}  {s}")
    if len(ecs_hits) > 120:
        print(f"  ... ({len(ecs_hits) - 120} more)")

    print("\n=== KEY ACTION / LOG / UI STRINGS & CODE XREFS ===")
    wanted_patterns = [
        r"^\[sortInventory\]",
        r"^(SortInventoryAction|RefillStacks|refillStacks|DepositStacks|depositStacks|DepositAll|depositAll|QuickStack|quickStack)$",
        r"^(doItemSlot|doItemSlot main content|renderItemSlotBackground|swapItems|quickMoveItem|quickMoveItemActionbar|quickMoveItemStorage)$",
        r"^(magicChestAddOne|magicChestAddStack|magicChestAddAll|AreaDepositResult|TransferItemToInventoryEvent|UiAutomaticTransferEvent)$",
        r"deposit.*stack|stack.*deposit|refill.*stack|quick.*stack|deposit.*all|area.*deposit",
        r"\[inventory|\[storage|\[chest|\[container|\[item",
    ]
    combined = re.compile("|".join(wanted_patterns), re.IGNORECASE)
    matched_strs = [(rva, s) for rva, s in all_strs if combined.search(s)]
    print(f"Matched {len(matched_strs)} key strings; scanning .text for RIP-relative LEA xrefs...")

    text = next(s for s in sections if s["name"] == ".text")
    text_bytes = data[text["roff"] : text["roff"] + text["rsize"]]
    starts, ends = parse_pdata(data, sections)

    target_rvas = {rva for rva, _ in matched_strs}
    xrefs = find_rip_lea_xrefs(text_bytes, text["vaddr"], target_rvas)

    # Group by enclosing function for clarity!
    func_strings: dict[tuple[int, int], list[tuple[int, str]]] = {}
    unreferenced = []
    for rva, s in matched_strs:
        xs = xrefs.get(rva, [])
        if not xs:
            unreferenced.append((rva, s))
            continue
        for xrva in xs:
            fn = find_enclosing_func(xrva, starts, ends)
            if fn:
                func_strings.setdefault(fn, []).append((xrva, s))

    print(f"\n=== FUNCTIONS REFERENCING KEY STRINGS ({len(func_strings)}) ===")
    for (fstart, fend), refs in sorted(func_strings.items()):
        size = fend - fstart
        # Deduplicate strings per function
        uniq = sorted({s for _, s in refs})
        print(f"  FUN_{image_base + fstart:x}  (size 0x{size:x} / {size} bytes)")
        for s in uniq[:10]:
            print(f"      -> {s}")
        if len(uniq) > 10:
            print(f"      -> ... (+{len(uniq) - 10} more)")


if __name__ == "__main__":
    main()
