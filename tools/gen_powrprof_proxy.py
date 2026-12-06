"""Generate exact 137-export MASM jump stubs + .def + name table for core/proxy/powrprof."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXPORTS_TXT = ROOT / "tools" / "out" / "powrprof_exports.txt"
PROXY_DIR = ROOT / "core" / "proxy"
PROXY_DIR.mkdir(parents=True, exist_ok=True)

exports: list[tuple[int, str]] = []
for line in EXPORTS_TXT.read_text(encoding="utf-8").splitlines():
    m = re.match(r"^\s*(\d+)\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+([A-Za-z0-9_@?]+)\s*$", line)
    if m:
        exports.append((int(m.group(1)), m.group(2)))

assert len(exports) == 137, f"Expected 137 powrprof exports, got {len(exports)}"

# 1. core/proxy/powrprof_names.inc
names_lines = [f"// Auto-generated from System32\\powrprof.dll ({len(exports)} exports)"]
names_lines.append(f"static constexpr size_t kPowrprofExportCount = {len(exports)};")
names_lines.append("static const char* const kPowrprofExportNames[kPowrprofExportCount] = {")
for _, name in exports:
    names_lines.append(f'    "{name}",')
names_lines.append("};")
(PROXY_DIR / "powrprof_names.inc").write_text("\n".join(names_lines) + "\n", encoding="utf-8")

# 2. core/proxy/powrprof_stubs.asm (x64 MASM lossless tail-jump trampolines with lazy loader)
asm_lines = [
    "; Auto-generated x64 forwarding stubs for System32\\powrprof.dll",
    "EXTERN g_powrprofProcs:QWORD",
    "EXTERN EqolResolvePowrprofProc:PROC",
    ".CODE",
    "",
    "eqol_lazy_dispatch PROC",
    "    sub rsp, 098h",
    "    mov [rsp+020h], rcx",
    "    mov [rsp+028h], rdx",
    "    mov [rsp+030h], r8",
    "    mov [rsp+038h], r9",
    "    mov [rsp+040h], r10",
    "    mov [rsp+048h], r11",
    "    movdqa [rsp+050h], xmm0",
    "    movdqa [rsp+060h], xmm1",
    "    movdqa [rsp+070h], xmm2",
    "    movdqa [rsp+080h], xmm3",
    "    mov ecx, eax",
    "    call EqolResolvePowrprofProc",
    "    movdqa xmm3, [rsp+080h]",
    "    movdqa xmm2, [rsp+070h]",
    "    movdqa xmm1, [rsp+060h]",
    "    movdqa xmm0, [rsp+050h]",
    "    mov r11, [rsp+048h]",
    "    mov r10, [rsp+040h]",
    "    mov r9,  [rsp+038h]",
    "    mov r8,  [rsp+030h]",
    "    mov rdx, [rsp+028h]",
    "    mov rcx, [rsp+020h]",
    "    add rsp, 098h",
    "    jmp rax",
    "eqol_lazy_dispatch ENDP",
    "",
]
for idx, (_, name) in enumerate(exports):
    sym = f"eqol_fwd_{idx}"
    lbl = f"eqol_lazy_{idx}"
    asm_lines.append(f"PUBLIC {sym}")
    asm_lines.append(f"{sym} PROC")
    asm_lines.append(f"    mov rax, qword ptr [g_powrprofProcs + {idx * 8}]")
    asm_lines.append("    test rax, rax")
    asm_lines.append(f"    jz {lbl}")
    asm_lines.append("    jmp rax")
    asm_lines.append(f"{lbl}:")
    asm_lines.append(f"    mov eax, {idx}")
    asm_lines.append("    jmp eqol_lazy_dispatch")
    asm_lines.append(f"{sym} ENDP")
asm_lines.append("END")
(PROXY_DIR / "powrprof_stubs.asm").write_text("\n".join(asm_lines) + "\n", encoding="utf-8")

# 3. core/proxy/powrprof_proxy.def
def_lines = ["LIBRARY powrprof", "EXPORTS"]
for idx, (ordinal, name) in enumerate(exports):
    def_lines.append(f"    {name}=eqol_fwd_{idx} @{ordinal}")
(PROXY_DIR / "powrprof_proxy.def").write_text("\n".join(def_lines) + "\n", encoding="utf-8")

print(f"Generated {len(exports)} powrprof proxy exports cleanly.")
