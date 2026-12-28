#!/usr/bin/env python3
# Turn the pictures of the design (../design) into the small files the menu loads (assets/*.rle).
# Run on Windows or Linux: python assets.py. Needs PIL, numpy and OpenCV. Only needed again when a picture changes.
# File: "2WI1", width, height (16 bit), then packets: byte n < 128 = n+1 pixels follow, n >= 128 = the next pixel n-126 times.
# A pixel is 4 bytes B G R A, colour already multiplied by alpha.
import math, os, re, struct, sys
import cv2
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
DESIGN = os.path.join(HERE, '..', 'design')
OUT = os.path.join(HERE, 'assets')
SIZES = ((1024, 1.0), (640, 0.625))                      # panel width, panel pixels per design pixel

# ---- the logo: the user's SVG, in two parts, because in his pictures the ribbon is a little bigger against the letters than in the SVG.
# Where the parts sit in the pictures, in pixels of the 1024x768 panel: left, top, right, bottom.
LOGO_AT = (34.0, 8.0)                                   # corner of the finished picture; menu code uses the same
RIBBON = (35.4, 9.2, 73.5, 47.4)
LETTERS = (74.4, 11.3, 158.4, 46.3)
# At this size the opening of the "s" closes with the SVG's stroke of 50: its two strokes are only about 43 apart. So the small pictures
# get thinner strokes (SVG stroke: stroke here), and the two ends of the "s" stop a little earlier (units of the SVG).
# In the SVG the "s" and the left end of the bar of the "t" are filled outlines; here they are drawn as strokes.
SMALL_S = 'M877 609C863 594 843 589 825 594C800 601 800 623 828 634L862 646C915 664 889 716 841 714Q814 714 798 698'
THIN = {50: 37, 54: 48}
TRIM = {50: 11}


