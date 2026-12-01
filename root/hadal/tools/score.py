"""Record the four original deck scores and HADAL's electromechanical sample bank."""
import math
from pathlib import Path
import random

ROOT = Path(__file__).resolve().parents[1]
RATE = 12500     # The cabinet interpolates two 25 kHz output samples per source sample.
PULSE = 2720     # An eighth note; two dotted beats make each bar.
BARS = 12
TAU = 2 * math.pi
rng = random.Random(7219)


def hz(note):
    """Use equal temperament with A4 at 440 Hz."""
    return 440 * 2 ** ((note-69)/12)


def tone(note, length, instrument):
    """Strike a glass tine, bow the pad, or pluck a low string with a decaying overtone."""
    f = hz(note)
    samples = []
    for i in range(round(length*RATE)):
        t = i / RATE
        a = TAU*f*t
        if instrument == "glass":
            env = min(t/.006,1)*math.exp(-4.1*t)
            value = math.sin(a+.9*math.exp(-8*t)*math.sin(2*a)) + .18*math.sin(3.01*a)
        elif instrument == "bass":
            env = min(t/.018,1)*math.exp(-3.6*t)
            value = math.sin(a) + .30*math.sin(2*a) + .11*math.sin(3*a)
        else:
            env = min(t/.19,1) * max(0,min((length-t)/.33,1))
            value = (math.sin(a) + .56*math.sin(1.003*a+1.1) + .18*math.sin(2*a)) * .65
        samples.append(value*env*min(1,(length-t)/.025))
    return samples


def percussion(kind):
    """Record a noise brush, a struck hull or a short falling-pitch kick drum."""
    length = {"kick":.26, "brush":.18, "tick":.065}[kind]
    samples=[]
    prev=0
    for i in range(int(RATE*length)):
        t=i/RATE
        n=rng.uniform(-1,1)
        if kind=="kick":
            a=TAU*(42*t+1.55*(1-math.exp(-40*t)))
            v=math.sin(a)*math.exp(-18*t)
        elif kind=="brush":
            v=(n*.58 + .4*math.sin(TAU*158*t)*math.exp(-9*t))*math.exp(-26*t)
        else:
            v=(n-prev)*.55*math.exp(-73*t)
        prev=n
        samples.append(v)
    return samples


def mix(track, start, note, gain):
    """Wrap releases into the opening bar so the cue loops without a cut."""
    for i,v in enumerate(note):
        track[(start+i)%len(track)] += v*gain


def song():
    """Arrange the descending bass, offbeat glass response, brushes and underwater echo."""
    track=[0.]*(BARS*6*PULSE)
    chords=[(38,53,57,64),(34,53,57,62),(31,50,55,58),(33,52,55,61),
            (38,53,57,65),(41,53,57,64),(36,52,55,62),(33,52,58,61),
            (34,50,53,60),(31,50,57,62),(33,52,58,61),(33,49,55,64)]
    for bar,(bass,a,b,c) in enumerate(chords):
        start=bar*6*PULSE
        for p,n in ((0,bass),(3,bass+12),(5,bass+7)):
            mix(track,start+p*PULSE,tone(n,.38 if p==0 else .21,"bass"),.29 if p==0 else .19)
        for n in (a,b,c):
            mix(track,start,tone(n,6*PULSE/RATE+.18,"pad"),.078)
        phrase=[(1,b+12),(3,c+12),(5,a+12)] if bar%2==0 else [(0,c+12),(2,b+12)]
        for p,n in phrase:
            note=tone(n,.68,"glass")
            mix(track,start+p*PULSE,note,.17)
            mix(track,start+(p+2)*PULSE,note,.057)
        for p in range(6):
            mix(track,start+p*PULSE,percussion("tick"),.046 if p%3 else .075)
        mix(track,start,percussion("kick"),.24)
        mix(track,start+3*PULSE,percussion("brush"),.14)
        if bar%4==3:
            mix(track,start+5*PULSE,percussion("brush"),.09)
    return track


def undertow():
    """The vault has a separate minor-key cue, alternating sonar replies over a running pulse."""
    track=[0.]*(6*6*PULSE)
    roots=(38,34,31,33,34,33)
    for bar,root in enumerate(roots):
        start=bar*6*PULSE
        for p,interval in enumerate((0,7,12,3,7,10)):
            mix(track,start+p*PULSE,tone(root+interval,.25,"bass"),.30 if p%3==0 else .19)
            mix(track,start+p*PULSE,percussion("tick"),.065)
        mix(track,start,percussion("kick"),.28)
        mix(track,start+3*PULSE,percussion("kick"),.17)
        for offset,interval in ((0,19),(2,24),(4,27)):
            hit=tone(root+interval,.81,"glass")
            mix(track,start+offset*PULSE,hit,.145)
            mix(track,start+(offset+1)*PULSE,hit,.08)
        mix(track,start,tone(root+12,1.43,"pad"),.13)
        mix(track,start+4*PULSE,percussion("brush"),.18)
    return track


