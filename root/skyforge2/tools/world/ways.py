"""Survey stakes for the dry valleys. Interior stakes carry bed elevations, including
deliberate saddles. Both ways from each source run right out into the dry moat.
"""
from terrain import *

# The sources are in world.md order. Level is the morning water surface.
SOURCES = [(1650,4050,372),(5600,7400,440),(7050,3700,352),(1900,6900,417),(3850,7850,535)]
WEST = [(3700,4000,235),(3830,4000,225)]
NORTH = [(4300,4610,235),(4300,4480,225)]
EAST = [(4900,4000,235),(4780,4000,225)]
NORTHWEST = [(3870,4430,235),(3960,4340,225)]
MOUTH = [(5600,7400,427),(5560,7250,450),(5430,7070,407),(5460,6880,389),
         (5330,6680,373),(5300,6500,343)]
STEPS = [(3850,7850,521),(3720,7760,550),(3570,7640,502),(3410,7300,464),
         (3520,6920,426),(3430,6520,386),(3510,6050,343)]
JOIN = [(3510,6050,343),(3580,5720,322),(3530,5430,302),(3670,5130,281),
        (3640,4900,262),(3770,4620,248)]+NORTHWEST
HIGH = [(1900,6900,404),(2040,6800,430),(2330,6770,397),(2650,6480,380),
        (3030,6410,366),(3330,6180,351)]+JOIN
WAYS = [
    [[(1650,4050,359),(1830,4060,379),(2020,3980,353),(2330,4020,329),(2600,3890,307),
      (2850,3880,287),(3100,3980,269),(3390,4040,253)]+WEST,
     [(1650,4050,359),(1730,4210,383),(2040,4440,346),(2350,4530,331),(2580,4470,310),
      (2690,4480,324),(2870,4540,292),(3210,4510,270),(3480,4400,253)]+NORTHWEST],
    [MOUTH+[(5190,6360,363),(4960,6130,327),(4830,5830,310),(4570,5600,291),
            (4550,5250,271),(4380,5030,254)]+NORTH,
     MOUTH+[(5460,6360,369),(5580,6120,330),(5510,5770,313),(5670,5440,295),
            (5560,5050,276),(5300,4780,259),(5150,4380,246)]+EAST],
    [[(7050,3700,339),(6840,3710,365),(6650,3830,333),(6410,3850,316),(6140,4040,299),
      (5810,4080,282),(5500,3940,264),(5210,3910,249)]+EAST,
     [(7050,3700,339),(6890,3540,373),(6650,3380,332),(6260,3350,310),(6000,3470,292),
      (5810,3460,305),(5520,3490,270),(5250,3660,255)]+EAST],
    [HIGH,[(1900,6900,404),(1710,6850,431),(1340,6630,398),(860,6560,382),
           (390,6250,365),(230,5860,353),(320,5460,342),(740,5170,327),
           (1360,5100,309),(2020,5150,291),(2610,5050,274),(3060,4860,259),
           (3480,4750,249)]+NORTHWEST],
    [STEPS[:-1]+JOIN, STEPS+[(3790,5820,326),(3940,5560,304),(3930,5340,291),
                             (3980,5270,308),(4060,5120,269),(4210,4990,257)]+NORTH]
]


def bend(route):
    """Round valley bends while retaining surveyed passes and confluences."""
    out = [route[0]]
    fixed = {(3510,6050),(5300,6500),(3870,4430),(4900,4000),(4300,4610)}
    for a,b,c in zip(route,route[1:],route[2:]):
        if (a[2]-b[2])*(b[2]-c[2])<=0 or b[:2] in fixed:
            out.append(b)
            continue
        start = np.array(b)+.32*(np.array(a)-b)
        end = np.array(b)+.32*(np.array(c)-b)
        for t in (0,.25,.5,.75,1):
            out.append(tuple(map(float,(1-t)**2*start+2*(1-t)*t*np.array(b)+t*t*end)))
    return out+[route[-1]]


WAYS = [[bend(route) for route in pair] for pair in WAYS]


