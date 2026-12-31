"""Boards for forms, the tools that go with them, rebar, cement and the wet surfaces. Metres, +x left, +y up, +z forward."""
import math
import numpy as np
from meshkit import Part
WOOD, WOOD2, END, STAKE = (196, 152, 96), (186, 142, 88), (222, 188, 136), (166, 122, 72)
PLY, STUD = (206, 170, 116), (188, 144, 90)
STEEL, ALU, DARK, BLACK, RUST = (178, 184, 188), (196, 201, 204), (52, 54, 58), (28, 28, 30), (128, 84, 62)
PAPER, PAPER2, LABEL = (204, 194, 172), (190, 180, 158), (44, 104, 146)
ROUGH, STIFF, SMOOTH, HARD = (98, 101, 102), (126, 127, 125), (112, 115, 116), (158, 158, 155)
SIZES = [(15, 50), (15, 100), (15, 200), (15, 300), (30, 50), (30, 100), (30, 200), (30, 300), (60, 100), (60, 200)]
PLANK, SHEET, PANEL = .040, .018, .056                               # how thick: a plank, the plywood, the plywood with its frame
V = lambda *a: np.array(a, float)

def thick(h): return PANEL if h == 60 else PLANK
def reach(h): return .15 + .5 * h / 100                             # how far the braces stand out
def studs(L):                                                       # where the frame of a sheet has its cross pieces
    n = round(L / .5); return [-L / 2 + .019 + i * (L - .038) / n for i in range(n + 1)]

def ends(p, since, col):
    """Colours the end faces along z of what was drawn since then. A second face over them would shimmer."""
    for i in range(since, len(p.tris)):
        a, b, c, _, *more = p.tris[i]; n = np.cross(np.subtract(b, a), np.subtract(c, a))
        if abs(n[2]) > .999 * np.linalg.norm(n): p.tris[i] = (a, b, c, col, *more)

def flat(p, h, l, at=(0, 0, 0)):
    """A board as it is carried: its width is the height it gives a form."""
    x, y, z = at; w, L = h / 200, l / 200
    if h != 60:
        n = len(p.tris); p.cbox((x, y, z), (w, PLANK / 2, L), WOOD, .003, 2); ends(p, n, END)
        return
    p.box((x, y + PANEL / 2 - SHEET / 2, z), (w, SHEET / 2, L), PLY)
    low, half = y - PANEL / 2 + .019, .019
    for s in (1, -1): p.box((x + s * (w - .020), low, z), (.019, half, L - .001), STUD)
    for k in studs(2 * L): p.box((x, low + .001, z + np.clip(k, -L + .021, L - .021)), (w - .039, half - .001, .019), WOOD2)

def side(p, xy, z0, z1, col):
    """A convex profile of (x, y) points, run from z0 to z1."""
    A, B = [(x, y, z0) for x, y in xy], [(x, y, z1) for x, y in xy]; n = len(xy)
    p.convex([A, B] + [[A[i], A[(i + 1) % n], B[(i + 1) % n], B[i]] for i in range(n)], col)

def key(p, T, h, z, s, col):
    """What closes the outside of a corner: past its end the board goes on as a wedge, to the 45 degree line that it shares with the board
    round the corner. In a straight row, or in a corner that points inward, the wedge is hidden in the neighbour: it is a little smaller."""
    a, top, low = T - .003, h - .006, .004; e = z + s * a
    A, B = [(0, low, z), (a, low, z), (a, low, e)], [(0, top, z), (a, top, z), (a, top, e)]
    p.convex([A, B] + [[A[i], A[(i + 1) % 3], B[(i + 1) % 3], B[i]] for i in range(3)], col)

