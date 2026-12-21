"""Build a compact bank of mono instruments and foley for the guest sequencer."""

from math import sin, pi, exp, tanh
import random

RATE = 25000
# Cue order matches enum Cue. Melodic roots are all D4.
D = 293.665
BANK = ['pick','gong','steel','draw','blow','ring','whoosh','wind','thunder','crack','bell',
        'zither','flute','drum','rim','bass','hat','bowl']


def instrument(name, t, noise, air):
    """Synthesize a single sample using inharmonic modes, tuned partials and colored noise."""
    a=2*pi*t
    h=a*D
    if name=='pick':
        return (.65*sin(h*2)+.25*sin(h*3))*exp(-19*t)
    if name=='gong':
        return sum(sin(a*f)*exp(-t*(i+1)) for i,f in enumerate([98,151,225,310,491,724,968]))*.34
    if name=='steel':
        return (.45*sin(a*1553)+.3*sin(a*2917)+.25*noise)*exp(-20*t)
    if name=='draw':
        return (.4*sin(a*(2233-1861*t))+.6*noise)*sin(t*35)*exp(-19*t)
    if name=='blow':
        return tanh(2*sin(a*(50+126*exp(-90*t)))+air*3+noise*.6)*exp(-14*t)
    if name=='ring':
        return sum(sin(a*f)*exp(-t*(i*3+4)) for i,f in enumerate([1175,1732,2360,3455,4967]))*.4+noise*.85*exp(-55*t)
    if name=='whoosh':
        return (air*4+noise*.18)*exp(-((t-.08)/.055)**2)
    if name=='wind':
        return (air*3+.25*sin(a*(310-400*t)))*exp(-((t-.09)/.063)**2)
    if name=='thunder':
        return tanh((air*6+.5*sin(h*(1+t))+.8*sin(h*.25))*min(1,.1+t*16))*exp(-4*t)
    if name=='crack':
        return (noise*exp(-21*t)+tanh(4*air+sin(a*(60+74*exp(-60*t))))*exp(-6*t))
    if name=='bell':
        return (.6*sin(a*880)+.3*sin(a*1318)+.1*sin(a*2600))*exp(-10*t)
    if name=='zither':
        bend=h+.22*(1-exp(-130*t))
        return sum(k*sin(bend*f)*exp(-t*(1.7+f*.85)) for f,k in
                   [(1,.64),(2.004,.31),(3.017,.17),(4.06,.11),(7.16,.12)])+noise*.3*exp(-140*t)
    if name=='flute':
        p=h+.56*sin(a*5.1)*min(1,t*7)-.9*(1-exp(-95*t))
        return (.71*sin(p)+.22*sin(2*p)+.08*sin(3*p)+.26*air)*min(1,t*11)*exp(-t*1.5)
    if name=='drum':
        p=a*80+2.6*(1-exp(-100*t))
        return (sin(p)+.36*sin(p*1.49)+air*1.2)*exp(-8*t)+noise*.55*exp(-120*t)
    if name=='rim':
        return (.45*sin(a*596)+.47*sin(a*776)+noise*.7)*exp(-32*t)
    if name=='bass':
        return (.84*sin(h)+.35*sin(2*h)+.21*sin(3*h))*exp(-t*5)
    if name=='hat':
        return (noise-air)*exp(-49*t)
    if name=='bowl':
        return (.62*sin(h)+.32*sin(h*2.72)+.16*sin(h*4.13))*exp(-2.5*t)
    raise ValueError(name)


def record():
    """Trim every tail to zero to keep the real-time one-shot player click free."""
    rng=random.Random(723)
    for name in BANK:
        duration={'gong':1.7,'ring':.95,'thunder':1,'crack':.76,'bell':.55,
                  'zither':1.28,'flute':1.58,'drum':.67,'bowl':1.5,'bass':.7}.get(name,.36)
        samples=[]
        air=0.
        for n in range(round(duration*RATE)):
            t=n/RATE
            noise=rng.uniform(-1,1)
            air=.87*air+.13*noise
            v=instrument(name,t,noise,air)
            fade=min(1,(duration-t)*10,t*2000)
            samples.append(round(tanh(v)*fade*23000))
        yield samples
