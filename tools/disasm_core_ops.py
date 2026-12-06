"""Disassemble the core inventory transaction transfer functions and slot helpers (read-only)."""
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


def parse_pdata(data: bytes, sections):
    pdata = next(s for s in sections if s["name"] == ".pdata")
    base = pdata["roff"]
    entries = []
    for i in range(pdata["vsize"] // 12):
        b, e, _ = struct.unpack_from("<III", data, base + i * 12)
        if b == 0 and e == 0:
            break
        entries.append((b, e))
    return entries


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
    entries = parse_pdata(data, sections)
    starts = [x[0] for x in entries]

    def bounds(rva: int):
        idx = bisect.bisect_right(starts, rva) - 1
        return entries[idx]

    targets = [
        (0x403390, 0x403430, "sort_prologue.asm"),
        (0x418F70, 0x4196F0, "fn_418f70_deposit_stacks.asm"),
        (0x4196F0, 0x419C90, "fn_4196f0_deposit_all.asm"),
        (0x418B30, 0x418F70, "fn_418b30_flag8_10.asm"),
        (0x41A2F0, 0x41A5B0, "fn_41a2f0_quick_move.asm"),
        (0x41C630, 0x41CD40, "fn_41c630_put_helper.asm"),
        (0x41CD40, 0x41D060, "fn_41cd40_put_stack.asm"),
        (0x41E730, 0x41E840, "fn_41e730_take_stack.asm"),
        (0xEA0490, 0xEA0500, "fn_ea0490_make_slot_key.asm"),
        (0xEBB470, 0xEBB5A0, "fn_ebb470_slot_owner.asm"),
    ]
    for lo, hi, name in targets:
        disasm(image_base + lo, image_base + hi, OUT_DIR / name)

    # Also check System32\powrprof.dll exports (read-only) so our proxy DLL forwards everything cleanly!
    powr = Path(r"C:\Windows\System32\powrprof.dll")
    if powr.exists():
        res = subprocess.run([str(DUMPBIN), "/NOLOGO", "/EXPORTS", str(powr)], capture_output=True, text=True, check=True)
        (OUT_DIR / "powrprof_exports.txt").write_text(res.stdout, encoding="utf-8")
        print(f"  wrote powrprof_exports.txt ({len(res.stdout.splitlines())} lines)")


if __name__ == "__main__":
    main()
