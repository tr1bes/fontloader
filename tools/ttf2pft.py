# ttf2pft.py - TTF -> Tribes 1.40 / xFont .pft + .pft.NNN.png pages (the Python version of
# FontLoader's Font::load; the format is in ../docs/PFT-FORMAT.md).
# usage: python ttf2pft.py font.ttf size outdir name      (needs Pillow)
# Copy the files into the game's config folder before the game starts (xFont scans at startup).
import struct, sys, os
from PIL import Image, ImageFont, ImageDraw

ttf, size, outdir, name = sys.argv[1:5]
size = int(size)
# one page block: PBMP, head (2, 256, 256, 8, 9), data (65536 zero bytes), DETL 4, PiDX 0x470
block = (b'PBMP' + struct.pack('<I', 0) + b'head' + struct.pack('<6I', 20, 2, 256, 256, 8, 9)
         + b'data' + struct.pack('<I', 0x10100) + bytes(65536)
         + b'DETL' + struct.pack('<I', 4) + b'PiDX' + struct.pack('<I', 0x470))
assert len(block) == 65596

font = ImageFont.truetype(ttf, size)
asc, desc = font.getmetrics()             # pixels above / below the baseline
PAGE = 256
pages = [Image.new('RGBA', (PAGE, PAGE), (255, 255, 255, 0))]
recs = [(0, 0, 0, 0, 0, 0, 0, 0)] * 256
x = y = 0; rowh = 0; pad = 2
for c in range(32, 256):
    ch = bytes([c]).decode('cp1252', errors='replace')
    if ch == '\ufffd':
        continue
    adv = int(round(font.getlength(ch)))
    l, t, r, b = font.getbbox(ch, anchor='ls')   # relative to the baseline: t < 0 above
    if r <= l or b <= t:                          # blank glyph (space): advance only
        recs[c] = (0, 0, 0, adv, 0, 0, 0, 0)
        continue
    # draw the glyph box from x=0 (left bearing folded into the box) so width ~ advance
    gl = min(0, l); gr = max(adv, r)
    w = gr - gl; h = max(b, 0) - t           # marks above the baseline (" ' ^) get rows down to it
    if x + w + pad > PAGE:
        x = 0; y += rowh + pad; rowh = 0
    if y + h + pad > PAGE:
        pages.append(Image.new('RGBA', (PAGE, PAGE), (255, 255, 255, 0)))
        x = y = 0; rowh = 0
    pg = pages[-1]
    mask = Image.new('L', (w, h), 0)
    ImageDraw.Draw(mask).text((-gl, -t), ch, font=font, fill=255, anchor='ls')
    glyph = Image.new('RGBA', (w, h), (255, 255, 255, 0)); glyph.putalpha(mask)
    pg.alpha_composite(glyph, (x, y))
    below = max(0, b)                     # rows below the baseline
    recs[c] = (len(pages) - 1, x, y, w, h, below, 0, 0)
    x += w + pad; rowh = max(rowh, h)

n = len(pages)
height = asc + desc
hdr = struct.pack('<13I', 2, 69, 0, 256, height, height, 0, 0, asc, 65536, 65536, 1, 256)
table = b''.join(struct.pack('<H', i) for i in range(256))
recb = b''.join(struct.pack('<8B', *r) for r in recs)
pbma = b'PBMA' + struct.pack('<I', n * 65596) + b'head' + struct.pack('<III', 8, 5, n)
body = hdr + table + recb + pbma + block * n + b'\0\0\0\0'
data = b'PFON' + struct.pack('<I', len(body) + 8 - 12) + body
assert len(data) == 0xa54 + n * 65596 + 4, (len(data), n)
os.makedirs(outdir, exist_ok=True)
open(os.path.join(outdir, name + '.pft'), 'wb').write(data)
for i, p in enumerate(pages):
    p.save(os.path.join(outdir, '%s.pft.%03d.png' % (name, i)))
print(name, 'pages', n, 'asc', asc, 'desc', desc, 'A', recs[65], 'g', recs[103])
