#!/usr/bin/env python3
"""Instant109 conclusion image: synthetic diagram only (not a game
screenshot).  Sky/ground bands are schematic, colours approximate."""
from PIL import Image, ImageDraw, ImageFont

img = Image.new('RGB', (1080, 1350), (26, 17, 11))
d = ImageDraw.Draw(img)
try:
    f1 = ImageFont.truetype(
        '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 60)
    f2 = ImageFont.truetype(
        '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 38)
except Exception:
    f1 = f2 = ImageFont.load_default()
lines = [('Falcon Instant109', f1), ('', f2),
         ('SPAN FORMAT DECODED', f1),
         ('slot73: di=y -> y*80, bx=80', f2),
         ('slot74: count,(x0,x1,color)*', f2),
         ('0xABCD = SMC placeholder', f2),
         ('lifter now reads operand', f2), ('', f2),
         ('original chain, no host model', f2),
         ('slot74 1482 rows, x 0..319', f2),
         ('474240 gradient pixels', f2),
         ('sky 186-193 / ground 200-203', f2),
         ('flight still not through', f2)]
y = 70
for t, f in lines:
    d.text((60, y), t, fill=(240, 230, 210), font=f)
    y += 84
# synthetic gradient schematic (labelled in the one-page note)
for i in range(8):
    d.rectangle([60, y + i * 14, 1020, y + i * 14 + 13],
                fill=(70 + i * 18, 110 + i * 14, 180))
for i in range(4):
    d.rectangle([60, y + 112 + i * 14, 1020, y + 112 + i * 14 + 13],
                fill=(90 + i * 30, 70 + i * 18, 35))
img.save('/home/hatch/workspace/proactivity/'
         'falcon-flight-instant109-20261221/'
         'falcon-flight-instant109-結論圖-20261221.png')
print('saved')
