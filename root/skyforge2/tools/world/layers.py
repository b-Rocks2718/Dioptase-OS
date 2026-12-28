"""Region authors see the same unmodified base. Save layers in a private local
cache, blend in name order, then do the work that must cross their boundaries.
"""
import hashlib
import importlib
import os
import pickle
from pathlib import Path
from world import *

HERE = Path(__file__).resolve().parent
WORK = Path(os.environ.get('SKYFORGE_WORK',GAME/'build'))/'world'
MAPS = ('height','cover','water')
LISTS = ('stamps','things','places','names')


def cached(name, key, build, force):
    """A changed file invalidates its own layer. Atomic replacement permits simultaneous builds."""
    folder = WORK/'cache'
    folder.mkdir(exist_ok=True,parents=True)
    path = folder/(name+'.layer')
    if not force and path.exists():
        with path.open('rb') as f:
            if f.readline() == key:
                return pickle.load(f)
    layer = build()
    temp = path.with_suffix(f'.{os.getpid()}.new')
    with temp.open('wb') as f:
        f.write(key)
        pickle.dump(layer,f,protocol=5)
    temp.replace(path)
    return layer


def region(base, module):
    """Copy only the requested rectangle and record the fields the author touched."""
    p = base.window(*module.BOUNDS)
    local = World(p.bounds)
    for field in MAPS:
        getattr(local,field)[:] = getattr(p,field)
    module.build(local)
    return local


def merge(w, base, local, feather):
    """Fade elevation and water, selecting discrete cover at half strength."""
    target, source = w.window(*local.bounds), base.window(*local.bounds)
    a,b,c,d = local.bounds
    alpha = np.ones_like(local.height)
    if feather:
        for edge,dist in ((a,local.x-a),(b,local.y-b),(c,c-local.x),(d,d-local.y)):
            if edge not in (0,SIZE):
                alpha *= smooth(0,feather,dist)
    for field in MAPS:
        new,old,dst = getattr(local,field),getattr(source,field),getattr(target,field)
        if field == 'cover':
            np.copyto(dst,new,where=(new!=old)&(alpha>=.5))
        else:
            np.copyto(dst,mix(dst,new,alpha),where=new!=old)
    for field in LISTS:
        getattr(w,field).extend(getattr(local,field))


def assemble(name=None, fresh=False):
    """Rebuild a named layer, reusing all unchanged layers under the same kit version."""
    import base
    sources = sorted((HERE/'regions').glob('[a-z]*.py'))
    if name and name not in ['base']+[p.stem for p in sources]:
        raise ValueError(f'no regions/{name}.py, available: {[p.stem for p in sources]}')
    shared = [HERE/f for f in ('layers.py','world.py','terrain.py','stamps.py','ways.py','base.py')]
    shared += [GAME/f for f in ('cover.h','thing.h','land_format.h','figures.h')]
    key = hashlib.sha256(b''.join(p.read_bytes() for p in shared)).hexdigest().encode()
    original = cached('base',key+b'\n',base.build,fresh or name=='base')
    w = copy.copy(original)
    for field in MAPS+LISTS:
        setattr(w,field,getattr(original,field).copy())
    for path in sources:
        mod = importlib.import_module('regions.'+path.stem)
        sig = key+hashlib.sha256(path.read_bytes()).hexdigest().encode()+b'\n'
        layer = cached(path.stem,sig,lambda: region(original,mod),fresh or name==path.stem)
        merge(w,original,layer,getattr(mod,'FEATHER',64))
    base.finish(w)
    import camps
    camps.build(w)
    from colony import dress
    dress(w)
    return w
