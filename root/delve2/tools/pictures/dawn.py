"""The same village under a clear sky. Keep the new spans last in the directory."""
import numpy as np
from PIL import Image
from .town import sky


# The three strips must have the same angular origin as the wet ones.
def paintings():
    yield from sky(morning=True)


# The soft gradients must quantize the same way across strip boundaries.
# Save a place for the small white disc among the much larger gold clouds.
def swatches(spans):
    field = np.concatenate([rgb for _,rgb,_,_ in spans],axis=1)
    sky = Image.fromarray(field).quantize(31,dither=Image.Dither.NONE)
    sky.putpalette(sky.getpalette()+[255,255,238])
    return sky
