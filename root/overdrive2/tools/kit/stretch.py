"""A day run follows consecutive pieces of up to five roads. Only its
two lines count as things, so even a long circuit needs two save slots.
The signs on the edge numbers describe the driving direction. A change
of road may enter the new one from either end.
"""


def stretch(w, number, *legs):
    """Place after the last junction. Each leg gives its road and its
    first and last metres, in driving order. None means the road's end."""
    if not 1 <= number <= 12 or not 1 <= len(legs) <= 5:
        raise ValueError(f"stretch {number}: expected 1..12 and one to five legs")
    count = 0
    for road in w.roads:
        road.number = count
        count += len(road.edges())
    first, last = [], []
    for r, a, b in legs:
        a = r.length if a is None else a
        b = r.length if b is None else b
        if a == b:
            raise ValueError(f"stretch {number}: empty leg of {r.name}")
        sign = 1 if b > a else -1
        first.append(sign*(1+r.edge_of(a+sign*.001)[0]))
        last.append(sign*(1+r.edge_of(b-sign*.001)[0]))
    for end, edges in enumerate((first,last)):
        road, a, b = legs[-1 if end else 0]
        w.thing("stretch",road,b if end else a,name=f"line_{number}_{end}",
                p=(number,end,len(legs),*edges))
