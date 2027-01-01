"""What finishes a road: jersey barriers, the bundle they come in, the clamp that lifts one, the line striper, its paint, and the arrows. models.py calls it.
The barrier is the US one: 3 m long, 81 cm high, 61 cm wide at its foot. Every thing stands as it is used: +y up, its foot at y = 0."""
import math
import numpy as np
from boards import HARD, WOOD2
from kit import STEEL, DARK, YELLOW, GREY, BLACK, ORANGE, WHITE
CONC, CONC2, JOINT = HARD, (148, 148, 145), (118, 118, 116)
LONG, HALF, TALL, KG = 3.0, .305, .81, 1810
PROFILE = [(HALF, 0), (HALF, .075), (.125, .33), (.075, TALL)]                 # its right half, from the foot up
EYES = [(0, TALL + .03, 0), (0, TALL + .03, 1.0), (0, TALL + .03, -1.0), (0, .36, .70), (0, .36, -.70)]      # three for chains, two inside where the clamp holds it
INNER, TOP = .28, .62                                                          # of the clamp: half the room between its legs, and where its beam begins. A barrier that stands is one convex body to the game, so it is wider halfway up than it looks
CLAMP_EYES = [(0, TOP + .30, 0), (0, TOP - .02, .70), (0, TOP - .02, -.70)]
TIMBER, PITCH = .09, .64                                                       # the bundle
WHITE_P, YELLOW_P = (236, 236, 232), (238, 186, 30)

def loop(p, x, y, z, r=.05, t=.011):
    pts = [(x, y - .10, z - r)] + [(x, y + r * math.sin(a), z - r * math.cos(a)) for a in np.linspace(0, math.pi, 7)] + [(x, y - .10, z + r)]
    for a, b in zip(pts, pts[1:]): p.tube(a, b, t, STEEL, 6)
def jersey(p, x=0, y=0, eyes=True):
    """One barrier. A tongue at its front, a groove at its back: the next one's tongue goes in there, so the row is closed in a bend too."""
    L = LONG / 2; prof = PROFILE + [(-a, b) for a, b in PROFILE[::-1]]; at = lambda q, z: (x + q[0], y + q[1], z)
    for i in range(8):
        a, b = prof[i], prof[(i + 1) % 8]
        p.quad(at(a, -L), at(b, -L), at(b, L), at(a, L), CONC)
    for lo, hi in ((0, 1), (1, 2), (2, 3)):                                     # the ends, in three steps
        (w0, y0), (w1, y1) = PROFILE[lo], PROFILE[hi]
        p.quad(at((w0, y0), L), at((w1, y1), L), at((-w1, y1), L), at((-w0, y0), L), CONC2); p.quad(at((-w0, y0), -L), at((-w1, y1), -L), at((w1, y1), -L), at((w0, y0), -L), CONC2)
    p.box((x, y + .40, L + .030), (.040, .36, .030), CONC2); p.box((x, y + .40, -L - .001), (.055, .385, .0015), JOINT)
    for s in (1, -1):
        for z in (-.9, .9): p.box((x + s * (HALF - .09), y + .0385, z), (.0930, .034, .13), JOINT)      # the slots for a fork
        for z in (-1.1, 0, 1.1): p.convex([[(x + s * .1135, y + .46, z - .05), (x + s * .1135, y + .46, z + .05), (x + s * .1040, y + .55, z + .05), (x + s * .1040, y + .55, z - .05)], [(x + s * .1, y + .46, z - .05), (x + s * .1, y + .46, z + .05), (x + s * .09, y + .55, z + .05), (x + s * .09, y + .55, z - .05)]] + [[(x + s * .1135, y + .46, z + e), (x + s * .1, y + .46, z + e), (x + s * .09, y + .55, z + e), (x + s * .1040, y + .55, z + e)] for e in (-.05, .05)], ORANGE)
    if eyes:
        for _, ey, ez in EYES[:3]: loop(p, x, y + ey - .02, ez)
    return [((HALF - .01, .10, L - .01), (x, y + .10, 0)), ((.125, (TALL - .20) / 2, L - .01), (x, y + .20 + (TALL - .20) / 2, 0))]
def standing(p): jersey(p, eyes=False)
def bundle(p):
    solid = []
    for i in range(4): solid += jersey(p, (i - 1.5) * PITCH, TIMBER, eyes=False)
    w = 2 * PITCH
    for z in (-.95, .95):
        p.box((0, TIMBER / 2, z), (w, TIMBER / 2 - .0005, .06), WOOD2)
        xs = [(-1.5 * PITCH - HALF - .003, TIMBER + .04), (-1.5 * PITCH - .078, TIMBER + TALL + .004), (1.5 * PITCH + .078, TIMBER + TALL + .004), (1.5 * PITCH + HALF + .003, TIMBER + .04)]
        for a, b in zip(xs, xs[1:]): p.convex([[(a[0], a[1], z - e), (b[0], b[1], z - e), (b[0], b[1] + .004, z - e), (a[0], a[1] + .004, z - e)] for e in (.02, -.02)] + [[(a[0], a[1] + h, z - .02), (b[0], b[1] + h, z - .02), (b[0], b[1] + h, z + .02), (a[0], a[1] + h, z + .02)] for h in (0, .004)], BLACK)
        solid.append(((w, TIMBER / 2, .06), (0, TIMBER / 2, z)))
    p.box((0, TIMBER + TALL + .045, 0), (1.5 * PITCH + .10, .035, .05), YELLOW)       # the bar one lifts it by
    for s in (1, -1): p.tube((s * .5 * PITCH, TIMBER + .6, 0), (s * .5 * PITCH, TIMBER + TALL + .05, 0), .02, STEEL, 8)
    loop(p, 0, TIMBER + TALL + .14, 0, .07, .014)
    return solid
