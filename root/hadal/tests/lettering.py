"""Check that shipping ROM captions have exactly the solid dot masks used by the guest."""
from pathlib import Path
import re
import struct
import sys

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"tools"))
from plate_codec import unpack

GLYPHS={c:tuple(map(int,bits.split(","))) for bits,c in
        re.findall(r"\{([\d,]+)\}, /\* (.) \*/",(ROOT/"alphabet.inc").read_text())}


def inscription(plate, x, y, words, ink, ground):
    """Check every dot and counter of a finished legend, including the spaces between glyphs."""
    pixels=unpack((ROOT/"art"/(plate+".rom")).read_bytes(),320*236)
    for index,c in enumerate(words):
        glyph=GLYPHS[c] if c!=" " else (0,0,0,0,0)
        for col,bits in enumerate((*glyph,0)):
            for row in range(7):
                px=x+index*6+col
                py=y+row
                actual=struct.unpack_from("<H",pixels,2*(320*py+px))[0]
                expected=ink if bits & (1<<row) else ground
                if actual!=expected:
                    raise ValueError(f"{plate} {words!r} at ({px},{py}): expected "
                                     f"opaque ink {expected:#05x}, read {actual:#05x}")


def check_glass():
    """Test the signed backglass and each plate separately to catch stale or softened ROMs."""
    inscription("backglass",144,222,"GPT-6.2-ASTRA / OPENAI CODEX",0xbef,0x321)
    inscription("backglass",236,187,"CHART ROOM",0xbef,0x321)
    for plate,deck in (("playfield","SONAR SHELF"),("meridian","MERIDIAN WRECK"),
                       ("garden","GLASS GARDEN"),("vault","BLACKWATER")):
        inscription(plate,210,31,deck,0xbef,0x210)
        inscription(plate,211,48,"SCORE",0xbd8,0x210)
        inscription(plate,209,218,"HOLD Z/M TO CATCH",0xbef,0x331)
        inscription(plate,209,227,"SPACE SERVE",0xbd8,0x331)


if __name__=="__main__":
    check_glass()
    print("HADAL native lettering passed on all five plates")
