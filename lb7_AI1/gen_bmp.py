#!/usr/bin/env python3
"""Generate 100 bright abstract 1920x1080 BMP images into ./input (fast)."""
import os, random, colorsys, time
from PIL import Image, ImageDraw

W, H = 1920, 1080
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "input")
os.makedirs(OUT, exist_ok=True)
rng = random.Random(20261205)


def bright():
    h = rng.random()
    s = 0.65 + 0.35 * rng.random()
    v = 0.75 + 0.25 * rng.random()
    r, g, b = colorsys.hsv_to_rgb(h, s, v)
    return (int(r * 255), int(g * 255), int(b * 255))


def palette(n):
    h0 = rng.random()
    return [to255(colorsys.hsv_to_rgb((h0 + i / n) % 1.0,
                                      0.7 + 0.3 * rng.random(),
                                      0.8 + 0.2 * rng.random()))
            for i in range(n)]


def to255(c):
    return tuple(int(x * 255) for x in c)


def small_then_upscale(small, scale, resample):
    return small.resize((small.width * scale, small.height * scale), resample)


# ---- pattern generators (each returns a full-size Image) ----

def p_gradient():
    w, h = 240, 135
    im = Image.new("RGB", (w, h))
    c1, c2 = to255(bright()), to255(bright())
    horizontal = rng.random() < 0.5
    for y in range(h):
        for x in range(w):
            t = (x / (w - 1)) if horizontal else (y / (h - 1))
            im.putpixel((x, y), tuple(int(c1[i] + (c2[i] - c1[i]) * t) for i in range(3)))
    return small_then_upscale(im, 8, Image.BICUBIC)


def p_stripes():
    im = Image.new("RGB", (W, H), to255(bright()))
    d = ImageDraw.Draw(im)
    cols = palette(rng.randint(4, 8))
    step = rng.randint(30, 140)
    mode = rng.choice(["v", "h", "d"])
    span = H if mode == "v" else (W if mode == "h" else W + H)
    for i, k in enumerate(range(-H, span, step)):
        c = cols[i % len(cols)]
        if mode == "v":
            d.rectangle([k, 0, k + step - 1, H], fill=c)
        elif mode == "h":
            d.rectangle([0, k, W, k + step - 1], fill=c)
        else:
            for x in range(0, W, 4):
                y0 = k + x
                y1 = y0 + step
                if -H <= y0 < H:
                    d.line([(x, max(0, y0)), (x, min(H - 1, y1))], fill=c)
    return im


def p_blocks():
    im = Image.new("RGB", (W, H), to255(bright()))
    d = ImageDraw.Draw(im)
    cols = palette(rng.randint(5, 10))
    gx, gy = rng.randint(6, 40), rng.randint(5, 25)
    cw, ch = W // gx, H // gy
    for y in range(gy):
        for x in range(gx):
            d.rectangle([x * cw, y * ch, (x + 1) * cw - 1, (y + 1) * ch - 1],
                        fill=cols[rng.randrange(len(cols))])
    return im


def p_circles():
    im = Image.new("RGB", (W, H), to255(bright()))
    d = ImageDraw.Draw(im)
    cols = palette(rng.randint(5, 9))
    for _ in range(rng.randint(40, 90)):
        cx, cy = rng.randrange(W), rng.randrange(H)
        r = rng.randint(15, 300)
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=cols[rng.randrange(len(cols))])
    return im


def p_rings():
    im = Image.new("RGB", (W, H), to255(bright()))
    d = ImageDraw.Draw(im)
    cols = palette(rng.randint(6, 12))
    cx, cy = rng.randint(W // 6, W - W // 6), rng.randint(H // 6, H - H // 6)
    r = max(W, H)
    th = rng.randint(20, 70)
    i = 0
    while r > 2:
        c = cols[i % len(cols)]
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=c)
        r -= th
        i += 1
    return im


def p_noise():
    gx, gy = rng.choice([(120, 68), (160, 90), (240, 135), (96, 54)])
    im = Image.new("RGB", (gx, gy))
    cols = [to255(bright()) for _ in range(rng.randint(4, 8))]
    px = im.load()
    for y in range(gy):
        for x in range(gx):
            px[x, y] = cols[rng.randrange(len(cols))]
    return im.resize((W, H), Image.NEAREST)


def p_starburst():
    im = Image.new("RGB", (W, H), to255(bright()))
    d = ImageDraw.Draw(im)
    cols = palette(rng.randint(6, 12))
    cx, cy = rng.randint(W // 8, W - W // 8), rng.randint(H // 8, H - H // 8)
    n = rng.randint(24, 60)
    for i in range(n):
        a0 = 2 * 3.141592653589793 * i / n
        a1 = 2 * 3.141592653589793 * (i + 1) / n
        R = max(W, H) * 1.5
        d.polygon([(cx, cy),
                   (cx + R * 1.2 * cos(a0), cy + R * 1.2 * sin(a0)),
                   (cx + R * 1.2 * cos(a1), cy + R * 1.2 * sin(a1))],
                  fill=cols[i % len(cols)])
    return im


def p_checker():
    im = Image.new("RGB", (W, H))
    d = ImageDraw.Draw(im)
    c1, c2 = to255(bright()), to255(bright())
    s = rng.randint(30, 120)
    for y in range(0, H, s):
        for x in range(0, W, s):
            d.rectangle([x, y, x + s - 1, y + s - 1],
                        fill=c1 if ((x // s + y // s) % 2 == 0) else c2)
    return im


def p_waves():
    im = Image.new("RGB", (W, H), to255(bright()))
    d = ImageDraw.Draw(im)
    cols = palette(rng.randint(5, 10))
    amp = rng.randint(30, 140)
    period = rng.randint(120, 600)
    phase = rng.random() * 6.28
    bands = rng.randint(8, 20)
    for i in range(bands):
        base = (i + 1) * H / (bands + 1)
        for x in range(0, W, 3):
            y = base + amp * sin(phase + 2 * 3.141592653589793 * x / period)
            d.line([(x, int(y)), (x + 3, int(y))], fill=cols[i % len(cols)], width=rng.randint(6, 25))
    return im


def p_triangles():
    im = Image.new("RGB", (W, H), to255(bright()))
    d = ImageDraw.Draw(im)
    cols = palette(rng.randint(5, 10))
    for _ in range(rng.randint(30, 70)):
        pts = [(rng.randrange(W), rng.randrange(H)) for _ in range(3)]
        d.polygon(pts, fill=cols[rng.randrange(len(cols))])
    return im


import math
cos, sin = math.cos, math.sin

STYLES = [p_gradient, p_stripes, p_blocks, p_circles, p_rings,
          p_noise, p_starburst, p_checker, p_waves, p_triangles]

t0 = time.time()
for i in range(1, 101):
    style = STYLES[(i - 1) % len(STYLES)]
    img = style()
    img.save(os.path.join(OUT, f"img_{i:03d}.bmp"))
    if i % 20 == 0:
        print(f"{i}/100 in {time.time()-t0:.1f}s", flush=True)
print(f"DONE 100 files in {time.time()-t0:.1f}s -> {OUT}")