def clamp(p):
    """It hangs by the eye on its top and stands astride a barrier. The pads are a model of their own: they move when it grips."""
    p.cbox((0, TOP + .06, 0), (.06, .06, 1.0), YELLOW, .015, 2); solid = [((.06, .06, 1.0), (0, TOP + .06, 0))]
    for z in (-.70, .70):
        p.cbox((0, TOP + .06, z), (INNER + .07, .055, .07), YELLOW, .012, 0)
        for s in (1, -1):
            x = s * (INNER + .035); p.cbox((x, TOP / 2 + .03, z), (.035, TOP / 2 + .03, .06), YELLOW, .01, 1); solid.append(((.035, TOP / 2, .06), (x, TOP / 2, z)))
            p.tube((s * .07, TOP + .02, z), (x, TOP - .20, z), .018, STEEL, 8); p.box((x, .015, z), (.042, .012, .075), DARK); p.cbox((x + s * .085, .16, z), (.05, .045, .045), DARK, .01, 0)
    for s in (1, -1): p.tube((0, TOP + .12, s * .62), (0, TOP + .27, .03 * s), .018, STEEL, 8)
    for s in (1, -1): p.box((s * .061, TOP + .06, 0), (.001, .04, .30), BLACK)
    loop(p, 0, TOP + .30, 0, .07, .016)
    return solid
def pad(p):
    """One pad of the clamp, its face toward -x at x = 0, and the rod it moves on."""
    p.cbox((.016, 0, 0), (.016, .06, .09), BLACK, .008, 2); p.tube((.03, 0, 0), (.17, 0, 0), .017, STEEL, 8)
def pail(p, col, x=0, y=0, z=0):
    p.tube((x, y - .19, z), (x, y + .165, z), .138, WHITE, 18, .150); p.tube((x, y + .165, z), (x, y + .190, z), .153, col, 18)
    p.tube((x, y - .08, z), (x, y + .06, z), .1475, col, 18, .1515)
    for s in (1, -1): p.box((x + s * .155, y + .12, z), (.008, .018, .018), DARK)
def striper(p):
    """A walk-behind line striper: three wheels, a motor, a pail of each colour, the gun at its front, and the bars one pushes it by."""
    wheel = lambda x, z, r, w: (p.tube((x - w, r, z), (x + w, r, z), r, BLACK, 20), p.tube((x - w - .004, r, z), (x + w + .004, r, z), r * .55, GREY, 14))
    for s in (1, -1):
        wheel(s * .33, -.28, .15, .035); p.tube((s * .25, .24, -.55), (s * .25, .24, .42), .018, ORANGE, 8); p.tube((s * .25, .24, -.45), (s * .25, .98, -.78), .017, ORANGE, 8)
        p.tube((s * .25, .98, -.78), (s * .25, 1.0, -.93), .020, BLACK, 10)
    wheel(0, .46, .10, .03); p.tube((-.33, .15, -.28), (.33, .15, -.28), .014, STEEL, 8); p.tube((0, .10, .46), (0, .27, .42), .018, STEEL, 8)
    for z, y in ((-.55, .24), (.42, .24), (-.62, .62)): p.tube((-.25, y, z), (.25, y, z), .016, ORANGE, 8)
    p.box((0, .265, -.05), (.24, .010, .42), DARK)
    p.cbox((0, .43, -.34), (.17, .15, .12), ORANGE, .03, 0); p.cbox((0, .61, -.34), (.10, .035, .08), BLACK, .02, 0); p.tube((.17, .47, -.34), (.215, .47, -.34), .07, BLACK, 14)      # the motor
    for s, col in ((1, WHITE_P), (-1, YELLOW_P)): pail(p, col, s * .135 * 1.14, .466, .12)
    p.tube((0, .46, -.22), (0, .46, -.06), .035, STEEL, 12); p.tube((-.05, .40, -.05), (0, .20, .56), .010, BLACK, 6)      # the pump and the hose
    p.tube((0, .30, .42), (0, .30, .66), .012, STEEL, 8); p.cbox((0, .22, .62), (.022, .06, .03), DARK, .008, 1); p.tube((0, .16, .62), (0, .11, .62), .012, YELLOW, 8)      # the gun
    p.tube((0, .30, .66), (0, .06, 1.02), .006, STEEL, 6); p.tube((0, .06, 1.02), (0, .02, 1.02), .005, ORANGE, 6)      # the pointer one looks along
    return [((.26, .09, .46), (0, .22, -.08)), ((.20, .18, .30), (0, .46, -.10))]
