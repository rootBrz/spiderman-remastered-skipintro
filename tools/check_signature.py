#!/usr/bin/env python3
"""Check that SkipIntro.asi's signature still fits a Spider-Man.exe build.

Usage: python3 -I tools/check_signature.py path/to/Spider-Man.exe

Reads SIGNATURE, PATCH_OFFSET and ORIGINAL from skipintro.c, then checks the
same conditions the ASI checks at runtime: exactly one match, the expected jz
(or the already-patched jmp), and a jump target that is "mov dword ptr [rsi+0Ch], 2".
"""
import pathlib
import re
import sys

src = (pathlib.Path(__file__).resolve().parent.parent / "skipintro.c").read_text()
sig = " ".join(re.findall(r'"([0-9A-F? ]+)"', src.split("SIGNATURE[] =", 1)[1].split(";", 1)[0])).split()
offset = int(re.search(r"PATCH_OFFSET = (\d+)", src).group(1))
jump = int(re.search(r"PATCHED\[\] = \{0xEB, 0x([0-9A-Fa-f]+)\}", src).group(1), 16)

exe = pathlib.Path(sys.argv[1]).read_bytes()
pattern = b"".join(b"." if t == "??" else re.escape(bytes([int(t, 16)])) for t in sig)
hits = [m.start() for m in re.finditer(pattern, exe, re.S)]
assert len(hits) == 1, f"signature matched {len(hits)} times"
at = hits[0] + offset
assert exe[at:at + 2] in (b"\x74\x23", b"\xeb\x11"), f"unexpected bytes {exe[at:at + 2].hex()}"
target = at + 2 + jump
assert exe[target:target + 7] == bytes.fromhex("C7460C02000000"), "jump target is not 'mov [rsi+0Ch], 2'"
print(f"OK: patch site at file offset {at:#x}, jump target {target:#x}")
