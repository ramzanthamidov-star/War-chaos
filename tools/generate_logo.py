#!/usr/bin/env python3
"""War Chaos logo v3"""
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import math

S = 1024
img = Image.new('RGBA', (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)

# Sky gradient
stops = [(0.0, (16, 24, 58)), (0.35, (38, 52, 96)), (0.62, (120, 82, 96)), (0.80, (228, 128, 72)), (1.0, (255, 178, 96))]
for y in range(S):
    t = y / S
    for i in range(len(stops) - 1):
        t0, c0 = stops[i]; t1, c1 = stops[i + 1]
        if t0 <= t <= t1:
            u = (t - t0) / (t1 - t0)
            r = int(c0[0] + (c1[0] - c0[0]) * u)
            g = int(c0[1] + (c1[1] - c0[1]) * u)
            b = int(c0[2] + (c1[2] - c0[2]) * u)
            d.line([(0, y), (S, y)], fill=(r, g, b, 255))
            break

# Sun
sun = Image.new('RGBA', (S, S), (0, 0, 0, 0))
sund = ImageDraw.Draw(sun)
sx, sy, sr = int(S*0.46), int(S*0.68), int(S*0.07)
for rad in range(int(sr*3.2), 0, -4):
    a = int(26 * (1 - rad/(sr*3.2)) ** 1.5)
    sund.ellipse([sx-rad, sy-rad, sx+rad, sy+rad], fill=(255, 190, 100, a))
sund.ellipse([sx-sr, sy-sr, sx+sr, sy+sr], fill=(255, 224, 160, 255))
img.alpha_composite(sun)

SIL = (12, 10, 18, 255)
RIM = (255, 150, 70, 255)
sc = S/1024.0

scene = Image.new('RGBA', (S, S), (0, 0, 0, 0))
sd = ImageDraw.Draw(scene)

# Ground
gy = int(S * 0.88)
sd.polygon([(0, gy+6), (S*0.28, gy - 14), (S*0.55, gy + 2), (S*0.8, gy - 20), (S, gy - 8), (S, S), (0, S)], fill=(8, 12, 8, 255))

# Tank
tx, ty = int(S*0.06), int(S*0.815)
def T(x, y): return (tx + x*sc, ty + y*sc)
sd.rounded_rectangle([T(0, 96)[0], T(0, 96)[1], T(400, 190)[0], T(400, 190)[1]], radius=int(44*sc), fill=SIL)
for i in range(6):
    wx, wy = T(48 + i*62, 143)
    sd.ellipse([wx-26*sc, wy-26*sc, wx+26*sc, wy+26*sc], fill=(4, 4, 8, 255))
sd.polygon([T(10, 100), T(56, 34), T(318, 30), T(392, 96), T(10, 100)], fill=SIL)
sd.line([T(56, 34), T(318, 30)], fill=(RIM[0], RIM[1], RIM[2], 150), width=int(3*sc))
sd.polygon([T(104, 34), T(126, -26), T(276, -28), T(300, 32), T(104, 34)], fill=SIL)
sd.line([T(126, -26), T(276, -28)], fill=RIM, width=int(4*sc))
# barrel: realistic length, elevated -28 deg
bx, by = T(272, -8)
ang = math.radians(-28)
blen, bw = 240*sc, 15*sc
dx, dy = math.cos(ang), math.sin(ang)
px, py = -dy, dx
sd.polygon([(bx + px*bw, by + py*bw), (bx - px*bw, by - py*bw),
            (bx + dx*blen - px*bw*0.5, by + dy*blen - py*bw*0.5),
            (bx + dx*blen + px*bw*0.5, by + dy*blen + py*bw*0.5)], fill=SIL)
sd.line([(bx + px*bw, by + py*bw), (bx + dx*blen + px*bw*0.5, by + dy*blen + py*bw*0.5)], fill=RIM, width=int(3*sc))
# muzzle brake
mx, my = bx + dx*blen, by + dy*blen
sd.ellipse([mx-13*sc, my-13*sc, mx+13*sc, my+13*sc], fill=SIL)
sd.line([T(118, -26), T(92, -140)], fill=SIL, width=int(4*sc))

# Aircraft: swept-wing fighter silhouette, crisp dart shape, slight bank
AS = 200
airL = Image.new('RGBA', (AS*2, AS*2), (0, 0, 0, 0))
ad = ImageDraw.Draw(airL)
cx0, cy0 = AS, AS
k = sc*1.05
def P(x, y): return (cx0 + x*k, cy0 + y*k)
# far wing (swept back, slightly shortened by perspective): dark
ad.polygon([P(-10, -4), P(70, -120), P(96, -112), P(52, -4)], fill=SIL)
# fuselage dart: pointed nose, tapering tail
ad.polygon([P(-150, 0), P(-110, -11), P(60, -9), P(142, -3), P(142, 4), P(60, 10), P(-110, 11)], fill=SIL)
# near wing: broad swept triangle dominating the silhouette
ad.polygon([P(-34, 2), P(-4, 4), P(96, 118), P(120, 108), P(64, 8), P(30, 2)], fill=SIL)
# wingtip missile rails hint
ad.polygon([P(96, 118), P(120, 108), P(112, 96), P(94, 104)], fill=SIL)
# tail fin (vertical, sweeping up)
ad.polygon([P(96, -2), P(140, 2), P(126, -52), P(100, -40)], fill=SIL)
# horizontal stabilizers
ad.polygon([P(96, 4), P(140, 6), P(118, 38), P(96, 32)], fill=SIL)
ad.polygon([P(92, -2), P(134, -4), P(118, -30), P(96, -26)], fill=SIL)
# canopy glint
ad.polygon([P(-96, -10), P(-30, -9), P(-48, -2), P(-90, -2)], fill=(255, 205, 125, 235))
# rim light along the spine and leading edge
ad.line([P(-148, -1), P(-110, -11)], fill=RIM, width=int(3*sc))
ad.line([P(-110, -11), P(60, -9)], fill=RIM, width=int(3*sc))
ad.line([P(-34, 2), P(96, 118)], fill=(RIM[0], RIM[1], RIM[2], 150), width=int(3*sc))
ad.line([P(-10, -4), P(70, -120)], fill=(RIM[0], RIM[1], RIM[2], 150), width=int(3*sc))
# damage smoke wisp trailing behind tail
for i in range(5):
    t = i/4
    sxv, syv = P(142 + i*38, 2 + i*10)
    rad = (8 + i*12)*k
    alpha = int(120*(1-t)) + 20
    ad.ellipse([sxv-rad, syv-rad*0.7, sxv+rad, syv+rad*0.7], fill=(22, 20, 26, alpha))
airR = airL.rotate(-8, resample=Image.BICUBIC, expand=False)
axc, ayc = int(S*0.80), int(S*0.17)
scene.alpha_composite(airR, (int(axc - AS), int(ayc - AS)))

# Missile geometry: flash at muzzle tip, missile climbing toward aircraft
dxs, dys = axc - mx, ayc - my
miss_angle = math.degrees(math.atan2(dys, dxs))
mlen = math.hypot(dxs, dys)*0.58
W = int(mlen*1.7); H = int(mlen*0.62)
miss = Image.new('RGBA', (W, H), (0, 0, 0, 0))
md = ImageDraw.Draw(miss)
my0 = H/2
bw2 = 15*sc
bx0, bx1 = H*0.58, H*0.58 + mlen
# smoke trail
for i in range(12):
    t = i/11
    sxv = bx0 - 8 - t*mlen*0.32
    rad = (8 + t*36)*sc
    alpha = int(150*(1-t)**1.5) + 14
    md.ellipse([sxv-rad, my0-rad*0.7, sxv+rad, my0+rad*0.7], fill=(232, 226, 220, alpha))
# body
md.rounded_rectangle([bx0, my0-bw2/2, bx1, my0+bw2/2], radius=bw2/2, fill=(34, 30, 38, 255))
# nose ogive
md.polygon([(bx1-2, my0-bw2/2), (bx1 + 62*sc, my0), (bx1-2, my0+bw2/2)], fill=(28, 24, 32, 255))
# rear + mid fins
fin = 24*sc
md.polygon([(bx0+4, my0-bw2/2), (bx0+2, my0-bw2/2-fin), (bx0+32*sc, my0-bw2/2)], fill=(24, 20, 28, 255))
md.polygon([(bx0+4, my0+bw2/2), (bx0+2, my0+bw2/2+fin), (bx0+32*sc, my0+bw2/2)], fill=(24, 20, 28, 255))
md.polygon([(bx1-104*sc, my0-bw2/2), (bx1-78*sc, my0-bw2/2-fin*0.6), (bx1-52*sc, my0-bw2/2)], fill=(24, 20, 28, 255))
md.polygon([(bx1-104*sc, my0+bw2/2), (bx1-78*sc, my0+bw2/2+fin*0.6), (bx1-52*sc, my0+bw2/2)], fill=(24, 20, 28, 255))
# exhaust flame
for ln, col in [(110, (255, 90, 20, 160)), (72, (255, 160, 50, 200)), (40, (255, 230, 150, 255))]:
    l = ln*sc
    md.polygon([(bx0+2, my0-bw2*0.32), (bx0 - l, my0), (bx0+2, my0+bw2*0.32)], fill=col)
md.line([(bx0+6, my0-bw2/2+1.5), (bx1, my0-bw2/2+1.5)], fill=(255, 160, 80, 210), width=int(2.5*sc))
# WAR CHAOS stencil
try:
    font = ImageFont.truetype('/System/Library/Fonts/Supplemental/Arial Black.ttf', 100)
except Exception:
    font = ImageFont.load_default()
tl = Image.new('RGBA', (1600, 160), (0, 0, 0, 0))
td = ImageDraw.Draw(tl)
td.text((8, 20), 'WAR CHAOS', font=font, fill=(255, 208, 110, 255))
bbox = tl.getbbox()
tl = tl.crop(bbox)
target_w = int((bx1 - bx0) * 0.80)
th = int(bw2*1.35)
tl = tl.resize((target_w, th), Image.LANCZOS)
miss.alpha_composite(tl, (int(bx0 + (bx1-bx0)*0.10), int(my0 - th/2)))

miss_rot = miss.rotate(-miss_angle, resample=Image.BICUBIC, expand=True)
ang_rad = math.radians(miss_angle)
tail_x, tail_y = mx + dxs*0.05, my + dys*0.05
lcx, lcy = W/2, H/2
ox = tail_x + math.cos(ang_rad)*(lcx - bx0) - math.sin(ang_rad)*(lcy - my0) - miss_rot.width/2
oy = tail_y + math.sin(ang_rad)*(lcx - bx0) + math.cos(ang_rad)*(lcy - my0) - miss_rot.height/2
scene.alpha_composite(miss_rot, (int(ox), int(oy)))

# Muzzle flash at barrel tip
flash = Image.new('RGBA', (S, S), (0, 0, 0, 0))
fd = ImageDraw.Draw(flash)
fx, fy = mx, my
for rad, col in [(88, (255, 90, 20, 80)), (58, (255, 150, 40, 140)), (36, (255, 210, 110, 200)), (20, (255, 245, 200, 255))]:
    rr = rad*sc
    pts = []
    for kk in range(16):
        a = kk*math.pi/8
        spike = rr*(1.0 if kk % 2 == 0 else 0.42)
        ex = math.cos(a)*spike; ey = math.sin(a)*spike
        along = ex*dx + ey*dy
        if along > 0: ex += dx*along*0.9; ey += dy*along*0.9
        pts.append((fx + ex, fy + ey))
    fd.polygon(pts, fill=col)
flash = flash.filter(ImageFilter.GaussianBlur(1.5))
scene.alpha_composite(flash)

img.alpha_composite(scene)

# vignette
vig = Image.new('L', (S, S), 0)
vd = ImageDraw.Draw(vig)
vd.ellipse([-S*0.22, -S*0.22, S*1.22, S*1.22], fill=255)
vig = vig.filter(ImageFilter.GaussianBlur(110))
black = Image.new('RGBA', (S, S), (0, 0, 0, 255))
img = Image.composite(img, black, vig)

img.save('/tmp/logo/warchaos_logo.png')
print('saved v3')
