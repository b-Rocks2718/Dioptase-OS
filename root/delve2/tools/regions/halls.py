"""The Halls of Answer. Three routes peel off a common gallery stair.
Each returns to a different height in the same nave. The service tunnels
and the clock descend beneath the west route, the choir lies to the north.
All dimensions are metres. The nave floor is the local datum.
"""
from kit import BOTH, CLEAR, FLOW, GLOW, WATER, ring
from kit.core import PICTURES

WAX = (1.75,.92,.32)
MOON = (.34,.65,1.7)
MINT = (.22,1.32,1.04)
NONE = {'wall':None,'floor':None,'ceiling':None}
# Room centres are labelled before adding the separate furniture and decks.
# Keep enough stone between storeys for the openings to close independently.
ROOMS = [
    ('Porch',(-9,-60,15),(9,-48,23)),
    ('Shaft',(-22,-59,15),(-12,-49,21)),
    ('Return',(-9,-46,0),(9,-34,20)),
    ('Lesson',(-34,-27,10),(-16,-11,18)),
    ('Stacks',(-36,-8,10),(-16,10,22)),
    ('Bindery',(-52,-7,10),(-39,7,16)),
    ('Library',(-36,13,10),(-16,27,20)),
    ('Index',(-52,12,10),(-39,24,16)),
    ('Dormitory',(16,-28,5),(32,-10,11)),
    ('Passage',(36,-28,5),(46,-12,10)),
    ('Kitchen',(16,-6,5),(32,8,13)),
    ('Pantry',(36,-8,5),(46,8,11)),
    ('Table',(16,12,5),(48,28,14)),
    ('Bells',(-36,-27,0),(-16,-12,9)),
    ('Court',(-36,-8,0),(-16,12,9)),
    ('Vestry',(-53,-8,0),(-40,8,7)),
    ('Clock',(-36,16,-12),(-16,32,8)),
    ('Cistern',(-54,16,-12),(-40,32,-3)),
    ('Records',(-54,-4,-12),(-40,12,-5)),
    ('Exchange',(16,18,0),(32,32,4)),
    ('Canteen',(16,36,0),(32,52,7)),
    ('Choir',(-12,36,0),(12,60,16)),
    ('Seal',(-9,64,0),(9,76,10)),
    ('Descent',(-4,80,-4.5),(4,100,5)),
    ('Landing',(-10,104,-4.5),(10,114,3)),
]

# Sill centres. True openings run east-west, the others north-south.
PASSAGES = [
    ('ShaftGate',-10.5,-54,15,3,True),('Entry',0,-47,15,2,False),
    ('LessonArch',-14,-20,10,4,True),('Press',-26,-9.5,10,3,False),
    ('Ink',-37.5,1,10,3,True),('Vellum',-46,9.5,10,5,False),
    ('Catalogue',-37.5,19,10,3,True),('ShelfWalk',-23,11.5,14,3,False),
    ('WestBolt',-14,20,10,4,True),
    ('DormArch',14,-20,5,4,True),('Linen',34,-22,5,4,True),
    ('Laundry',41,-10,5,4,False),('Salt',34,2,5,4,True),
    ('Hearth',24,-8,5,4,False),('Meals',27,10,5,4,False),
    ('Bread',42,10,5,4,False),('EastBolt',14,20,5,4,True),
    ('BellArch',-14,-20,0,4,True),('Frost',-24,-10,0,4,False),
    ('Font',-38,0,0,4,True),('Hours',-26,14,0,4,False),
    ('ClockBolt',-14,24,0,4,True),('Drain',-38,24,-12,4,True),
    ('Register',-47,14,-12,4,False),
    ('NorthBolt',14,24,0,4,True),('Alms',24,34,0,4,False),
    ('Outside',14,44,0,4,True),('Screen',0,34,0,4,False),
    ('Sanctum',0,62,0,4,False),('Lead',0,78,0,4,False),
    ('Last',0,102,-4.5,4,False)
]


# Keep the room shell coarse enough to light the whole vault in a single view.
def shells(r):
    with r.zone('Nave'):
        r.section([(-12,0),(-12,18),(-7,21),(0,22),(7,21),(12,18),(12,0)],
                  -32,32,{'floor':'floor_chequer','ceiling':'ceiling_star'},density=16,lux=4)
    for name,a,b in ROOMS:
        with r.zone(name):
            walls = 'lime_big_2' if name in ('Stacks','Library','Lesson') else 'lime_big'
            wood = name in ('Bindery','Index','Dormitory','Canteen','Kitchen','Passage','Pantry')
            if name in ('Clock','Cistern','Records','Descent','Landing'):
                walls = 'lime_worn'
            # The pipes are the choir walls. One continuous bank fills the
            # gaps behind the pierced trim without a second opaque layer.
            if name == 'Choir':
                r.box(a,b,{'wall':'flues','floor':'floor_flags','ceiling':'ceiling_star'},
                      density=(16,9),lux=1.8)
                continue
            r.box(a,b,{'wall':'plaster_old' if wood else walls,
                       'floor':'planks' if wood else 'floor_flags',
                       'ceiling':'wood_dark' if wood else
                       'lime_small' if walls=='lime_worn' else 'ceiling_star'},density=36,lux=1.8)
    for name,x,y,z,depth,across in PASSAGES:
        wide = name in ('Screen','Sanctum','Lead')
        # Leave a full storey of headroom below the gallery decks at the
        # three open crossings where a rising player could catch the lintel.
        width = 3.8 if name == 'BellArch' else 3
        height = {'BellArch':4.5, 'Frost':4.75, 'Hearth':4.75}.get(name,3.25)
        with r.at((x,y,z),-90 if across else 0):
            r.doorway((0,0,0),6 if wide else width,6 if wide else height,
                      depth,name,door=GATE_NO.get(name,-1),shape='flat',frame=False)


# Each stair flight and landing is a separate piece, never crossing a portal.
def flight(r,a,b,width,n,mat='floor_flags'):
    with r.piece(origin=tuple((x+y)/2 for x,y in zip(a,b))):
        with r.run(a,b) as (length,rise):
            for i in range(n):
                z = (i+(rise>0))*rise/n
                r.box((-width/2,i*length/n,z-abs(rise/n)),
                      (width/2,(i+1)*length/n,z),mat,density=32,lux=2)


# A broad north landing at every turn allows an immediate return to the nave.
def galleries(r):
    for level in range(4):
        z = level*5
        # The ceiling meets the underside of the landing without a lower
        # arched corner for a crouched jumper to wedge into.
        r.doorway((0,-33,z),4,3.5 if level else 4.5,2,f'Level{level}',
                  shape='round' if level else 'flat',frame=False)
        if not level:
            continue
        r.block((-9,-37,z-.4),(9,-34,z),'floor_mosaic',density=40,lux=1.6)
        for x in (-9,6):
            r.block((x,-44,z-.4),(x+3,-37,z),'floor_flags',density=40,lux=1.6)
        side = 1 if level%2 else -1
        y = -38.5 if side > 0 else -42
        if level == 3:
            # The centre bridge passes over the low end of the final flight.
            r.block((-1.9,-44,14.8),(1.1,-37,15),'floor_mosaic',density=32,lux=2)
            r.block((-6,-40,9.7),(-2.25,-37,10),'floor_flags',lux=1)
            flight(r,(-2.25,y,10),(6,y,15),3,11)
        else:
            flight(r,(-6*side,y,z-5),(6*side,y,z),3,14)
        if level == 3:
            # Split the overlook balcony so side wings cull cleanly at goal 222.
            for x0,x1 in ((-12,-4),(-4,4),(4,12)):
                r.block((x0,-32,z-.5),(x1,-28,z),'floor_mosaic',density=20,lux=4)
        else:
            r.block((-12,-32,z-.5),(12,-28,z),'floor_mosaic',density=20,lux=4)
        # Split each 60 m gallery slab in two so half culls when looking sideways.
        # Fold the solid rail collider and opaque carved architrave into the same piece.
        for x in (-12,8):
            s = 1 if x>0 else -1
            for y0 in (-28,2):
                with r.piece(origin=(x+2,y0+15,z-.25)):
                    r.box((x,y0,z-.5),(x+4,y0+30,z),{'floor':'floor_flags','wall':'lime_trim'},
                          density=20,lux=4)
                    x0,x1 = (7.92,8.14) if s>0 else (-8.14,-7.92)
                    r.box((x0,y0,z-1.25),(x1,y0+30,z-.5),'lime_trim_2',density=28,lux=4)
                    solid_rail(r,(s*8.06-.06,y0,z),(s*8.06+.06,y0+30,z+1.05))
    r.block((-9,-46,14.6),(9,-44,15),'floor_flags',lux=1)


# A rectangular procession down the inside of the tower. The north landing
# leaves a clear path between the entrance and the nave-side return gate.
def lower(r):
    r.block((-36,16,-.5),(-16,19,0),'floor_flags',lux=1)
    r.block((-19,19,-.5),(-16,32,0),'floor_flags',lux=1)
    flight(r,(-34,19,0),(-34,28,-3),3,10)
    r.block((-36,28,-3.5),(-32,32,-3),'floor')
    flight(r,(-32,30,-3),(-23,30,-6),3,10)
    r.block((-23,28,-6.5),(-19,32,-6),'floor')
    flight(r,(-21,28,-6),(-21,19,-9),3,10)
    r.block((-23,16,-9.5),(-19,19,-9),'floor')
    flight(r,(-23,17.5,-9),(-32,17.5,-12),3,10)
    flight(r,(0,80,0),(0,95,-4.5),5,25,'lime_worn')


# Lay the high reading route before the stacks go in, to check its headroom.
def shelf_path(r):
    for i in range(5):
        z = 10.8+.8*i
        r.block((-25,-6+i*3,10),(-21,-3.5+i*3,z),'slate_shelf',lux=1)
    r.block((-26,8,10),(-20,10,14),'slate_shelf',lux=1)
    r.block((-27,13,13.5),(-19,16,14),'floor_flags',lux=1)
    flight(r,(-23,16,14),(-23,24,10),3,12)


# A single UV span centred on a vertical panel facing south before rotation.
# Long borders repeat horizontally without multiplying the number of faces.
def panel(r,at,w,h,mat,yaw=0,flags=0,repeats=1,lux=2):
    size = PICTURES[mat]["size"]
    with r.at(at,yaw):
        r.poly([(-w/2,0,h/2),(w/2,0,h/2),(w/2,0,-h/2),(-w/2,0,-h/2)],
               mat,flags,density=(size*repeats/w,size/h),offset=(size*repeats/2,size/2),lux=lux)


# What is left of a band w wide and h high about the local origin where passages have been cut
# through its wall: pairs of ends along local x.
def uncut(r,w,h):
    parts = [(-w/2,w/2)]
    for at,along,width,height,depth in r.openings:
        x,y,z = r.frame.T @ (at-r.origin)
        if abs((r.frame.T @ along)[1]) > .1 or abs(y) > depth/2+.3 or z > h/2-.05 or z+height < .05-h/2:
            continue
        parts = [p for a,b in parts for p in ((a,min(b,x-width/2)),(max(a,x+width/2),b)) if p[1]-p[0] > .05]
    return parts


# A repeating vertical band (frieze, dado, wainscot) at fixed texel density,
# safe for narrow strips where a full 128-texel vertical span would overflow.
# It stops at every passage: panelling across a doorway looks like a barrier.
def strip(r,at,w,h,mat,yaw=0,density=36,flags=0,lux=2):
    with r.at(at,yaw):
        for a,b in uncut(r,w,h):
            r.poly([(a,0,h/2),(b,0,h/2),(b,0,-h/2),(a,0,-h/2)],
                   mat,flags,density=density,offset=(0,0),lux=lux)


# Frame a doorway strictly outside its clear width and height so openings
# never narrow. Local -y protrudes into the room, matching panel() yaw.
# Reuses an enclosing piece when called inside one.
def portal_frame(r,at,w,h,yaw=0,mat='lime_trim',key=None,thick=.38,depth=.34):
    with r.at(at,yaw):
        for s in (-1,1):
            x0,x1 = (w/2,w/2+thick) if s>0 else (-w/2-thick,-w/2)
            r.block((x0,-depth,0),(x1,.04,h+thick),mat,density=32,lux=2)
        r.block((-w/2-thick,-depth-.05,h),(w/2+thick,.04,h+thick),mat,density=32,lux=2)
        if key:
            r.block((-.32,-depth-.09,h-.03),(.32,.04,h+thick+.08),key,density=32,lux=2)


# A proud wall pier protruding toward local -y. One box keeps face count low.
def pilaster(r,at,h,yaw=0,mat='lime_trim',w=.52,depth=.32):
    with r.at(at,yaw):
        r.block((-w/2,-depth,0),(w/2,.04,h),mat,density=32,lux=2)


# A transverse ceiling rib spanning local x from -span/2 to +span/2 at z=0.
def ceiling_rib(r,at,span,yaw=0,mat='lime_trim',w=.44,drop=.46):
    with r.at(at,yaw):
        r.block((-span/2,-w/2,-drop),(span/2,w/2,.04),mat,density=32,lux=2)


# A flat floor inlay (runner, threshold mat, carpet) at uniform texel density.
def mat_floor(r,at,w,d,mat,density=44,lux=2):
    with r.at(at):
        r.poly([(-w/2,d/2,0),(w/2,d/2,0),(w/2,-d/2,0),(-w/2,-d/2,0)],
               mat,density=density,offset=(0,0),lux=lux)


# A slender hanging chain for chandeliers and censers (narrower than bell chains).
def cord(r,at,length):
    with r.at(at):
        for yaw in (0,90):
            with r.at((0,0,0),yaw):
                r.poly([(-.1,0,0),(.1,0,0),(.1,0,-length),(-.1,0,-length)],
                       'chain',CLEAR|BOTH,density=64,offset=(16,0),lux=1.5)


# The lower part of the arch is open apart from narrow uprights.
# Keep only the upper gold-ribbed crest below the gallery slab so cutout
# overdraw stays low at the nave overlook and galleries.
def tracery(r,at,w,h,yaw,repeats,top=.5):
    size = PICTURES['gallery_lace']['size']
    with r.at(at,yaw):
        r.poly([(-w/2,0,h*top),(w/2,0,h*top),(w/2,0,h*.26),(-w/2,0,h*.26)],
               'gallery_lace',CLEAR|BOTH,
               density=(size*repeats/w,size/h),offset=(size*repeats/2,size/2),lux=4)


# Invisible body-only collision rail so players can lean on visible railings
# without falling, while sight, light, and signs pass straight through.
def solid_rail(r,lo,hi):
    r.block(lo,hi,NONE,collision='glass bodies')


# A lamp toggles both the illumination and the visible flames. Keep the
# cold twin hidden on load. Region code follows the common lamp's state.
def bank(r,name,at,w,h,yaw=0,count=1,lux=2):
    for cold,mat in enumerate(('votive_row','votive_cold')):
        with r.piece(name+('_off' if cold else '_on'),at,hidden=bool(cold)):
            panel(r,at,w,h,mat,yaw,CLEAR|BOTH,count,lux=lux)


