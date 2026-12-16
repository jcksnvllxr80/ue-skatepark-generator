"""Draws the plugin's textures. Run it with any Python that has numpy and Pillow, then make_materials.py in the editor.

    python make_textures.py <folder to write to>
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
N = 2048


def noise(rng, power, low, high, stretch=(1.0, 1.0)):
    """Seamless noise between two frequencies (per tile), from 0 to 1 with a mean of a half"""
    f = np.fft.rfft2(rng.standard_normal((N, N)))
    y = np.fft.fftfreq(N)[:, None] * N * stretch[0]
    x = np.fft.rfftfreq(N)[None, :] * N * stretch[1]
    r = np.maximum(np.hypot(x, y), 1e-6)
    f *= r ** -power * (1 / (1 + (low / r) ** 4)) * (1 / (1 + (r / high) ** 4))
    f[0, 0] = 0
    n = np.fft.irfft2(f, (N, N))
    return np.clip(0.5 + n / (6 * n.std()), 0, 1)


def blur(a, sigma):
    f = np.fft.rfft2(a)
    y, x = np.fft.fftfreq(N)[:, None], np.fft.rfftfreq(N)[None, :]
    return np.fft.irfft2(f * np.exp(-2 * (np.pi * sigma) ** 2 * (x * x + y * y)), (N, N))


def step(a, low, high):
    t = np.clip((a - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def cracks(rng, count, wobble, width):
    """Edges between the cells of points, bent by noise"""
    points = rng.random((count, 2)) * N
    points = np.concatenate([points + (i * N, j * N) for i in (-1, 0, 1) for j in (-1, 0, 1)])
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    yy = yy + (noise(rng, 1.6, 2, 90) - 0.5) * wobble
    xx = xx + (noise(rng, 1.6, 2, 90) - 0.5) * wobble
    first = np.full((N, N), 1e9, np.float32)
    second = first.copy()
    for py, px in points:
        d = np.hypot(yy - py, xx - px)
        second = np.where(d < first, first, np.minimum(second, d))
        first = np.minimum(first, d)
    return 1 - step(second - first, 0, width)


def save_rgb(name, a):
    Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, name + '.png'))


def save_normal(name, height, strength):
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength
    n = np.stack([-dx, -dy, np.ones_like(dx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    save_rgb(name, n * 0.5 + 0.5)


def mix(a, b, t):
    return np.asarray(a) * (1 - t[..., None]) + np.asarray(b) * t[..., None]


def concrete():
    """Trowelled smooth by hand, three metres to a tile"""
    rng = np.random.default_rng(3)
    cloud, mottle, grain = noise(rng, 1.5, 1, 14), noise(rng, 1.1, 8, 120), noise(rng, 0.2, 200, 1000)
    trowel = noise(rng, 0.9, 10, 260, (1.0, 5.0)) * step(noise(rng, 1.5, 2, 8), 0.4, 0.65)
    pores = step(noise(rng, 0.0, 120, 420), 0.80, 0.90) * step(noise(rng, 1.2, 3, 20), 0.45, 0.62)
    crack = cracks(rng, 5, 260, 3.2) * step(noise(rng, 1.4, 1, 7), 0.52, 0.60)
    stain = step(noise(rng, 1.6, 2, 22), 0.60, 0.82)
    tone = 0.40 + 0.13 * (cloud - 0.5) + 0.13 * (mottle - 0.5) + 0.07 * (grain - 0.5) + 0.06 * (trowel - 0.25)
    rgb = tone[..., None] * np.array([1.03, 1.0, 0.94])
    rgb = mix(rgb, rgb * np.array([0.70, 0.66, 0.60]), stain * 0.8)
    rgb = mix(rgb, np.array([0.12, 0.11, 0.10]), np.clip(pores * 0.55 + crack * 0.85, 0, 1))
    save_rgb('T_Concrete_D', rgb)
    save_normal('T_Concrete_N', blur(0.5 * mottle + 0.25 * grain + 0.5 * trowel - 1.2 * pores - 2.2 * crack, 0.7), 1.5)
    rough = 0.66 + 0.16 * (mottle - 0.5) - 0.14 * step(trowel, 0.25, 0.6) + 0.2 * np.clip(pores + crack, 0, 1) + 0.08 * (grain - 0.5)
    save_rgb('T_Concrete_M', np.stack([rough, noise(rng, 1.2, 2, 60), noise(rng, 0.8, 20, 400)], -1))


def wood():
    """Brown sheets made for ramps, with wheel marks. One sheet of 1.2 by 1.2 metres to a tile."""
    rng = np.random.default_rng(5)
    fibre = noise(rng, 0.7, 20, 900, (1.0, 14.0))
    cloud = noise(rng, 1.4, 1, 12)
    scratch = step(noise(rng, 0.1, 100, 900, (40.0, 1.0)), 0.74, 0.86) * step(noise(rng, 1.3, 2, 14), 0.5, 0.7)
    marks = step(noise(rng, 0.9, 6, 200, (14.0, 1.0)), 0.60, 0.80) * step(noise(rng, 1.4, 1, 6), 0.42, 0.62)
    rgb = (0.30 + 0.10 * (cloud - 0.5) + 0.11 * (fibre - 0.5))[..., None] * np.array([1.22, 0.86, 0.58])
    rgb = mix(rgb, np.array([0.055, 0.05, 0.047]), marks * 0.6)
    rgb = mix(rgb, np.array([0.46, 0.35, 0.25]), scratch * 0.6)
    yy, xx = np.mgrid[0:N, 0:N]
    edge = np.minimum(np.minimum(xx, N - xx), np.minimum(yy, N - yy))
    seam = 1 - step(edge, 2, 5)
    screw = np.zeros((N, N))
    for gy in (0.04, 0.35, 0.65, 0.96):
        for gx in (0.04, 0.35, 0.65, 0.96):
            d = np.hypot(yy - gy * N, xx - gx * N)
            screw = np.maximum(screw, 1 - step(d, 6.5, 8.5))
    rgb = mix(rgb, np.array([0.03, 0.026, 0.022]), seam)
    rgb = mix(rgb, np.array([0.34, 0.33, 0.32]), screw * 0.9)
    save_rgb('T_Wood_D', rgb)
    save_normal('T_Wood_N', blur(0.25 * fibre - 0.5 * scratch - 4 * seam - 1.5 * screw, 0.8), 1.2)
    save_rgb('T_Wood_M', np.stack([0.50 + 0.16 * (fibre - 0.5) + 0.2 * scratch - 0.1 * marks, cloud, noise(rng, 0.8, 20, 400)], -1))


def metal():
    """Steel that boards have slid along: bright and scratched lengthwise, rust where they haven't"""
    rng = np.random.default_rng(7)
    scratch = noise(rng, 0.3, 30, 1000, (1.0, 30.0))
    cloud = noise(rng, 1.3, 2, 30)
    rust = step(noise(rng, 1.1, 3, 160), 0.60, 0.74)
    rgb = (0.46 + 0.16 * (scratch - 0.5) + 0.1 * (cloud - 0.5))[..., None] * np.array([1.0, 0.985, 0.96])
    save_rgb('T_Metal_D', rgb)
    save_normal('T_Metal_N', blur(scratch + 0.5 * rust, 0.6), 0.9)
    save_rgb('T_Metal_M', np.stack([0.36 + 0.22 * (scratch - 0.5) + 0.12 * (cloud - 0.5), rust, cloud], -1))


