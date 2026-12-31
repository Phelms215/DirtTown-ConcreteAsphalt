"""What a bridge stands on: footings, columns, caps, and the steel form a column is cast in. models.py calls it.
What goes onto what is data: PARTS below goes into figures.toml, and src/mix/parts.h reads it. A beam or a deck later is one more row here.
Every part stands as it is used: +y up, its foot at y = 0, the lifting eye on top."""
import math
import numpy as np
from meshkit import Part
from boards import HARD, ends
from kit import STEEL, DARK, YELLOW, BLUE, GREY, BLACK
CONC, CONC2, JOINT = HARD, (148, 148, 145), (118, 118, 116)
FOOT, FOOT_H = .80, .45                                                        # half its width, and its height
COL, COL_H = .40, 2.50
CAP, CAP_W, CAP_H, CAP_END = 1.80, .40, .70, .35                               # half its length, half its width, its height, and that of its ends
SKIN = .06                                                                     # what the form is wider than the column

def loop(p, at, r=.07):
    """A lifting eye: a loop of steel, across x."""
    x, y, z = at; pts = [(x, y - .13, z - r)] + [(x, y + r * math.sin(t), z - r * math.cos(t)) for t in np.linspace(0, math.pi, 7)] + [(x, y - .13, z + r)]
    for a, b in zip(pts, pts[1:]): p.tube(a, b, .014, STEEL, 8)
def starters(p, y, h, w):
    """The ends of the bars that stick up into the next part."""
    for x in (-w, w):
        for z in (-w, w): p.tube((x, y, z), (x, y + h, z), .013, (128, 84, 62), 6)

def footing(p):
    p.cbox((0, FOOT_H / 2, 0), (FOOT, FOOT_H / 2, FOOT), CONC, .03, 1)
    p.box((0, FOOT_H + .004, 0), (COL + .03, .004, COL + .03), CONC2)
    for s in (1, -1): p.box((0, FOOT_H + .0095, s * (COL + .022)), (COL + .03, .0015, .004), YELLOW); p.box((s * (COL + .022), FOOT_H + .0095, 0), (.004, .0015, COL + .017), YELLOW)      # where the column goes
    starters(p, FOOT_H, .16, .24); loop(p, (0, FOOT_H + .10, 0))
    return [((FOOT, FOOT_H / 2, FOOT), (0, FOOT_H / 2, 0))]
def column(p):
    p.cbox((0, COL_H / 2, 0), (COL, COL_H / 2, COL), CONC, .035, 1)
    for y in (.02, COL_H - .02): p.cbox((0, y, 0), (COL + .003, .008, COL + .003), JOINT, .036, 1)
    for y in (.85, 1.65):
        for s in (1, -1):
            for x in (-.2, .2): p.tube((x, y, s * (COL - .002)), (x, y, s * (COL + .002)), .016, JOINT, 10)                          # where the form's ties went through
    starters(p, COL_H, .16, .24); loop(p, (0, COL_H + .10, 0))
    return [((COL, COL_H / 2, COL), (0, COL_H / 2, 0))]
def cap(p):
    side = [(-CAP, CAP_H - CAP_END), (-COL - .05, 0), (COL + .05, 0), (CAP, CAP_H - CAP_END), (CAP, CAP_H), (-CAP, CAP_H)]
    A, B = [(x, y, -CAP_W) for x, y in side], [(x, y, CAP_W) for x, y in side]
    p.convex([A, B] + [[A[i], A[(i + 1) % 6], B[(i + 1) % 6], B[i]] for i in range(6)], CONC)
    for x in SEATS: p.box((x, CAP_H + .025, 0), (.20, .025, .26), CONC2); p.box((x, CAP_H + .058, 0), (.15, .008, .21), BLACK)          # what beams will lie on
    loop(p, (.45, CAP_H + .10, 0)); loop(p, (-.45, CAP_H + .10, 0)); p.tube((-.45, CAP_H + .17, 0), (.45, CAP_H + .17, 0), .016, STEEL, 8); loop(p, (0, CAP_H + .24, 0), .06)
    e = (CAP - COL - .05) / 2
    return [((COL + .05, CAP_H / 2, CAP_W), (0, CAP_H / 2, 0))] + [((e, CAP_END / 2, CAP_W), (s * (COL + .05 + e), CAP_H - CAP_END / 2, 0)) for s in (1, -1)]
