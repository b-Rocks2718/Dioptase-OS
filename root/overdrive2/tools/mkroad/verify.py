"""Exercise the host compiler in an explicit scratch directory. Check the mapped
file independently, including index ranges, shared corners, shadowing, junction
orientation, precision limits, budget caps and diagnostics for bad input.
"""
import argparse
from pathlib import Path
from struct import pack, unpack_from
import subprocess
import sys
import tempfile

import clearance

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BASE = """region check sea
sun 0 90 180 90
tex paint
edge straight 0 2
s 0 0 0 0 1 0 0 0 1 4 4 1 1 1 2 0
s 0 4 0 0 1 0 0 0 1 4 4 1 1 1 2 0
"""
FLOOR = "f 0 16 1 4 -2 0 0 0 0 -2 4 0 0 64 2 4 0 64 64 2 0 0 64 0\n"


def tables(data):
    """Check the game can address every range without stepping into another table."""
    h = unpack_from('<41i', data)
    assert data[:4] == b'OVD2' and h[1:3] == (1, len(data)), 'invalid version or file size'
    sizes = (96, 40, 48, 12, 24, 8, 2, 12, 20, 52, 1, 4)
    end = 164
    for i, stride in enumerate(sizes):
        assert h[15+i] >= end and h[15+i] % 4 == 0, f'overlap or alignment in table {i}'
        end = h[15+i]+h[3+i]*stride
    if h[34]:
        at,w,rows,step = h[34:38]
        assert at == end and min(w,rows,step)>0, 'map must immediately follow the textures'
        assert max(data[at:at+w*rows])<=7, 'unrecognised map ink'
        end = (at+w*rows+3) & ~3
    else:
        assert not any(h[35:40]), 'legacy file has partial terrain map metadata'
    assert end == len(data), 'unexpected bytes after final aligned table'
    screens = set()
    for i in range(h[5]):
        c = unpack_from('<8i8h', data, h[17]+48*i)
        assert 0 <= c[14] <= 3 and not c[15], f'chunk {i} offset scale or reserve'
        assert 0 <= c[9] <= c[8] <= 255 and c[4]+c[8] <= h[6], f'chunk {i} corner prefix'
        assert c[7]+c[12] <= h[10], f'chunk {i} lamp range'
        for j in range(c[8]):
            xyz = unpack_from('<3h', data, h[18]+(c[4]+j)*12)
            assert sum((k << c[14])**2 for k in xyz) <= c[3]**2, f'chunk {i} sphere clips corner {j}'
        for far in (0, 1):
            assert c[5+far]+c[10+far] <= h[7], f'chunk {i} face range'
            for j in range(c[5+far], c[5+far]+c[10+far]):
                at = h[19]+24*j
                if unpack_from("<h",data,at+6)[0]&32:
                    screens.add(i)
                assert max(data[at:at+4]) < c[8+far], f'face {j} needs a corner outside its mesh'
    named = {unpack_from('<h', data, h[24]+52*i+26)[0] for i in range(h[12])}
    reserved = named | screens
    for i in range(h[8]):
        first, count, poor = unpack_from('<ihh', data, h[20]+8*i)
        assert 0 <= poor <= count and 0 <= first <= h[9]-count, f'group {i} range'
        ids = unpack_from(f'<{count}h', data, h[21]+2*first)
        assert sum(j not in reserved for j in ids[:count-poor]) <= 140, f'group {i} near cap'
        assert sum(j not in reserved for j in ids[count-poor:]) <= 240, f'group {i} poor cap'
        assert len(set(ids)) == count and all(0 <= j < h[5] for j in ids), f'group {i} chunk indices'
    return h


