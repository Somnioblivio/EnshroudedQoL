"""Disassemble doItemSlotMainContent and small inventory helpers to verify exact C++ struct offsets."""
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE_PATH = ROOT / "enshrouded.exe"
OUT_DIR = ROOT / "tools" / "out"
DUMPBIN = Path(
    r"C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\dumpbin.exe"
)

BASE = 0x140000000
RANGES = [
    (0xC10550, 0xC11250, "fn_c10550_slot_main_content.asm"),
    (0xB228F0, 0xB22B00, "fn_b228f0_slot_display.asm"),
    (0x41B380, 0x41B5B0, "fn_41b380_collect_chunks.asm"),
    (0x41B900, 0x41BA20, "fn_41b900_get_slot_ptr.asm"),
    (0xEC4FF0, 0xEC5100, "fn_ec4ff0_slot_protected.asm"),
    (0xEA8E10, 0xEA9050, "fn_ea8e10_get_slot_links.asm"),
]

OUT_DIR.mkdir(parents=True, exist_ok=True)
for lo, hi, fname in RANGES:
    res = subprocess.run(
        [str(DUMPBIN), "/NOLOGO", "/DISASM:BYTES", f"/RANGE:0x{BASE+lo:X},0x{BASE+hi:X}", str(EXE_PATH)],
        capture_output=True,
        text=True,
        check=True,
    )
    (OUT_DIR / fname).write_text(res.stdout, encoding="utf-8")
    print(f"wrote {fname} ({len(res.stdout.splitlines())} lines)")
