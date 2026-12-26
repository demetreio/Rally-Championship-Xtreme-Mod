"""Sabaduri gate boards, Georgian flags, bend markers and delineator posts."""
from math import atan2, cos, sin
from .menu import _flag, _texture, _text, _RED, _WHITE, _INK, _AMBER
from .road import normal


SIZE = 512
# Atlas rectangles, left/top inclusive. Padding isolates mip levels.
START = (16, 12, 496, 72)
FINISH = (16, 96, 496, 156)
FLAG = (16, 184, 208, 312)
ARROW = (236, 184, 364, 312)
POST = (400, 184, 432, 456)
MAST = (458, 184, 490, 456)
GATE = (16, 336, 156, 496)
EDGE = (178, 336, 220, 482)


def _atlas():
    pixels = [_INK]*(SIZE*SIZE)

    def fill(x, y, w, h, colour):
        for j in range(y, y+h):
            i = SIZE*j+x
            pixels[i:i+w] = [colour]*w

    def flag(x, y, span):
        height = span*2//3
        image = _flag(span, height, span)
        for j in range(height):
            i = SIZE*(j+y)+x
            pixels[i:i+span] = image[j*span:(j+1)*span]

    for rect, label in ((START, 'START'), (FINISH, 'FINISH')):
        y = rect[1]
        fill(16, y, 480, 60, _WHITE)
        fill(18, y+2, 476, 56, _INK)
        flag(26, y+6, 72)
        for j in range(56):
            x = 119 - j//3
            fill(x, y+j+2, 12, 1, _RED)
            fill(x+16, y+j+2, 4, 1, _RED)
            fill(x+271, y+j+2, 18, 1, _RED)
        _text(pixels, SIZE, 256-(6*len(label)-1)*3, y+9, label, _WHITE, 6)
        for j in range(4):
            for i in range(6):
                if (i+j)%2 == 0:
                    fill(414+12*i, y+6+12*j, 12, 12, _WHITE)
    flag(*FLAG[:2], 192)
    fill(236, 184, 128, 128, _WHITE)
    fill(239, 187, 122, 122, _INK)
    fill(243, 191, 114, 114, _AMBER)
    for j in range(100):
        fill(295-abs(j-50)*3//4, 198+j, 41, 1, _INK)
    for i in range(32):
        v = 245-round(.094*(i-11)**2)
        fill(400+i, 184, 1, 272, (v, v, v, 255))
        fill(458+i, 184, 1, 272, (v-44, v-41, v-40, 255))
    fill(400, 206, 32, 75, _INK)
    fill(406, 220, 20, 45, _RED)
    fill(408, 222, 16, 7, (255, 166, 135, 255))
    fill(16, 336, 140, 160, _RED)
    for y in (344, 361, 459, 476):
        fill(16, y, 140, 9, _WHITE)
    fill(178, 336, 42, 146, (79, 84, 89, 255))
    return _texture(SIZE, SIZE, pixels)


def build(points):
    """Emit opaque, non-colliding material 6 in the RCX stage frame."""
    faces = []

    def frame(i):
        x, y, z = points[i]
        nx, nz = normal(points, i)

        def at(right, height, ahead=0.):
            return x-right*nx-ahead*nz, y-height, z-right*nz+ahead*nx
        return at

    def panel(a, b, c, d, rect, reverse=False, both=False):
        left, top, right, bottom = rect
        u, v = (left+.5)/SIZE, (right-.5)/SIZE
        t, w = (top+.5)/SIZE, (bottom-.5)/SIZE
        if reverse:
            u, v = v, u
        tl, tr = (*a, 0xffffff, u, t), (*b, 0xffffff, v, t)
        bl, br = (*c, 0xffffff, u, w), (*d, 0xffffff, v, w)
        faces.extend(((6, tl, tr, bl), (6, bl, tr, br)))
        if both:
            faces.extend(((6, bl, tr, tl), (6, br, tr, bl)))

    def box(at, offset, width, depth, low, high, rect, side=EDGE):
        x, z = width*.5, depth*.5
        rim = ((-x, -z), (x, -z), (x, z), (-x, z))
        top = [at(offset+u, high, v) for u, v in rim]
        foot = [at(offset+u, low, v) for u, v in rim]
        for j in range(4):
            k = (j+1)%4
            tile = rect if j%2 == 0 else side
            # The rim traverses each broad face from screen right to left.
            # Reverse U on both lettered faces, preserving their winding.
            panel(top[j], top[k], foot[j], foot[k], tile, reverse=tile in (START, FINISH))
        panel(top[3], top[2], top[0], top[1], side)
        if low > 0:
            panel(foot[0], foot[1], foot[3], foot[2], side)

    finish = len(points)-21
    for i, banner in ((21, START), (finish, FINISH)):
        at = frame(i)
        for side in (-1, 1):
            box(at, side*4.12, .46, .54, -.23, 4.64, GATE)
        first = len(faces)
        box(at, 0., 8.72, .6, 4.64, 5.73, banner)
        # U must increase towards camera right from either approach.
        nx, nz = normal(points, i)
        for face, direction in ((first, 1), (first+4, -1)):
            _, a, b, _ = faces[face]
            across = (b[0]-a[0])*nx + (b[2]-a[2])*nz
            if direction*across*(b[4]-a[4]) <= 0:
                raise ValueError(f'Mirrored gate lettering at knot {i}')
        # Fixed ripples and a slight sag keep the flag silhouette readable
        # on the approach and in replays from the other side of the gate.
        for j in (i-5, i+3, i+8):
            base = frame(j)
            for side in (-1, 1):
                box(base, side*4.5, .065, .065, -.26, 4.28, MAST, MAST)
                def cloth(k, depth):
                    t = k/6
                    return base(side*(4.5+1.83*t), 4.19-depth-.17*t+.06*sin(7*t),
                                .3*t+.13*sin(9*t))
                for k in range(6):
                    panel(cloth(k, 0), cloth(k+1, 0), cloth(k, 1.22), cloth(k+1, 1.22),
                          (16+32*k, 184, 48+32*k, 312), both=True)

    def bend(i):
        a, b = normal(points, i-3)
        c, d = normal(points, i+3)
        return atan2(a*d-b*c, a*c+b*d)

    marked = set()
    for i in range(34, finish-14):
        angle = bend(i)
        if abs(angle) < .73 or any(abs(bend(j)) > abs(angle) for j in range(i-6, i+7)):
            continue
        outside = -1 if angle > 0 else 1
        for j in (i-2, i, i+2):
            at = frame(j)
            x = 4.43*outside
            box(at, x, .085, .085, -.3, 1.47, MAST, MAST)
            # Turn each sign towards the approaching car. The arrow points
            # away from the outside shoulder, into the coming turn.
            def corner(u, y):
                return at(x+u*cos(.83), y, -u*outside*sin(.83))
            panel(corner(-.47, 1.92), corner(.47, 1.92),
                  corner(-.47, .98), corner(.47, .98), ARROW, angle < 0, True)
            marked.update((j-1, j, j+1))
    for i in range(34, finish-12, 13):
        if i not in marked:
            for side in (-1, 1):
                box(frame(i), 4.23*side, .135, .12, -.19, .98, POST, MAST)
    return faces, _atlas()