def paint(p, col):
    for x in (-.46, 0, .46): p.box((x * .9, .045, 0), (.045, .045, .33), WOOD2)
    for z in (-.27, 0, .27): p.box((0, .10, z), (.50, .010, .06), WOOD2)
    for i in range(6): pail(p, col, (i % 3 - 1) * .325, .30, (i // 3 - .5) * .325)
    return [((.50, .245, .33), (0, .245, 0))]

def line(p, col): p.box((0, -.002, 0), (.5, .002, .5), col)                    # 1 x 1 m, its top at y = 0
def flat(p, pts):
    """A flat shape of triangles out of (x, z), seen from above."""
    for a, b, c in pts:
        q = [np.array((x, 0., z)) for x, z in (a, b, c)]
        if np.cross(q[1] - q[0], q[2] - q[0])[1] < 0: q = [q[0], q[2], q[1]]
        p.tris.append((*q, WHITE_P))
def arrow(p, straight, side):
    """side: 1 left, -1 right, 0 none. 2.9 m long, its middle at the origin, as the US manual has them."""
    B, T = -1.45, 1.45; quad = lambda a, b, c, d: [(a, b, c), (a, c, d)]; w = .075
    if straight: flat(p, quad((-w, B), (w, B), (w, T - .95), (-w, T - .95)) + [((-.25, T - .95), (.25, T - .95), (0, T))])
    if side:
        z = .05 if straight else .62; lo = z - .17 if straight else B; s = side                # where it turns off
        if not straight: flat(p, quad((-w, B), (w, B), (w, z - .10), (-w, z - .10)))
        pts = [(-w * s, z - .10), (w * s, z - .10), (.16 * s, z + .075), (-w * s, z + .075)] if not straight else [(w * s, z - .28), (w * s, z - .05), (.20 * s, z + .075), (.20 * s, z - .075)]
        flat(p, quad(*pts))
        if not straight: flat(p, [((w * s, z - .10), (.16 * s, z - .075), (.16 * s, z + .075))])
        x0 = .16 if not straight else .20; flat(p, quad((x0 * s, z - .075), (.24 * s, z - .075), (.24 * s, z + .075), (x0 * s, z + .075)) + [((.24 * s, z - .30), (.24 * s, z + .30), (.66 * s, z))])
ARROWS = {'straight': (1, 0), 'left': (0, 1), 'right': (0, -1), 'straight_left': (1, 1), 'straight_right': (1, -1)}

def models(save, folder):
    save(folder, 'jersey', standing); save(folder, 'clamp_pad', pad); save(folder, 'striper', striper)
    for name, col in (('white', WHITE_P), ('yellow', YELLOW_P)): save(folder, 'paint_' + name, pail, col); save(folder, 'line_' + name, line, col)
    for name, how in ARROWS.items(): save(folder, 'arrow_' + name, arrow, *how)
def items(item):
    L = LONG / 2
    item('conc_jersey', 'Jersey Barrier, 3 m', jersey, KG, solid='given', middle=(0, .30, 0), inertia=(HALF, TALL / 2, L), eye=EYES[0], eyes=EYES[1:])
    item('conc_jersey_bundle', 'Jersey Barriers, bundle of 4', bundle, 4 * KG + 60, solid='given', middle=(0, .38, 0), inertia=(2 * PITCH, .45, L), eye=(0, TIMBER + TALL + .15, 0))
    item('conc_barrier_clamp', 'Barrier Clamp', clamp, 180, solid='given', middle=(0, .50, 0), inertia=(.30, .40, 1.0), eye=CLAMP_EYES[0], eyes=CLAMP_EYES[1:])
    item('conc_striper', 'Line Striper, walk-behind', striper, 32, solid='given', middle=(0, .30, -.08), inertia=(.35, .45, .6), eye=(0, .62, 0))
    for name, col in (('white', WHITE_P), ('yellow', YELLOW_P)):
        item('conc_paint_' + name, 'Road Paint, %s, 6 pails' % name, paint, 175, col, solid='given', middle=(0, .25, 0), inertia=(.5, .25, .33), eye=(0, .52, 0))
def figures():
    v = lambda a: '[' + ', '.join('%.4g' % (x + 0) for x in a) + ']'
    t = '\n[jersey]                      # a barrier and the clamp: where chains hold them, the last two of the barrier and the lower two of the clamp are for each other\n'
    t += 'kg = %g\neyes = %s\nclamp_eyes = %s\nclamp_over = %g              # how high the clamp\'s foot is over that of the barrier it stands on\npad = [%g, %g, %g]\nbundle = [%g, %g]\n' % (KG, v(sum(EYES, ())), v(sum(CLAMP_EYES, ())), TALL - TOP + .01, INNER - .012, .16, .70, PITCH, TIMBER)
    return t
PILES = [('conc_striper', 'striper', 1), ('conc_paint_white', 'paint_white', 6), ('conc_paint_yellow', 'paint_yellow', 6)]
