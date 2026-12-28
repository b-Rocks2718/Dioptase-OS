"""Give the real solver an ideal 18 m cut through each saddle, one route at a time.
The rest of the terrain and all water depths come from the assembled regions.
"""
from layers import assemble,WORK
from build_land import cooked
from ways import *
import subprocess
import tempfile
import sys


def openings(w, route, level):
    """Cut only uphill stretches, rejoining the natural grade beyond each sill."""
    v = copy.copy(w)
    v.height = w.height.copy()
    for k in range(1,len(route)-1):
        a,b,c = route[k-1:k+2]
        if a[2] >= b[2] or b[2] <= c[2]:
            continue
        start = level-3 if k==1 else a[2]-.25
        channel(v,[pt[:2] for pt in (a,b,c)],start,c[2],18,5,cut_only=True)
    y,x = np.where(v.height < w.height)
    return np.column_stack((x,y,np.rint(v.height[y,x]*32))).astype('<i4')


def check(root):
    """Flood the connected basin with the same radius and ceiling as harbour.c."""
    w = assemble()
    data,arrays,lift = cooked(w)
    (root/'data').mkdir()
    (root/'data/land.dat').write_bytes(data)
    exe = root/'flow_check'
    subprocess.run(['sh','tools/host/build.sh',exe,'tools/world/flow_check.c','land.c','land_load.c',
                    'stamp.c','fx.c','water.c','cover.c','tools/host/plat_host.c'],cwd=GAME,check=True)
    w.height += lift/32
    p = w.around(4300,4000,640)
    p.height = p.height.copy()
    p.water = p.water.copy()
    p.height[p.distance(4302,4002)>624] = 270
    y,x = np.where(p.lake(4786,4002,262+1/32))
    held = np.column_stack((x+p.bounds[0]//4,y+p.bounds[1]//4,-np.ones_like(x))).astype('<i4')
    failed = []
    for i,branches in enumerate(WAYS):
        for j,route in enumerate(branches):
            name = f'W{i+1}{"ab"[j]}'
            if len(sys.argv)>1 and name not in sys.argv[1:]:
                continue
            cuts = root/name
            np.vstack((held,openings(w,route,SOURCES[i][2]))).tofile(cuts)
            if subprocess.run([exe,root,str(i+1),cuts],cwd=GAME).returncode:
                failed.append(name)
    if failed:
        raise SystemExit(f'No arrival after five simulated minutes on {failed}')


if __name__ == '__main__':
    WORK.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=WORK) as temp:
        check(Path(temp))