# Letters as lines in a box of 1 by 1, with y down
LETTERS = {
    'A': [[(0, 1), (.5, 0), (1, 1)], [(.22, .64), (.78, .64)]],
    'C': [[(.95, .18), (.6, 0), (.15, .2), (.03, .55), (.25, .95), (.65, 1), (.97, .8)]],
    'D': [[(.05, 0), (.05, 1), (.6, .95), (.97, .55), (.65, .06), (.05, 0)]],
    'E': [[(.95, 0), (.05, .03), (.05, 1), (.97, .97)], [(.05, .5), (.75, .48)]],
    'F': [[(.95, 0), (.05, .03), (.05, 1)], [(.05, .48), (.72, .46)]],
    'G': [[(.93, .15), (.55, 0), (.1, .25), (.06, .7), (.45, 1), (.93, .85), (.93, .52), (.55, .52)]],
    'H': [[(.05, 0), (.05, 1)], [(.95, 0), (.95, 1)], [(.05, .5), (.95, .48)]],
    'I': [[(.5, 0), (.5, 1)]],
    'K': [[(.05, 0), (.05, 1)], [(.95, 0), (.1, .52), (.97, 1)]],
    'L': [[(.08, 0), (.05, 1), (.95, .97)]],
    'N': [[(.05, 1), (.07, 0), (.93, 1), (.95, 0)]],
    'O': [[(.5, 0), (.06, .3), (.06, .7), (.5, 1), (.94, .7), (.94, .3), (.5, 0)]],
    'P': [[(.05, 1), (.05, 0), (.8, .05), (.92, .32), (.7, .55), (.05, .58)]],
    'R': [[(.05, 1), (.05, 0), (.75, .04), (.9, .28), (.65, .5), (.05, .54)], [(.42, .54), (.97, 1)]],
    'S': [[(.93, .12), (.5, 0), (.1, .22), (.5, .5), (.92, .75), (.5, 1), (.05, .87)]],
    'T': [[(.0, .03), (1, 0)], [(.5, 0), (.5, 1)]],
    'U': [[(.05, 0), (.07, .7), (.45, 1), (.9, .75), (.95, 0)]],
    'V': [[(0, 0), (.5, 1), (1, 0)]],
    'W': [[(0, 0), (.25, 1), (.5, .35), (.75, 1), (1, 0)]],
    'X': [[(.02, 0), (.98, 1)], [(.98, 0), (.02, 1)]],
    'Y': [[(0, 0), (.5, .5), (1, 0)], [(.5, .5), (.5, 1)]],
    'Z': [[(.05, .02), (.95, 0), (.05, 1), (.97, .97)]],
    '8': [[(.5, .48), (.12, .25), (.5, 0), (.88, .25), (.5, .48), (.06, .75), (.5, 1), (.94, .75), (.5, .48)]],
    '0': [[(.5, 0), (.06, .3), (.06, .7), (.5, 1), (.94, .7), (.94, .3), (.5, 0)], [(.8, .15), (.2, .85)]],
}