# The ten paintings share the gallery sightline, the last spanning two rows.
def cycle(r):
    for i in range(10):
        s = -1 if i<5 else 1
        y = -23+i*10 if i<5 else 27-(i-5)*10
        z = 5 if i<5 else 10
        w = 3.6 if i<9 else 6
        with r.at((s*11.91,y,z+2.35),-90*s):
            with r.piece(f'Panel{i+1}',(0,0,0)):
                if i < 9:
                    panel(r,(0,0,0),w,w,f'mural_{i+1:02d}',lux=2)
                else:
                    for j in range(6):
                        panel(r,(2*(j%3)-2,0,1-2*(j//3)),2,2,f'mural_10_{j+1}',lux=2)
            bank(r,f'PanelLight{i+1}',(0,-.22,-1.78),w,1.06,lux=4)
        r.thing('picture',(s*11.78,y,z+2.35),90+90*s,12+i,name=f'Painting{i+1}')
        r.thing('lamp',(s*10.35,y,z),0,0,1,3,name=f'PanelLight{i+1}')
        r.lamp((s*10.35,y,z+1.45),WAX,5,style='own',name=f'PanelLight{i+1}')
        if i == 9:
            r.lamp((9.9,y,13.8),(.61,.73,1.12),5)


# Recesses beside the wheel catch the cool spill before the brass door.
def screen(r):
    panel(r,(0,29.7,13.4),14,14,'rose_window',flags=CLEAR|GLOW,lux=6)
    for s in (-1,1):
        panel(r,(s*8,31.75,10),2,12,'choir_cloth',flags=CLEAR)
        r.lamp((s*4.5,29,13),(.42,1.36,3.8),16)
        panel(r,(s*4.8,30.5,1),3.25,1.75,'votive_row',flags=CLEAR)
        r.lamp((s*3.6,29,2.5),(4.8,2.9,.9),12)
    for i in (-1,0,1):
        x = i*2.1
        panel(r,(x,28.8,6.4),1.97,2.32,'reply_slate',flags=CLEAR)
        with r.piece(f'Reply{i+2}',(x,28.74,6.4),hidden=True):
            art = ('sign_light','sign_wake','sign_after')[i+1]
            panel(r,(x,28.74,6.4),1.46,1.46,art,flags=CLEAR|GLOW)
        r.thing('light',(i*2.1,28.8,6.4),0,0,name=f'Answer{i+2}',target='Accord')
        r.lamp((i*2.1,27.6,6.5),(.23,.29,.57),3,style='own',name=f'Answer{i+2}')


# Trunks take the gallery loads. Pierced spandrels and lines of tapers
# run in the gaps between them. The interior of each gallery stays walkable.
def nave(r):
    cycle(r)
    screen(r)
    for s in (-1,1):
        for y in range(-28,33,10):
            with r.piece(origin=(s*7.6,y,9)):
                # Square stone piers cut face and span-split work across the nave.
                r.prism(ring((s*7.6,y),.94,4,45),0,18.7,'column_shaft',density=19,lux=4)
            if y in (-18,2,22):
                panel(r,(s*6.5,y,14.2),1.9,7.6,'choir_cloth',flags=CLEAR|BOTH,lux=4)
                r.lamp((s*5.5,y-2,12),WAX,9)
        for z in (5,10,15):
            for j,y in enumerate((-20.5,-5.5,9.5,24.5)):
                name = f'Rail{z}{"E" if s>0 else "W"}{j}'
                bank(r,name,(s*8.1,y,z+.51),15,1.02,90,4,lux=4)
                r.lamp((s*7,y,z+.9),(3.6,1.65,.57),10,style='own',name=name)
                r.thing('lamp',(s*8.65,y,z),0,0,1,3,name=name)
        with r.piece(origin=(s*7.5,1,.51)):
            for y in (-23,-13,-3,7,17,27):
                panel(r,(s*7.45,y,.51),4,1.02,'votive_row',90,CLEAR|BOTH,lux=4)
        for y in (-23,-13,-3,7,17,27):
            r.lamp((s*6.3,y,2.1),(3.5,1.6,.53),10,style=1)
            r.lamp((s*7,y,17.7),(.57,1.16,3.6),12)
        with r.piece(origin=(s*4,-28.1,15.5)):
            panel(r,(s*4.1,-28.1,15.51),4.2,1.02,'votive_row',flags=CLEAR|BOTH,repeats=2,lux=4)
            # Keep the central gap (-2.0..2.0) open for the iconic drop from the
            # overlook, while holding bodies along the flanking candle rails.
            x0,x1 = (2.0,6.2) if s>0 else (-6.2,-2.0)
            solid_rail(r,(x0,-28.16,15),(x1,-28.04,16.05))
        r.lamp((s*3,-28.8,16.4),WAX,7)
    # Solid transverse stone vault ribs replace the huge overhead cutout lace
    # panels (Piece 176), eliminating 4,800+ cutout pixels at goal 222.
    for y in (-18,2,22):
        with r.piece(origin=(0,y,21.0)):
            r.box((-7.8,y-.38,20.55),(7.8,y+.38,22.0),'lime_trim',density=28,lux=4)
    for y in (-17,3,22):
        r.lamp((0,y,17.5),(.9,1.6,4),18)
        r.lamp((0,y,3),(.52,.91,2.4),13)
    for s in (-1,1):
        for y in (-18,2,22):
            r.lamp((s*6.35,y,7),(1.7,.8,.26),12)
    r.lamp((0,27,10),(1.8,3,7),22)


# Opening side in world degrees, and kind of lock.
# The library bolt in particular keeps the lower bypass out of the shelf walk.
GATES = {
    'ShaftGate': (0,2), 'WestBolt': (180,2), 'Catalogue': (0,2),
    'EastBolt': (0,2), 'ClockBolt': (180,2), 'NorthBolt': (0,2),
    'Screen': (-90,1), 'Sanctum': (-90,1), 'Lead': (-90,1),
}
GATE_NO = {name:i for i,name in enumerate(GATES)}


# Raise the leaf clear of the whole portal. The illustrated south face runs
# from u=0 at the left jamb and v=0 at the lintel to 128 at the opposite edge.
def gates(r):
    for name,x,y,z,depth,across in PASSAGES:
        if name not in GATES:
            continue
        yaw,lock = GATES[name]
        w,h = (6,6) if name in ('Screen','Sanctum','Lead') else (3,3.25)
        art = 'door_seal' if name=='Lead' else 'door_order'
        with r.at((x,y,z),-90 if across else 0):
            with r.piece(name,(0,-.25,h/2),moves=True):
                r.box((-w/2,-.38,0),(w/2,-.12,h),art,
                      density=(128/w,128/h),offset=(64,0),lux=1)
            if name == 'Screen':
                # Only the nave owns the moving leaf. Give the choir a
                # matching painted back for when it hides the whole nave.
                with r.piece('ScreenBack',(0,.12,h/2),moves=True,hidden=True):
                    panel(r,(0,.12,h/2),w,h,art,180,lux=1)
        r.thing('door',(x,y,z),yaw,GATE_NO[name],0,lock,3 if w==6 else 1,
                name=name)


# Paired lamp and flame rail. A controlling name reserves a light style.
def votive(r,at,yaw=0,w=3,name=None):
    with r.at(at,yaw):
        count = max(1,round(w/3))
        if name:
            bank(r,name,(0,0,.65),w,1.3,count=count)
        else:
            panel(r,(0,0,.65),w,1.3,'votive_row',flags=CLEAR|BOTH,repeats=count)
        r.lamp((0,-1,1.45),WAX,9,style='own' if name else 1,name=name)
        if name:
            r.thing('lamp',(0,-.3,0),-90,0,1,3,name=name)


# Each little bed is kept distinct from the wall lights by a green nightlight.
def bed(r,n,at,yaw):
    with r.at(at,yaw):
        r.thing('bed',(0,0,0),0,n,1,name=f'Rest{n}')
        r.lamp((0,1,1),(.29,1.1,.76),4)


# A gilded panel of figures is lit from below in each bay of the vestibule.
def thresholds(r):
    gates(r)
    bed(r,1,(7,-56,15),180)
    r.thing('beast',(1,-51,15),-95,18,name='Verger')
    r.thing('figure',(-1.2,-51.4,15),-65,name='broom')
    r.thing('figure',(-2.1,-52.2,15),20,name='bucket')
    r.thing('title',(0,-54,15),name='Halls')
    r.thing('start',(-19,-54,15),0,3,name='FromShaft')
    r.thing('exit',(-21,-54,15),180,1,3,120,name='ToShaft')
    r.thing('exit',(0,-59,15),-90,2,1,110,name='ToMine')
    panel(r,(0,-59.9,17),4,4,'door_mine',180)
    panel(r,(-21.9,-54,17),4,4,'gate_iron',90,CLEAR)
    # Frame the three vestibule ways differently: timber for the mine, iron-bound
    # stone for the shaft, gilt limestone toward the nave.
    with r.piece(origin=(0,-54,19)):
        portal_frame(r,(0,-60,15),4,4,180,mat='timber',key='iron_plate',thick=.48,depth=.44)
        portal_frame(r,(-9,-54,15),3,3.25,90,mat='lime_worn',key='iron_plate',thick=.4,depth=.34)
        portal_frame(r,(0,-48,15),3,3.25,0,mat='lime_trim',thick=.28,depth=.26)
        mat_floor(r,(0,-54,15.03),3.2,10.6,'floor_mosaic',density=44)
        for y in (-57.5,-50.5):
            pilaster(r,(-9,y,15),8,90,mat='lime_trim')
            pilaster(r,(9,y,15),8,-90,mat='lime_trim')
        for x in (-6.2,6.2):
            pilaster(r,(x,-60,15),8,180,mat='lime_trim')
        for y in (-57.5,-50.5):
            ceiling_rib(r,(0,y,23),18,0,mat='lime_trim',w=.46,drop=.5)
        strip(r,(8.92,-54,18.9),11.6,1.0,'lime_trim_2',-90,density=32)
        strip(r,(-8.92,-54,18.9),11.6,1.0,'lime_trim_2',90,density=32)
        strip(r,(0,-59.92,19.9),17.6,1.0,'lime_trim_2',180,density=32)
        for s in (-1,1):
            panel(r,(s*5.5,-59.88,17.1),2.2,3.4,'choir_cloth',180,CLEAR)
        panel(r,(8.88,-54,16.8),2.2,3.2,'choir_cloth',-90,CLEAR)
        cord(r,(0,-53.5,23),2.1)
    r.thing('figure',(0,-53.5,19.7),0,0,-1,115,name='chandelier')
    r.lamp((0,-53.5,19.6),(1.6,.86,.3),8)
    r.thing('figure',(-5.5,-58.6,15),90,name='bench')
    r.thing('figure',(7.9,-52.2,15),0,name='bench')
    r.thing('figure',(-6.6,-50.5,15),-45,name='lectern')
    r.thing('figure',(-7.8,-50.8,15),0,name='tablet')
    # Shaft gatehouse: heavy stone lock, iron header, watcher's registry and draft.
    with r.piece(origin=(-17,-54,18)):
        portal_frame(r,(-22,-54,15),4,4,90,mat='lime_worn',key='iron_plate',thick=.52,depth=.5)
        portal_frame(r,(-12,-54,15),3,3.25,-90,mat='lime_trim',thick=.38,depth=.34)
        mat_floor(r,(-17,-54,15.03),8.8,3.2,'floor_chequer',density=44)
        for x in (-19.6,-14.4):
            pilaster(r,(x,-49,15),6,0,mat='lime_worn',w=.46,depth=.3)
            pilaster(r,(x,-59,15),6,180,mat='lime_worn',w=.46,depth=.3)
            ceiling_rib(r,(x,-54,21),10,90,mat='lime_worn',w=.44,drop=.48)
        strip(r,(-17,-58.92,18.7),9.6,.95,'lime_trim_3',180,density=34)
        strip(r,(-17,-49.08,18.7),9.6,.95,'lime_trim_3',0,density=34)
        panel(r,(-17,-58.88,16.8),2.4,3.4,'choir_cloth',180,CLEAR)
        r.box((-19,-58.9,15),(-14.6,-58.2,15.85),'lime_trim',density=32,lux=2)
        cord(r,(-17,-54,21),1.7)
    for y in (-56.4,-51.6):
        links(r,(-21.3,y,21),5.8)
    r.thing('figure',(-17,-54,18.2),0,1,-1,name='censer')
    r.thing('figure',(-16.8,-57.5,15),90,name='bench')
    r.thing('figure',(-14.3,-57.4,15),135,name='lectern')
    r.thing('figure',(-19.5,-57.6,15),90,name='tablet')
    r.thing('figure',(-16.2,-58.5,15.85),20,name='book')
    r.thing('figure',(-17.8,-58.5,15.85),-15,name='cup')
    r.lamp((-13.4,-54,17.8),(1.5,.8,.28),7)
    r.lamp((-20.3,-54,17),MINT,8)
    votive(r,(-17,-49.35,15))
    # Give the timber and bronze exits different edges against the blue porch.
    r.lamp((1.3,-58.1,16.9),(1.14,.47,.12),5)
    r.lamp((-2,-56,18),(.21,.56,2.46),8)
    r.lamp((-10.6,-54.8,17.5),(.39,.78,2.62),6)
    for s in (-1,1):
        with r.piece(origin=(s*5,-49,18)):
            r.box((s*5-3,-48.7,15),(s*5+3,-48,22.9),'lime_trim_2',density=(27,12),lux=2)
            panel(r,(s*5,-48.76,19.5),2.7,6,'choir_cloth',flags=CLEAR)
        votive(r,(s*5,-49.2,15),w=5,name='PorchEast' if s>0 else 'PorchWest')
        r.lamp((s*3,-51,20.7),(.57,1.5,3.1),10)
        r.prism(ring((s*3,-53),.6,8),15,23,'column_shaft',detail=True,lux=1)
    panel(r,(0,-48.15,20.6),4.6,4.6,'rose_window',flags=CLEAR|GLOW)
    r.lamp((0,-51.6,16.9),WAX,8)
    r.thing('sign',(-3,-48.91,17.3),-90,14,165,0,name='Greeting')
    for i in range(4):
        z = 5*i
        s = -1 if i%2==0 else 1
        votive(r,(s*7.5,-34.25,z),w=2.6)
        r.lamp((-s*7,-40,z+2.4),MOON,9)
        r.lamp((s*4,-41,z+2),WAX,8)
        if i:
            panel(r,(0,-31.8,z+3.9),10.5,1.1,'lime_trim_2',180,repeats=3,lux=4)
        else:
            # Only half a metre of fascia remains below the first landing.
            r.poly([(5.5,-31.8,5),(-5.5,-31.8,5),(-5.5,-31.8,4.5),(5.5,-31.8,4.5)],
                   'lime_trim_2',density=32,lux=2)
        r.lamp((0,-30,z+2),(.35,.85,1.94),9)
    # Dress the four-storey stairwell with continuous corner piers, storey friezes,
    # solid low stone parapets on drop edges (occluding behind and preventing falls),
    # and a distinct floor landmark plus step-foot light on every flight.
    with r.piece(origin=(0,-40,10)):
        for y in (-44,-37):
            pilaster(r,(-9,y,0),20,90,mat='lime_trim',w=.52,depth=.3)
            pilaster(r,(9,y,0),20,-90,mat='lime_trim',w=.52,depth=.3)
            ceiling_rib(r,(0,y,20),18,0,mat='lime_trim',w=.48,drop=.5)
        for i in range(4):
            z = 5*i
            fmat = 'lime_trim_3' if i==0 else 'lime_trim_2'
            strip(r,(8.92,-40,z+3.9),11.4,.95,fmat,-90,density=34)
            strip(r,(-8.92,-40,z+3.9),11.4,.95,fmat,90,density=34)
            for sx in (-1,1):
                strip(r,(sx*5.5,-34.08,z+3.9),6.2,.95,fmat,0,density=34)
        # Distinct floor inlays and wall cues so each landing is recognisable at once:
        # ground = mint mosaic + font; floor 1 = warm carpet + bench; floor 2 = chequer + books.
        panel(r,(-8.9,-40.5,12.2),3.4,3.4,'book_spines',90,repeats=2)
        panel(r,(8.9,-40.5,7.3),2.4,4.0,'choir_cloth',-90,CLEAR)
        panel(r,(-8.9,-40.5,2.3),2.4,4.0,'choir_cloth',90,CLEAR)
        panel(r,(8.9,-40.5,17.3),2.4,4.0,'choir_cloth',-90,CLEAR)
        mat_floor(r,(0,-35.5,5.03),9.0,2.4,'carpet',density=44)
        mat_floor(r,(0,-35.5,10.03),9.0,2.4,'floor_chequer',density=44)
        # Solid low stone parapets along the top bridge and open north-landing drops
        # prevent accidental plunges and occlude the shaft behind goal 222.
        for x in (-1.94,1.0):
            r.box((x,-44,15),(x+.16,-37,15.88),'lime_trim',density=32,lux=2)
        r.box((-6,-37.14,15),(-1.94,-36.98,15.88),'lime_trim',density=32,lux=2)
        r.box((1.16,-37.14,15),(6,-36.98,15.88),'lime_trim',density=32,lux=2)
        r.box((-6,-37.14,5),(6,-36.98,5.88),'lime_trim',density=32,lux=2)
        r.box((-2.25,-37.14,10),(6,-36.98,10.88),'lime_trim',density=32,lux=2)
        # Gilt-capped stone newel posts marking the foot of all three ascending flights.
        for nx,ny,nz in ((-6.2,-40.25,0),(6.2,-40.25,5),(-2.45,-40.25,10)):
            r.box((nx-.22,ny-.22,nz),(nx+.22,ny+.22,nz+1.25),'lime_trim',density=32,lux=2)
            r.box((nx-.26,ny-.26,nz+1.25),(nx+.26,ny+.26,nz+1.42),'gold_leaf',density=32,lux=2)
        # Undercroft south alcove at ground level beneath the first flight.
        r.box((-3.2,-46,0),(3.2,-45.2,.45),'lime_trim',density=32,lux=2)
        strip(r,(0,-45.92,3.9),17.4,.95,'lime_trim_3',180,density=34)
        portal_frame(r,(0,-46,15),3,3.25,180,mat='lime_trim',thick=.34,depth=.28)
        mat_floor(r,(0,-40,.03),5.4,5.4,'floor_mosaic',density=44)
        cord(r,(0,-40.5,20),1.8)
        cord(r,(-4,-35.5,14.6),1.6)
        cord(r,(4,-35.5,9.6),1.6)
        cord(r,(0,-35.5,4.6),1.4)
    r.thing('figure',(0,-40.5,17.0),0,0,-1,110,name='chandelier')
    r.thing('figure',(-4,-35.5,11.9),0,1,-1,name='censer')
    r.thing('figure',(4,-35.5,6.9),0,1,-1,name='censer')
    r.thing('figure',(0,-35.5,2.1),0,1,-1,name='censer')
    r.thing('figure',(0,-45.0,.45),90,name='font')
    r.thing('figure',(-2.6,-45.2,.45),90,name='tablet')
    r.thing('figure',(2.6,-45.2,.45),90,name='tablet')
    r.thing('figure',(-7.7,-42.5,5),0,name='bench')
    r.thing('figure',(-7.7,-40.8,5),0,name='table')
    r.thing('figure',(-7.7,-40.8,5.82),0,name='teapot')
    r.thing('figure',(7.7,-42.5,10),180,name='lectern')
    r.thing('figure',(7.8,-41.0,10),180,name='tablet')
    # Warm step-foot pools so the lowest step of every flight reads immediately.
    r.lamp((-6.2,-38.5,1.4),(2.4,1.35,.42),6)
    r.lamp((6.2,-42.0,6.4),(2.4,1.35,.42),6)
    r.lamp((-2.6,-38.5,11.4),(2.4,1.35,.42),6)
    for s in (-1,1):
        panel(r,(s*4.2,-45.8,9),3,17,'choir_cloth',180,CLEAR|BOTH)
    r.lamp((0,-43,16.7),WAX,10)
    r.lamp((0,-44.5,1.8),(1.55,.85,.3),7)
    r.lamp((0,-42,1.6),MINT,8)
    for z in (1.7,6.7,11.7):
        r.lamp((1,-35.5,z),(.18,.62,1.98),6)


# Trestles occupy only the ends, so the centre stays open under a long board.
def bench(r,at,length,yaw=0,width=1.25):
    with r.at(at,yaw), r.piece(origin=(0,0,.5)):
        w = length/2
        d = width/2
        r.box((-w,-d,.68),(w,d,.9),'planks',density=36,lux=1.7)
        for s in (-1,1):
            x = s*(w-.4)
            r.box((x-.13,-d+.1,0),(x+.13,d-.1,.68),'wood_dark',density=32,lux=2)


# A narrow ladder on the front of a case, with space to step off at its head.
def ladder(r,name,at,h,yaw=0):
    with r.at(at,yaw), r.piece(origin=(0,0,h/2)):
        for s in (-1,1):
            r.box((s*.5-.055,-.22,0),(s*.5+.055,-.09,h+.35),'timber',lux=1)
        for i in range(round(h/.45)):
            z = .25+i*.45
            r.box((-.5,-.18,z),(.5,-.12,z+.07),'gold_leaf',lux=1)
        r.thing('climb',(0,-.24,0),-90,60,round(h*100),name=name)


# Five desks are spread out along the walk. The first scribe can be watched
# alone from the threshold, with no straight shot from the later writing bays.
def desk(r,n,x,y,yaw,sign):
    with r.at((x,y,10),yaw):
        bench(r,(0,0,0),3.2)
        r.thing('figure',(.48,0,.9),-86,name='book')
        r.thing('beast',(0,1.45,0),-90,11,0,sign+1,100,1,1,
                name=f'Writer{n}')
        r.thing('lamp',(-1.1,0,.9),0,2,1,0,name=f'Desk{n}')
        r.lamp((-1.1,0,1.6),WAX,8,style='own',name=f'Desk{n}')


# The reader must get above the shelves. The cases at either side are taller
# than the walk and guide the sightline towards the glass above its far door.
def west(r):
    bed(r,2,(-18,-25,10),90)
    desk(r,1,-26,-20,90,0)
    desk(r,2,-30,-5,0,4)
    desk(r,3,-45,1,-90,6)
    desk(r,4,-46,16,180,2)
    desk(r,5,-31,21,-90,0)
    r.thing('logic',(-30,18,10),0,5,1,name='Lessons',target='WestReply')
    r.thing('sign',(-33.8,-20,12.6),0,0,210,0,name='FirstLight')
    r.thing('hint',(-20,-20,10),0,1,225,name='AnswerHint')
    for y in (-25,-13):
        r.block((-33.9,y-1.6,10),(-32,y+1.6,16.75),'slate_shelf',density=48,lux=1.25)
        r.prism(ring((-22,y),.63,6),10,18,'column_shaft',detail=True,lux=1)
    panel(r,(-33.92,-20,14),5.6,7.9,'lime_trim_2',90,repeats=2)
    for y in (-23,-17):
        panel(r,(-32.4,y,14.5),1.8,6.6,'choir_cloth',90,CLEAR)
    votive(r,(-33.45,-20,10),90,4)
    votive(r,(-25,-26.5,10),180)
    r.lamp((-29,-16,14),(.87,1.14,2.6),10)
    r.lamp((-26,-23,13),WAX,8)
    panel(r,(-26,-11.2,15.6),4.4,4.4,'rose_window',flags=CLEAR|GLOW)
    r.lamp((-26,-13.5,14.5),(.32,.94,3.2),13)
    panel(r,(-26,-26.8,14),3,7,'choir_cloth',180,CLEAR)
    r.lamp((-19,-20,12),(.4,.65,1.4),9)
    r.thing('area',(-28,-13,10),0,150,150,210,0,name='DeskPass',target='FirstReply')
    # Dress Lesson as a novice schoolroom: framed thresholds, bay frieze, ceiling
    # ribs, study shelves on the east wall, and perimeter novice benches.
    with r.piece(origin=(-25,-19,14)):
        portal_frame(r,(-16,-20,10),3,3.25,-90,mat='lime_trim',thick=.36,depth=.3)
        portal_frame(r,(-26,-11,10),3,3.25,0,mat='lime_trim',key='gold_leaf',thick=.38,depth=.32)
        mat_floor(r,(-26,-20,10.03),5.4,5.4,'floor_mosaic',density=44)
        for y in (-24,-16):
            pilaster(r,(-16,y,10),8,-90,mat='lime_trim',w=.48,depth=.3)
        for x in (-30,-20):
            pilaster(r,(x,-11,10),8,0,mat='lime_trim',w=.48,depth=.3)
            pilaster(r,(x,-27,10),8,180,mat='lime_trim',w=.48,depth=.3)
        for x in (-29,-22):
            ceiling_rib(r,(x,-19,18),16,90,mat='lime_trim',w=.46,drop=.5)
        strip(r,(-16.08,-19,13.7),15.4,.95,'lime_trim_2',-90,density=34)
        strip(r,(-25,-11.08,13.7),17.4,.95,'lime_trim_2',0,density=34)
        strip(r,(-25,-26.92,13.7),17.4,.95,'lime_trim_2',180,density=34)
        r.box((-17.2,-15.8,10),(-16,-12.2,15.6),'book_spines',density=44,lux=1.5)
        r.box((-20.4,-12.2,10),(-17.4,-11,14.8),'slate_shelf',density=44,lux=1.5)
        cord(r,(-25.5,-20,18),2.0)
    r.thing('figure',(-25.5,-20,14.8),0,0,-1,110,name='chandelier')
    r.lamp((-25.5,-20,14.6),(1.65,.92,.35),8)
    r.thing('figure',(-21,-24.6,10),90,name='bench')
    r.thing('figure',(-19.6,-14.0,10),0,name='bench')
    r.thing('figure',(-21,-23.6,10),90,name='lectern')
    r.thing('figure',(-31.2,-23.4,10),45,name='tablet')
    r.thing('figure',(-31.2,-15.8,10),-45,name='tablet')
    # Thick banks of writing tablets leave a turning aisle at the west wall.
    for x,y,w,d,h in [(-36,-7,2,5,9),(-36,4,2,6,11),(-32,4,4,2,7),
                      (-29,1,2,8,8),(-19,-8,3,5,10),(-19,0,3,10,11)]:
        with r.piece(origin=(x+w/2,y+d/2,10+h/2)):
            r.box((x,y,10),(x+w,y+d,10+h),'slate_shelf',density=40,lux=1.6)
            r.box((x-.12,y-.12,10+h),(x+w+.12,y+d+.12,10.26+h),'wood_dark',lux=1)
    # Stacks: overhead timber tie-beams, wall friezes, framed doors, and a fallen
    # chandelier in the west bay with its snapped chain dangling from the vault.
    with r.piece(origin=(-26,1,16)):
        portal_frame(r,(-26,-8,10),3,3.25,180,mat='lime_trim',thick=.36,depth=.3)
        portal_frame(r,(-36,1,10),3,3.25,90,mat='wood_dark',thick=.38,depth=.34)
        for y in (-4,2,7):
            ceiling_rib(r,(-26,y,22),20,0,mat='timber',w=.44,drop=.55)
        strip(r,(-35.92,1,13.7),17.4,.95,'lime_trim_2',90,density=34)
        strip(r,(-16.08,1,13.7),17.4,.95,'lime_trim_2',-90,density=34)
        strip(r,(-26,-7.92,13.7),19.4,.95,'lime_trim_2',180,density=34)
        strip(r,(-26,9.92,13.7),19.4,.95,'lime_trim_2',0,density=34)
        cord(r,(-30.5,2.2,22),6.2)
        r.prism(ring((-30.5,2.2),.56,6),10,10.14,'gold_leaf',density=48,lux=1.4)
        r.beam((-30.9,1.9,10.14),(-30.1,2.5,10.52),.09,mat='gold_leaf')
    r.thing('figure',(-30.5,2.2,10.15),35,0,0,115,name='chandelier')
    r.thing('figure',(-29.7,1.7,10),120,name='book')
    r.thing('figure',(-31.2,2.7,10),-40,name='book')
    r.thing('figure',(-31.6,1.2,10),20,name='tablet')
    r.lamp((-30.5,2.2,10.9),(1.45,.72,.22),5)
    ladder(r,'CaseLadder',(-28,.91,10),8.26)
    r.thing('hint',(-23,-6.85,10),0,2,160,name='ShelfHint')
    panel(r,(-23,9.85,19.65),4.3,4.3,'rose_window',flags=CLEAR|GLOW)
    r.lamp((-23,7,18.6),(.44,1.17,4.1),17)
    r.lamp((-22,-4,15.7),(2.9,1.43,.45),12)
    r.lamp((-33,1,13),MOON,10)
    for x,y in ((-26,-3),(-20,5),(-31,8)):
        panel(r,(x,y,18),2,7,'choir_cloth',flags=CLEAR|BOTH)
        r.lamp((x,y-.8,14.3),WAX,8)
    # A shut end of the bindery, large enough to hide a small reading room.
    for y in (-7,2):
        r.block((-49,y,10),(-48,y+5,16),'book_spines',density=48,lux=1)
    with r.piece('Spine',(-48.5,0,12),moves=True):
        r.box((-49,-2,10),(-48,2,16),'lime_worn',lux=1)
        panel(r,(-47.96,0,12),3,3,'web',-90,CLEAR)
    r.thing('crack',(-47.9,0,10),0,0,name='Spine')
    # Bindery workshop: timber rafters, wainscot dado, framed south book wall,
    # standing book-press in the northeast corner, and a pasting bench.
    with r.piece(origin=(-43.5,0,13)):
        portal_frame(r,(-39,1,10),3,3.25,-90,mat='wood_dark',thick=.36,depth=.3)
        portal_frame(r,(-46,7,10),3,3.25,0,mat='wood_dark',thick=.36,depth=.3)
        mat_floor(r,(-43.5,1,10.03),6.8,3.2,'carpet',density=44)
        for x in (-46.2,-43.2,-40.2):
            ceiling_rib(r,(x,0,16),14,90,mat='timber',w=.36,drop=.42)
        for y in (-4,4.5):
            pilaster(r,(-39,y,10),6,-90,mat='timber',w=.36,depth=.24)
        strip(r,(-39.06,0,10.6),13.4,1.2,'wainscot',-90,density=44)
        strip(r,(-43.5,6.94,10.6),8.6,1.2,'wainscot',0,density=44)
        # Frame the south bookcase panel with real timber stiles and cornice.
        for x in (-48.2,-44.0,-39.8):
            r.box((x-.18,-7,10),(x+.18,-6.6,15.7),'wood_dark',density=32,lux=2)
        r.box((-48.4,-7,15.4),(-39.6,-6.5,15.85),'wood_dark',density=32,lux=2)
        # Standing wooden book-press in the northeast corner.
        r.box((-42.1,4.9,10),(-40.1,6.1,10.85),'wood_dark',density=36,lux=1.6)
        for x in (-41.9,-40.3):
            r.box((x-.1,5.4,10.85),(x+.1,5.6,13.0),'timber',density=36,lux=1.6)
        r.box((-42.2,5.3,12.6),(-40.0,5.7,13.0),'wood_dark',density=36,lux=1.6)
        r.box((-41.6,5.2,11.35),(-40.6,5.8,11.75),'book_spines',density=48,lux=1.4)
        cord(r,(-43.2,-1.8,16),1.6)
    bench(r,(-41.3,-5.4,10),2.8,0,1.1)
    r.thing('figure',(-42.1,-5.4,10.9),0,name='bucket')
    r.thing('figure',(-40.7,-5.2,10.9),0,name='bowl')
    r.thing('figure',(-41.2,-5.6,10.9),25,name='book')
    r.thing('figure',(-41.3,-4.1,10),90,name='chair')
    r.thing('figure',(-41.1,5.5,10.85),15,name='book')
    r.thing('figure',(-40.2,3.4,10),180,name='tablet')
    r.thing('figure',(-43.2,-1.8,13.3),0,1,-1,name='censer')
    r.lamp((-41.2,4.8,12.4),(1.5,.85,.32),6)
    # Secret walled-up reading hermitage behind the cracked Spine wall.
    with r.piece(origin=(-50.5,0,13)):
        for y in (-4,0,4):
            ceiling_rib(r,(-50.5,y,16),3,0,mat='lime_worn',w=.36,drop=.4)
        strip(r,(-51.92,0,13.4),13.4,.95,'lime_trim_2',90,density=34)
        panel(r,(-50.5,6.88,12.8),2.2,4.4,'choir_cloth',0,CLEAR)
        panel(r,(-50.5,-6.88,12.8),2.2,4.4,'choir_cloth',180,CLEAR)
        mat_floor(r,(-50.5,2.5,10.03),2.2,4.2,'carpet',density=44)
    r.thing('figure',(-50.5,4.8,10),0,name='table')
    r.thing('figure',(-50.6,4.7,10.82),30,name='book')
    r.thing('figure',(-50.1,4.9,10.82),0,name='cup')
    r.thing('figure',(-50.5,3.5,10),90,name='chair')
    r.thing('figure',(-50.5,-5.6,10),90,name='tablet')
    r.lamp((-50.5,4.4,12.2),(1.35,.72,.26),5)
    r.lamp((-50.4,0,11.4),MINT,6)
    votive(r,(-42,6.7,10))
    panel(r,(-44,-6.85,13),9,5,'book_spines',180,repeats=4)
    r.lamp((-42,-4,13),MOON,8)
    r.lamp((-46.7,.6,13.2),(.13,.73,1.28),5)
    r.lamp((-45.3,20,14.8),(.16,.46,1.64),6)
    for x in (-51,-41):
        r.block((x,13,10),(x+1,17,15.9),'book_spines',lux=1)
        r.block((x,21,10),(x+1,24,15.9),'slate_shelf',lux=1)
    # Index: tabernacle surround for the dark-reading slate, timber joists,
    # wainscot walls, and quiet seating on the west side (no light near the slate).
    with r.piece(origin=(-45.5,18,13)):
        portal_frame(r,(-46,12,10),3,3.25,180,mat='wood_dark',thick=.36,depth=.3)
        portal_frame(r,(-39,19,10),3,3.25,-90,mat='wood_dark',key='gold_leaf',thick=.36,depth=.3)
        mat_floor(r,(-46,20.2,10.03),3.4,4.8,'floor_mosaic',density=44)
        for y in (15,18.5,22):
            ceiling_rib(r,(-45.5,y,16),13,0,mat='timber',w=.38,drop=.42)
        # Carved shrine framing the dark-reading slate at (-46, 23.87, 13).
        for x in (-48.35,-43.65):
            r.box((x-.24,23.58,10),(x+.24,24,15.4),'wood_dark',density=32,lux=2)
        r.box((-48.6,23.5,15.05),(-43.4,24,15.55),'wood_dark',density=32,lux=2)
        r.box((-48.2,23.3,10),(-43.8,24,10.35),'lime_trim',density=32,lux=2)
        strip(r,(-51.92,18,10.6),11.4,1.2,'wainscot',90,density=44)
        strip(r,(-39.08,18,10.6),11.4,1.2,'wainscot',-90,density=44)
        strip(r,(-45.5,12.08,10.6),12.4,1.2,'wainscot',180,density=44)
        strip(r,(-51.92,18,13.6),11.4,.95,'lime_trim_2',90,density=34)
        panel(r,(-51.86,19,12.8),2.4,4.2,'choir_cloth',90,CLEAR)
    r.thing('figure',(-49.6,20.6,10),90,name='bench')
    r.thing('figure',(-51.2,18.4,10),0,name='tablet')
    r.thing('figure',(-51.2,19.6,10),0,name='tablet')
    r.thing('figure',(-49.6,13.4,10),45,name='bench')
    panel(r,(-46,23.87,13),4,4,'slate_floor')
    with r.piece('Reading',(-46,23.7,13),hidden=True):
        panel(r,(-46,23.72,13),4,4,'sign_light',flags=GLOW|CLEAR)
    r.thing('lamp',(-46,22.8,10),0,2,1,0,name='IndexCandles',target='ReadSlate')
    r.lamp((-46,22,11.38),WAX,8,style='own',name='IndexCandles')
    r.lamp((-50,19,12),MINT,7)
    r.thing('figure',(-44,22,10),180,name='lectern')
    r.thing('area',(-46,22,10),0,180,125,180,1,name='DarkReading',target='ReadSlate')
    # The upper landing runs round to a shorter gallery facing the library.
    r.block((-35,13,13.5),(-27,16,14),'planks',lux=1)
    for x in (-34,-28,-19):
        r.block((x,24.5,10),(x+2,27,19.8),'book_spines',density=44,lux=1.45)
        panel(r,(x+1,24.4,17),1.6,5,'choir_cloth',flags=CLEAR)
    for x in (-32,-27):
        r.prism(ring((x,15),.5,6),10,13.5,'column_shaft',detail=True,lux=1)
    # Library: high balcony balusters, framed doors, tall east bookcases,
    # ceiling ribs, twin chandeliers framing the rose window, and an under-deck study.
    with r.piece(origin=(-26,20,15)):
        portal_frame(r,(-36,19,10),3,3.25,90,mat='lime_trim',key='gold_leaf',thick=.36,depth=.3)
        portal_frame(r,(-16,20,10),3,3.25,-90,mat='lime_trim',key='gold_leaf',thick=.36,depth=.3)
        mat_floor(r,(-26,19.6,10.03),11.5,3.0,'carpet',density=44)
        panel(r,(-29.8,15.94,14.55),10.4,1.1,'balusters',0,CLEAR|BOTH,repeats=6)
        panel(r,(-20.2,15.94,14.55),2.4,1.1,'balusters',0,CLEAR|BOTH,repeats=2)
        solid_rail(r,(-35.0,15.88,14),(-24.6,16.0,15.05))
        solid_rail(r,(-21.4,15.88,14),(-19.0,16.0,15.05))
        for x in (-30,-20):
            ceiling_rib(r,(x,20,20),14,90,mat='lime_trim',w=.46,drop=.52)
        for y in (14.4,22.8):
            r.box((-17.4,y,10),(-16,y+3.2,17.4),'book_spines',density=44,lux=1.5)
        strip(r,(-16.08,20,13.7),13.4,.95,'lime_trim_2',-90,density=34)
        strip(r,(-35.92,20,13.7),13.4,.95,'lime_trim_2',90,density=34)
        strip(r,(-26,13.08,13.1),19.4,.95,'lime_trim_2',180,density=34)
        for x in (-30.5,-19.2):
            cord(r,(x,20.5,20),2.4)
    for x in (-30.5,-19.2):
        r.thing('figure',(x,20.5,16.4),0,0,-1,110,name='chandelier')
    r.thing('figure',(-31.8,14.4,10),0,name='table')
    r.thing('figure',(-32.1,14.3,10.82),15,name='book')
    r.thing('figure',(-31.4,14.5,10.82),-20,name='cup')
    r.thing('figure',(-30.5,14.4,10),180,name='chair')
    r.thing('figure',(-19.6,14.8,10),-90,name='lectern')
    r.thing('figure',(-18.4,14.6,10),180,name='tablet')
    r.lamp((-31.8,14.4,12.4),(1.55,.88,.32),6)
    votive(r,(-31,15.85,14),180,5)
    votive(r,(-22.5,26.55,10),w=5)
    panel(r,(-23,26.82,16.4),6,6,'rose_window',flags=CLEAR|GLOW)
    r.lamp((-23,23,16),(.59,1.25,4.1),14)
    r.lamp((-32,17,13),MOON,10)
    r.lamp((-27,17.6,12),(.29,.85,2.55),7)
    r.lamp((-34.7,19.4,12),(1.66,.65,.15),5)
    r.lamp((-17.7,20,12),WAX,9)
    r.thing('logic',(-20,20,10),0,2,1,name='WestReply',target='Answer1')


# A plank frame with a short stone pillow, flung across the service passage.
def bunk(r,x,y,z,yaw):
    with r.at((x,y,z),yaw):
        r.box((-1.23,-.59,0),(1.23,.59,.35),
              {'wall':'planks','floor':'blanket'},density=58,lux=1.1)
        r.box((.65,-.52,.35),(1.16,.52,.53),'lime_worn',density=44,lux=1.4)


# A horizontal tile spans the whole board in v and repeats along its length.
def inset(r,at,w,d,mat,repeats=1):
    with r.at(at):
        r.poly([(-w/2,d/2,0),(w/2,d/2,0),(w/2,-d/2,0),(-w/2,-d/2,0)],
               mat,density=(128*repeats/w,128/d),offset=(64*repeats,64),lux=1.3)


# The rail behind the benches and the fallen cloth occupy the far side of
# the hall. Leave the near side free all the way from the pantry to the bolt.
def refectory(r):
    bench(r,(32,22,5),30.5,width=2.4)
    inset(r,(32,22,5.94),30.5,2.4,'table_places',30)
    for x in (21,28.33,35.67,43):
        with r.piece(origin=(x,22,7)):
            r.box((x-.14,12,13.3),(x+.14,28,14),'timber',density=30,lux=2)
            r.box((x-.25,21.35,5),(x+.25,22.65,5.68),'wood_dark',lux=1)
            for y in (19.95,24.05):
                r.box((x-3.45,y-.24,5),(x+3.45,y+.24,5.48),'wood_dark',density=32,lux=2)
            panel(r,(x,27.7,10),2,7,'choir_cloth',flags=CLEAR)
        votive(r,(x,27.4,5),w=5)
        r.lamp((x,21,7.2),(2.1,1.12,.47),8,style=1)
        r.thing('figure',(x,22,5.94),name='candlestick')
        r.prism(ring((x,16),.46,6),5,13.3,'column_shaft',detail=True,lux=1)
    panel(r,(47.8,20,10),6.5,6.5,'rose_window',-90,CLEAR|GLOW)
    # Dress the 32m south wall with rhythmic piers, frieze, and indigo hangings,
    # frame the three thresholds, and hang three chandeliers down the board.
    with r.piece(origin=(32,18,9)):
        portal_frame(r,(27,12,5),3,3.25,180,mat='lime_trim',thick=.36,depth=.3)
        portal_frame(r,(42,12,5),3,3.25,180,mat='lime_trim',thick=.36,depth=.3)
        portal_frame(r,(16,20,5),3,3.25,90,mat='lime_trim',key='gold_leaf',thick=.38,depth=.32)
        mat_floor(r,(18.6,16,5.03),3.4,3.8,'floor_mosaic',density=44)
        mat_floor(r,(29,15.5,5.03),16,2.4,'carpet',density=44)
        for x in (21,28.33,35.67,43):
            pilaster(r,(x,12,5),9,180,mat='lime_trim',w=.5,depth=.32)
        strip(r,(32,12.08,8.9),31.4,.95,'lime_trim_2',180,density=34)
        strip(r,(16.08,20,8.9),15.4,.95,'lime_trim_2',90,density=34)
        for x in (23.6,32.0,38.4):
            panel(r,(x,12.12,7.1),2.0,3.8,'choir_cloth',180,CLEAR)
        # Carved slate tabernacle framing EastReply cleanly on the west wall.
        for y in (14.2,17.8):
            r.box((16,y-.22,5),(16.38,y+.22,8.55),'wood_dark',density=32,lux=2)
        r.box((16,13.95,8.35),(16.42,18.05,8.72),'wood_dark',density=32,lux=2)
        r.box((16,14.0,5),(16.42,18.0,5.32),'lime_trim',density=32,lux=2)
        r.box((16,14.2,5.32),(16.32,17.8,5.46),'gold_leaf',density=32,lux=2)
        r.box((16,14.2,8.22),(16.32,17.8,8.36),'gold_leaf',density=32,lux=2)
        panel(r,(16.08,16,6.85),3.2,2.8,'slate_floor',90)
        for x in (24.67,32.0,39.33):
            cord(r,(x,22,14),2.2)
    for x in (24.67,32.0,39.33):
        r.thing('figure',(x,22,10.6),0,0,-1,115,name='chandelier')
    r.thing('figure',(17.8,22.0,5.94),20,name='teapot')
    r.thing('figure',(18.4,21.5,5.94),0,name='cup')
    r.thing('figure',(45.8,22.0,5.94),-35,name='teapot')
    r.lamp((44,19,9),(.51,1.35,3.6),15)
    r.lamp((27,14,8),MOON,10)
    r.lamp((18.2,16,7.4),(1.55,.95,.42),7)
    r.thing('figure',(18.4,13.6,5),135,name='lectern')
    r.thing('face',(16.2,16,6.65),0,8,6,32,1,name='EastReply',target='Answer2')


# A low firebox beneath a battered hood. The firebed is set back from the lip.
def oven(r,x,y,z,yaw=0):
    with r.at((x,y,z),yaw), r.piece(origin=(0,0,2.5)):
        r.box((-2.5,-.9,0),(2.5,1,.5),'brick_old',lux=1)
        r.box((-2.5,-.9,2.4),(2.5,1,3),'iron_plate',lux=1)
        r.box((-1.72,-.35,3),(1.72,1,6),'soot',density=32,lux=2)
        for s in (-1,1):
            r.box((s*2.15-.35,-.9,.5),(s*2.15+.35,1,2.4),'brick_old_3',lux=1)
        panel(r,(0,.9,1.45),3.7,1.95,'soot')
        inset(r,(0,0,.54),3.65,1.78,'lava_crust')
        r.lamp((0,-.6,1.22),(2.9,.68,.16),10,style=2)
        r.lamp((0,-2.4,1.55),(1.15,.32,.06),9,style=2)


# Open three-tier timber larder shelving on the same footprint as the old stubs.
def rack(r,x,y,z,w,d):
    with r.piece(origin=(x+w/2,y+d/2,z+1.8)):
        for px in (x+.06,x+w-.24):
            for py in (y+.06,y+d-.24):
                r.box((px,py,z),(px+.18,py+.18,z+3.6),'wood_dark',density=36,lux=1.8)
        for dz in (1.0,2.1,3.2):
            r.box((x,y,z+dz),(x+w,y+d,z+dz+.14),'planks',density=36,lux=1.8)


# The pantry repeats the sleeping-room plan in food and fuel. A small hoist
# behind the grille is a reason to come back with a later sign.
def kitchen(r):
    oven(r,17,1,5,90)
    bench(r,(24,1,5),5,90,2)
    r.thing('figure',(24,2,5.9),name='bucket')
    r.thing('figure',(24,-.3,5.9),name='bowl')
    r.thing('figure',(24.3,.8,5.9),35,name='teapot')
    r.thing('loose',(30,-4,5),0,2,name='Cask')
    r.thing('loose',(19,6,5),0,1,name='Kindling')
    for x in (21,29):
        r.block((x,-6,12.35),(x+.38,8,13),'timber',density=32,lux=2)
    r.block((17,6.5,5),(24,8,5.85),'planks',lux=1)
    for x in (18,19,20,21,22,23):
        r.thing('figure',(x,7.3,5.85),name='bowl')
    panel(r,(20.5,7.91,7.65),7,3.5,'tile_kitchen',repeats=3)
    # Kitchen joinery: framed doors, deep timber surround on the warm window,
    # dresser shelves above the tiled counter, hearth apron, and stacked firewood.
    with r.piece(origin=(24,1,8)):
        portal_frame(r,(24,-6,5),3,4.75,180,mat='timber',thick=.36,depth=.3)
        portal_frame(r,(32,2,5),3,3.25,-90,mat='timber',thick=.36,depth=.3)
        portal_frame(r,(27,8,5),3,3.25,0,mat='timber',thick=.36,depth=.3)
        mat_floor(r,(19.2,1,5.03),3.0,5.2,'slate_floor',density=44)
        ceiling_rib(r,(25,1,13),14,90,mat='timber',w=.38,drop=.65)
        for x in (21,29):
            pilaster(r,(x,-6,5),8,180,mat='timber',w=.38,depth=.26)
            pilaster(r,(x,8,5),8,0,mat='timber',w=.38,depth=.26)
        # Deep timber surround framing the east window_warm.
        for y in (-5.0,-.6):
            r.box((31.55,y-.22,6.7),(32,y+.22,11.3),'wood_dark',density=36,lux=1.8)
        for z in (6.65,11.15):
            r.box((31.5,-5.2,z),(32,-.4,z+.24),'wood_dark',density=36,lux=1.8)
        # Two oak dresser shelves above the north tiled splashback.
        for z in (7.0,8.2):
            r.box((17,7.32,z),(24,8,z+.14),'wood_dark',density=36,lux=1.8)
        r.box((16.9,7.25,9.35),(24.1,8,9.62),'wood_dark',density=36,lux=1.8)
        # Stacked firewood beside the north cheek of the hearth.
        r.box((16,4.0,5),(17.2,5.6,6.05),'log_end',density=44,lux=1.6)
        strip(r,(31.94,1,5.6),13.4,1.2,'wainscot',-90,density=44)
        strip(r,(24,-5.94,5.6),15.4,1.2,'wainscot',180,density=44)
        # Overhead pot-rail suspended above the chopping bench.
        r.box((23.85,-1.2,8.55),(24.15,3.2,8.78),'iron_plate',density=36,lux=1.8)
        for y in (-.8,2.8):
            cord(r,(24,y,13),4.3)
    r.thing('figure',(24,1.0,7.5),0,1,-1,name='censer')
    r.thing('figure',(18.4,7.6,7.14),0,name='teapot')
    r.thing('figure',(20.0,7.6,7.14),0,name='bowl')
    r.thing('figure',(21.5,7.6,7.14),0,name='cup')
    r.thing('figure',(22.8,7.6,7.14),0,name='bowl')
    r.thing('figure',(19.2,7.6,8.34),0,name='cup')
    r.thing('figure',(22.0,7.6,8.34),0,name='bowl')
    r.thing('figure',(18.2,-1.8,5),0,name='bucket')
    r.lamp((20.5,6.5,7.7),WAX,7)
    panel(r,(31.9,-2.8,9),4.2,4.2,'window_warm',-90,GLOW)
    r.lamp((29,-2,9),(2.6,1.31,.55),10)
    r.lamp((26,6,8),MOON,11)
    # A stripe of window light across the bowls, blue shade at the far doors.
    r.lamp((26.1,.9,8.8),(2.24,1.08,.29),7,spot=((-1,-.2,-.8),17,41))
    r.lamp((23.3,-5.9,6.8),(.26,.63,1.85),5)
    r.thing('sound',(20,1,5),0,3,149,14,name='HearthFire')
    votive(r,(39.35,7.5,5),w=2.2)
    # Pantry: open tiered shelving racks, timber joists, wainscot, framed doors,
    # and a stone curb and header framing the hoist cage.
    for x,y in ((36,-7),(44.8,-7),(36,4)):
        rack(r,x,y,5,1.2,4)
    for px,py,pz,fig in ((36.7,-5.8,6.14,'bowl'),(36.7,-4.6,6.14,'teapot'),
                         (36.7,-5.2,7.24,'cup'),(36.7,-3.9,7.24,'bowl'),
                         (45.3,-5.8,6.14,'bucket'),(45.3,-4.4,6.14,'bowl'),
                         (45.3,-5.0,7.24,'teapot'),(36.7,5.2,6.14,'bowl'),
                         (36.7,6.5,6.14,'cup'),(36.7,5.8,7.24,'bucket')):
        r.thing('figure',(px,py,pz),0,name=fig)
    with r.piece(origin=(41,0,8)):
        portal_frame(r,(41,-8,5),3,3.25,180,mat='wood_dark',thick=.34,depth=.28)
        portal_frame(r,(36,2,5),3,3.25,90,mat='wood_dark',thick=.34,depth=.28)
        portal_frame(r,(42,8,5),3,3.25,0,mat='wood_dark',thick=.34,depth=.28)
        mat_floor(r,(44.3,5.5,5.03),3.2,4.8,'slate_floor',density=44)
        for y in (-5,-1,3,6):
            ceiling_rib(r,(41,y,11),10,0,mat='timber',w=.36,drop=.42)
        strip(r,(45.94,0,5.6),15.4,1.2,'wainscot',-90,density=44)
        strip(r,(36.06,0,5.6),15.4,1.2,'wainscot',90,density=44)
        r.box((42.4,2.85,8.5),(46,3.35,8.92),'iron_plate',density=36,lux=1.8)
        r.box((42.4,2.85,8.5),(42.85,8,8.92),'iron_plate',density=36,lux=1.8)
        cord(r,(44.4,5.5,11),2.5)
    for x,y in ((39,-5),(42,-6),(37,-1),(44,1)):
        r.thing('loose',(x,y,5),0,2,name=f'Barrel{x}')
    with r.piece('Hoist',(44,5.5,6.7),moves=True):
        r.box((42.6,3,5),(45.9,3.3,8.5),'gate_iron',flags=CLEAR,lux=1)
        r.box((42.6,3.3,5),(42.78,8,8.5),'gate_iron',flags=CLEAR,lux=1)
    r.thing('lift',(42.45,5.5,5),180,0,370,0,0,0,90,name='Hoist')
    r.lamp((44.4,5,6.7),MINT,7)
    r.lamp((40,-2.5,7),WAX,9)
    r.thing('chest',(45,6,5),180,3,name='Copper')


# Parallel rows of sleeping places break up at the kitchen end. The displaced
# beds reappear round the corner. The guards can be passed one at a time.
def east(r):
    bed(r,3,(18,-26,5),0)
    with r.piece(origin=(24,-19,5.25)):
        for i in range(6):
            y = -26+2.7*i
            bunk(r,21,y,5,180)
            if i in (0,1):
                bunk(r,29,y,5,0)
        for y in (-23,-16):
            r.box((16,y-.2,10.45),(32,y+.2,11),'timber',density=32,lux=2)
            r.box((18,y-.2,5),(18.4,y+.2,10.45),'timber',lux=1)
    # Dormitory: wainscot walls, framed south window, framed doors, tidy hooks
    # and bedside pieces on the west side vs emptied hooks and stray items east.
    with r.piece(origin=(24,-19,8)):
        portal_frame(r,(16,-20,5),3,3.25,90,mat='lime_trim',thick=.36,depth=.3)
        portal_frame(r,(32,-22,5),3,3.25,-90,mat='wood_dark',thick=.36,depth=.3)
        portal_frame(r,(24,-10,5),3,4.75,0,mat='timber',thick=.36,depth=.3)
        mat_floor(r,(24.8,-19,5.03),2.6,14.4,'carpet',density=44)
        ceiling_rib(r,(24,-12.5,11),16,0,mat='timber',w=.38,drop=.55)
        for y in (-25,-16,-12.5):
            pilaster(r,(32,y,5),6,-90,mat='timber',w=.36,depth=.26)
        # Deep timber frame around the warm south window.
        for x in (21.9,26.1):
            r.box((x-.2,-28,6.5),(x+.2,-27.55,10.7),'wood_dark',density=36,lux=1.8)
        for z in (6.45,10.55):
            r.box((21.7,-28,z),(26.3,-27.5,z+.22),'wood_dark',density=36,lux=1.8)
        strip(r,(16.06,-19,5.6),17.4,1.2,'wainscot',90,density=44)
        strip(r,(31.94,-19,5.6),17.4,1.2,'wainscot',-90,density=44)
        strip(r,(24,-27.94,5.6),15.4,1.2,'wainscot',180,density=44)
        strip(r,(24,-10.06,5.6),15.4,1.2,'wainscot',0,density=44)
    for y in (-25.2,-17.8,-13.4):
        r.thing('figure',(16.04,y,6.65),0,name='coat_hook')
    for y in (-17.8,-14.8,-13.6):
        r.thing('figure',(31.96,y,6.65),180,name='coat_hook')
    r.thing('figure',(18.4,-17.8,5),0,name='chair')
    r.thing('figure',(18.4,-17.8,5.52),20,name='book')
    r.thing('figure',(18.4,-14.0,5),0,name='bench')
    r.thing('figure',(18.4,-13.8,5.48),0,name='cup')
    r.thing('figure',(30.6,-15.6,5),135,name='chair')
    r.thing('figure',(29.8,-13.5,5),-40,name='book')
    r.thing('figure',(30.9,-12.5,5),0,name='cup')
    for i,(x,y,sign) in enumerate(((24,-24,9),(27,-18,6),(21,-14,3),
                                   (41,-18,7),(28,3,2),(39,15,9))):
        r.thing('beast',(x,y,5),-110 if i else 160,6,1,sign+1,name=f'Sleeper{i+1}')
    for y in (-25,-17,-12):
        panel(r,(31.8,y,8.3),3,4,'choir_cloth',-90,CLEAR)
        r.lamp((29.8,y,8),MOON,9)
    votive(r,(28,-10.25,5),w=4,name='NightWatch')
    r.lamp((22,-22,7),WAX,9)
    r.lamp((21,-13,7),(.86,.48,.25),7)
    panel(r,(21,-10.3,8),2,5,'choir_cloth',flags=CLEAR)
    panel(r,(24,-27.75,8.6),4,4,'window_warm',180,GLOW)
    r.lamp((24,-25,8.75),(2.02,.9,.38),8)
    r.thing('figure',(22,-22,5),name='candlestick')
    r.thing('sign',(26,-10.18,6.95),-90,8,160,0,name='Watch')
    with r.piece(origin=(42,-21,5)):
        for x,y,z,angle in ((39,-25,5,15),(40,-25.2,5.53,150),
                            (44,-22,5,65),(43,-20,5,192),(39,-16,5,67)):
            bunk(r,x,y,z,angle)
        panel(r,(45.7,-21,8),5,5,'choir_cloth',-90,CLEAR)
    # Service passage: timber framing, wainscot, linen shelves along the west wall
    # with folded blankets, hooks, and abandoned cleaning gear.
    with r.piece(origin=(41,-20,7.5)):
        portal_frame(r,(36,-22,5),3,3.25,90,mat='wood_dark',thick=.34,depth=.28)
        portal_frame(r,(41,-12,5),3,3.25,0,mat='wood_dark',thick=.34,depth=.28)
        for y in (-25,-21,-17,-14):
            ceiling_rib(r,(41,y,10),10,0,mat='timber',w=.36,drop=.42)
            pilaster(r,(46,y,5),5,-90,mat='timber',w=.34,depth=.24)
        strip(r,(45.94,-20,5.6),15.4,1.2,'wainscot',-90,density=44)
        strip(r,(36.06,-20,5.6),15.4,1.2,'wainscot',90,density=44)
        strip(r,(41,-27.94,5.6),9.4,1.2,'wainscot',180,density=44)
        # Linen cupboard shelves tucked against the west wall north of Linen door.
        for y in (-19.2,-13.8):
            r.box((36,y-.12,5),(37.0,y+.12,8.6),'wood_dark',density=36,lux=1.8)
        for z in (6.1,7.3,8.5):
            r.box((36,-19.2,z),(37.0,-13.8,z+.14),'planks',density=36,lux=1.8)
        for y,z in ((-18.0,6.24),(-15.5,6.24),(-17.2,7.44),(-14.8,7.44)):
            r.box((36.15,y-.6,z),(36.9,y+.6,z+.42),'blanket',density=48,lux=1.6)
    for y in (-23.2,-19.0,-15.4):
        r.thing('figure',(45.96,y,6.65),180,name='coat_hook')
    r.thing('figure',(37.2,-24.6,5),-25,name='broom')
    r.thing('figure',(37.5,-25.4,5),0,name='bucket')
    r.thing('figure',(41.5,-27.1,5),75,name='chair')
    r.thing('figure',(41.0,-14.0,5),0,name='rag_rug')
    votive(r,(44,-27.6,5),180)
    r.lamp((42,-21,7.4),(.78,1.28,2.53),10)
    r.lamp((40,-14,7),WAX,8)
    kitchen(r)
    refectory(r)


# Centre one link strip at u=16. Cross the strips to keep the chain visible
# along both aisles without an opaque back or a solid in the stairwell.
def links(r,at,length):
    with r.at(at), r.piece(origin=(0,0,-length/2)):
        for yaw in (0,90):
            with r.at((0,0,0),yaw):
                r.poly([(-.31,0,0),(.31,0,0),(.31,0,-length),(-.31,0,-length)],
                       'chain',CLEAR|BOTH,density=48,offset=(16,0),lux=1.3)


# The belfry has three notes at reachable height and a fourth above a ledge.
# The hanging chains disappear inside the bells once the figures are drawn.
def bells(r):
    for i,(x,y,z) in enumerate(((-22,-24,0),(-26,-19,0),(-29,-14,0),(-34,-21,5.4))):
        links(r,(x,y,9),7-z)
        r.thing('bell',(x,y,z+1.4),0,i*2,name=f'Note{i}',target='Carillon')
        r.lamp((x+.6,y-.6,z+2),WAX,8)
    r.block((-36,-24,4.9),(-32,-17,5.4),'planks',lux=1)
    r.thing('sign',(-35.56,-20,2.5),0,2,215,0,name='Strike')
    panel(r,(-35.7,-20,2.5),4.4,4.4,'hour_dial',90,CLEAR)
    r.lamp((-33,-20,2),(.32,1.55,1.56),10)
    for x in (-30,-23):
        r.block((x,-27,8.25),(x+.52,-12,9),'timber',density=32,lux=2)
        panel(r,(x,-25,5.9),2.2,5.6,'choir_cloth',flags=CLEAR|BOTH)
    r.lamp((-23,-15,5),MOON,11)
    for x in (-32,-20):
        r.prism(ring((x,-16),.63,6),0,9,'column_shaft',detail=True,lux=1)
        votive(r,(x,-12.32,0),w=4)
        panel(r,(x,-12.2,5.1),3.5,6,'flues')
    panel(r,(-26,-26.74,5.1),6,6,'hour_dial',180,CLEAR)
    r.lamp((-26,-24,5),(.42,1.56,1.78),10)
    with r.piece('HighStep',(-31,-22,2.35),moves=True,hidden=True):
        r.box((-32,-23.2,0),(-30,-20.8,4.7),'column_shaft',lux=1)
    r.thing('seed',(-30.9,-22,0),90,2,470,0,name='HighStep')
    r.thing('chest',(-34,-18,5.4),-90,4,name='Chimes')
    r.thing('hint',(-20,-19,0),0,1,150,name='BellHint')
    # Belfry gantry beams, framed portals, ledge parapet, and ringer's corner.
    with r.piece(origin=(-26,-19.5,4.5)):
        portal_frame(r,(-16,-20,0),3.8,4.5,-90,mat='lime_trim',thick=.4,depth=.32)
        portal_frame(r,(-24,-12,0),3,4.75,0,mat='lime_trim',key='gold_leaf',thick=.38,depth=.32)
        mat_floor(r,(-26,-19,.03),5.2,5.2,'floor_mosaic',density=44)
        for y in (-24,-19,-14):
            ceiling_rib(r,(-26,y,9),20,0,mat='timber',w=.42,drop=.72)
        for y in (-24.5,-15.5):
            pilaster(r,(-16,y,0),9,-90,mat='lime_trim',w=.48,depth=.3)
        for x in (-30,-22):
            pilaster(r,(x,-27,0),9,180,mat='lime_trim',w=.48,depth=.3)
        strip(r,(-16.08,-19.5,5.0),14.4,.95,'lime_trim_3',-90,density=34)
        strip(r,(-26,-26.92,5.0),19.4,.95,'lime_trim_3',180,density=34)
        strip(r,(-26,-12.08,5.0),19.4,.95,'lime_trim_3',0,density=34)
        # Corbel under the high bell balcony and solid balusters along its side edges.
        r.box((-36,-24,4.15),(-34.2,-17,4.9),'lime_trim',density=32,lux=2)
        panel(r,(-34,-24.04,5.95),4,1.1,'balusters',180,CLEAR|BOTH,repeats=2)
        panel(r,(-34,-16.96,5.95),4,1.1,'balusters',0,CLEAR|BOTH,repeats=2)
        solid_rail(r,(-36,-24.1,5.4),(-32,-23.98,6.45))
        solid_rail(r,(-36,-17.02,5.4),(-32,-16.9,6.45))
    r.thing('figure',(-18.6,-25.4,0),90,name='bench')
    r.thing('figure',(-17.0,-24.2,0),180,name='tablet')
    r.thing('figure',(-18.2,-14.0,0),-135,name='lectern')
    r.thing('figure',(-17.4,-13.2,0),0,name='book')


# The cold reflection in the well is the only green light in the cloister.
# The arcades leave a continuous passage round all four sides of the font.
def cloister(r):
    for x in (-32,-20):
        for y in (-4,2,8):
            r.prism(ring((x,y),.56,6),0,9,'column_shaft',detail=True,density=32,lux=2)
        panel(r,(x,2,6),12,6,'gallery_lace',90,CLEAR|BOTH,2)
    for y in (-4,8):
        panel(r,(-26,y,6),12,6,'gallery_lace',flags=CLEAR|BOTH)
    for x,y in ((-34,-6),(-18,10),(-33,10),(-18,-6)):
        votive(r,(x,y,0),180 if y<0 else 0)
    # Cloister outer ambulatory framing: distinct thresholds, wall frieze, ceiling ribs.
    with r.piece(origin=(-26,2,5)):
        portal_frame(r,(-24,-8,0),3,4.75,180,mat='lime_trim',thick=.36,depth=.3)
        portal_frame(r,(-36,0,0),3,3.25,90,mat='wood_dark',thick=.36,depth=.3)
        portal_frame(r,(-26,12,0),3,3.25,0,mat='lime_trim',key='gold_leaf',thick=.38,depth=.32)
        for y in (-4,8):
            ceiling_rib(r,(-26,y,9),20,0,mat='lime_trim',w=.44,drop=.48)
        strip(r,(-16.08,2,5.6),19.4,.95,'lime_trim_3',-90,density=34)
        strip(r,(-35.92,2,5.6),19.4,.95,'lime_trim_3',90,density=34)
        strip(r,(-26,-7.92,5.6),19.4,.95,'lime_trim_3',180,density=34)
        strip(r,(-26,11.92,5.6),19.4,.95,'lime_trim_3',0,density=34)
        for y in (-5.5,9.5):
            cord(r,(-18.5,y,9),1.6)
    for y in (-2.5,6.5):
        r.thing('figure',(-17.0,y,0),0,name='bench')
    for y in (-5.5,9.5):
        r.thing('figure',(-18.5,y,6.3),0,1,-1,name='censer')
    r.prism(ring((-26,2),3.3,12),0,.4,'lime_trim_3',detail=True,density=32,lux=2)
    r.prism(ring((-26,2),2.88,12),.4,.65,'glass',detail=True,lux=1)
    with r.piece('FrostCap',(-26,2,1),moves=True):
        r.prism(ring((-26,2),2.86,12),.65,.91,'ice',lux=1)
        for x,y,h in ((-27,2,2),(-26,2,3.6),(-25.5,3,2.3),(-25,1.5,1.57)):
            r.hull([(*v,.9) for v in ring((x,y),.44,5)]+[(x+.2,y,h)],'ice',lux=1)
    r.thing('ice',(-26,1,.65),name='FrostCap')
    r.thing('figure',(-26,2,.65),name='font')
    r.lamp((-26,2,4.9),(.26,2.7,2.9),15)
    r.lamp((-26,-1,1.9),(.31,1.31,2.3),8)
    r.lamp((-26,10,3),MOON,10)
    bed(r,4,(-50,-4,0),90)
    bench(r,(-46,4,0),5)
    for y in (-6,1):
        r.block((-53,y,0),(-51.5,y+4,6.5),'book_spines',density=38,lux=1.7)
    panel(r,(-46,-7.7,3.5),3.3,5.9,'choir_cloth',180,CLEAR)
    # Vestry: robing almery with hooks and hanging indigo robes, lavabo basin,
    # timber ceiling joists, wainscot dado, and draped vesting table.
    with r.piece(origin=(-46.5,0,3.5)):
        portal_frame(r,(-40,0,0),3,3.25,-90,mat='wood_dark',thick=.36,depth=.3)
        mat_floor(r,(-45.5,.5,.03),8.4,3.2,'carpet',density=44)
        mat_floor(r,(-46,4,.92),3.4,1.1,'cloth_indigo',density=48)
        for x in (-50,-46,-42):
            ceiling_rib(r,(x,0,7),16,90,mat='timber',w=.38,drop=.44)
        for y in (-4.5,4.5):
            pilaster(r,(-40,y,0),7,-90,mat='timber',w=.36,depth=.26)
        strip(r,(-40.06,0,.6),15.4,1.2,'wainscot',-90,density=44)
        strip(r,(-46.5,-7.94,.6),12.4,1.2,'wainscot',180,density=44)
        strip(r,(-46.5,7.94,.6),12.4,1.2,'wainscot',0,density=44)
        # South robing press: open timber canopy and shoe bench beneath hung robes.
        r.box((-48.8,-8,0),(-43.0,-7.2,.46),'wood_dark',density=36,lux=1.8)
        for x in (-48.8,-43.2):
            r.box((x,-8,0),(x+.24,-7.15,4.35),'wood_dark',density=36,lux=1.8)
        r.box((-48.9,-8,4.15),(-42.9,-7.1,4.45),'wood_dark',density=36,lux=1.8)
        for x in (-47.8,-44.2):
            panel(r,(x,-7.85,2.3),1.3,3.2,'cloth_indigo',180,CLEAR)
        for y in (-5.2,5.2):
            panel(r,(-40.14,y,2.3),1.4,3.2,'cloth_indigo',-90,CLEAR)
        cord(r,(-46,4,7),1.5)
    for x in (-48.0,-46.8,-45.6,-44.4,-43.2):
        r.thing('figure',(x,-7.94,1.8),90,name='coat_hook')
    for y in (-6.0,-3.4,3.4,6.0):
        r.thing('figure',(-40.06,y,1.8),180,name='coat_hook')
    r.thing('figure',(-41.8,6.4,0),180,name='font')
    r.thing('figure',(-40.9,5.5,0),0,name='bucket')
    r.thing('figure',(-40.8,7.2,0),-30,name='broom')
    r.thing('figure',(-44.6,4.0,.9),0,name='cup')
    r.thing('figure',(-47.4,4.0,.9),25,name='tablet')
    r.thing('figure',(-46,4,4.4),0,1,-1,name='censer')
    r.lamp((-46,-6.0,3.2),(1.5,.85,.3),7)
    r.lamp((-46,-5,3),WAX,8)
    for x in (-50,-44):
        panel(r,(x,7.8,3.5),2,6,'choir_cloth',flags=CLEAR)
    votive(r,(-46,7.65,0),w=5)
    r.lamp((-42,-2,2.4),MOON,9)
    r.lamp((-50.4,2.7,3.2),(1.76,.72,.14),6)
    r.thing('figure',(-46,4,.9),name='book')
    r.thing('chest',(-51,5,0),0,2,name='Vesting')


# Upper and lower vessels face one another across the suspended water. A
# named sheet over the central stem can be revealed when the clock restarts.
def clock(r):
    with r.piece(origin=(-26,24,-3)):
        for z,h,radius,mat in ((-12,1,3.2,'lime_trim_3'),(-11,1,2.65,'gold_leaf'),
                               (-10,2,2.32,'glass'),(-8,.46,2.7,'gold_leaf'),
                               (-7.54,6.54,.63,'flues'),(-1,.48,2.7,'gold_leaf'),
                               (-.52,5.92,2.45,'iron_plate'),(5.4,.56,2.86,'gold_leaf'),
                               (5.96,2.04,1.9,'flues')):
            r.prism(ring((-26,24),radius,10),z,z+h,mat,density=32,lux=2)
        panel(r,(-26,21.36,2.95),6.3,6.3,'hour_dial',flags=CLEAR)
        panel(r,(-26,21.28,2.95),3.36,3.36,'sign_after',flags=CLEAR|GLOW)
        for x in (-29,-23):
            panel(r,(x,24,-3.4),1.35,13.8,'choir_cloth',90,CLEAR|BOTH)
    # Keep Clock shaft trim lean (the 40 steps already drive face counts):
    # horizontal frieze bands at every flight, balustrade rails flanking the dial
    # bridge cleanly, and two portal frames.
    with r.piece(origin=(-26,24,-2)):
        portal_frame(r,(-16,24,0),3,3.25,-90,mat='lime_trim',key='gold_leaf',thick=.36,depth=.3)
        portal_frame(r,(-36,24,-12),3,3.25,90,mat='lime_worn',thick=.36,depth=.3)
        mat_floor(r,(-26,17.6,.03),8.4,2.4,'floor_mosaic',density=44)
        for x in (-31,-21):
            ceiling_rib(r,(x,24,8),16,90,mat='lime_worn',w=.46,drop=.5)
        for z in (3.6,-2.2,-8.2):
            strip(r,(-35.92,24,z),15.4,.95,'lime_trim_3',90,density=34)
            strip(r,(-16.08,24,z),15.4,.95,'lime_trim_3',-90,density=34)
            strip(r,(-26,31.92,z),19.4,.95,'lime_trim_3',0,density=34)
            strip(r,(-26,16.08,z),19.4,.95,'lime_trim_3',180,density=34)
        # Pierced balusters edge the upper deck without crossing the dial bridge or stair.
        panel(r,(-30.0,19.04,.55),4.8,1.1,'balusters',0,CLEAR|BOTH,repeats=3)
        panel(r,(-21.7,19.04,.55),5.4,1.1,'balusters',0,CLEAR|BOTH,repeats=3)
        panel(r,(-19.04,25.5,.55),13,1.1,'balusters',90,CLEAR|BOTH,repeats=7)
        solid_rail(r,(-32.4,18.98,0),(-27.6,19.1,1.05))
        solid_rail(r,(-24.4,18.98,0),(-19.0,19.1,1.05))
        solid_rail(r,(-19.1,19.0,0),(-18.98,32.0,1.05))
        # Mark the lowest step of the spiral stair at z=-12 with a mosaic mat
        # and gilt-capped newel post so it stands out immediately from Drain.
        mat_floor(r,(-33.4,17.5,-11.97),2.6,2.8,'floor_mosaic',density=44)
        r.box((-32.4,19.05,-12),(-31.95,19.5,-10.65),'lime_trim',density=32,lux=2)
        r.box((-32.45,19.0,-10.65),(-31.9,19.55,-10.48),'gold_leaf',density=32,lux=2)
    r.lamp((-33.0,17.5,-10.6),(2.6,1.45,.45),7)
    r.lamp((-34.0,19.0,1.2),(2.2,1.2,.38),5)
    r.thing('figure',(-22.4,17.6,0),90,name='lectern')
    r.thing('figure',(-29.6,17.6,0),90,name='tablet')
    with r.piece('Running',(-26,24,-4),hidden=True):
        for yaw in (0,90):
            panel(r,(-26,24,-4.32),2,6.45,'water',yaw,BOTH|FLOW|WATER)
    r.block((-27.6,19,-.44),(-24.4,21.3,0),'lime_trim_3',lux=1)
    r.thing('sign',(-26,21.18,2.95),-90,12,228,0,name='HoursFace')
    r.thing('area',(-26,18,0),0,225,110,180,1,name='Dial',target='AtDial')
    r.thing('way',(-27,17,0),name='Tick')
    r.lamp((-26,19,3.7),(3.1,1.68,.59),11)
    r.lamp((-26,19.9,.58),(.24,1.45,1.77),9)
    for x,y,z,c in ((-33,19,3,MOON),(-33,28,0,WAX),(-25,30,-2,MOON),
                    (-21,26,-5,WAX),(-21,19,-7,MOON),(-30,18,-9,WAX),
                    (-33,24,-10,MINT),(-17.4,24,2,WAX)):
        r.lamp((x,y,z),c,10)
    for x in (-32,-20):
        links(r,(x,25,8),18)
        r.lamp((x,25,-4),(.22,1.49,1.73),12)
    for y in (21,27):
        panel(r,(-35.8,y,-3),2.1,17,'choir_cloth',90,CLEAR)
    votive(r,(-26,31.6,-12),w=5)
    r.lamp((-26,27,-9),(.2,1.61,2.7),12)
    r.thing('area',(-32,23,-12),0,230,300,180,0,name='Spiral',target='Memory')


# A flight of eleven stones rises from the lower archive to the last reading
# ledge. Its first three treads stay in place as a clue to the missing run.
def archive(r):
    bed(r,5,(-52,29,-12),0)
    for y in (19,28):
        r.prism(ring((-45,y),1,8),-12,-3,'lime_worn',detail=True,lux=1)
    for x in (-50,-44):
        panel(r,(x,31.9,-7),3.6,7,'flues')
    r.lamp((-46,29,-7),(.41,1.41,2.93),13)
    r.lamp((-42,23,-10),WAX,9)
    votive(r,(-51,16.45,-12),180)
    with r.piece(origin=(-51,23,-11.6)):
        r.prism(ring((-51,23),2.26,8),-12,-11.65,'lime_trim',lux=1)
        r.prism(ring((-51,23),2.12,8),-11.65,-11.55,'water',flags=WATER,lux=1)
    r.lamp((-51,23,-10.8),(.12,1.76,2.34),6)
    r.lamp((-48.3,25.5,-6.6),(.19,.73,2.1),10)
    r.thing('sound',(-51,20,-12),0,0,137,12,name='Drips')
    r.thing('beast',(-44,20,-12),110,11,0,7,name='Keeper')
    # Cistern: vaulted ceiling ribs tied to the columns, a wall sluice pouring
    # into the basin, floor drainage runnel, and worker's corner.
    with r.piece(origin=(-47,24,-7.5)):
        portal_frame(r,(-40,24,-12),3,3.25,-90,mat='lime_worn',thick=.38,depth=.32)
        portal_frame(r,(-47,16,-12),3,3.25,180,mat='lime_trim',thick=.38,depth=.32)
        mat_floor(r,(-45.2,23,-11.97),7.4,1.2,'slate_floor',density=44)
        for y in (19,28):
            ceiling_rib(r,(-47,y,-3),14,0,mat='lime_worn',w=.52,drop=.58)
            pilaster(r,(-40,y,-12),9,-90,mat='lime_worn',w=.5,depth=.34)
            pilaster(r,(-54,y,-12),9,90,mat='lime_worn',w=.5,depth=.34)
        ceiling_rib(r,(-45,24,-3),16,90,mat='lime_worn',w=.52,drop=.58)
        for yaw,at,w in ((-90,(-40.08,24,-8.2),15.4),(90,(-53.92,24,-8.2),15.4),
                         (0,(-47,31.92,-8.2),13.4),(180,(-47,16.08,-8.2),13.4)):
            strip(r,at,w,.95,'lime_trim_3',yaw,density=34)
        # Carved west-wall water conduit pouring into the round cistern basin.
        for y in (21.6,24.4):
            r.box((-54,y-.28,-12),(-53.45,y+.28,-6.6),'lime_trim',density=32,lux=2)
        r.box((-54,21.32,-7.0),(-53.35,24.68,-6.4),'lime_trim',density=32,lux=2)
        panel(r,(-53.6,23,-9.3),1.8,4.6,'water',90,BOTH|FLOW|WATER)
        cord(r,(-51,23,-3),2.1)
    r.thing('figure',(-51,23,-6.2),0,1,-1,name='censer')
    r.thing('figure',(-41.2,18.2,-12),0,name='bench')
    r.thing('figure',(-42.0,17.2,-12),0,name='bucket')
    r.thing('figure',(-48.4,25.2,-12),0,name='bucket')
    r.thing('figure',(-41.0,16.9,-12),25,name='broom')
    for x in (-54,-41.2):
        for y in (1,7):
            r.block((x,y,-12),(x+1.2,y+3.5,-5),'slate_shelf',lux=1)
    r.block((-53.8,-4,-8.4),(-42,-.5,-8),'floor_mosaic',lux=1)
    for x in (-53,-43):
        r.block((x,-4,-12),(x+1,-.5,-8.4),'slate_shelf',lux=1)
    # Records archive: stepped north arch so looking back from the reading ledge
    # is framed, parapet rails on the balcony, ceiling ribs, and study alcoves.
    with r.piece(origin=(-47,4,-8.5)):
        portal_frame(r,(-47,12,-12),3,3.25,0,mat='lime_trim',key='gold_leaf',thick=.42,depth=.36)
        mat_floor(r,(-47,10.3,-11.97),3.6,2.6,'floor_mosaic',density=44)
        for y in (0.5,5.0,9.5):
            ceiling_rib(r,(-47,y,-5),14,0,mat='lime_worn',w=.46,drop=.5)
        for yaw,at,w in ((0,(-47,11.92,-8.3),13.4),(90,(-53.92,4,-8.3),15.4),
                         (-90,(-40.08,4,-8.3),15.4)):
            strip(r,at,w,.95,'lime_trim_2',yaw,density=34)
        for x in (-50.8,-43.2):
            panel(r,(x,11.88,-8.8),2.2,4.4,'choir_cloth',0,CLEAR)
        # Parapet rails flanking the restored flight on the reading balcony.
        panel(r,(-51.1,-.54,-7.45),5.0,1.1,'balusters',0,CLEAR|BOTH,repeats=3)
        panel(r,(-43.8,-.54,-7.45),3.2,1.1,'balusters',0,CLEAR|BOTH,repeats=2)
        solid_rail(r,(-53.6,-.6,-8),(-48.6,-.48,-6.95))
        solid_rail(r,(-45.4,-.6,-8),(-42.2,-.48,-6.95))
        # Dark slate in a carved wood-and-gold frame behind LastHour so the
        # sign writes onto clear dark stone with nothing blocking its width.
        for x in (-48.7,-45.3):
            r.box((x-.22,-4,-8),(x+.22,-3.65,-5.15),'wood_dark',density=32,lux=2)
        r.box((-48.95,-4,-5.32),(-45.05,-3.6,-5.0),'wood_dark',density=32,lux=2)
        r.box((-48.7,-4,-7.85),(-45.3,-3.7,-7.72),'gold_leaf',density=32,lux=2)
        r.box((-48.7,-4,-5.46),(-45.3,-3.7,-5.33),'gold_leaf',density=32,lux=2)
        panel(r,(-47,-3.92,-6.58),3.0,2.3,'slate_floor',180)
        cord(r,(-47,5.5,-5),1.7)
    r.thing('figure',(-47,5.5,-7.8),0,1,-1,name='censer')
    r.thing('figure',(-44.4,-2.1,-8),-135,name='lectern')
    r.thing('figure',(-50.5,11.1,-12),-90,name='tablet')
    r.thing('figure',(-43.5,11.1,-12),-90,name='tablet')
    r.thing('figure',(-50.8,5.6,-12),0,name='bench')
    r.thing('figure',(-43.2,5.8,-12),180,name='lectern')
    r.thing('figure',(-50.8,5.6,-11.5),20,name='book')
    with r.piece('Steps',(-47,6,-11),moves=True):
        r.stairs((-47,9,-12),(-47,6.41,-10.91),3,3)
        for x,y,z in ((-48,1.5,-11.5),(-45,3,-11.7),(-47,3.8,-11.6)):
            r.box((x-.6,y-.3,-12),(x+.6,y+.3,z),'lime_worn',lux=1)
    with r.piece('Steps_whole',(-47,4,-10),moves=True,hidden=True):
        r.stairs((-47,9,-12),(-47,-.5,-8),3,11)
    # During the repair each missing tread rises separately before the
    # common ruin handler hands collision back to the complete flight.
    for i in range(8):
        y,z = 9-(i+3)*9.5/11, -12+(i+4)*4/11
        with r.piece(f'Tread{i}',(-47,y-.43,z),moves=True,hidden=True):
            r.box((-48.5,y-9.5/11,z-4/11),(-45.5,y,z),'floor_flags',lux=1)
    r.thing('ruin',(-47,9.1,-12),90,0,0,name='Steps',target='Restored')
    r.thing('face',(-47,-3.5,-6.65),90,12,5,36,1,name='LastHour',target='ClockReply')
    r.thing('logic',(-47,10,-12),0,3,1,name='ClockReply',target='Answer3')
    votive(r,(-50.2,-3.6,-8),180,2.2)
    votive(r,(-43.8,-3.6,-8),180,2.2)
    r.lamp((-47,3,-6.5),(.55,1.95,3.4),13)
    r.lamp((-47,9,-10),WAX,9)
    r.thing('hint',(-47,10,-12),0,1,130,name='RestoreHint')


# All three lower rooms can be explored before either shortcut is opened.
def undercroft(r):
    bells(r)
    cloister(r)
    clock(r)
    archive(r)


# In the service rooms the big table is reduced to offcuts, the glass to
# barred hatches, and the clean ashlar to plain plaster.
def alms(r):
    for x in (20,28):
        r.block((x,19,0),(x+.7,26,4),'lime_worn',density=33,lux=2)
        panel(r,(x+.34,27.5,2),3,4,'gate_iron',flags=CLEAR|BOTH)
    # Exchange: turn the barred hatches into proper alms booths with oak counter
    # ledges, masonry headers, petitioner waiting benches, and ceiling beams.
    with r.piece(origin=(24,25,2)):
        portal_frame(r,(16,24,0),3,3.25,90,mat='lime_trim',thick=.34,depth=.28)
        portal_frame(r,(24,32,0),3,3.25,0,mat='lime_trim',thick=.34,depth=.28)
        mat_floor(r,(24,25.5,.03),3.2,11.4,'floor_mosaic',density=44)
        for y in (21,25,29):
            ceiling_rib(r,(24,y,4),16,0,mat='timber',w=.34,drop=.36)
        for x in (20,28):
            r.box((x-.25,26,.88),(x+.95,29,1.06),'wood_dark',density=36,lux=1.8)
            r.box((x,26,3.25),(x+.7,29.45,4),'lime_worn',density=32,lux=2)
            r.box((x,29,0),(x+.7,29.45,3.25),'lime_worn',density=32,lux=2)
        for yaw,at,w in ((90,(16.08,25,3.15),13.4),(-90,(31.92,25,3.15),13.4),
                         (180,(24,18.08,3.15),15.4),(0,(24,31.92,3.15),15.4)):
            strip(r,at,w,.8,'lime_trim_2',yaw,density=34)
        panel(r,(24,18.12,2.0),2.6,3.2,'choir_cloth',180,CLEAR)
    r.thing('figure',(21.5,22.5,0),0,name='bench')
    r.thing('figure',(27.2,22.5,0),0,name='bench')
    r.thing('figure',(22.0,30.2,0),-45,name='lectern')
    r.thing('figure',(26.2,30.4,0),-90,name='tablet')
    r.thing('figure',(20.34,27.0,1.06),0,name='bowl')
    r.thing('figure',(20.34,28.0,1.06),0,name='cup')
    r.thing('figure',(28.34,27.4,1.06),0,name='bowl')
    r.lamp((24,24,3.1),(1.55,.88,.34),8)
    votive(r,(24,18.35,0),180)
    r.lamp((18.7,25.7,2.9),(.17,.65,1.62),5)
    r.lamp((21.4,27.7,1.8),(1.71,.72,.22),6)
    r.lamp((25,30,2),MOON,9)
    r.thing('loose',(29,29,0),0,1,name='Parcel')
    r.thing('figure',(30,21,0),90,name='bucket')
    oven(r,31,47,0,-90)
    for i,(x,y,angle) in enumerate(((20,49,8),(27,42,60),(21,40,-17))):
        bench(r,(x,y,0),4.2,angle)
        with r.at((x,y,0),angle):
            for u in (-1.4,0,1.4):
                r.thing('figure',(u,.1,.9),name='bowl')
            r.thing('figure',(0,-1.34,0),90,name='bench')
        r.block((x-.22,36,6.55),(x+.22,52,7),'timber',density=32,lux=2)
    # Canteen of those shut out: framed doors and barred north window, timber
    # wall framing and wainscot, east sideboard with stacked ware, hurried relics.
    with r.piece(origin=(24,44,3.5)):
        portal_frame(r,(24,36,0),3,3.25,180,mat='timber',thick=.36,depth=.3)
        portal_frame(r,(16,44,0),3,3.25,90,mat='lime_trim',thick=.36,depth=.3)
        mat_floor(r,(29.0,47,.03),3.0,5.0,'slate_floor',density=44)
        for y in (41,47):
            ceiling_rib(r,(24,y,7),16,0,mat='timber',w=.36,drop=.42)
        for x in (20,27):
            pilaster(r,(x,36,0),7,180,mat='timber',w=.36,depth=.24)
            pilaster(r,(x,52,0),7,0,mat='timber',w=.36,depth=.24)
        # Deep stone frame around the north barred iron window.
        for x in (16.5,21.5):
            r.box((x-.22,51.5,1.1),(x+.22,52,6.1),'lime_worn',density=32,lux=2)
        for z in (1.05,5.95):
            r.box((16.3,51.45,z),(21.7,52,z+.24),'lime_worn',density=32,lux=2)
        # East sideboard counter, upper shelf, and stacked hearth firewood.
        r.box((31.2,37.2,0),(32,42.4,.78),'planks',density=36,lux=1.8)
        r.box((31.35,37.2,2.2),(32,42.4,2.34),'wood_dark',density=36,lux=1.8)
        r.box((31.0,42.9,0),(32,44.4,1.05),'log_end',density=44,lux=1.6)
        strip(r,(16.06,44,.6),15.4,1.2,'wainscot',90,density=44)
        strip(r,(31.94,44,.6),15.4,1.2,'wainscot',-90,density=44)
        strip(r,(24,36.06,.6),15.4,1.2,'wainscot',180,density=44)
        strip(r,(24,51.94,.6),15.4,1.2,'wainscot',0,density=44)
    for y in (38.0,39.6,41.2):
        r.thing('figure',(16.06,y,1.7),0,name='coat_hook')
    r.thing('figure',(17.2,37.2,0),-25,name='broom')
    r.thing('figure',(29.4,43.4,0),0,name='bucket')
    r.thing('figure',(27.2,37.2,0),125,name='chair')
    r.thing('figure',(25.2,39.2,0),35,name='book')
    r.thing('figure',(20.0,49.0,.9),0,name='teapot')
    r.thing('figure',(21.0,40.0,.9),0,name='cup')
    r.thing('figure',(27.0,42.0,.9),0,name='cup')
    panel(r,(19,51.7,3.6),4.8,4.8,'gate_iron',flags=CLEAR,repeats=2)
    r.lamp((19,50,3.6),(.48,1.1,2.5),11)
    r.lamp((26.5,42.9,2.9),(.34,1.33,3.6),8)
    r.lamp((22,39,2),WAX,8)
    votive(r,(16.28,48,0),90,3)
    panel(r,(16.15,48,3.85),4.4,4.4,'lime_trim_2',90)
    r.thing('figure',(22,39,0),name='candlestick')
    r.thing('sound',(29,47,0),0,3,95,11,name='AlmsFire')


# Four rising banks form a broken circle. Four radial aisles meet in the
# duelling floor and each bank gives cover behind a full-height pier.
def stalls(r):
    for i in (1,2,5,6,9,10,13,14):
        with r.piece(origin=(*ring((0,48),9,16,11.25)[i],.9)):
            for j in range(4):
                inner = ring((0,48),7.35+j,16)
                outer = ring((0,48),8.35+j,16)
                plan = [inner[i],inner[i+1],outer[i+1],outer[i]]
                r.prism(plan,0,.44*(j+1),{'wall':'wood_dark','floor':'planks'},
                        density=26,lux=2.5)
        x,y = ring((0,48),10.73,16,11.25)[i]
        r.thing('figure',(x,y,1.76),i*22.5+191.25,10,0,95,name='answerer')
    for s in (-1,1):
        for t in (-1,1):
            x,y = s*5,48+t*5
            r.prism(ring((x,y),.53,6),0,16,'column_shaft',detail=True,density=22,lux=3)
            panel(r,(x,y-.56,9),2.24,10,'choir_cloth',flags=CLEAR|BOTH)
            r.lamp((x,y-t*1.5,6.6),(2.4,1.32,.48),12)
            r.lamp((s*8,48+t*7,3.3),WAX,9,style=1)
        with r.at((s*11.7,48,0),-s*90):
            tracery(r,(0,-.1,6.95),21,4.9,0,3)
            panel(r,(0,-.2,4.04),21,1.02,'votive_row',flags=CLEAR,repeats=6)
        r.lamp((s*10,48,7.8),(.6,1.35,3.2),12)
        for y,yaw in ((59.75,0),(36.25,180)):
            panel(r,(s*7,y-.16 if yaw==0 else y+.16,2.84),7.8,1.25,
                  'votive_row',yaw,CLEAR,2)
        r.lamp((s*6,57,10),(.64,1.3,4.3),13)
    panel(r,(0,59.43,11),9.7,9.7,'rose_window',flags=CLEAR|GLOW)
    r.lamp((0,58.3,3),(3.8,2.1,.81),10)
    r.lamp((0,57,9),(.42,1.52,3.9),15)
    r.lamp((0,51,3.2),(2.7,1.38,.43),12)
    r.lamp((0,43,3.1),(.36,1.38,2.7),12)
    r.lamp((0,38,2.8),(3.8,2.1,.75),11)
    r.prism(ring((0,48),5.6,16),0,.2,'floor_mosaic',detail=True,density=32,lux=2)
    r.thing('scene',(0,46,.2),90,3,280,name='ChoirScene')
    r.thing('beast',(0,53,.2),-90,13,3,0,100,1,1,name='Cantor',target='Sanctum')
    r.thing('area',(0,40,0),0,1190,115,430,0,name='ChoirEntry',target='Cantor')


# Kneelers are static figures, so the procession does not use the creature
# budget. Leave a break for the player on either side of the centre figure.
def seal(r):
    for i,x in enumerate((-6,-4.6,-3,0,3,4.6,6)):
        y = 71.6+.06*x*x
        r.thing('figure',(x,y,0),90+x*3,9,0,100,name='answerer')
        r.thing('way',(x,y,0),90,name=f'Kneel{i+1}')
        r.lamp((x,y+.86,.85),(.8,.42,.16),5,style=1)
    for s in (-1,1):
        panel(r,(s*5.9,75.7,5),5.6,9.9,'lime_trim_2',repeats=2)
        votive(r,(s*5.9,75.35,0),w=5)
        r.lamp((s*4.6,67,4.1),MOON,10)
        r.prism(ring((s*6,67),.56,6),0,10,'column_shaft',detail=True,density=32,lux=2)
        panel(r,(s*8.8,70,5.4),4,8.5,'choir_cloth',-90*s,CLEAR)
    r.thing('scene',(0,68,0),90,4,230,name='SealScene')
    panel(r,(0,75.8,8),5.8,3.9,'flues')
    # Keep Seal trim ultra-low-face so open-portal views from Choir stay cheap.
    with r.piece(origin=(0,70,5)):
        mat_floor(r,(0,67.5,.03),3.8,6.6,'floor_mosaic',density=44)
        for s in (-1,1):
            strip(r,(s*8.92,70,6.8),11.4,1.0,'lime_trim_2',-90*s,density=32)
        ceiling_rib(r,(0,70,10),18,0,mat='lime_trim',w=.5,drop=.5)
    r.lamp((0,74.7,4.6),(.72,1.44,3.3),12)
    r.lamp((0,67,2.5),WAX,9)


# Small steps and a low endpoint make the scale change perceptible after the
# choir. Cut stone gives way to the two different shores of the lower landing.
def descent(r):
    for i in range(4):
        s = 1 if i%2==0 else -1
        y = 81.2+4.2*i
        z = -1.26*i
        with r.piece(origin=(s*3.38,y,z)):
            r.box((s*3.38-.43,y-1,-4.5),(s*3.38+.43,y+1,z+.3),'lime_worn',lux=1)
            votive(r,(s*3.38,y,z+.3),-90*s,1.85)
    # Three stone ribs step progressively lower down the stair, compressing the
    # grand ceiling toward the child-scale landing below.
    with r.piece(origin=(0,90,0)):
        for y,soffit in ((84.0,3.2),(90.0,1.7),(96.0,.2)):
            r.box((-4,y-.28,soffit),(4,y+.28,5),'lime_worn',density=32,lux=2)
            for s in (-1,1):
                x0,x1 = (3.64,4) if s>0 else (-4,-3.64)
                r.box((x0,y-.28,-4.5),(x1,y+.28,soffit),'lime_trim',density=32,lux=2)
        for s in (-1,1):
            strip(r,(s*3.92,89,1.2),17.5,.95,'lime_trim_3',-90*s,density=34)
            strip(r,(s*3.92,96,-2.2),7.2,.95,'lime_trim_3',-90*s,density=34)
        # Recessed stele framing the lectern where the second ring waits.
        panel(r,(-3.88,96,-2.4),2.4,3.8,'choir_cloth',90,CLEAR)
        r.box((-3.96,94.6,-4.5),(-3.55,97.4,-4.2),'lime_trim',density=32,lux=2)
        mat_floor(r,(-2.4,96,-4.47),2.2,2.8,'floor_mosaic',density=44)
        portal_frame(r,(0,100,-4.5),3,3.25,0,mat='lime_worn',thick=.42,depth=.36)
    r.lamp((0,98,-1.5),(.28,1.78,1.46),10)
    r.lamp((-2.4,96,-2.8),(.55,1.2,1.9),6)
    r.thing('area',(0,96,-4.5),0,330,120,230,0,name='Second',target='RingTwo')
    r.thing('way',(-2.4,96,-4.5),0,name='RingStand')
    r.thing('figure',(-2.4,96,-4.5),0,name='lectern')
    r.thing('start',(-7,109,-4.5),0,4,name='FromSea')
    r.thing('start',(7,109,-4.5),180,5,name='FromWood')
    # The lower fork divides into sea-stone west and timbered wood east around
    # a central Order shrine, so both ways read differently from the threshold.
    with r.piece(origin=(0,109,-1)):
        portal_frame(r,(0,104,-4.5),3,3.25,180,mat='lime_worn',thick=.42,depth=.34)
        mat_floor(r,(0,109,-4.47),4.8,4.8,'floor_mosaic',density=48)
        mat_floor(r,(-7.2,109,-4.47),4.6,5.2,'sand_marble',density=44)
        mat_floor(r,(7.2,109,-4.47),4.6,5.2,'moss_violet',density=44)
        for x in (-4.4,4.4):
            ceiling_rib(r,(x,109,3),10,90,mat='lime_trim',w=.46,drop=.55)
            pilaster(r,(x,114,-4.5),7.5,0,mat='lime_trim',w=.52,depth=.34)
            pilaster(r,(x,104,-4.5),7.5,180,mat='lime_trim',w=.52,depth=.34)
        # Central north shrine behind the votive bank.
        r.box((-3.2,113.3,-4.5),(3.2,114,-3.95),'lime_trim',density=32,lux=2)
        for s in (-1,1):
            r.prism(ring((s*3.0,113.4),.34,6),-4.5,3,'column_shaft',density=32,lux=2)
        panel(r,(0,113.86,-1.1),5.4,4.6,'lime_trim_2',0,repeats=2)
        panel(r,(0,113.78,-.6),2.2,4.4,'choir_cloth',0,CLEAR)
        # West (Sea) wing: stepped wave_stone surround and shell dado.
        for y in (106.4,111.6):
            r.box((-10,y-.42,-4.5),(-9.25,y+.42,.45),'wave_stone',density=32,lux=2)
        r.box((-10,106.0,.05),(-9.15,112.0,.75),'wave_stone',density=32,lux=2)
        for y,yaw in ((113.9,0),(104.1,180)):
            strip(r,(-7.2,y,-2.8),4.8,2.2,'wave_stone',yaw,density=48)
            strip(r,(-7.2,y,-4.05),4.8,.8,'shell',yaw,density=48)
        # East (Wood) wing: bark piers, timber lintel, and overhead leaf canopy.
        for y in (106.4,111.6):
            r.box((9.25,y-.42,-4.5),(10,y+.42,.45),'bark_sleeve',density=32,lux=2)
            r.beam((9.4,y,.35),(6.8,y,2.85),.22,mat='root')
        r.box((9.15,106.0,.05),(10,112.0,.75),'bark_sleeve',density=32,lux=2)
        for y,yaw in ((113.9,0),(104.1,180)):
            strip(r,(7.2,y,-2.8),4.8,2.2,'bark_sleeve',yaw,density=48)
            strip(r,(7.2,y,-4.05),4.8,.8,'moss_violet',yaw,density=48)
        for y in (106.8,111.2):
            panel(r,(8.2,y,1.6),2.4,2.4,'slate_leaf',-90,CLEAR|BOTH)
        cord(r,(0,109,3),1.7)
    r.thing('figure',(0,109,.2),0,1,-1,name='censer')
    r.thing('figure',(-3.6,112.4,-4.5),-110,name='tablet')
    r.thing('figure',(3.6,112.4,-4.5),-70,name='tablet')
    r.thing('figure',(-6.6,113.1,-4.5),90,name='bench')
    r.thing('figure',(6.6,113.1,-4.5),90,name='bench')
    r.lamp((-6.0,109,1.3),(.28,.95,2.2),11)
    r.lamp((6.0,109,1.3),(.22,1.65,.78),11)
    r.lamp((0,111.4,-1.8),WAX,8)
    for s,mat,dest,colour,exitname in ((-1,'wave_stone',4,MOON,'ToSea'),
                                       (1,'bark_sleeve',5,MINT,'ToWood')):
        panel(r,(s*9.65,109,-1.04),8,6.88,mat,-90*s,repeats=2)
        panel(r,(s*9.4,109,-2.24),4.5,4.5,'door_order',-90*s)
        r.lamp((s*7.5,109,-2),colour,10)
        r.thing('exit',(s*9,109,-4.5),90-90*s,dest,0,150,name=exitname)
    votive(r,(0,113.6,-4.5),w=5)


# The last bed belongs to the common nave floor and is usable before the gate.
def north(r):
    bed(r,6,(10,28,0),-90)
    alms(r)
    stalls(r)
    seal(r)
    descent(r)


# Twenty little finds. The two large optional caches are separate chests.
# A faint halo, too small to read as a guiding lamp, identifies the odd seam.
FINDS = [
    ('ReturnFoot',(-7,-45,0)), ('SouthLight',(10,-25,15)),
    ('WestEnd',(-10,29,15)), ('LastPanel',(10,-25,10)),
    ('LessonEnd',(-30,-25,10)), ('TallCase',(-28,3,18.26)),
    ('BehindSpine',(-50.6,-2.5,10)), ('BookWalk',(-34,14,14)),
    ('Blankets',(44,-15,5)), ('Flour',(39,-6.3,5)),
    ('FarBench',(46,26,5)), ('BehindHearth',(19,-4,5)),
    ('Belfry',(-33,-25,0)), ('InIce',(-25,2,.65)),
    ('Corner',(-34,6,0)), ('ClockFoot',(-17,30,-12)),
    ('Dripping',(-52,19,-12)), ('Papers',(-52,9,-12)),
    ('ByTheGrille',(30,30,0)), ('LastPlace',(18,50,0)),
]


# Untargeted turns retire on approach. Only the actual tasks wait for a
# signal, so the guide does not keep pointing at the start of each route.
ROUTE = [
    ((0,-51,15),None), ((0,-29,15),None),
    ((7,-39,15),None), ((-10,-20,10),None),
    ((-21,-20,10),None), ((-26,-7,10),None),
    ((-23,9,14),None), ((-26,20,10),None),
    ((-35,19,10),None), ((-46,22,10),None),
    ((-45,1,10),None), ((-30,-5,10),'Answer1'),
    ((-7,-42,10),None), ((10,-20,5),None),
    ((24,-16,5),None), ((24,5,5),None),
    ((19,16,5),'Answer2'), ((7,-38,5),None),
    ((-10,-20,0),None), ((-26,-19,0),None),
    ((-26,9,0),None), ((-26,18,0),None),
    ((-33,23,-12),None), ((-47,10,-12),None),
    ((-47,-2,-8),'Answer3'), ((-17,24,0),None),
    ((0,30,0),None), ((0,40,0),'Sanctum'),
    ((0,68,0),'Lead'), ((0,96,-4.5),None), ((0,109,-4.5),None),
]


# Room values follow ROOM_* in audio.h. Anchor each near a threshold or on
# a known walkable surface, including the rooms with several stacked floors.
ACOUSTICS = {
    1: {'Bindery':(-42,0,10),'Index':(-45,19,10),'Dormitory':(24,-17,5),
        'Passage':(41,-15,5),'Kitchen':(27,6,5),'Pantry':(40,3,5),
        'Table':(26,14,5),'Canteen':(24,37,0),'Vestry':(-43,0,0)},
    3: {'Shaft':(-18,-55,15),'Bells':(-18,-20,0),'Clock':(-26,17,0)},
    4: {'Porch':(1,-56,15),'Return':(0,-36,0),'Lesson':(-19,-21,10),
        'Stacks':(-26,-7,10),'Library':(-20,19,10),'Court':(-26,-6,0),
        'Exchange':(24,27,0),'Descent':(0,97,-4.5),'Landing':(0,110,-4.5)},
    5: {'Nave':(0,-26,0),'Choir':(0,48,.2),'Seal':(0,67,0)},
    6: {'Cistern':(-42,22,-12),'Records':(-47,10,-12)},
}


# Generic mechanisms take the same names as their pieces and light layers.
# A few words with no destination thing are inputs to the region script.
def marks(r):
    for name,p in FINDS:
        r.thing('crystal',p,0,1,name=name)
        x,y,z = p
        r.lamp((x,y,z+.42),(.16,.68,.34),2.3)
    for i,(at,target) in enumerate(ROUTE):
        r.thing('goal',at,0,i+1,name=f'Turn{i+1}',target=target)
    for sound,anchors in ACOUSTICS.items():
        for name,at in anchors.items():
            r.thing('room',at,0,sound,name='Echo'+name)
    r.thing('logic',(0,29,0),0,3,1,name='Accord',target='Screen')
    r.thing('sound',(0,31,0),0,9,126,23,name='Murmur')
    r.thing('sound',(-27,-18,10),0,8,115,9,name='Quill')
    r.thing('sound',(-20,-54,15),0,1,104,11,name='Breeze')
    r.thing('sound',(-26,3,.65),0,6,105,9,name='Rime')
    r.thing('beast',(-31,6,0),-50,6,1,8,name='FountainGuard')
    r.thing('beast',(25,46,0),180,11,1,5,name='Reader')


# The first return view looks back up to the same sill across all four floors.
def build(r):
    r.thing('start',(0,-57,15),90,name='FromMine')
    r.emit("ambient", (.065,.065,.104))
    shells(r)
    galleries(r)
    lower(r)
    shelf_path(r)
    nave(r)
    thresholds(r)
    west(r)
    east(r)
    undercroft(r)
    north(r)
    marks(r)
    r.storeys = {'loft':16,'books':11,'cells':6,'floor':1,'under':-11}
    r.sections = {'length':('x',0),'west':('x',-25),'span':('y',-20)}
