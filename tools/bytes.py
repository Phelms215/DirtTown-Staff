"""Holds src/game/build.h against the game's file: the first bytes of every routine, and where the hooked calls lead. It only reads.
usage: python3 -I bytes.py <dirttown.exe>"""
import re, struct, sys, os
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]; n = struct.unpack_from('<H', d, pe + 6)[0]; o = pe + 24 + struct.unpack_from('<H', d, pe + 20)[0]
parts = [struct.unpack_from('<IIII', d, o + i * 40 + 8) for i in range(n)]
def at(rva, k):
    for vs, va, rs, rp in parts:
        if va <= rva < va + vs: return d[rva - va + rp:rva - va + rp + k]
t = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../src/game/build.h')).read().replace('""', '')
bad = 0
for rva, hx in re.findall(r'\{ (0x[0-9A-F]+), "([0-9a-f]{16,})" \}', t):
    want = bytes.fromhex(hx); have = at(int(rva, 16), len(want)); ok = want == have; bad += not ok; print(rva, 'ok' if ok else 'IS ' + have.hex() + ', NOT ' + hx)
for site, to in re.findall(r'\{ (0x[0-9A-F]+), (0x[0-9A-F]+) \}', t):
    s = int(site, 16); b = at(s, 5); leads = s + 5 + struct.unpack('<i', b[1:])[0]; ok = b[0] == 0xE8 and leads == int(to, 16); bad += not ok; print(site, '->', hex(leads), 'ok' if ok else 'WRONG')
sys.exit(bad > 0)
