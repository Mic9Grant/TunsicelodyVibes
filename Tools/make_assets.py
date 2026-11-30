# © 2026 Danvion Michael Grant — all rights reserved
# Builds Assets/background.jpg, Assets/disc.png and Assets/arm.png from the
# turntable artwork (top-left frame = arm up, second frame = arm down).
# Usage: python3 make_assets.py <artwork.png> <AssetsFolder>
import sys, numpy as np, cv2
from PIL import Image, ImageFilter, ImageDraw

src, out = sys.argv[1], sys.argv[2]
sheet = Image.open(src).convert("RGB")
fw, fh = sheet.width // 3, sheet.height // 3
frame = np.asarray(sheet.crop((fw, 0, 2 * fw, fh))).copy()   # arm-down frame (native 512x341)
S = 3                                  # native -> background pixels (logical x1.5, background is 2x)
W, H = 2560, 1600                      # 2x of the 1280x800 window

# 1. remove the painted fader caps (we draw live caps on top) by copying slot texture from below
def patch(x0, y0, x1, y1, dy):
    frame[y0:y1, x0:x1] = frame[y0 + dy:y1 + dy, x0:x1]
patch(68, 164, 95, 180, 22)    # pitch fader
patch(423, 165, 443, 180, 17)  # wow & flutter
patch(448, 165, 467, 180, 17)  # vinyl crackle
patch(473, 154, 493, 174, 22)  # output

deck = Image.fromarray(frame).resize((fw * S, fh * S), Image.LANCZOS)
deck = deck.filter(ImageFilter.UnsharpMask(radius=2, percent=90, threshold=2))
deckA = np.asarray(deck).copy()

# 2. disc + arm mask
cx, cy, r = 272.5 * S, 158.5 * S, 134.6 * S
poly = [(452, 66), (440, 85), (430, 102), (421, 120), (415, 138), (410, 150), (403, 168), (396, 186), (386, 198), (371, 210), (358, 218), (345, 226)]
mask = Image.new("L", deck.size, 0)
d = ImageDraw.Draw(mask)
d.line([(x * S, y * S) for x, y in poly], fill=255, width=int(11 * S), joint="curve")
d.polygon([(x * S, y * S) for x, y in [(316, 222), (352, 204), (377, 212), (364, 242), (340, 254), (318, 250)]], fill=255)
mk = np.asarray(mask).astype(np.float32) / 255
gray = cv2.cvtColor(deckA, cv2.COLOR_RGB2GRAY).astype(np.float32)
yy, xx = np.mgrid[0:deckA.shape[0], 0:deckA.shape[1]]
dist = np.hypot(xx - cx, yy - cy)
inDisc = dist < r
armSel = (mk > 0.5) & ((gray > 52) | (dist > r - 8))
cart = np.zeros_like(mk, dtype=bool)
cart[int(202 * S):int(256 * S), int(314 * S):int(380 * S)] = True
armSel |= (mk > 0.5) & cart
armSel = cv2.dilate(armSel.astype(np.uint8), np.ones((5, 5), np.uint8)).astype(bool) & (mk > 0.2)
armAlpha = cv2.GaussianBlur(armSel.astype(np.float32), (5, 5), 1.2)

# clean disc: fill arm pixels with grooves from the same radius at another angle
def rotd(a):
    return cv2.warpAffine(deckA, cv2.getRotationMatrix2D((cx, cy), a, 1.0), (deckA.shape[1], deckA.shape[0])).astype(np.float32)
rot = 0.5 * rotd(100) + 0.5 * rotd(-110)
fm = (mk > 0.1).astype(np.uint8)
cv2.circle(fm, (int(356 * S), int(246 * S)), int(14 * S), 1, -1)        # cartridge glow
fm = cv2.dilate(fm, np.ones((31, 31), np.uint8)).astype(np.float32)
fw8 = cv2.GaussianBlur(fm, (0, 0), 6)[..., None] * inDisc[..., None]
clean = (deckA * (1 - fw8) + rot * fw8).astype(np.uint8)
R = int(np.ceil(r)) + 2
x0, y0 = int(round(cx)) - R, int(round(cy)) - R
disc = clean[y0:y0 + 2 * R, x0:x0 + 2 * R]
dd = dist[y0:y0 + 2 * R, x0:x0 + 2 * R]
alpha = np.clip((r - dd) / 2.0 + 0.5, 0, 1)
Image.fromarray(np.dstack([disc, (alpha * 255).astype(np.uint8)])).save(f"{out}/disc.png", optimize=True)

ys, xs = np.where(armAlpha > 0.02)
ax0, ay0, ax1, ay1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
arm = np.dstack([deckA[ay0:ay1, ax0:ax1], (armAlpha[ay0:ay1, ax0:ax1] * 255).astype(np.uint8)])
Image.fromarray(arm).save(f"{out}/arm.png", optimize=True)
print("disc", x0 / 2, y0 / 2, 2 * R / 2, "arm", ax0 / 2, ay0 / 2, (ax1 - ax0) / 2, (ay1 - ay0) / 2)

# 3. full background: deck top-left, brushed-metal extension right + bottom, wood cheeks
rng = np.random.default_rng(7)
base = np.array([40, 41, 44], np.float32)
streak = rng.normal(0, 1, (H, W)).astype(np.float32)
streak = cv2.GaussianBlur(streak, (0, 0), sigmaX=40, sigmaY=0.6) * 22
fine = rng.normal(0, 3.0, (H, W)).astype(np.float32)
shade = np.linspace(1.08, 0.86, H)[:, None]
metal = np.clip((base[None, None, :] + (streak + fine)[..., None]) * shade[..., None], 0, 255)
bg = metal.astype(np.uint8)
wood = np.asarray(deck)[:, 0:24]                         # left wood cheek of the artwork
woodTall = cv2.resize(wood, (24, H), interpolation=cv2.INTER_LINEAR)
bg[:, 0:24] = woodTall
bg[:, W - 24:W] = woodTall[:, ::-1]
bg[0:deck.height, 0:deck.width] = np.asarray(deck)
img = Image.fromarray(bg)
dr = ImageDraw.Draw(img)
def bevel(x0, y0, x1, y1):
    dr.rectangle([x0, y0, x1, y1], outline=(18, 18, 20), width=4)
    dr.line([(x0 + 4, y0 + 4), (x1 - 4, y0 + 4)], fill=(92, 94, 98), width=2)
    dr.line([(x0 + 4, y1 - 4), (x1 - 4, y1 - 4)], fill=(14, 14, 16), width=2)
def screw(x, y):
    dr.ellipse([x - 11, y - 11, x + 11, y + 11], fill=(70, 72, 76), outline=(15, 15, 16), width=3)
    dr.line([(x - 7, y - 4), (x + 7, y + 4)], fill=(20, 20, 22), width=4)
bevel(deck.width - 6, 6, W - 30, deck.height - 4)
bevel(30, deck.height + 6, W - 30, H - 10)
for x, y in [(deck.width + 22, 30), (W - 54, 30), (deck.width + 22, deck.height - 30), (W - 54, deck.height - 30),
             (54, H - 34), (W - 54, H - 34), (54, deck.height + 30), (W - 54, deck.height + 30)]:
    screw(x, y)
img.save(f"{out}/background.jpg", quality=90, optimize=True)