def salvage():
    """A slow waltz for the lost mail steamer, with brass tines against the ship's timbers."""
    beat=4100
    track=[0.]*(8*3*beat)
    for bar,(low,melody) in enumerate(((43,71),(38,69),(40,67),(35,66),
                                       (36,64),(43,67),(38,69),(38,66))):
        start=bar*3*beat
        mix(track,start,tone(low,.64,"bass"),.31)
        for pulse in (1,2):
            mix(track,start+pulse*beat,tone(low+19,.30,"glass"),.12)
            mix(track,start+pulse*beat,percussion("brush"),.07)
        mix(track,start,tone(melody,.83,"pad"),.27)
        mix(track,start+2*beat,tone(melody+3,.43,"glass"),.17)
        mix(track,start,percussion("kick"),.24)
    return track


def bellows():
    """Overlapping ascending glass figures climb through the two garden chimneys."""
    pulse=2050
    track=[0.]*(8*6*pulse)
    for bar,low in enumerate((48,43,46,41,48,43,41,43)):
        start=bar*6*pulse
        mix(track,start,tone(low,.85,"bass"),.25)
        mix(track,start,tone(low+19,1.13,"pad"),.15)
        for beat,interval in enumerate((12,19,24,16,23,28)):
            note=tone(low+interval,.43,"glass")
            mix(track,start+beat*pulse,note,.18 if beat%3==0 else .12)
            mix(track,start+(beat+2)*pulse,note,.05)
        mix(track,start+3*pulse,percussion("brush"),.14)
    return track


def effect(name, notes, length):
    """Give each coil and reward its own attack, decay and resonant material."""
    a=[0.] * round(length*RATE)
    for i in range(len(a)):
        t=i/RATE
        n=rng.uniform(-1,1)
        if name=="FLIP":
            a[i]=(.57*n+.6*math.sin(TAU*(105*t+.8*(1-math.exp(-90*t)))))*math.exp(-76*t)
        elif name=="KICK":
            a[i]=(.25*n+.85*math.sin(TAU*(64*t+1.3*(1-math.exp(-40*t)))))*math.exp(-25*t)
        elif name=="SPRING":
            a[i]=(.2*n+math.sin(TAU*(98*t+200*t*t)+1.4*math.sin(500*t))*.7)*math.exp(-9*t)
        elif name=="DRAIN":
            a[i]=math.sin(TAU*(176*t-110*t*t))*.8*math.exp(-5*t)
        elif name=="BUZZ":
            a[i]=(.5*math.sin(420*t)+.25*math.sin(1260*t)+.2*n)*math.exp(-5*t)
    for when,note in notes:
        wave=tone(note,max(.06,length-when),"glass")
        for j,v in enumerate(wave):
            pos=round(when*RATE)+j
            if pos<len(a): a[pos]+=v*.78
    return a


def pcm(samples, gain):
    """Quantize the mastered stem to signed eight-bit PCM inside the ROM."""
    return bytes(round(max(-1,min(1,x*gain))*126)&255 for x in samples)


def record():
    """Keep the effect offsets and the packed sample bank in lockstep."""
    music=song()
    (ROOT/"art/groove.rom").write_bytes(pcm(music,1.35))
    lower=undertow()
    (ROOT/"art/undertow.rom").write_bytes(pcm(lower,1.35))
    effects=[("FLIP",[],.085),("KICK",[],.18),("SPRING",[],.34),("BELL",[(0,77)],.44),
             ("METAL",[(0,70),(.045,77)],.28),("DRAIN",[],.55),("BUZZ",[],.36),
             ("CHIME",[(0,74),(.085,77),(.17,81)],.59),
             ("DIVE",[(0,74),(.10,69),(.21,62),(.31,57)],.76),
             ("PEARL",[(0,74),(.10,77),(.20,81),(.30,86),(.40,89)],.92)]
    bank=bytearray()
    lines=["/* Generated by tools/score.py from the original score and coil sampler. */",
           "#define MUSIC_SAMPLES "+str(len(music)), "#define DEEP_SAMPLES "+str(len(lower))]
    for name,notes,duration in effects:
        clip=pcm(effect(name,notes,duration),.92)
        lines.extend([f"#define {name}_AT {len(bank)}",f"#define {name}_LEN {len(clip)}"])
        bank.extend(clip)
    lines.append(f"#define STRIKE_SAMPLES {len(bank)}")
    (ROOT/"art/strikes.rom").write_bytes(bank)
    for name,cue in (("salvage",salvage()),("bellows",bellows())):
        (ROOT/"art"/(name+".rom")).write_bytes(pcm(cue,1.35))
        lines.append(f"#define {name.upper()}_SAMPLES {len(cue)}")
    (ROOT/"sounds.h").write_text("\n".join(lines)+"\n")


if __name__=="__main__":
    record()
