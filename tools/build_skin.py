#!/usr/bin/env python3
"""Builds assets/background.jpg (artwork without knobs/values/menu text) and assets/cap.png
(a knob cap sprite without its pointer) from the full amp artwork.  usage: build_skin.py art.png assets/"""
import sys, numpy as np, cv2
art, out = sys.argv[1], sys.argv[2]
im = cv2.imread(art); rng = np.random.default_rng(7)
H, W = im.shape[:2]
KX = [296, 493, 690, 887, 1084]
ROWS = [(422.5, 374, 496), (581.5, 533, 655), (736.5, 688, 808)]   # cap cy, patch y0, y1

def fill_h(img, x0, y0, x1, y1):
    """horizontal-brushed metal: interpolate each row between its left/right neighbours, add streak grain."""
    L = img[y0:y1, x0-8:x0-3].astype(np.float32); R = img[y0:y1, x1+3:x1+8].astype(np.float32)
    lm, rm = L.mean(1), R.mean(1)                       # (rows,3)
    sd = np.concatenate([L - lm[:, None], R - rm[:, None]], 1).std()
    t = np.linspace(0, 1, x1 - x0)[None, :, None]
    base = lm[:, None] * (1 - t) + rm[:, None] * t
    n = rng.normal(0, 1, (y1 - y0, x1 - x0, 1)).astype(np.float32)
    n = cv2.blur(n, (9, 1)).reshape(y1 - y0, x1 - x0, 1) * 2.2 * sd
    n2 = rng.normal(0, 1, (y1 - y0, x1 - x0, 1)).astype(np.float32) * 0.5 * sd
    img[y0:y1, x0:x1] = np.clip(base + n + n2, 0, 255).astype(np.uint8)

def fill_col(img, x0, y0, x1, y1, sx):
    col = img[y0:y1, sx:sx+6].astype(np.float32).mean(1, keepdims=True)
    img[y0:y1, x0:x1] = np.repeat(col, x1 - x0, 1).astype(np.uint8)

bg = im.copy()
for r, (cy, y0, y1) in enumerate(ROWS):
    for i in range(5 if r < 2 else 3):
        cx = KX[i]; fill_h(bg, cx - 68, y0, cx + 68, y1)
# combo/menu text (keep frame + chevron)
fill_col(bg, 1230, 410, 1352, 446, 1346)
fill_col(bg, 1441, 410, 1553, 446, 1556)
fill_col(bg, 1274, 568, 1482, 604, 1488)
cv2.imwrite(f"{out}/background.jpg", bg, [cv2.IMWRITE_JPEG_QUALITY, 94])

# knob cap sprite from the GAIN knob, pointer removed
cx, cy, R = 294.5, 424.5, 37.0
x0, y0, S = 252, 382, 85
crop = im[y0:y0+S, x0:x0+S].copy()
mask = np.zeros((S, S), np.uint8); mask[393-y0:419-y0, 291-x0:297-x0] = 255
crop = cv2.inpaint(crop, mask, 4, cv2.INPAINT_TELEA)
yy, xx = np.mgrid[0:S, 0:S]; d = np.hypot(xx + x0 - cx + 0.5, yy + y0 - cy + 0.5)   # pixel centres
a = np.clip((R - d) / 1.6, 0, 1)
rgba = np.dstack([crop, (a * 255).astype(np.uint8)])
cv2.imwrite(f"{out}/cap.png", rgba)
print("ok", bg.shape, rgba.shape)