def smooth(line, parts=14):
    """A curve through the points"""
    p = np.array([line[0], *line, line[-1]], float)
    out = []
    for i in range(1, len(p) - 2):
        for t in np.linspace(0, 1, parts, endpoint=False):
            a, b, c, d = p[i - 1:i + 3]
            curve = 0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3)
            out.append(0.55 * curve + 0.45 * (b + (c - b) * t))
    return out + [tuple(p[-1])]


W, H = 1900, 1000


def mask(lines, width, soft):
    image = Image.new('L', (W, H), 0)
    draw = ImageDraw.Draw(image)
    for line in lines:
        points = [tuple(q) for q in line]
        draw.line(points, fill=255, width=int(width), joint='curve')
        for x, y in points:
            draw.ellipse((x - width / 2, y - width / 2, x + width / 2, y + width / 2), fill=255)
    return np.asarray(image.filter(ImageFilter.GaussianBlur(soft)), float) / 255


def drips(rng, shape, count, longest):
    """Paint runs down from the lower edges"""
    lines = []
    ys, xs = np.nonzero(shape > 0.6)
    for _ in range(count):
        i = rng.integers(len(xs))
        x = xs[i]
        y = ys[xs == x].max()
        long = rng.uniform(0.25, 1) * longest
        lines.append([(x + rng.normal(0, 0.6), y - 12 + long * t) for t in np.linspace(0, 1, 12)])
    return lines


def put(canvas, colour, amount):
    rgb, alpha = canvas
    over = amount + alpha * (1 - amount)
    safe = np.maximum(over, 1e-5)
    for c in range(3):
        rgb[c] = (colour[c] * amount + rgb[c] * alpha * (1 - amount)) / safe
    canvas[1] = over


def word_lines(rng, word, size, overlap, slant):
    lines = []
    total = sum(0.55 if c == 'I' else 1 for c in word)
    step_x = size[0] / total
    x = (W - size[0]) / 2
    for index, c in enumerate(word):
        wide = step_x * (0.55 if c == 'I' else 1)
        turn = rng.uniform(-0.09, 0.09)
        rise = rng.uniform(-0.06, 0.06) * size[1]
        grown = rng.uniform(0.92, 1.1)
        for line in LETTERS[c]:
            points = []
            for px, py in smooth(line):
                lx, ly = (px - 0.5) * wide * (1 + overlap) * grown, (py - 0.5) * size[1] * grown
                lx -= slant * ly
                points.append((x + wide / 2 + lx * np.cos(turn) - ly * np.sin(turn), H / 2 + rise + lx * np.sin(turn) + ly * np.cos(turn)))
            lines.append(points)
        x += wide
    return lines