def form(p, h, l):
    """The board standing: its inner face at x = 0, the braces toward +x, the ground at y = 0. Stakes go 20 cm into the ground."""
    H, L, T, D = h / 100, l / 200, thick(h), reach(h); e = L - .001           # a millimetre short, so that no two ends lie in one plane
    if h != 60:
        side(p, [(0, 0), (T, 0), (T, H - .003), (T - .003, H), (0, H)], -e, e, WOOD)
    else:
        side(p, [(0, 0), (SHEET, 0), (SHEET, H), (0, H)], -e, e, PLY)
        for y in (.019, H - .019): p.box((SHEET + .019, y, 0), (.019, .0189, e), STUD)
        for k in studs(l / 100): p.box((SHEET + .0185, H / 2, np.clip(k, -e + .020, e - .020)), (.0185, H / 2 - .038, .019), WOOD2)
    for s in (1, -1): key(p, T, H, s * e, s, WOOD if h != 60 else STUD)
    at = {50: (0,), 100: (-.27, .27), 200: (-.73, 0, .73), 300: (-1.2, -.4, .4, 1.2)}[l]
    w = .015 + .010 * (H > .2) + .004 * (H > .5)                               # the lumber gets stouter with the height
    for z in at:
        side(p, [(T, -.20), (T + .030, -.20), (T + .030, H - .025), (T, H - .012)], z - w - .006, z + w + .006, STAKE)          # the stake against the board
        side(p, [(D - .030, -.20), (D, -.20), (D, .055), (D - .030, .070)], z - w - .003, z + w + .003, STAKE)                  # the stake that holds the brace
        side(p, [(T + .029, .004), (D - .029, .004), (D - .029, .030), (T + .029, .030)], z - w * .7, z + w * .7, WOOD2)        # along the ground
        a, b, t = V(T + .029, H * .84), V(D - .016, .050), .026                # and the brace
        side(p, [a, b, b - (0, t), (T + .029, H * .84 - t * 1.35)], z - w * .85, z + w * .85, WOOD2)

# ---- tools. The float lies along z like the shovel, its middle at 0: held with its grip up by PITCH, its blade lies flat
PITCH, BLADE = 35, V(0, -.030, .82)                                 # the middle of the blade's sole
def float_(p):
    a = math.radians(PITCH); n, f = V(0, math.cos(a), -math.sin(a)), V(0, math.sin(a), math.cos(a)); x = V(1, 0, 0)
    def slab(mid, hx, hf, hn, col, c=0):
        P = lambda u, v, k: mid + x * u + f * v + n * k
        loop = [(-hx, -hf + c), (-hx + c, -hf), (hx - c, -hf), (hx, -hf + c), (hx, hf - c), (hx - c, hf), (-hx + c, hf), (-hx, hf - c)] if c else [(-hx, -hf), (hx, -hf), (hx, hf), (-hx, hf)]
        A, B = [P(*q, -hn) for q in loop], [P(*q, hn) for q in loop]; m = len(loop)
        p.convex([A, B] + [[A[i], A[(i + 1) % m], B[(i + 1) % m], B[i]] for i in range(m)], col)
    slab(BLADE + n * .006, .30, .095, .006, ALU, .02)
    slab(BLADE + n * .020, .27, .012, .009, STEEL)                              # the rib across its back
    top = BLADE + n * .030; end = V(0, 0, .74)
    slab(BLADE + n * .022 , .035, .05, .011, DARK)
    p.tube(top, end, .013, DARK, 10); p.tube(end + (0, 0, .03), end - (0, 0, .10), .020, DARK, 12)
    p.tube((0, 0, -.90), (0, 0, .68), .0155, WOOD, 12); p.tube((0, 0, -.93), (0, 0, -.62), .019, BLACK, 12); p.tube((0, 0, -.10), (0, 0, .12), .019, BLACK, 12)