def verify(work):
    """Use only private outputs. Bad records must leave the last good file untouched."""
    runtime = work/'verify_road'
    subprocess.run(['gcc', '-std=c11', '-DHOST_BUILD', '-O2', '-fwrapv', '-fno-builtin',
                    HERE/'verify_road.c', ROOT/'road.c', ROOT/'fx.c', '-lm', '-o', runtime], check=True)
    subprocess.run([runtime], check=True)
    exe = work/'mkroad'
    subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2',
                    '-DHOST_BUILD', '-fwrapv', '-fno-builtin', HERE/'main.c', ROOT/'road.c',
                    ROOT/'fx.c', '-pthread', '-lm', '-o', exe], check=True)
    raw, road = work/'check.raw', work/'check.road'
    (work/'data').mkdir()
    (work/'data/pictures.tex').write_bytes(pack('<12i', 0x58455444, 1, 1, 0, 48, *([0]*7))+b'paint\0')

    def run(text, fast=False, error=None, simplify=True, prune=True):
        """Check diagnostics include the originating file and record number."""
        raw.write_text(text)
        previous = road.read_bytes() if road.exists() else None
        options = (['-fast'] if fast else []) + ([] if simplify else ['-no-simplify'])
        if not prune:
            options.append('-no-prune')
        result = subprocess.run([exe, raw, road]+options,
                                cwd=work, capture_output=True, text=True)
        if error:
            assert result.returncode and f'{raw}:{error}' in result.stderr, result.stderr
            assert road.read_bytes() == previous, 'bad input replaced valid output'
            return result.stderr
        assert not result.returncode, result.stderr
        data = road.read_bytes()
        return data, tables(data), result.stderr

    generated = subprocess.check_output([sys.executable, HERE/'test.py'])
    assert generated == (HERE/'test.raw').read_bytes(), 'regenerate the raw circuit'
    data, h, warnings = run(generated.decode())
    assert data == (ROOT/'data/test.road').read_bytes(), 'recompile the committed test circuit'
    assert data == run(generated.decode())[0], 'worker scheduling changed output'
    assert h[3] == 11 and h[8] == 53 and "tex 'wet_lane' missing" in warnings, 'group count or texture lookup'
    assert min(data[h[16]+40*i+32] for i in range(177,204)) < 64, 'tunnel remains daylight bright'
    assert unpack_from('<h', data, h[16]+40*(211+40)+36)[0] > 500, 'loop requires positive lift'

    assert "tex 'film'" not in run(BASE.replace("tex paint", "tex film"))[2], "live film page looked up in DTEX"

    # An odd number of map bytes needs padding. Negative origins are
    # stored in road units, while the pitch stays in metres.
    atlas = BASE+"map 3 3 16 -32 8\ncells 012\ncells 345\ncells 670\n"
    mapped, meta, _ = run(atlas)
    assert meta[35:40]==(3,3,16,-8192,2048), 'map size, origin or scale changed'
    assert mapped[meta[34]:]==bytes(range(8))+bytes(4), 'map rows or alignment changed'
    run(atlas.replace("345","358"), error=9)
    run(atlas.replace("345","35"), error=9)
    run(atlas.replace("cells 670","chunk 0"), error=10)
    run(atlas+"map 1 1 16 0 0\n", error=11)

    # Follow the original 20 groups with the new 33 steel practice groups.
    assert unpack_from('<h',data,h[15]+3*96+14)[0] == 20, 'original group prefix changed'
    assert unpack_from('<h',data,h[15]+10*96+12)[0] == 16, 'practice pipe cannot wrap'
    underside = unpack_from('<i',data,h[15]+7*96)[0]
    assert unpack_from('<h',data,h[16]+40*underside+22)[0] < -16000, 'ceiling lost its inverted normal'

    turned = BASE+"""link straight 1 back 1 -4 0 2
edge back 0 2
s -2 8 0 0 -1 0 0 0 1 2 2 1 1 1 1 0
s -2 4 0 0 -1 0 0 0 1 2 2 1 1 1 1 0
block 1 0 1 1 0 1 0 2 -
block 0 0 2 1 0 1 0 2 gate
group gate
lamp 0 1 1 255 0 0 .5 0 4 1
thing 4 gate target -1 0 0 0 1 2 3 90 1 2 3 4 5 6 7 8
"""
    data, h, warnings = run(turned)
    assert not warnings, warnings
    assert unpack_from('<6h', data, h[15]+52) == (1, 1, -1024, 0, 512, 1), 'turned exit mapping'
    assert unpack_from('<h', data, h[23])[0] == 0, 'collision blocks must be sorted'
    assert unpack_from('<hh', data, h[24]+24) == (1024, 0), 'thing yaw or named lamp group'
    run(turned.replace('-2 4 0', '-2 4.1 0'), error='7: link')
    run(turned.replace('-4 0 2', '-4 2 2'), error='7: link')
    run(BASE.replace('0 4 0 0 1', '0 4 0 1 0'), error='6: s')
    run(BASE.replace('straight 0 2', 'straight 0 1'), error='4: edge')
    run(BASE+'chunk 0\n'+FLOOR.replace('f 0', 'f 1'), error='8: f')
    run(BASE+'chunk 0\n'+FLOOR.replace('-2 0 0', 'NaN 0 0'), error='8: f')

    # Only the widths change units. The same link must fit at both scales.
    wide = BASE.replace('straight 0 2','straight 8 2').replace('4 4 1 1','300 300 1 1')
    data, h, _ = run(wide)
    assert unpack_from('<hh', data, h[16]+24) == (2400,2400), 'wide eighth-metre widths'
    assert (h[27],h[30]) == (-76800,76800), 'wide map extent in file units'
    run(wide.replace('300 300','4096 300'), error='5: left width')
    run(wide.replace('straight 8','straight 0'), error='5: left width')
    run(turned.replace('straight 0 2','straight 8 2'))
    run(turned.replace('back 0 2','back 8 2'))

    # The two lips coincide at the roof. Bounds must include the walls
    # and the floor, not only the endpoints of the arc.
    pipe = BASE.replace('straight 0','straight 16').replace('4 4 1 1 1 2 0','25.13274 25.13274 1 1 1 2 0 .125')
    data,h,_ = run(pipe)
    assert unpack_from('<h',data,h[16]+38)[0] == 2048, 'incorrect curl code'
    assert (h[27],h[30],h[29],h[32]) == (-2048,2048,0,4096), 'pipe lost interior extrema'
    run(pipe.replace('25.13274','24'),error='5: s: EDGE_PIPE')
    run(BASE.replace('1 1 1 2 0','1 1 1 2 0 1'),error='5: s: curl')

    def inspect(text):
        """Audit the source alone and keep the last compiled road intact."""
        raw.write_text(text)
        previous = road.read_bytes()
        report = subprocess.check_output([exe, raw, '-audit'], cwd=work, text=True)
        assert road.read_bytes() == previous, 'audit changed the compiled road'
        return report

    tagged = 'chunk 0 # warehouse\n'
    wall = 'f 0 2 1 4 -1 1 0 0 0 -1 1 2 0 1 1 1 2 1 1 1 1 0 1 0\n'
    block = 'block straight 0 1 .5 0 1 0 2 -\n'
    hits = inspect(BASE+tagged+wall)
    assert hits.count('warehouse') == 1 and 'check straight 1.00 -1.00 paint' in hits, hits
    assert not inspect(BASE+tagged+wall+block), 'visible closed box reported as a fault'
    assert 'invisible block' in inspect(BASE+block+tagged+FLOOR), 'pavement concealed an invisible box'
    figure = 'thing 16 crate - straight 1 0 0 0 1 0 0 0 100 0 0 0 0 0 0\n'
    assert not inspect(BASE+block+figure), 'permanent figure mistaken for empty space'
    gate = 'thing 4 door - straight 1 0 0 0 1 0 0 0 0 0 0 0 0 0 0\ngroup door\n'
    assert not inspect(BASE+gate+wall), 'a gate can hide its own group'
    assert inspect(BASE+gate.replace('4 door', '10 door')+wall), 'non-gate owner hid the wall'
    beam = 'f 0 2 1 4 -.2 .7 2.5 0 0 -.2 .8 2.5 0 1 .2 .8 2.5 1 1 .2 .7 2.5 1 0\n'
    assert inspect(BASE+tagged+beam), 'missed a thin beam above the roof between samples'
    assert not inspect(BASE+tagged+beam.replace('2.5', '2.6')), 'beam clears the camera'
    # Span the roof seam and continue past both 0.8 m probe margins.
    roof = 'f 0 2 1 4 -1.5 .7 14 0 0 -1.5 .8 14 0 1 1.5 .8 14 1 1 1.5 .7 14 1 0\n'
    assert inspect(pipe+tagged+roof), 'missed a beam near the inverted pipe roof'
    verge = 'f 0 2 1 4 3 1 0 0 0 3 1 1 0 1 4 1 1 1 1 4 1 0 1 0\n'
    assert not inspect(BASE+tagged+verge), 'a low verge clipped only the tolerated margin'
    assert inspect(BASE+tagged+verge.replace(' 3 1 ', ' 2.7 1 ')), 'verge projects into the lane'
    high = 'f 0 2 1 4 3 1 0 0 0 3 1 1.5 0 1 4 1 1.5 1 1 4 1 0 1 0\n'
    assert inspect(BASE+tagged+high), 'high verge overhang was ignored'

    # One 64-pixel DTEX page with a hole at every probe, then opaque texels.
    catalog = work/'data/pictures.tex'
    original = catalog.read_bytes()
    header = pack('<12i', 0x58455444, 1, 1, 0, 48, 6, 1, 0, 64, 0, 0, 0)+b'paint\0'
    cutout = BASE+tagged+wall.replace('f 0 2','f 0 3')
    catalog.write_bytes(header.ljust(64+4096, b'\0')+bytes(4096))
    assert not inspect(cutout), 'transparent panel obstructs the lane'
    catalog.write_bytes(header.ljust(64+4096, b'\0')+bytes([1])*4096)
    assert inspect(cutout), 'opaque texels of a cut-out must be tested'
    catalog.write_bytes(original)

    # A vertical bank seen only from behind. The poor run has a
    # different UV phase, so sharing its storage cannot mask a missed flag.
    bank = 'f 0 0 0 4 -2 15 0 0 0 2 15 0 1 0 2 15 4 1 1 -2 15 4 0 1\n'
    patch = BASE.replace('paint','rock')+'chunk 0\n'
    distant_bank = bank.replace('f 0 0 0','f 0 0 2').replace('4 0 1\n','4 0 2\n')
    def double_sided(text):
        """Inspect actual packed face flags, including any separate poor run."""
        data, h, _ = run(text)
        return sum(bool(unpack_from('<h',data,h[19]+24*i+6)[0]&2) for i in range(h[7]))

    exposed = patch+bank+distant_bank
    assert double_sided(exposed)==2, 'exposed bank must close in both levels of detail'
    separate = distant_bank.replace(' 15 ', ' 65 ')
    assert double_sided(patch+bank+separate)==1, 'unrelated poor bank acquired a back'
    under = "edge under 0 2\ns 0 13 0 0 1 0 0 0 1 4 4 1 1 1 2 2\ns 0 17 0 0 1 0 0 0 1 4 4 1 1 1 2 2\n"
    assert not double_sided(exposed+under), 'open road changed the lining of a nearby tunnel'
    assert run(exposed)[0]==run(exposed)[0], 'survey scheduling changed the baked file'
    assert not double_sided(exposed.replace('rock','paint')), 'non-land wall acquired a back'
    assert not double_sided(exposed.replace('1 1 1 2 0\n','1 1 1 2 2\n')), 'tunnel eyes exposed a bank'
    assert not double_sided(patch+bank.replace('f 0 0 0','f 0 16 0')), 'road became two-sided'
    front = 'f 0 0 1 4 -3 13 0 0 0 -3 13 5 0 1 3 13 5 1 1 3 13 0 1 0\n'
    assert not double_sided(exposed+front), 'near front failed to hide a bank'
    assert not double_sided(patch+front), 'clockwise front mistaken for back'
    assert double_sided(patch+front.replace(' 13 ', ' -13 '))==1, 'missed the reverse chase view'
    shifted = bank.replace('-2 15', '39 15').replace(' 2 15',' 41 15')
    assert not double_sided(patch+shifted), 'sample fell outside the horizontal field of view'
    assert double_sided(patch.replace('4 4 1 1 1','54 54 1 1 1')+shifted), 'wide-road side view omitted'

    # A roof between the lamp and the test floor must block direct and solar light.
    lit = BASE+'chunk 0\n'+FLOOR+'light 0 2 4 255 0 0 15 20\n'
    roof = 'f 0 2 1 4 -8 -8 2 0 0 -8 8 2 0 1 8 8 2 1 1 8 -8 2 1 0\n'
    data, h, _ = run(lit+roof)
    assert not data[h[18]+6] and not data[h[18]+10], 'solid roof leaked direct light'
    data, h, _ = run(lit+roof, True)
    assert data[h[18]+6] and data[h[18]+10] == 255, 'quick mode should skip shadows'
    data, h, _ = run(lit.replace('light', 'chunk 1\nlight'))
    assert not data[h[18]+6], 'lamp style leaked onto another style'
    data, h, _ = run(BASE+'chunk 0\n'+FLOOR+FLOOR.replace('64','128'))
    assert h[6] == 4, 'different UVs should share positions and lighting'
    data, h, _ = run(BASE+'chunk 0\n'+FLOOR.replace('64','2048'))
    assert h[7] > 1, 'oversized UV spans require subdivision'

    # Terrain keeps its original grid even under a bright pool. A wall of
    # the same size gets smaller faces only within eight metres of the lamp.
    wall = 'f 0 0 1 4 -6 0 0 0 0 -6 0 6 0 1 6 0 6 1 1 6 0 0 1 0\n'
    lit_wall = BASE+'chunk 0\n'+wall+'light 0 7 3 255 255 255 20 40\n'
    assert run(lit_wall, True)[1][6] > 4, 'wall inside lamp pool stayed coarse'
    assert run(lit_wall.replace('0 7 3','0 9 3'), True)[1][6] == 4, 'wall beyond 8 m refined'
    assert run(lit_wall.replace('paint','rock'), True)[1][6] == 4, 'rock cut refined'
    assert run(lit_wall.replace(wall,roof), True)[1][6] == 4, 'flat ground refined'
    assert run(lit_wall.replace(wall,roof.replace('f 0 2','f 0 16')), True)[1][6] > 4, 'road pool lost'

    # The triangle contains the road without placing a vertex on it.
    # Flush land and a high bridge both fall outside the open height band.
    land = BASE.replace('tex paint','tex paint\ntex grass')+'chunk 0\n'+FLOOR
    for z in (0, 1, 3, -1):
        scene = land+f'f 1 0 1 3 -20 -10 {z} 0 0 0 30 {z} 1 1 20 -10 {z} 1 0\n'
        if z == 1:
            run(scene, True, error='7: terrain grass')
            both = run(scene+scene[len(land):], True, error='7: terrain grass')
            assert both.count('terrain grass in chunk') == 2, 'only the first obstructing face was reported'
        # A custom picture exercises the same diagnostic independently
        # in the viewer, even when the compiler rejects built-in terrain.
        run(scene.replace('grass','custom_grass'), True)
        errors = list(clearance.inspect(road, ['custom_grass']))
        if z == 1:
            assert len(errors) == 1 and 'edge 0 straight' in errors[0] and 'grass lies 1.000' in errors[0], errors
        else:
            assert not errors, f'ground {z} m from surface triggered clearance error'
    run(land+'f 1 0 1 3 2 0 1 0 0 2 4 1 0 1 4 0 1 1 0\n', True)
    assert not list(clearance.inspect(road)), 'touching the road edge has no overlap area'

    # Adjacent quads meet at matching UVs. The detailed run must keep its
    # original two faces even when both runs initially share storage.
    next_tile = 'f 0 16 1 4 -2 4 0 0 64 -2 8 0 0 128 2 8 0 64 128 2 4 0 64 64\n'
    pair = BASE+'chunk 0\n'+FLOOR+next_tile
    for enabled in (False, True):
        data, h, _ = run(pair, True, simplify=enabled)
        counts = unpack_from('<4h', data, h[17]+32)
        assert counts == ((6,4,2,1) if enabled else (6,6,2,2)), f'poor mesh join {counts}'
    data, h, _ = run(pair.replace('0 128', '0 100'), True)
    assert unpack_from('<h', data, h[17]+38)[0] == 2, 'distorted UVs joined'
    data, h, _ = run(pair+'light -2 4 1 255 255 255 3 1\n', True)
    assert unpack_from('<h', data, h[17]+38)[0] == 2, 'bright seam removed'
    rail = BASE+'chunk 0\nf 0 2 1 4 0 250 0 0 0 0 250 1 0 1 8 250 1 8 1 8 250 0 8 0\n'
    data, h, _ = run(rail, True)
    assert unpack_from('<hh',data,h[17]+36) == (1,0), 'distant subpixel rail still present'
    data, h, _ = run(rail.replace('250','110'), True)
    assert unpack_from('<hh',data,h[17]+36) == (1,1), 'closer rail lost'

    # Six-sided visibility must reject the distant wall behind a solid wall.
    # Both quads face the road. In quick mode distance alone admits both.
    walls = BASE+"""chunk 0
f 0 0 1 4 -25 15 -20 0 0 -25 15 20 0 1 25 15 20 1 1 25 15 -20 1 0
chunk 0
f 0 0 1 4 -10 120 -10 0 0 -10 120 10 0 1 10 120 10 1 1 10 120 -10 1 0
"""
    assert run(walls)[1][9] == 1 and run(walls, True)[1][9] == 2, 'wall occlusion or distance mode'
    assert run(walls.replace(' 15 ', ' -15 '))[1][9] == 2, 'visible far wall lost'
    far = BASE+"""chunk 0
f 0 2 2 4 -45 1400 -45 0 0 -45 1400 45 0 1 45 1400 45 1 1 45 1400 -45 1 0
"""
    assert run(far)[1][9] and not run(far.replace('2 2 4','2 1 4'))[1][9], 'landmark exemption'
    # The detail range changes meshes, while permanent fog can remove a
    # whole chunk. The latter also applies to otherwise exempt landmarks.
    wall = 'chunk 0\nf 0 2 1 4 -10 240 0 0 0 -10 240 30 0 1 10 240 30 1 1 10 240 0 1 0\n'
    for fast in (True, False):
        data,h,_ = run(BASE+wall,fast)
        assert unpack_from('<hh',data,h[20]+4)==(1,1), 'default 180 m range should use the poor wall'
        data,h,_ = run(BASE+'rich 350\n'+wall,fast)
        assert unpack_from('<hh',data,h[20]+4)==(1,0), 'explicit long range lost the detailed wall'
        # The sphere starts about 158 m from the last sample, over
        # 180 m from the middle of this 64 m stretch. Check both ends.
        stretch = BASE[:BASE.index('edge ')]+'edge straight 0 17\n'+''.join(
            f's 0 {y} 0 0 1 0 0 0 1 4 4 1 1 1 2 0\n' for y in range(0,65,4))
        for position in ('240','-176'):
            here = wall.replace('240',position)
            data,h,_ = run(stretch+here,fast)
            assert unpack_from('<hh',data,h[20]+4)==(1,0), 'nearest end should keep wall detail'
            data,h,_ = run(stretch+'rich 150\n'+here,fast)
            assert unpack_from('<hh',data,h[20]+4)==(1,1), 'shorter local range should use the poor wall'
        assert run(BASE+'visibility 270\n'+wall.replace('240','380'),fast)[1][9]==0, 'wall beyond fog'
        assert run(BASE+'visibility 270\n'+wall.replace('240','290'),fast)[1][9]==1, 'near side of sphere lost'
    assert run(far+'visibility 270\n')[1][9]==0, 'landmark escaped permanent haze'
    for key in ('visibility', 'rich'):
        run(BASE+key+' 0\n',error=7)
        run(BASE+key+' 1201\n',error=7)
        run(BASE+(key+' 180\n')*2,error=8)

    # An unrelated large neighbour must not turn a small substitute into
    # a landmark just because the two happen to pack together.
    patch = far.replace('45 1400', '5 1400').replace('1400 45','1400 5').replace('1400 -45','1400 -5')
    both = patch+far[far.index('chunk'):].replace('2 2 4','2 1 4')
    assert run(both)[1][9] == 0, 'packed neighbour extended a small marker past 1200 m'

    # Two adjacent 300 m sea tiles fit as one distant chunk. Both axes
    # exceed the fine grid. Every corner must recover the authored place.
    sea = BASE+"""chunk 0
f 0 0 1 4 -300 1200 0 0 0 -300 1500 0 0 1 0 1500 0 1 1 0 1200 0 1 0
chunk 0
f 0 0 1 4 0 1200 0 1 0 0 1500 0 1 1 300 1500 0 2 1 300 1200 0 2 0
"""
    data, h, _ = run(sea)
    c = unpack_from('<8i8h',data,h[17])
    assert h[5] == 1 and c[14] == 2 and 335*256 < c[3] < 336*256, 'scaled sea reach'
    places = {tuple((v << c[14])+o for v,o in zip(unpack_from('<3h',data,h[18]+12*j),c))
              for j in range(h[6])}
    assert places == {(x*256,y*256,0) for x in (-300,0,300) for y in (1200,1500)}, 'scaled seam'
    assert run(sea.replace('1200','0').replace('1500','300'))[1][5] > 1, 'near sea too large'
    # Opposite slopes share an edge with a flat face but differ by 60 degrees.
    slopes = ''.join(f'f 0 0 1 3 0 0 0 0 0 0 2 0 0 1 2 0 {z} 1 0\n'
                     for z in (0, 1.155, -1.155))
    assert run(BASE+'chunk 0\n'+slopes)[1][6] == 7, 'sharp edge merged through a third face'
    # A thin detail, then separate oversized and overpopulated chunks.
    thin = 'f 0 0 0 3 0 0 0 0 0 0 4 0 0 0 .1 4 0 0 0\n'
    data, h, _ = run(BASE+'chunk 0\n'+thin)
    assert unpack_from('<hh', data, h[17]+36) == (1,0), 'automatic detail filtering'
    data, h, _ = run(BASE+'chunk 0\n'+''.join(
        f'f 0 0 1 3 {i} 0 0 0 0 {i} 1 0 0 0 {i+.5} 1 0 0 0\n' for i in range(100)))
    assert h[5] > 1, 'corner overflow must split spatially'
    # Equal-style neighbours must coalesce, so use separate styles to make
    # 145 independent candidates and keep the original cap test meaningful.
    assert run(BASE+('chunk 0\n'+FLOOR)*2)[1][5] == 1, 'same-style pieces stayed separate'
    data, h, warnings = run(BASE+''.join(f'chunk {i}\n'+FLOOR for i in range(145)), True)
    assert h[9] == 140 and 'dropped 5 near' in warnings, 'report visibility overflow'

    # A gate sized for a single lane can be smaller on screen than a
    # 60 m water tile beyond the fog. Reserve its place before those tiles.
    tile = 'f 0 0 1 4 0 460 0 0 0 0 520 0 0 1 60 520 0 1 1 60 460 0 1 0\n'
    gate = 'f 0 0 1 4 0 120 0 0 0 0 120 3 0 1 4 120 3 1 1 4 120 0 1 0\n'
    water = BASE+''.join(f'chunk {i}\n'+tile for i in range(240))
    data,h,warnings = run(water+'chunk 240\n'+gate,True)
    assert 240 in unpack_from('<240h',data,h[21]), 'distant tile displaced the nearby gate'
    assert '0 within 250 m' in warnings, 'missing foreground omission count'

    # 140 objects next to the midpoint cannot displace the paving under
    # the eye at the start of the same 64 m visibility group.
    full = BASE[:BASE.index('\ns ')].replace('straight 0 2','straight 0 17')+'\n'
    full += ''.join(f's 0 {4*i} 0 0 1 0 0 0 1 4 4 1 1 1 2 0\n' for i in range(17))
    side = 'f 0 0 1 4 8 30 0 0 0 8 34 0 0 1 12 34 0 1 1 12 30 0 1 0\n'
    crowded = full+''.join(f'chunk {i}\n'+side for i in range(140))
    data, h, _ = run(crowded+'chunk 140\n'+FLOOR, True)
    assert 140 in unpack_from('<140h',data,h[21]), 'lost paving at the start of a full group'

    # The slats behind a film are regular scenery. A separately hidden
    # projection must still get a slot when the surrounding street is full.
    screen = ('group cinema\nf 0 32 1 4 -6 130 0 0 0 -6 130 14 0 72 6 130 14 128 72 6 130 0 128 0\n'
              'thing 10 cinema - -1 0 0 0 0 130 7 0 1 200 0 0 0 0 0 0\n')
    for fast in (True,False):
        data,h,_ = run(crowded+screen,fast)
        film = unpack_from('<h',data,h[24]+26)[0]
        assert film in unpack_from(f'<{h[9]}h',data,h[21]), 'nearby projection lost behind scenery'
        assert h[9]==141, 'a film must retain its own slot without displacing scenery'
        fixed = screen.replace('group cinema','chunk 140')
        assert run(crowded+fixed,fast)[1][9]==141, 'fixed projection displaced scenery'

    # A film's horizontal trigger can reach past both the quick and full
    # range cutoffs. Keep it even when its chunk is above the road.
    distant = screen.replace(' 130 ', ' 1300 ').replace(' 200 ', ' 1350 ')
    for fast in (True,False):
        assert run(BASE+distant,fast)[1][9]==1, 'film omitted inside its p1 trigger'
        # A fixed wall can carry the projection without being hideable.
        fixed = distant.replace('group cinema','chunk 0')
        assert run(BASE+fixed,fast)[1][9]==1, 'ungrouped projection lost inside its trigger'
        assert run(BASE+'visibility 270\n'+fixed,fast)[1][9]==1, 'fog removed an active screen'

    # This distant gate is too thin to survive automatic mesh selection.
    # Its sole face must remain alongside a completely full poor run.
    slat = ('group slat\nf 0 0 0 4 0 480 0 0 0 0 480 .1 0 1 4 480 .1 1 1 4 480 0 1 0\n'
            'thing 4 slat - -1 0 0 0 0 480 0 0 1 0 0 0 0 0 0 0\n')
    assert run(BASE+'visibility 270\n'+slat)[1][9]==1, 'scenery cutoff removed named gate'
    data,h,_ = run(water+slat,True)
    assert unpack_from('<hh',data,h[20]+4)==(241,240), 'near-only gate lost at distance'
    assert unpack_from('<h',data,h[21])[0]==0, 'gate did not use its surviving near mesh'
    data,h,_ = run(water+slat.replace('f 0 0 0 4','f 0 0 1 4'),True)
    assert unpack_from('<hh',data,h[20]+4)==(241,241), 'simplification dropped a named gate'

    # A portal just beyond a group end is large at the end, small at the
    # midpoint. The middle-distance shortcut must never rank it by the
    # midpoint alone or its arch can disappear until the next group.
    side = 'f 0 0 1 4 17 30 0 0 0 17 34 0 0 1 21 34 0 1 1 21 30 0 1 0\n'
    portal = 'f 0 0 1 4 -2 82 0 0 0 -2 82 4 0 1 2 82 4 1 1 2 82 0 1 0\n'
    crowded = full+''.join(f'chunk {i}\n'+side for i in range(140))
    data,h,_ = run(crowded+'chunk 140\n'+portal,True)
    assert 140 in unpack_from('<140h',data,h[21]), 'lost portal close to the end of a full group'

    # The first visibility pass admits thin cutouts inside 350 m. The
    # second pass can omit one only behind a permanent opaque foreground.
    screen = 'chunk 0\nf 0 2 1 4 -36 40 -36 0 0 -36 40 36 0 1 36 40 36 1 1 36 40 -36 1 0\n'
    sign = 'chunk 1\nf 0 3 1 4 -3 240 0 0 0 -3 240 6 0 1 3 240 6 1 1 3 240 0 1 0\n'
    assert run(BASE+screen+sign, prune=False)[1][9] == 2, 'expected the original two entries'
    assert run(BASE+screen+sign)[1][9] == 1, 'hidden cutout survived every probe'
    assert run(BASE+screen+sign.replace('240', '59'))[1][9] == 2, 'removed a close cutout'
    assert run(BASE+screen.replace('0 2 1 4', '0 3 1 4')+sign)[1][9] == 2, 'masked wall hid a sign'

    # A far cutout behind a solid wall uses no slots. A perforated wall
    # may reveal it and cannot write to the visibility cube's depth buffer.
    tree = 'chunk 1\nf 0 3 1 4 -18 500 -18 0 0 -18 500 18 0 1 18 500 18 1 1 18 500 -18 1 0\n'
    wall = 'chunk 0\nf 0 2 1 4 -30 180 -30 0 0 -30 180 30 0 1 30 180 30 1 1 30 180 -30 1 0\n'
    assert run(BASE+tree+wall)[1][9] == 1, 'hidden cutout displaced real scenery'
    assert run(BASE+tree+wall.replace('f 0 2','f 0 3'))[1][9] == 2, 'cutout occluded distant tree'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('scratch', type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=args.scratch.resolve()) as folder:
        verify(Path(folder))
    print('mkroad checks passed')
