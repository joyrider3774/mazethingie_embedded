#!/usr/bin/env python3
"""Makes the PlayStation 2 memory card icon (.icn) of the game's save from its box art.

  python tools/ps2icn.py metadata/boxart.png platforms/ps2/icon.icn

The icon is a flat square standing on the browser's floor, the box art as its 128x128 texture,
with one shape and an animation of one frame that holds it still. The file is what icon.sys names
for the list, copy and delete icons, see PlatformPS2.cpp.

The format: a header (file id 0x00010000, the number of shapes, the texture type, 1.0f, the number
of vertices), then every vertex as a position for each shape (4 x int16, 4096 = 1.0), a normal
(4 x int16), a texture coordinate (2 x int16, 4096 = 1.0) and a colour (4 x uint8, 0x80 = full),
then the animation header and its frames, then the texture as 128x128 pixels of 16 bits, red in the
lowest five bits and the top bit set.
"""
import struct
import sys

from PIL import Image

ONE = 4096


def icn(box):
    tex = box.convert("RGB").resize((128, 128), Image.NEAREST)
    # x from -1 to 1, y from -2 (top) to 0 (the floor): the browser counts y downwards
    corners = {"tl": (-ONE, -2 * ONE, 0.0, 0.0), "tr": (ONE, -2 * ONE, 1.0, 0.0),
               "bl": (-ONE, 0, 0.0, 1.0), "br": (ONE, 0, 1.0, 1.0)}
    triangles = ["tl", "tr", "bl", "tr", "br", "bl"]
    out = bytearray()
    # texture type 0x07: a texture that is not compressed
    out += struct.pack("<IIIfI", 0x00010000, 1, 0x07, 1.0, len(triangles))
    for name in triangles:
        x, y, u, v = corners[name]
        out += struct.pack("<hhhh", x, y, 0, 0)
        out += struct.pack("<hhhh", 0, 0, -ONE, 0)
        out += struct.pack("<hh", int(u * ONE), int(v * ONE))
        out += struct.pack("<BBBB", 0x80, 0x80, 0x80, 0x80)
    # the animation: one frame of the one shape, held
    out += struct.pack("<IIfII", 0x01, 1, 1.0, 0, 1)
    out += struct.pack("<IIII", 0, 1, 1, 0)
    out += struct.pack("<ff", 1.0, 1.0)
    for y in range(128):
        for x in range(128):
            r, g, b = tex.getpixel((x, y))
            out += struct.pack("<H", 0x8000 | (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10))
    return bytes(out)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    data = icn(Image.open(sys.argv[1]))
    open(sys.argv[2], "wb").write(data)
    print("%s: %d bytes" % (sys.argv[2], len(data)))