def rle(im, name):
    im = im.convert('RGBA')
    px = []
    for r, g, b, a in im.getdata():
        px.append(bytes(((b * a + 127) // 255, (g * a + 127) // 255, (r * a + 127) // 255, a)))
    out = bytearray(b'2WI1' + struct.pack('<HH', *im.size))
    i, n = 0, len(px)
    while i < n:
        k = 1
        while i + k < n and k < 129 and px[i + k] == px[i]:
            k += 1
        if k > 1:
            out += bytes((k + 126,)) + px[i]
            i += k
            continue
        j = i
        while j < n and j - i < 128 and not (j + 1 < n and px[j] == px[j + 1]):
            j += 1
        out += bytes((j - i - 1,)) + b''.join(px[i:j])
        i = j
    with open(os.path.join(OUT, name), 'wb') as f:
        f.write(out)
    print('%-20s %4dx%-4d %7d bytes' % (name, *im.size, len(out)))


def premul(im):
    r, g, b, a = im.split()
    from PIL import ImageChops as C
    return Image.merge('RGBA', (C.multiply(r, a), C.multiply(g, a), C.multiply(b, a), a))


def unpremul(im):
    p = np.asarray(im).astype(np.float32)
    a = p[..., 3:]
    p[..., :3] = np.where(a > 0, np.minimum(255, p[..., :3] * 255 / np.maximum(a, 1)), 0)
    return Image.fromarray(np.round(p).astype(np.uint8), 'RGBA')


# ---- a very small SVG reader: just what the three logo files use (M L H V C Q Z with absolute numbers, circles, round strokes)
def lines_of(d):
    """Path text -> list of (points, closed)."""
    out, p, start = [], [], (0, 0)
    tok = re.findall(r'[MLHVCQZ]|-?[\d.]+', d)
    i, cmd = 0, ''
    x = y = 0.0
    while i < len(tok):
        if tok[i].isalpha():
            cmd = tok[i]
            i += 1
            if cmd == 'Z':
                out.append((p, True))
                p = []
                x, y = start
                continue
        n = {'M': 2, 'L': 2, 'H': 1, 'V': 1, 'C': 6, 'Q': 4}[cmd]
        v = [float(t) for t in tok[i:i + n]]
        i += n
        if cmd == 'M':
            if p:
                out.append((p, False))
            x, y = start = v
            p = [(x, y)]
            cmd = 'L'
            continue
        if cmd in 'LHV':
            x, y = (v if cmd == 'L' else (v[0], y) if cmd == 'H' else (x, v[0]))
            p.append((x, y))
            continue
        q = [(x, y)] + [(v[k], v[k + 1]) for k in range(0, n, 2)]
        for s in range(1, 41):
            t = s / 40
            c = q
            while len(c) > 1:
                c = [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for a, b in zip(c, c[1:])]
            p.append(c[0])
        x, y = v[-2:]
    if p:
        out.append((p, False))
    return out


def shapes(path):
    """[(part, colour, mask-drawing function)] in drawing order; part 'ribbon' or 'letters'."""
    text = open(path, encoding='utf-8').read()
    res, group = [], {}
    for tag in re.findall(r'<(/?\w+)([^>]*)>', text):
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', tag[1]))
        if tag[0] == 'g':
            group = a
        elif tag[0] == '/g':
            group = {}
        elif tag[0] in ('path', 'circle'):
            a = {**group, **a}
            if a.get('stroke') == 'none':
                if a['d'].startswith('M938'):            # the end of the bar: the whole bar is a stroke below
                    continue
                a = {**group, 'd': SMALL_S, 'stroke-width': '50'}
            elif a.get('d', '').endswith('M965 597H1011'):
                a['d'] = a['d'].replace('M965 597H1011', 'M933 597H1011')
            stroke = a.get('stroke')
            part = 'letters' if stroke or tag[0] == 'circle' else 'ribbon'
            res.append((part, stroke or a['fill'], tag[0], a))
    return res


def trimmed(l, d):
    for _ in range(2):
        rest = d
        while len(l) > 2 and rest > 0:
            step = math.dist(l[0], l[1])
            if step > rest:
                l = [(l[0][0] + (l[1][0] - l[0][0]) * rest / step, l[0][1] + (l[1][1] - l[0][1]) * rest / step)] + l[1:]
            else:
                l = l[1:]
            rest -= step
        l = l[::-1]
    return l


def draw_logo(path, s, thin=THIN, trim=TRIM, k=8):
    """The logo for a panel with s pixels per design pixel, as RGBA; k = steps per pixel for smooth edges."""
    ox, oy = math.floor(LOGO_AT[0] * s), math.floor(LOGO_AT[1] * s)
    w, h = math.ceil(LETTERS[2] * s) + 1 - ox, math.ceil(max(RIBBON[3], LETTERS[3]) * s) + 1 - oy
    acc = np.zeros((h * k, w * k, 4), np.float32)
    parts = shapes(path)

    def pts(part, a, kind):
        if kind == 'circle':
            x, y, r = (float(a[n]) for n in ('cx', 'cy', 'r'))
            return [([(x - r, y - r), (x + r, y + r)], True)], 0
        t = float(a.get('stroke-width', 0))
        return [(trimmed(l, trim.get(t, 0)), c) for l, c in lines_of(a['d'])], thin.get(t, t) / 2 if a.get('stroke') else 0

    for part, box in (('ribbon', RIBBON), ('letters', LETTERS)):
        mine = [(c, kind, a) + pts(part, a, kind) for p, c, kind, a in parts if p == part]
        xs = [x + d for *_, ls, r in mine for l, _ in ls for x, _ in l for d in (-r, r)]
        ys = [y + d for *_, ls, r in mine for l, _ in ls for _, y in l for d in (-r, r)]
        fx, fy = (box[2] - box[0]) / (max(xs) - min(xs)), (box[3] - box[1]) / (max(ys) - min(ys))

        def to(x, y):
            return ((box[0] + (x - min(xs)) * fx) * s - ox) * k, ((box[1] + (y - min(ys)) * fy) * s - oy) * k
        for colour, kind, a, ls, r in mine:
            m = np.zeros((h * k, w * k), np.uint8)
            if kind == 'circle':
                x, y = to(float(a['cx']), float(a['cy']))
                cv2.ellipse(m, (round(x * 16), round(y * 16)), (round(float(a['r']) * fx * s * k * 16), round(float(a['r']) * fy * s * k * 16)), 0, 0, 360, 255, -1, cv2.LINE_8, 4)
            for l, closed in ls if kind == 'path' else ():
                p = np.array([to(x, y) for x, y in l])
                q = np.round(p * 16).astype(np.int32)
                if not a.get('stroke'):
                    cv2.fillPoly(m, [q], 255, cv2.LINE_8, 4)
                    continue
                rad = (round(r * fx * s * k * 16), round(r * fy * s * k * 16))
                for i in range(len(p) - 1):
                    steps = max(1, int(np.hypot(*(p[i + 1] - p[i]))))
                    for j in range(steps + 1):
                        c = p[i] + (p[i + 1] - p[i]) * j / steps
                        cv2.ellipse(m, (round(c[0] * 16), round(c[1] * 16)), rad, 0, 0, 360, 255, -1, cv2.LINE_8, 4)
            on = (m > 0)[..., None]
            rgb = [int(colour[i:i + 2], 16) for i in (1, 3, 5)]
            acc = np.where(on, np.array(rgb + [255], np.float32), acc)
    small = acc * np.concatenate([np.repeat(acc[..., 3:] / 255, 3, 2), np.ones_like(acc[..., 3:])], 2)
    small = small.reshape(h, k, w, k, 4).mean((1, 3))
    return unpremul(Image.fromarray(np.round(small).astype(np.uint8), 'RGBA')), ox, oy


# ---- the disc seen from the front: the user's tilted disc with its tilt undone.
# Three ellipses were measured in disc.png (1254x1254): the rim of the upper face, the white ring round the hub, and the hole: centre,
# half axes, angle. The hole does not sit in the middle of the ring there, and only with the ring the disc runs true. upper.c has the same.
RIM = (636.83, 646.45, 373.94, 634.69, 56.33)
RING = (621.05, 618.45, 122.09, 204.22, 57.38)
HOLE = (626.63, 621.87, 63.81, 104.53, 58.89)
RING_R, HOLE_R = 0.324, 0.168                            # their radius : disc radius
TURN = -148                                              # degrees; the calm part of the reflection sits at the right, where the disc looks out of the case
FLAT_R = {1024: 196.4, 640: 122.75}                      # measured in top-cover.webp


def flat_disc(src, radius, k=4):
    n = 2 * math.ceil(radius) + 2
    y, x = np.mgrid[0:n * k, 0:n * k].astype(np.float32)
    u, v = ((x + 0.5) / k - n / 2) / radius, ((y + 0.5) / k - n / 2) / radius
    r, f = np.hypot(u, v), np.arctan2(v, u) + math.radians(TURN)

    def at(e):
        t = math.radians(e[4])
        c, s = e[2] * np.cos(f), e[3] * np.sin(f)
        return e[0] + c * math.cos(t) - s * math.sin(t), e[1] + c * math.sin(t) + s * math.cos(t)
    c = np.clip(r, HOLE_R * 1.02, 0.98)                  # the rim itself is drawn below
    q = np.where(c < RING_R, (c - HOLE_R) / (RING_R - HOLE_R), (c - RING_R) / (1 - RING_R))
    x, y = [np.where(c < RING_R, h + (m - h) * q, m + (e - m) * q).astype(np.float32) for h, m, e in zip(at(HOLE), at(RING), at(RIM))]
    im = cv2.remap(src, x, y, cv2.INTER_CUBIC)[..., :3]
    im = np.clip(im, 0, 255)[..., ::-1]

    def ring(r0, r1, rgb, a):
        nonlocal im
        m = (np.clip((r - r0) * radius + 0.5, 0, 1) * np.clip((r1 - r) * radius + 0.5, 0, 1) * a)[..., None]
        im = im * (1 - m) + np.array(rgb, np.float32) * m
    ring(0.9805, 0.9915, (100, 76, 142), 0.9)            # dark line, then the light rim, as in top-cover.webp
    ring(0.9915, 1.01, (226, 194, 252), 0.95)
    a = ((r <= 1) & (r >= HOLE_R)).astype(np.float32)[..., None]
    p = np.concatenate([im * a, a * 255], 2).reshape(n, k, n, k, 4).mean((1, 3))
    return unpremul(Image.fromarray(np.round(np.clip(p, 0, 255)).astype(np.uint8), 'RGBA'))


def main():
    os.makedirs(OUT, exist_ok=True)
    disc = Image.open(os.path.join(DESIGN, 'disc.png')).convert('RGBA')
    rle(unpremul(premul(disc).resize((417, 417), Image.LANCZOS)), 'disc-1024.rle')
    rle(Image.open(os.path.join(DESIGN, 'disc-rgds.png')), 'disc-640.rle')     # drawn for 640x480 by the user, used as it is
    src = cv2.imread(os.path.join(DESIGN, 'disc.png'), cv2.IMREAD_UNCHANGED).astype(np.float32)
    for size, r in FLAT_R.items():
        rle(flat_disc(src, r), 'flat-%d.rle' % size)
    for theme, name in (('navy', '2wist.svg'), ('light', '2wist-light.svg'), ('black', '2wist-black.svg')):
        for size, s in SIZES:
            rle(draw_logo(os.path.join(DESIGN, name), s)[0], 'logo-%s-%d.rle' % (theme, size))


if __name__ == '__main__':
    sys.exit(main())