SOLE, GRIP = -.045, V(0, .135, .50)                                 # the screed's lower edge, and its two grips at z and -z
def screed(p):
    p.box((0, .003, 0), (.019, .042, .9985), ALU); p.box((0, SOLE + .004, 0), (.0215, .004, 1.0), STEEL)
    for s in (1, -1):
        p.box((0, .003, s * .9985), (.0205, .043, .0045), DARK)
        for e in (.075, -.075): p.tube((0, .04, s * .5 + e), (0, .135, s * .5 + e), .009, DARK, 10)
        p.box((0, .049, s * .5), (.0195, .005, .105), DARK)
        p.tube((0, .135, s * .5 - .095), (0, .135, s * .5 + .095), .017, BLACK, 12)

def rebar(p, l, at=(0, 0, 0), r=.008, col=RUST, ribs=True):
    """A ribbed bar, along z."""
    x, y, z = at; L = l / 200; n = len(p.tris); p.tube((x, y, z - L), (x, y, z + L), r, col, 8); ends(p, n, STEEL)      # cut ends are bright
    if ribs:
        n = round(l / 5); step = 2 * (L - .025) / n; hi = tuple(min(255, c + 22) for c in col)
        for i in range(n + 1): k = z - L + .025 + i * step; p.tube((x, y, k - .006), (x, y, k + .006), r + .0016, hi, 6)

BAG = V(.175, .060, .25)                                            # half a bag's size, 25 kg
def bag(p, at=(0, 0, 0), turned=False):
    at = V(*at); put = lambda x, y, z: at + (V(z, y, x) if turned else V(x, y, z))
    def ring(z, k, t):                                                          # the bag's outline there: k of its width, t of its thickness
        a, b = BAG[0] * k, BAG[1] * t; return [put(x, y, z) for x, y in ((-a * .82, -b), (a * .82, -b), (a, -b * .45), (a, b * .45), (a * .82, b), (-a * .82, b), (-a, b * .45), (-a, -b * .45))]
    cuts = [(-.236, .90, .30), (-.205, .97, .82), (-.120, 1, 1), (.045, 1, 1), (.120, 1, 1), (.205, .97, .82), (.236, .90, .30)]
    cols = [PAPER2, PAPER, PAPER, LABEL, PAPER, PAPER2]
    for i, ((z0, a0, b0), (z1, a1, b1)) in enumerate(zip(cuts, cuts[1:])):
        A, B = ring(z0, a0, b0), ring(z1, a1, b1); caps = ([A] if i == 0 else []) + ([B] if i == len(cols) - 1 else [])
        shell = [[A[k], A[(k + 1) % 8], B[(k + 1) % 8], B[k]] for k in range(8)]; mid = (sum(A) + sum(B)) / 16
        for f in shell + caps:
            m = np.cross(f[1] - f[0], f[2] - f[0]); f = f if np.dot(m, sum(f) / len(f) - mid) > 0 else f[::-1]
            for k in range(1, len(f) - 1): p.tris.append((f[0], f[k], f[k + 1], cols[i]))
    for s in (1, -1):                                                           # the sewn ends
        q = put(0, 0, s * .2425); h = V(.155, .006, .0075); p.box(q, (h[2], h[1], h[0]) if turned else h, PAPER2)

# ---- a piece of what runs down the chute of the truck: 1 m along z, lying in the chute's round. Many of them in a row, drawn shorter, are the stream
def flow(p, seed, col=None):
    rng = np.random.default_rng(seed); A, K = np.linspace(-.95, .95, 8), np.linspace(-.5, .5, 6); under, over = [], []
    for k, z in enumerate(K):
        s = .90 if k in (0, len(K) - 1) else rng.uniform(.95, 1.03)
        lo = [np.array((.232 * math.sin(a) * s, .10 - .232 * math.cos(a), z)) for a in A]
        hi = [q.copy() for q in lo]
        for i in range(1, len(A) - 1): hi[i][1] = -.040 + rng.uniform(-.012, .040) * s
        under.append(lo); over.append(hi)
    tone = lambda: tuple(int(np.clip(c + rng.integers(-9, 10), 0, 255)) for c in col or ROUGH)
    for k in range(len(K) - 1):
        for i in range(len(A) - 1):
            for g, up in ((over, True), (under, False)):
                q = [g[k][i], g[k + 1][i], g[k + 1][i + 1], g[k][i + 1]]; q = q if up else q[::-1]; c = tone()
                p.tris += [(q[0], q[1], q[2], c), (q[0], q[2], q[3], tone())]
    for k, front in ((len(K) - 1, True), (0, False)):
        ring = under[k] + over[k][-2:0:-1]; ring = ring if front else ring[::-1]; c = tone()
        for a, b in zip(ring[1:], ring[2:]): p.tris.append((ring[0], a, b, c))

