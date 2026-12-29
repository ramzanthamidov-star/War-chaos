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

# Shell geometry: flash at the muzzle, a small tracer-hot shell already
# partway along its arc toward the aircraft — a dart, not a lance.
dxs, dys = axc - mx, ayc - my
pathlen = math.hypot(dxs, dys)
ux, uy = dxs/pathlen, dys/pathlen          # along the trajectory
pxv, pyv = -uy, ux                          # perpendicular

shell_layer = Image.new('RGBA', (S, S), (0, 0, 0, 0))
sd2 = ImageDraw.Draw(shell_layer)

# smoke trail: puffs from the muzzle chasing the shell up the first half
for i in range(14):
    t = i/13
    frac = 0.06 + t*0.44
    sxv, syv = mx + dxs*frac, my + dys*frac
    rad = (7 + t*30)*sc
    alpha = int(140*t**1.2) + 16
    sd2.ellipse([sxv-rad, syv-rad*0.72, sxv+rad, syv+rad*0.72], fill=(232, 226, 220, alpha))

# tracer streak: a hot fading line immediately behind the shell
tail_frac, head_frac = 0.30, 0.56
for seg in range(10):
    t0 = tail_frac + (head_frac - tail_frac)*seg/10
    t1 = tail_frac + (head_frac - tail_frac)*(seg+1)/10
    x0, y0 = mx + dxs*t0, my + dys*t0
    x1, y1 = mx + dxs*t1, my + dys*t1
    heat = seg/9
    col = (255, int(120 + 100*heat), int(40 + 60*heat), int(60 + 150*heat))
    sd2.line([(x0, y0), (x1, y1)], fill=col, width=int((3 + 7*heat)*sc))

# the shell itself at 56–68% along the path: slender, hot, copper-banded
s0, s1 = 0.56, 0.68
bx0, by0 = mx + dxs*s0, my + dys*s0
bx1, by1 = mx + dxs*s1, my + dys*s1
bw2 = 10*sc
nx, ny = mx + dxs*(s1 + 0.045), my + dys*(s1 + 0.045)   # nose ogive tip
# body
sd2.polygon([
    (bx0 + pxv*bw2, by0 + pyv*bw2),
    (bx1 + pxv*bw2, by1 + pyv*bw2),
    (bx1 - pxv*bw2, by1 - pyv*bw2),
    (bx0 - pxv*bw2, by0 - pyv*bw2)], fill=(52, 36, 30, 255))
# nose ogive
sd2.polygon([
    (bx1 + pxv*bw2, by1 + pyv*bw2),
    (nx, ny),
    (bx1 - pxv*bw2, by1 - pyv*bw2)], fill=(64, 42, 32, 255))
# copper driving bands across the body
for bt in (0.18, 0.38):
    cxv, cyv = bx0 + (bx1-bx0)*bt, by0 + (by1-by0)*bt
    sd2.line([(cxv + pxv*bw2, cyv + pyv*bw2), (cxv - pxv*bw2, cyv - pyv*bw2)],
             fill=(232, 160, 90, 255), width=int(4.5*sc))
# white-hot core line down the body — the tracer burn
sd2.line([(bx0, by0), (bx1, by1)], fill=(255, 210, 130, 230), width=int(3*sc))

# heat halo blooming around the shell
halo = Image.new('RGBA', (S, S), (0, 0, 0, 0))
hd = ImageDraw.Draw(halo)
hcx, hcy = (bx0+bx1)/2, (by0+by1)/2
for rad, col in [(46, (255, 120, 30, 60)), (28, (255, 170, 60, 110)), (14, (255, 220, 140, 170))]:
    rr = rad*sc
    hd.ellipse([hcx-rr*1.8, hcy-rr, hcx+rr*1.8, hcy+rr], fill=col)
halo = halo.filter(ImageFilter.GaussianBlur(6))
scene.alpha_composite(halo)
scene.alpha_composite(shell_layer)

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