def valleys(w):
    """Blend asymmetric floodplains into the hills, keeping the shared centres graded."""
    # Nearest stake segments set the floor. A broad shoulder prevents a raised
    # reach from draining sideways before the next low ground. No vertical cut banks.
    near = np.full(w.height.shape,1e6,'f')
    bed = np.zeros_like(near)
    segments = {pair for branches in WAYS for path in branches for pair in zip(path,path[1:])}
    reach = 260
    for (x,y,z),(xx,yy,zz) in sorted(segments):
        p = w.window(min(x,xx)-reach,min(y,yy)-reach,max(x,xx)+reach,max(y,yy)+reach)
        a,b,c,d = (v//CELL for v in p.bounds)
        du,dv = xx-x,yy-y
        t = np.clip(((p.x-x)*du+(p.y-y)*dv)/(du*du+dv*dv),0,1)
        r = np.hypot(p.x-x-t*du,p.y-y-t*dv)
        old = near[b:d,a:c]
        np.copyto(bed[b:d,a:c],z+(zz-z)*t,where=r<old)
        np.minimum(old,r,out=old)
    ripple = fractal(w,310,3,216)
    span = np.clip(178+66*ripple,115,reach)
    # The wettest line remains narrow. Outside it the benches rise at different rates.
    apron = smooth(10,span*.57,near)
    grade = bed + (12+5*ripple)*apron
    strength = smooth(span,span*.21,near)
    # Preserve tall relief at the outside of a valley, e.g. the trunk and rock stacks.
    shoulder = np.maximum(grade,w.height)
    blend = mix(grade,shoulder,smooth(span*.09,span*.72,near))
    w.height[:] = mix(w.height,blend,strength)
    # Break the line of the dry reaches with washes and bars. Soften the
    # distant joins of two different beds without altering their gradients.
    wash = fractal(w,102,3,298)
    w.paint(near<26+14*ripple,SAND)
    w.paint((near<24+11*ripple)&(wash>.04),DAMP)
    w.paint((near<17)&(wash>.73),PEBBLES)
    blend = .68*smooth(14,58,near)*smooth(245,106,near)
    for _ in range(4):
        z = w.height
        avg = (np.roll(z,2,0)+np.roll(z,-2,0)+np.roll(z,2,1)+np.roll(z,-2,1))*.25
        w.height[:] = mix(z,avg,blend)
    for i,(x,y,level) in enumerate(SOURCES):
        p = w.around(x,y,280)
        radius = p.distance(x,y)
        # The basin blends into its two outlets before the first saddle, with
        # scalloped shores even where the original ground was lower than the lake.
        edge = 109+21*fractal(p,90,3,30+i*5)
        floor = level-14+22*smooth(edge*.28,edge,radius)
        mask = smooth(edge+42,edge,radius)
        p.height[:] = mix(p.height,np.minimum(p.height,floor),mask)
        p.paint(radius<edge,ROCK if i==2 else DAMP)
        p.lake(x,y,level)
        w.thing(THING_SPRING,x,y,i+1,22,0)
    # The four-metre samples at each mouth meet the common bed before the centreline.
    q = w.around(4300,4000,550)
    r = q.distance(4300,4000)
    q.height[:] = mix(q.height,225,smooth(514,488,r)*smooth(418,435,r))
    # The second water loses itself at the bottom of a broad pit.
    p = w.around(5300,6500,305)
    r = p.distance(5300,6500)
    target = 343+r*.24
    p.height[:] = mix(p.height,np.minimum(target,p.height),smooth(300,220,r))
    p.paint(r<145,SAND)


def reports(w):
    """Measure the barriers remaining in the actual assembled map, including the lakes."""
    for i,branches in enumerate(WAYS):
        for j,path in enumerate(branches):
            line = [s[:2] for s in path]
            yield f'W{i+1}{"ab"[j]}',w.falls(line,surface=True)


if __name__ == '__main__':
    from layers import assemble
    for route,sills in reports(assemble()):
        print(route,[(x,y,round(z,2)) for x,y,z in sills if z>=.25])
