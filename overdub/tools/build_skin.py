#!/usr/bin/env python3
"""Builds assets/background.jpg (artwork without knobs / values / dropdown text) and assets/cap.png
(a knob cap + skirt sprite without its pointer).  usage: build_skin.py art.png assets/"""
import sys, numpy as np, cv2
art, out = sys.argv[1], sys.argv[2]
im = cv2.imread(art); rng = np.random.default_rng(11)

KNOBS = [(265.5, 376), (577.5, 376), (890.5, 376), (1201.5, 376), (1516.5, 376),
         (322.5, 678), (699.5, 678), (1078.5, 678), (1454.5, 678)]
ROW_RECT = {376: (293, 490), 678: (592, 783)}

def fill_h(img, x0, y0, x1, y1):
    L = img[y0:y1, x0-8:x0-3].astype(np.float32); R = img[y0:y1, x1+3:x1+8].astype(np.float32)
    lm, rm = L.mean(1), R.mean(1)
    sd = np.concatenate([L - lm[:, None], R - rm[:, None]], 1).std()
    t = np.linspace(0, 1, x1 - x0)[None, :, None]
    base = lm[:, None] * (1 - t) + rm[:, None] * t
    n = rng.normal(0, 1, (y1 - y0, x1 - x0, 1)).astype(np.float32)
    n = cv2.blur(n, (9, 1)).reshape(y1 - y0, x1 - x0, 1) * 2.2 * sd
    n2 = rng.normal(0, 1, (y1 - y0, x1 - x0, 1)).astype(np.float32) * 0.5 * sd
    img[y0:y1, x0:x1] = np.clip(base + n + n2, 0, 255).astype(np.uint8)

bg = im.copy()
for cx, cy in KNOBS:
    y0, y1 = ROW_RECT[cy]; x0 = int(round(cx)) - 97
    fill_h(bg, x0, y0, x0 + 194, y1)
# "3 Guitars" text inside the dropdown (frame + chevron stay)
col = bg[118:160, 1625:1631].astype(np.float32).mean(1, keepdims=True)
bg[118:160, 1428:1622] = np.repeat(col, 1622 - 1428, 1).astype(np.uint8)
cv2.imwrite(f"{out}/background.jpg", bg, [cv2.IMWRITE_JPEG_QUALITY, 94])

# cap + skirt sprite from the DELAY knob (cap centre 265.5,376.5), pointer removed
x0, y0, S = 194, 305, 144
crop = im[y0:y0+S, x0:x0+S].copy()
gx0, gx1 = 262 - x0, 271 - x0                      # pointer groove columns
for yy_ in range(323 - y0, 356 - y0):               # bridge the groove row by row from its neighbours
    l = crop[yy_, gx0-3:gx0].astype(np.float32).mean(0); r = crop[yy_, gx1:gx1+3].astype(np.float32).mean(0)
    for k, xx_ in enumerate(range(gx0, gx1)):
        t = (k + 0.5) / (gx1 - gx0); crop[yy_, xx_] = (l * (1 - t) + r * t).astype(np.uint8)
yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
ecx, ecy, rx, ry = 71.5, 74.5, 67.0, 64.0
d = np.sqrt(((xx + 0.5 - ecx - 0.5) / rx) ** 2 + ((yy + 0.5 - ecy - 0.5) / ry) ** 2)
a = np.clip((1.0 - d) * 36.0 / 1.0, 0, 1)      # ~1.8 px feather
cv2.imwrite(f"{out}/cap.png", np.dstack([crop, (a * 255).astype(np.uint8)]))
print("ok")
