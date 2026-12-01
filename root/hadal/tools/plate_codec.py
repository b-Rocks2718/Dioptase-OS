"""Pack exact native-color pixels with packets that end inside an eight-row transfer band."""
from collections import defaultdict, deque
import struct

WIDTH=320
BAND=8*WIDTH
COPY=0x8000


def pack(raw):
    """Emit literal spans and backward pixel copies. Copies may overlap, like a run of one ink."""
    pixels=struct.unpack(f"<{len(raw)//2}H",raw)
    history=defaultdict(lambda:deque(maxlen=12))
    stream=[]
    start=0
    while start<len(pixels):
        end=min(start+BAND,len(pixels))
        i=start
        literals=i
        while i<end:
            best=0
            distance=0
            key=pixels[i:i+3]
            if i+3<=end:
                for at in reversed(history[key]):
                    if i-at>65535:
                        break
                    n=3
                    while i+n<end and pixels[at+n]==pixels[i+n]:
                        n+=1
                    if n>best:
                        best,distance=n,i-at
                        if i+n==end:
                            break
            if best:
                if i>literals:
                    stream.extend((i-literals,*pixels[literals:i]))
                stream.extend((COPY|best,distance))
                advance=best
                literals=i+advance
            else:
                advance=1
            for j in range(i,i+advance):
                history[pixels[j:j+3]].append(j)
            i+=advance
        if literals<end:
            stream.extend((end-literals,*pixels[literals:end]))
        start=end
    return struct.pack(f"<{len(stream)}H",*stream)


def unpack(data, count):
    """Read the press format back, verifying source bounds and every guest service boundary."""
    words=struct.unpack(f"<{len(data)//2}H",data)
    pixels=[]
    i=0
    while i<len(words):
        header=words[i]
        n=header & (COPY-1)
        i+=1
        if not 0<n<=min(BAND-len(pixels)%BAND,count-len(pixels)):
            raise ValueError(f"plate span at word {i-1} crosses a band or image boundary")
        if header & COPY:
            if i>=len(words) or not 0<words[i]<=len(pixels):
                raise ValueError(f"invalid backwards distance at plate word {i}")
            distance=words[i]
            i+=1
            for _ in range(n):
                pixels.append(pixels[-distance])
        else:
            if i+n>len(words):
                raise ValueError(f"truncated literal span at plate word {i}")
            pixels.extend(words[i:i+n])
            i+=n
    if len(pixels)!=count:
        raise ValueError(f"plate contains {len(pixels)} pixels, expected {count}")
    return struct.pack(f"<{count}H",*pixels)
