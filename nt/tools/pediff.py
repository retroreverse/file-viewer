"""List the byte ranges in which out/DANTXT.DLL and ref/DANTXT.DLL differ, per section."""
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def sections(d):
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    n, opt = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
    for i in range(n):
        s = pe + 24 + opt + 40 * i
        yield (d[s:s + 8].rstrip(b'\0').decode(), *struct.unpack_from('<4I', d, s + 8))


ours, ref = [(ROOT / p).read_bytes() for p in ('out/DANTXT.DLL', 'ref/DANTXT.DLL')]
print(f'bytes that differ: {sum(a != b for a, b in zip(ours, ref))}, sizes {len(ours)} {len(ref)}')
for a, b in zip(sections(ours), sections(ref)):
    print(a[0], [hex(x) for x in a[1:]], '' if a == b else f'REF {[hex(x) for x in b[1:]]}')
ranges = []
for k, (a, b) in enumerate(zip(ours, ref)):
    if a != b:
        if ranges and k - ranges[-1][1] < 8:
            ranges[-1][1] = k + 1
        else:
            ranges.append([k, k + 1])
for i, j in ranges[:25]:
    where = next((f'{s[0]} {i - s[4] + s[2]:x}' for s in sections(ref) if s[4] <= i < s[4] + s[3]), 'header')
    print(f'{i:5x}..{j:5x} {where:14} ours {ours[i:min(j, i + 24)].hex(" ")}\n{"":28}ref  {ref[i:min(j, i + 24)].hex(" ")}')
print(len(ranges), 'ranges')
