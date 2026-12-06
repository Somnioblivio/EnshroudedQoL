"""Map all inventory transaction callers and ECS event/action handlers in enshrouded.exe (read-only)."""
import bisect
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE_PATH = ROOT / "enshrouded.exe"


def fnv1a_32(s: str) -> int:
    h = 0x811C9DC5
    for b in s.encode("ascii"):
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h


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


def find_callers(text: bytes, text_va: int, target_rvas: set[int], starts, ends):
    res = {t: [] for t in target_rvas}
    n = len(text)
    for i in range(n - 5):
        if text[i] == 0xE8:
            disp = struct.unpack_from("<i", text, i + 1)[0]
            dst = text_va + i + 5 + disp
            if dst in res:
                res[dst].append((text_va + i, enclosing(text_va + i, starts, ends)))
    return res


def find_imm32_in_text(text: bytes, text_va: int, val: int, starts, ends):
    needle = struct.pack("<I", val)
    hits = []
    pos = 0
    while True:
        idx = text.find(needle, pos)
        if idx == -1:
            break
        rva = text_va + idx
        hits.append((rva, enclosing(rva, starts, ends)))
        pos = idx + 1
    return hits


def find_strings_for_func(text: bytes, text_va: int, fstart: int, fend: int, rdata_bytes: bytes, rdata_va: int) -> list[str]:
    out = []
    lo = fstart - text_va
    hi = fend - text_va
    if lo < 0 or hi > len(text):
        return out
    i = lo
    while i < hi - 7:
        b0 = text[i]
        if (b0 == 0x48 or b0 == 0x4C) and text[i + 1] == 0x8D and (text[i + 2] & 0xC7) == 0x05:
            disp = struct.unpack_from("<i", text, i + 3)[0]
            target = text_va + i + 7 + disp
            if rdata_va <= target < rdata_va + len(rdata_bytes):
                off = target - rdata_va
                end = rdata_bytes.find(b"\x00", off, min(len(rdata_bytes), off + 120))
                if end != -1 and end - off >= 4:
                    raw = rdata_bytes[off:end]
                    if all(32 <= c < 127 for c in raw):
                        out.append(raw.decode("ascii"))
            i += 7
            continue
        i += 1
    return sorted(set(out))


def main():
    data = EXE_PATH.read_bytes()
    image_base, sections = parse_pe(data)
    starts, ends = parse_pdata(data, sections)
    text = next(s for s in sections if s["name"] == ".text")
    rdata = next(s for s in sections if s["name"] == ".rdata")
    text_bytes = data[text["roff"] : text["roff"] + text["rsize"]]
    rdata_bytes = data[rdata["roff"] : rdata["roff"] + rdata["rsize"]]

    # 1. Check exact pdata entries around sortInventory (0x403428)
    print("=== PDATA ENTRIES AROUND sortInventory (0x403000..0x404200) ===")
    for s, e in zip(starts, ends):
        if 0x402800 <= s <= 0x404500:
            strs = find_strings_for_func(text_bytes, text["vaddr"], s, e, rdata_bytes, rdata["vaddr"])
            s_preview = ", ".join(strs[:4])
            print(f"  FUN_{image_base+s:x} .. 0x{image_base+e:x} (size 0x{e-s:x})  strings: {s_preview}")

    # 2. All callers of InventoryTransaction::begin (0x41e420), commit (0x415110), putStack (0x41cd40), takeItemStack (0x41e730)
    tx_funcs = {
        0x41E420: "tx_begin",
        0x415110: "tx_commit",
        0x41E730: "tx_takeItemStack",
        0x41CD40: "tx_putStack",
    }
    callers = find_callers(text_bytes, text["vaddr"], set(tx_funcs.keys()), starts, ends)

    # Aggregate by caller function!
    caller_map: dict[tuple[int, int], set[str]] = {}
    for target, cs in callers.items():
        name = tx_funcs[target]
        for _, fn in cs:
            if fn:
                caller_map.setdefault(fn, set()).add(name)

    print(f"\n=== ALL FUNCTIONS CALLING tx_begin / tx_commit / take / put ({len(caller_map)}) ===")
    for (fs, fe), ops in sorted(caller_map.items()):
        strs = find_strings_for_func(text_bytes, text["vaddr"], fs, fe, rdata_bytes, rdata["vaddr"])
        ops_str = ",".join(sorted(ops))
        print(f"  FUN_{image_base+fs:x} (size 0x{fe-fs:x}) [{ops_str}]")
        for st in strs[:6]:
            print(f"      str: {st}")

    # 3. Search .text for FNV-1a hashes of key ECS action/event/component types
    ecs_types = [
        "keen::ecs::Inventory",
        "keen::ecs::InventoryLink",
        "keen::ecs::SortInventoryAction",
        "keen::ecs::SortInventoryEvent",
        "keen::ecs::InventoryTransferAction",
        "keen::ecs::TransferItemToInventoryEvent",
        "keen::ecs::AreaDepositEvent",
        "keen::ecs::AreaDepositResult",
        "keen::ecs::UiAutomaticTransferEvent",
        "keen::ecs::ItemAction",
    ]
    print("\n=== FNV-1a TYPE HASH CODE REFERENCES IN .text ===")
    for t in ecs_types:
        h = fnv1a_32(t)
        hits = find_imm32_in_text(text_bytes, text["vaddr"], h, starts, ends)
        uniq_fns = sorted({fn for _, fn in hits if fn})
        print(f"  {t:42s} hash=0x{h:08X} -> {len(hits)} hits in {len(uniq_fns)} funcs:")
        for fs, fe in uniq_fns[:12]:
            strs = find_strings_for_func(text_bytes, text["vaddr"], fs, fe, rdata_bytes, rdata["vaddr"])
            sp = f"  strs={strs[:3]}" if strs else ""
            print(f"      FUN_{image_base+fs:x} (size 0x{fe-fs:x}){sp}")

    # 4. Also find all ECS component types mentioning Persistent / Guid / Unique / Save / World / Storage / Chest / Station / Factory / Crafting
    print("\n=== ECS PERSISTENCE / IDENTITY / STATION / CHEST COMPONENT NAMES ===")
    rx = re.compile(rb"keen::ecs::[A-Za-z0-9_]*(Persist|Guid|Uuid|Unique|Save|Chest|Storage|Station|Factory|Actionbar|Backpack|Player|Owner|Position|Transform)[A-Za-z0-9_]*\x00", re.IGNORECASE)
    found_ecs = sorted({m.group(0)[:-1].decode("ascii") for m in rx.finditer(rdata_bytes)})
    for s in found_ecs[:100]:
        print(f"  {s}")
    if len(found_ecs) > 100:
        print(f"  ... (+{len(found_ecs)-100} more)")


if __name__ == "__main__":
    main()
