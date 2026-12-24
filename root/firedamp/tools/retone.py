#!/usr/bin/env python3
"""retone.py: write the colours that all strata share (pack.py, common) into the
look files that are there already, after they have been changed. The painted
colours stay as they are."""
import glob
import os
import struct

from pack import COLOURS, OWN, common

here = os.path.dirname(os.path.abspath(__file__))
tones, gives = common()
for path in sorted(glob.glob(os.path.join(here, '..', 'data', '*.look'))):
    data = bytearray(open(path, 'rb').read())
    for i in range(OWN):
        struct.pack_into('<I', data, i * 4, tones[i] & 0xFFFFFFFF)
        struct.pack_into('<I', data, (COLOURS + i) * 4, gives[i] & 0xFFFFFFFF)
    open(path, 'wb').write(data)
    print(os.path.basename(path), len(data))
