"""Verify persistent container components and generate/verify unique AOB patterns (read-only)."""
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


def count_pattern(buf: bytes, pat: str) -> list[int]:
    parts = [b"." if t == "??" else re.escape(bytes([int(t, 16)])) for t in pat.split()]
    rx = re.compile(b"".join(parts), re.DOTALL)
    return [m.start() for m in rx.finditer(buf)]


def make_prologue_bytes(text: bytes, text_va: int, rva: int, n: int = 32) -> str:
    off = rva - text_va
    bs = text[off : off + n]
    return " ".join(f"{b:02X}" for b in bs)


def main():
    data = EXE_PATH.read_bytes()
    image_base, sections = parse_pe(data)
    text = next(s for s in sections if s["name"] == ".text")
    rdata = next(s for s in sections if s["name"] == ".rdata")
    text_bytes = data[text["roff"] : text["roff"] + text["rsize"]]
    rdata_bytes = data[rdata["roff"] : rdata["roff"] + rdata["rsize"]]

    # 1. Check FNV-1a hashes of persistence/position/inventory/equipment ECS components
    print("=== COMPONENT HASHES (FNV-1a 32) ===")
    candidates = [
        "keen::ecs::Inventory",
        "keen::ecs::InventoryEmptyState",
        "keen::ecs::OwnerRelationship",
        "keen::ecs::CurrentTransform",
        "keen::ecs::WorldPosition",
        "keen::ecs::Transform",
        "keen::ecs::EntityTransform",
        "keen::ecs::Position",
        "keen::ecs::StaticTransform",
        "keen::ecs::PlayerEquipment",
        "keen::ecs::Equipment",
        "keen::ecs::Actionbar",
        "keen::ecs::FactoryStation",
        "keen::ecs::Guid",
        "keen::ecs::EntityGuid",
        "keen::ecs::PersistentId",
    ]
    # Also scan .rdata for all keen::ecs::*Transform* / *Position* / *Owner* / *Equipment* / *Actionbar* / *Guid*
    rx = re.compile(rb"keen::ecs::[A-Za-z0-9_]*(Transform|Position|Owner|Equip|Actionbar|Guid|Persist|Chest|Storage)[A-Za-z0-9_]*\x00")
    found = sorted({m.group(0)[:-1].decode("ascii") for m in rx.finditer(rdata_bytes)})
    for s in found:
        h = fnv1a_32(s)
        in_rdata = rdata_bytes.find(struct.pack("<I", h)) != -1
        in_text = text_bytes.find(struct.pack("<I", h)) != -1
        if in_rdata or in_text:
            print(f"  {s:48s} 0x{h:08X}  rdata={in_rdata} text={in_text}")

    # 2. Dump first 40 bytes of each target function so we can craft clean, wildcarded AOB patterns
    targets = {
        "sortInventory":              0x403390,
        "transferItemHandler":        0x402830,
        "depositOrRefillMatching":    0x418F70,
        "transferAll":                0x4196F0,
        "quickMoveActionbarStorage":  0x418B30,
        "addItemToInventory":         0x41C630,
        "transferSlotToSlot":         0x419C90,
        "collectInventoryChunks":     0x41B380,
        "collectSortedChunks":        0x41AE50,
        "putItemInSlot":              0x41C450,
        "putStack":                   0x41CD40,
        "takeItemStack":              0x41E730,
        "takeItemAmount":             0x41E570,
        "getPlayerEquipment":         0x3DDDB0,
        "isPlayerEquipment":          0xEC0BC0,
        "isSlotEmpty":                0xEC3A90,
        "isSlotProtectedDeposit":     0xEC4FF0,
        "isSlotProtectedTransferAll": 0xEC5060,
        "getItemInfo":                0xEB4FC0,
        "getSlotOwnerEntity":         0xEBB470,
        "getComponent":               0x9B9890,
        "getComponentFast":           0x9B9520,
        "getStorageFromWorld":        0x9C6570,
        "doItemSlot":                 0xC0F870,
        "doItemSlotMainContent":      0xC10550,
        "areaDeposit":                0x4181B0,
        "tx_begin":                   0x41E420,
        "tx_commit":                  0x415110,
        "tx_rollback":                0x41D430,
        "freeChunkArray":             0x41DEB0,
        "getSlotPtr":                 0x41B900,
        "getSlotPtrConst":            0x41ACF0,
        "tx_addDeposited":            0x41CEA0,
        "findSpecialSlot":            0x41BA20,
        "resolveItemCategory":        0xEAFF20,
        "getSlotLinks":               0xEA8E10,
        "findInventoryComp":          0x400480,
        "sortItemsList":              0x401510,
    }
    print("\n=== TARGET FUNCTION PROLOGUES (first 32 bytes) & UNIQUENESS ===")
    for name, rva in targets.items():
        b32 = make_prologue_bytes(text_bytes, text["vaddr"], rva, 32)
        hits = count_pattern(text_bytes, b32)
        print(f"  {name:28s} 0x{image_base+rva:x}  hits={len(hits)}  {b32}")


if __name__ == "__main__":
    main()
