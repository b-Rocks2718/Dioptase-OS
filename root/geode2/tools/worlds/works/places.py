"""Post numbers trace the loading route, both shops and the two doorways.
Keep the arrival space beside each post free of machines and conductors.
"""
POSTS = [(117,30,215,-124),(97,30,188,-120),(86,39,172,-96),
         (65,30,140,-90),(45,30,112,-45),(43,60,96,0),
         (171,30,128,-90),(168,36,117,-20),(154,30,149,-45),(121,30,156,-90)]


def build(w):
    """Set the posts after all the fixtures so the records are contiguous."""
    # The first post offers the shed or the fork. Both shops are visible there.
    onward = (10,3,4,5,6,0,8,0,7,4)
    for n,(x,y,z,yaw) in enumerate(POSTS,1):
        w.mark("lamp",x+.5,y,z+.5,yaw=yaw,number=n,next=onward[n-1],next2={1:2,10:9}.get(n,0))
    for i,(x,y,z) in enumerate(((118,30,215),(85,39,172),(42,60,96),(167,36,117),
                                 (120,30,155),(122,10,123)),1):
        w.mark("flower",x+.5,y,z+.5,number=i)