def throw_up(seed, word, fill, fill2, line, glow):
    """Fat letters with an outline"""
    rng = np.random.default_rng(seed)
    lines = word_lines(rng, word, (1380, 520), 0.0, 0.12)
    canvas = [np.zeros((3, H, W)), np.zeros((H, W))]
    fat = 640 / len(word) * 0.62 if len(word) > 3 else 150
    put(canvas, glow, mask(lines, fat + 78, 9) * 0.92)
    put(canvas, line, mask(lines, fat + 40, 3))
    inside = mask(lines, fat, 3)
    down = np.linspace(0, 1, H)[:, None]
    blend = step(down + (noise_at(rng, 60) - 0.5) * 0.3, 0.38, 0.66)
    put(canvas, [fill[c] * (1 - blend) + fill2[c] * blend for c in range(3)], inside)
    # The letters' own lines again, thinner, so that they can be read
    put(canvas, line, mask(lines, 11, 2.2) * 0.9)
    shine = [[(x - fat * 0.23, y - fat * 0.26) for x, y in one[:len(one) // 4]] for one in lines]
    put(canvas, (0.95, 0.95, 0.92), mask([s for s in shine if len(s) > 3], 13, 3) * 0.85)
    put(canvas, line, mask(drips(rng, inside, 9, 190), 9, 1.6) * 0.95)
    return canvas


def noise_at(rng, size):
    small = Image.fromarray((rng.random((H // size + 2, W // size + 2)) * 255).astype(np.uint8))
    return np.asarray(small.resize((W, H), Image.BICUBIC), float) / 255


def tag(seed, word, colour, extra=()):
    """Written quickly with a can"""
    rng = np.random.default_rng(seed)
    lines = word_lines(rng, word, (1250, 430), 0.14, 0.28)
    lines += [smooth(line) for line in extra]
    canvas = [np.zeros((3, H, W)), np.zeros((H, W))]
    core = mask(lines, 34, 7)
    mist = mask(lines, 62, 26) * (0.35 + 0.65 * (rng.random((H, W)) > 0.55))
    put(canvas, colour, np.clip(mist * 0.45, 0, 1))
    put(canvas, colour, np.clip(core * 1.15, 0, 1))
    put(canvas, colour, mask(drips(rng, core, 7, 230), 9, 2) * 0.95)
    return canvas


def save_tag(name, canvas):
    rng = np.random.default_rng(99)
    rgb, alpha = canvas
    worn = noise_at(rng, 9) * 0.5 + noise_at(rng, 42) * 0.5
    alpha = alpha * (1 - 0.8 * step(worn, 0.66, 0.80))
    speckle = rng.random((H, W)) * 0.06
    out = np.concatenate([np.clip(rgb + speckle - 0.03, 0, 1), np.clip(alpha, 0, 1)[None]]).transpose(1, 2, 0)
    image = Image.fromarray((out * 255 + 0.5).astype(np.uint8), 'RGBA').resize((1024, 512), Image.LANCZOS)
    image.save(os.path.join(OUT, name + '.png'))


def graffiti():
    black, white = (0.03, 0.03, 0.04), (0.9, 0.9, 0.87)
    crown = [[(780, 190), (740, 70), (850, 130), (930, 40), (1010, 130), (1130, 70), (1080, 190), (780, 190)]]
    under = [[(340, 800), (900, 850), (1560, 770), (1250, 850)]]
    arrow = [[(250, 850), (1000, 800), (1650, 830)], [(1520, 740), (1660, 830), (1540, 930)]]
    save_tag('T_Graffiti_1', throw_up(11, 'SK8', (0.95, 0.75, 0.10), (0.90, 0.28, 0.08), black, white))
    save_tag('T_Graffiti_2', throw_up(12, 'GRIND', (0.25, 0.75, 0.80), (0.10, 0.30, 0.62), black, (0.92, 0.86, 0.30)))
    save_tag('T_Graffiti_3', throw_up(13, 'RAW', (0.90, 0.90, 0.88), (0.62, 0.64, 0.68), black, (0.75, 0.12, 0.10)))
    save_tag('T_Graffiti_4', throw_up(14, 'FLOW', (0.92, 0.40, 0.60), (0.48, 0.18, 0.55), (0.10, 0.04, 0.16), white))
    save_tag('T_Graffiti_5', tag(15, 'OLLIE', black, under))
    save_tag('T_Graffiti_6', tag(16, 'ZERO', (0.62, 0.07, 0.06), crown))
    save_tag('T_Graffiti_7', tag(17, 'VERT', (0.08, 0.16, 0.45), arrow))
    save_tag('T_Graffiti_8', tag(18, 'NOPE', (0.88, 0.88, 0.86), under + crown))


concrete()
wood()
metal()
graffiti()