# ---- wet concrete, 1 x 1 m with its top at 0. It has sides, 6 cm down, for where the next piece lies lower
def wet(p, n, low, col, spots, seed):
    rng = np.random.default_rng(seed); g = np.linspace(-.5, .5, n + 1)
    x, z = np.meshgrid(g, g, indexing='ij'); y = -rng.random((n + 1, n + 1)) * low
    if low:                                                                     # inside, off the straight grid; level all round, so that pieces side by side meet
        j = .22 / n; x[1:-1, 1:-1] += rng.uniform(-j, j, (n - 1, n - 1)); z[1:-1, 1:-1] += rng.uniform(-j, j, (n - 1, n - 1))
        y[[0, -1], :] = y[:, [0, -1]] = 0
    P = np.stack([x, y, z], 2); tone = lambda: tuple(int(np.clip(c + d, 0, 255)) for d in [rng.integers(-spots, spots + 1) if spots else 0] for c in col)
    for i in range(n):
        for k in range(n):
            a, b, c, d = P[i, k], P[i, k + 1], P[i + 1, k + 1], P[i + 1, k]
            if (i + k) % 2: a, b, c, d = b, c, d, a
            for t in ((a, b, c), (a, c, d)): p.tris.append((*t, tone()))
    e = 0; dark = tuple(int(c * .9) for c in col)
    for a, b in (((-.5, -.5), (.5, -.5)), ((.5, -.5), (.5, .5)), ((.5, .5), (-.5, .5)), ((-.5, .5), (-.5, -.5))):
        p.quad((a[0], e, a[1]), (b[0], e, b[1]), (b[0], -.06, b[1]), (a[0], -.06, a[1]), dark)

# The same cut off along a board that stands askew: any three corners, so it can only be flat
def corner(p, col): p.tris.append(((0, 0, 0), (0, 0, 1), (1, 0, 0), col))

# ---- asphalt. Hot mix in the hopper: 1 x 1 m, 1 m high in the middle, its foot at 0
MIX, ROADS, CRUMBS = (25, 25, 27), {'black': (33, 33, 35), 'dark': (47, 47, 49), 'gray': (61, 61, 63)}, (70, 69, 68)
def heap(p):
    rng = np.random.default_rng(31); n = 14; g = np.linspace(-.5, .5, n + 1); x, z = np.meshgrid(g, g, indexing='ij')
    y = np.clip(1 - (np.abs(x) * 2) ** 2.4 * .75 - (np.abs(z) * 2) ** 2.4 * .75, .12, 1) * (1 - rng.random((n + 1, n + 1)) * .07); P = np.stack([x, y, z], 2)
    tone = lambda: tuple(int(np.clip(c + d, 0, 255)) for d in [rng.integers(-7, 8)] for c in MIX)
    for i in range(n):
        for k in range(n): a, b, c, d = P[i, k], P[i, k + 1], P[i + 1, k + 1], P[i + 1, k]; p.tris += [(a, b, c, tone()), (a, c, d, tone())]
    for e in range(n):
        for a, b in ((P[e, 0], P[e + 1, 0]), (P[e + 1, n], P[e, n]), (P[0, e + 1], P[0, e]), (P[n, e], P[n, e + 1])):
            a, b = np.array(a), np.array(b); p.quad(a, b, b * (1, 0, 1), a * (1, 0, 1), MIX)