SEATS = (-1.35, 0, 1.35)
def form(p):
    """Four steel panels with ribs, open at the top. A bar over it carries the lifting eye, and leaves room for the hose."""
    I, O, H = COL, COL + SKIN, COL_H
    for s in (1, -1):
        p.box((s * (I + .006), H / 2, 0), (.005, H / 2, I + .011), BLUE); p.box((0, H / 2, s * (I + .006)), (I, H / 2, .005), BLUE)
        for y in (.05, .55, 1.05, 1.55, 2.05, H - .05):
            p.box((s * (I + .011 + .022), y, 0), (.022, .028, O), DARK); p.box((0, y, s * (I + .011 + .022)), (I + .010, .028, .022), DARK)
        for z in (-O + .02, O - .02): p.box((s * (O - .02), H / 2, z), (.024, H / 2 - .002, .024), YELLOW)
        for y in (.30, 1.30, 2.30):                                             # the wedges that hold it shut
            for z in (-I - .02, I + .02): p.box((s * (O + .012), y, z), (.012, .05, .016), STEEL)
        p.tube((s * (O - .02), H - .05, 0), (s * (O - .02), H + .33, 0), .022, STEEL, 10)
    p.tube((-O + .02, H + .32, 0), (O - .02, H + .32, 0), .022, STEEL, 10); loop(p, (0, H + .42, 0))
    t = SKIN / 2
    return [((t, H / 2, O), (s * (I + t), H / 2, 0)) for s in (1, -1)] + [((I, H / 2, t), (0, H / 2, s * (I + t))) for s in (1, -1)]

#     item, title, name on its card, shape, kg, tall, onto, half its foot, eye, seats, the form's m3 and what it makes
PARTS = (
    ('conc_footing', 'Bridge Footing, 1.6 x 1.6 m', 'footing', footing, 2750, FOOT_H, ('ground',), (FOOT, FOOT), FOOT_H + .17, [('column', (0, FOOT_H, 0))], None),
    ('conc_column', 'Bridge Column, 2.5 m', 'column', column, 2400, COL_H, ('column', 'slab'), (COL, COL), COL_H + .17, [('column', (0, COL_H, 0))], None),
    ('conc_cap', 'Bridge Cap, 3.6 m', 'cap', cap, 3900, CAP_H, ('column',), (COL, CAP_W), CAP_H + .30, [('beam', (x, CAP_H + .066, 0)) for x in SEATS], None),
    ('conc_column_form', 'Column Form, 2.5 m', 'column form', form, 420, COL_H, ('column', 'slab'), (COL + SKIN, COL + SKIN), COL_H + .49, [], (4 * COL * COL * COL_H, COL, 'conc_column')),
)
def middle(tall): return (0, tall / 2, 0)
def figures():
    v = lambda a: '[' + ', '.join('%.4g' % (x + 0) for x in a) + ']'; t = ''
    for item, _, name, _, kg, tall, onto, half, eye, seats, cast in PARTS:
        t += '\n[[part]]\nitem = "%s"\nname = "%s"\nonto = %s\nfoot = [0, 0, 0]\nmiddle = %s\nhalf = %s\ntall = %g\nkg = %g\ndamping = 0.35\neye = [0, %g, 0]\n' % (item, name, '[' + ', '.join('"%s"' % o for o in onto) + ']', v(middle(tall)), v(half), tall, kg, eye)
        if cast: t += 'holds = %g\ninside = %g\nfloor = 0\nmakes = "%s"\n' % cast
        for kind, at in seats: t += '\n[[part_seat]]\npart = "%s"\ntype = "%s"\nat = %s\n' % (item, kind, v(at))
    return t
def items(item):
    for name, title, _, shape, kg, tall, _, half, eye, _, _ in PARTS:
        i = tuple(max(.25, x) for x in ((CAP if name == 'conc_cap' else half[0]), tall / 2, half[1]))
        item(name, title, shape, kg, solid='given', middle=middle(tall), inertia=i, eye=(0, eye, 0))
def wet_top(p, col):
    """The concrete in a form, seen from above: 1 x 1 m, its top at y = 0."""
    p.box((0, -.02, 0), (.5, .02, .5), col)
