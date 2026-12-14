"""Check the new quest props, real lettering, material data and ground split."""
from pathlib import Path
import json
import math
import struct

ROOT = Path(__file__).resolve().parent
specs = json.loads((ROOT / 'Art/StoryRelics/assets.json').read_text(encoding='utf-8'))['assets']
assert [s['glyph'] for s in specs[:3]] == ['엘', '안', '리']
assert len(specs) == 4 and (ROOT / 'Art/StoryRelics/Story-Relics.blend').is_file()
geometry = []
for spec in specs:
    path = ROOT / 'SimpleGame/Assets/Environment' / (spec['name'] + '.mch')
    data = path.read_bytes()
    magic, version, n, m = struct.unpack_from('<4I', data)
    assert magic == 0x3448434D and version == 1 and m % 3 == 0
    assert n == spec['vertices'] and m // 3 == spec['triangles'] and 1000 < m // 3 < 20000
    assert len(data) == 16 + n * 52 + m * 4
    rows = list(struct.iter_unpack('<13f', data[16:16 + n * 52]))
    indices = struct.unpack_from(f'<{m}I', data, 16 + n * 52)
    assert all(i < n for i in indices)
    assert all(all(math.isfinite(x) for x in row) for row in rows)
    assert all(0 <= row[9] <= 1 and .04 <= row[10] <= 1 and 0 <= row[11] <= 1 and row[12] == 0 for row in rows)
    assert any(row[9] > .6 for row in rows), 'Bronze/gold material was not exported'
    for axis in range(3):
        values = [row[axis] for row in rows]
        assert max(values) - min(values) > .25, 'Prop became flat'
    ground = sum(all(rows[i][2] <= spec['ground_split_z'] for i in indices[k:k + 3]) for k in range(0, m, 3))
    assert 0 < ground < m // 3, 'Ground pass lost its separate footing'
    if spec['glyph']:
        assert any('Raised silver name glyph ' + spec['glyph'] in part for part in spec['parts'])
        geometry.append(data[16:16 + n * 52])
    else:
        for part in ('Hollow cast bronze bell with inner wall', 'Visible bronze clapper', 'Braided ringing rope'):
            assert part in spec['parts']
    assert data == (ROOT / 'x64/Release/Assets/Environment' / path.name).read_bytes()
    print(f"{spec['name']}: {m // 3} triangles, {ground} ground triangles, runtime matches")
assert len(set(geometry)) == 3
print('RELIC_ASSETS PASS: four real 3D meshes, three distinct Korean name glyphs, hollow bell/clapper/rope, metallic surfaces and separate ground passes')
