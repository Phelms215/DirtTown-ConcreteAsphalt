"""A bridge: footings, columns, caps, the steel form a column is cast in, abutments, beams, the deck, barriers, and the slab behind each end. models.py calls it.
What goes onto what is data: PARTS below goes into figures.toml, and src/mix/parts.h reads it. How the upper parts go together: src/mix/bridge.h.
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
def column(p, COL_H=COL_H):
    p.cbox((0, COL_H / 2, 0), (COL, COL_H / 2, COL), CONC, .035, 1)
    for y in (.02, COL_H - .02): p.cbox((0, y, 0), (COL + .003, .008, COL + .003), JOINT, .036, 1)
    for y in (.85, 1.65) if COL_H > 2 else (.5,):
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

def short(p): return column(p, SHORT)
SHORT = 1.0

# ---- what lies on them. The road is at y = SEAT + BEAM_H + DECK over the foot of an abutment, and every part's own top is level with it
BEAM_H, DECK, SEAT = .80, .25, .75                                             # a beam's height, that of the deck with its concrete, and where a beam lies on an abutment
WIDE, BACK = 1.995, .30                                                        # half the width of an abutment, and how far it reaches back from the middle of its footing
TOP = SEAT + BEAM_H + DECK
PANEL, PANEL_L, CURB, RAW = 4.30, 1.245, .40, .18                              # half a panel's width and length, its edge strips, and how thick it comes
RAMP, RAMP_H = 3.0, .20                                                        # the slab behind an abutment
BARS = (128, 84, 62)

def eye(p, x, y, z):
    """A lifting eye in something one drives on: in a pocket, and hardly over it."""
    p.box((x, y + .0015, z), (.09, .0015, .13), BLACK); loop(p, (x, y - .05, z), .07)
def abutment(p):
    h = SEAT - .066
    for a, b in (((-BACK, BACK), (0, h)), ((-BACK, -.01), (h, TOP))): p.prism([(a[0], b[0]), (a[1], b[0]), (a[1], b[1]), (a[0], b[1])], -WIDE, WIDE, CONC)
    for x in SEATS: p.box((x, h + .025, .14), (.24, .025, .13), CONC2); p.box((x, h + .058, .14), (.18, .008, .10), BLACK)
    p.box((0, h - .10, BACK + .002), (WIDE - .05, .025, .002), YELLOW)          # this side looks to the river
    for x in (-1.0, 1.0): p.box((x, h / 2 - .08, BACK + .001), (.006, h / 2 - .12, .001), JOINT)
    eye(p, 0, TOP, -.155)
    return [((WIDE, h / 2, BACK), (0, h / 2, 0)), ((WIDE, (TOP - h) / 2, (BACK - .01) / 2), (0, (TOP + h) / 2, -(BACK + .01) / 2))]
def beam(p, span):
    """An I beam of concrete, 4 cm short of the middle of the cap at each end."""
    L = span / 2 - .04; prof = [(-.22, 0), (.22, 0), (.22, .12), (.08, .22), (.08, .62), (.25, .70), (.25, BEAM_H), (-.25, BEAM_H), (-.25, .70), (-.08, .62), (-.08, .22), (-.22, .12)]
    for i in range(12):                                                         # its sides; the ends are blocks as wide as its foot
        (a, b), (c, d) = prof[i], prof[(i + 1) % 12]; p.quad((a, b, -L), (c, d, -L), (c, d, L), (a, b, L), CONC if i not in (3, 9) else CONC2)
    for s in (1, -1):
        p.box((0, .41, s * (L - .30)), (.218, .29, .30), CONC2)
        p.box((0, BEAM_H / 2, s * (L + .001)), (.215, BEAM_H / 2 - .01, .001), JOINT); p.box((0, BEAM_H - .05, s * (L + .0025)), (.248, .05, .0025), JOINT); p.box((0, .06, s * (L + .004)), (.21, .05, .001), CONC2)
    for z in np.arange(-L + .6, L - .5, .6): p.box((0, BEAM_H + .03, z), (.10, .03, .007), BARS)      # what holds the deck on it
    for z in (-span / 4, 0, span / 4): loop(p, (0, BEAM_H + .08, z))
    return [((.22, .085, L), (0, .085, 0)), ((.08, .24, L), (0, .41, 0)), ((.25, .075, L), (0, .725, 0))]
def beam10(p): return beam(p, 10)
def beam15(p): return beam(p, 15)
def panel(p):
    """Deck as it comes: hollow inside, with a mat of bars on it. Its box is as high as the road will be: so nothing changes under a wheel when the concrete is in."""
    p.box((0, RAW / 2, 0), (PANEL, RAW / 2, PANEL_L), CONC2)
    for s in (1, -1):
        p.box((s * (PANEL - CURB / 2), (RAW + DECK) / 2, 0), (CURB / 2, (DECK - RAW) / 2, PANEL_L), CONC)
        for z in np.linspace(-1.0, 1.0, 7): p.box((s * (PANEL + .001), RAW / 2, z), (.001, .05, .09), BLACK)      # the hollows
        p.box((s * (PANEL - CURB / 2), DECK + .0015, 0), (.19, .0015, .012), JOINT); p.box((s * (PANEL - CURB / 2), DECK + .003, 0), (.012, .0015, .19), YELLOW)      # the foot of a barrier
    w = PANEL - CURB - .05
    for z in np.linspace(-1.05, 1.05, 6): p.tube((-w, .196, z), (w, .196, z), .010, BARS, 4)
    for x in np.linspace(-w + .1, w - .1, 18): p.tube((x, .214, -PANEL_L + .03), (x, .214, PANEL_L - .03), .009, BARS, 4)
    for x in (-PANEL / 2, 0, PANEL / 2): eye(p, x, DECK - .05, 0)
    return [((PANEL, DECK / 2, PANEL_L), (0, DECK / 2, 0))]
def barrier(p):
    L = 2.495; prof = [(-.20, 0), (.20, 0), (.20, .08), (.13, .30), (.08, .85), (-.08, .85), (-.13, .30), (-.20, .08)]
    A, B = [(x, y, -L) for x, y in prof], [(x, y, L) for x, y in prof]
    lower = lambda P: [P[0], P[1], P[2], P[3], P[6], P[7]]; upper = lambda P: [P[6], P[3], P[4], P[5]]
    p.convex([lower(A), lower(B)] + [[lower(A)[i], lower(A)[(i + 1) % 6], lower(B)[(i + 1) % 6], lower(B)[i]] for i in (0, 1, 2, 4, 5)], CONC)
    p.convex([upper(A), upper(B)] + [[upper(A)[i], upper(A)[(i + 1) % 4], upper(B)[(i + 1) % 4], upper(B)[i]] for i in (1, 2, 3)], CONC)
    for s in (1, -1):
        for z in (-1.9, 0, 1.9): p.convex([[(s * (.109), .561, z - .06), (s * (.109), .561, z + .06), (s * .100, .66, z + .06), (s * .100, .66, z - .06)], [(s * .09, .561, z - .06), (s * .09, .561, z + .06), (s * .085, .66, z + .06), (s * .085, .66, z - .06)]], YELLOW)
    for z in (-1.25, 0, 1.25): loop(p, (0, .93, z), .05)
    return [((.20, .15, L), (0, .15, 0)), ((.105, .275, L), (0, .575, 0))]
def approach(p):
    p.box((0, RAMP_H / 2, -RAMP / 2 - .0025), (WIDE, RAMP_H / 2, RAMP / 2 - .0025), CONC)
    for z in (-RAMP / 4, -3 * RAMP / 4): p.box((0, RAMP_H + .001, z), (WIDE - .02, .001, .006), JOINT)
    eye(p, 0, RAMP_H, -RAMP / 2)
    for x in (-1.2, 1.2): eye(p, x, RAMP_H, -RAMP / 2)
    return [((WIDE, RAMP_H / 2, RAMP / 2 - .0025), (0, RAMP_H / 2, -RAMP / 2 - .0025))]

#     item, title, name on its card, shape, kg, tall, onto, half its foot, eye, seats, the form's m3 and what it makes, and what the upper parts have more:
#     foot, middle, eye (where it is not over the middle), eyes, feet, road (half its width, z, z, y), top (what is poured on it: half x, half z, from y, m3), ahead
PARTS = (
    ('conc_footing', 'Bridge Footing, 1.6 x 1.6 m', 'footing', footing, 2750, FOOT_H, ('ground',), (FOOT, FOOT), FOOT_H + .17, [('column', (0, FOOT_H, 0))], None),
    ('conc_column', 'Bridge Column, 2.5 m', 'column', column, 2400, COL_H, ('column', 'slab'), (COL, COL), COL_H + .17, [('column', (0, COL_H, 0))], None),
    ('conc_cap', 'Bridge Cap, 3.6 m', 'cap', cap, 3900, CAP_H, ('column',), (COL, CAP_W), CAP_H + .30, [('beam', (x, CAP_H + .066, 0)) for x in SEATS], None),
    ('conc_column_form', 'Column Form, 2.5 m', 'column form', form, 420, COL_H, ('column', 'slab'), (COL + SKIN, COL + SKIN), COL_H + .49, [], (4 * COL * COL * COL_H, COL, 'conc_column')),
    ('conc_column_short', 'Bridge Column, 1 m', 'short column', short, 960, SHORT, ('column', 'slab'), (COL, COL), SHORT + .17, [('column', (0, SHORT, 0))], None),
    ('conc_abutment', 'Bridge Abutment, 4 m', 'abutment', abutment, 7000, TOP, ('column',), (WIDE, BACK), TOP, [('beam', (x, SEAT, 0)) for x in SEATS] + [('approach', (0, TOP, -BACK))], None,
        dict(middle=(0, .74, -.068), eye=(0, TOP, -.155), road=(WIDE, -BACK, -.01, TOP), ahead=True)),
    ('conc_beam_10m', 'Bridge Beam, 10 m', 'beam', beam10, 5200, BEAM_H, ('beam',), (.25, 5), BEAM_H + .08, [], None, dict(feet=('beam', (0, 0, -5), (0, 0, 5)), eyes=((0, BEAM_H + .08, -2.5), (0, BEAM_H + .08, 2.5)))),
    ('conc_beam_15m', 'Bridge Beam, 15 m', 'beam', beam15, 7800, BEAM_H, ('beam',), (.25, 7.5), BEAM_H + .08, [], None, dict(feet=('beam', (0, 0, -7.5), (0, 0, 7.5)), eyes=((0, BEAM_H + .08, -3.75), (0, BEAM_H + .08, 3.75)))),
    ('conc_deck_panel', 'Bridge Deck Panel, 8.6 x 2.5 m', 'deck panel', panel, 6800, DECK, ('deck',), (PANEL, PANEL_L), DECK, [('barrier', (s * (PANEL - CURB / 2), DECK, 0)) for s in (-1, 1)], None,
        dict(eyes=((-PANEL / 2, DECK, 0), (PANEL / 2, DECK, 0)), road=(PANEL, -PANEL_L, PANEL_L, DECK), top=(PANEL - CURB, PANEL_L, RAW, 4 * (PANEL - CURB) * PANEL_L * (DECK - RAW)))),
    ('conc_barrier', 'Bridge Barrier, 5 m', 'barrier', barrier, 2200, .85, ('barrier',), (.20, 2.5), .93, [], None, dict(feet=('barrier', (0, 0, -1.25), (0, 0, 1.25)), eyes=((0, .93, -1.25), (0, .93, 1.25)), middle=(0, .33, 0))),
    ('conc_approach', 'Bridge Approach Slab, 4 x 3 m', 'approach slab', approach, 5700, RAMP_H, ('approach',), (WIDE, RAMP / 2), RAMP_H, [], None,
        dict(foot=(0, RAMP_H, 0), middle=(0, RAMP_H / 2, -RAMP / 2), eye=(0, RAMP_H, -RAMP / 2), eyes=((-1.2, RAMP_H, -RAMP / 2), (1.2, RAMP_H, -RAMP / 2)), road=(WIDE, -RAMP, -.005, RAMP_H))),
)
def middle(tall): return (0, tall / 2, 0)
def more(row): return row[11] if len(row) > 11 else {}
def figures():
    v = lambda a: '[' + ', '.join('%.5g' % (x + 0) for x in a) + ']'; t = ''
    for row in PARTS:
        item, _, name, _, kg, tall, onto, half, eye, seats, cast = row[:11]; m = more(row)
        t += '\n[[part]]\nitem = "%s"\nname = "%s"\nonto = %s\nfoot = %s\nmiddle = %s\nhalf = %s\ntall = %g\nkg = %g\ndamping = 0.35\neye = %s\n' % (item, name, '[' + ', '.join('"%s"' % o for o in onto) + ']', v(m.get('foot', (0, 0, 0))), v(m.get('middle', middle(tall))), v(half), tall, kg, v(m.get('eye', (0, eye, 0))))
        for key in ('road', 'top'):
            if key in m: t += '%s = %s\n' % (key, v(m[key]))
        if cast: t += 'holds = %g\ninside = %g\nfloor = 0\nmakes = "%s"\n' % cast
        for kind, at in seats: t += '\n[[part_seat]]\npart = "%s"\ntype = "%s"\nat = %s\n' % (item, kind, v(at)) + ('ahead = true\n' if m.get('ahead') and kind == 'beam' else '')
        if 'feet' in m:
            for at in m['feet'][1:]: t += '\n[[part_foot]]\npart = "%s"\nonto = "%s"\nat = %s\n' % (item, m['feet'][0], v(at))
        for at in m.get('eyes', ()): t += '\n[[part_eye]]\npart = "%s"\nat = %s\n' % (item, v(at))
    return t
def items(item):
    for row in PARTS:
        name, title, _, shape, kg, tall, _, half, eye = row[:9]; m = more(row)
        i = tuple(max(.25, x) for x in ((CAP if name == 'conc_cap' else half[0]), tall / 2, half[1]))
        item(name, title, shape, kg, solid='given', middle=m.get('middle', middle(tall)), inertia=i, eye=m.get('eye', (0, eye, 0)), eyes=m.get('eyes', ()))
def wet_top(p, col):
    """The concrete in a form, seen from above: 1 x 1 m, its top at y = 0."""
    p.box((0, -.02, 0), (.5, .02, .5), col)
