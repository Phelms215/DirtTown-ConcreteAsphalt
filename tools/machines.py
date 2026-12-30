"""The mixer truck, the towed mixer, the paver and the batch plant. None has a script: the mod's own code reads their levers and drives
their rams. models.py calls it."""
import math, tomllib
from meshkit import Part, write_mesh
from kit import *
import heavy
V = lambda *a: np.array(a, float)
LIP, POST, SCREED = V(0, 1.30, -8.45), V(0, 2.10, -6.15), -7.35                              # the end of the truck's chute; where the paver lays

def finish(out, item, title, parts, M, voices=VOICES):
    speck = lambda name, at, parent: (parts.append(Part(name, at, parent)), parts[-1].box(at, (.00001,) * 3, BLACK))
    O = np.array(CAB); speck('cab_seat', O - (0, .52, 0), 'body'); speck('cab_wheel', O + (0, .687, .332), 'body')
    for k, e in (('axis', (0, -.045, .107)), ('grip_l', (.177, .097, .041)), ('grip_r', (-.177, .097, .041))): speck('cab_wheel_' + k, O + (0, .687, .332) + np.array(e), 'cab_wheel')
    write_mesh(f'{out}/{item}.mesh', parts)
    for x in (.55, -.55): M += '[[recovery]]\nbody = "chassis"\nside = "front"\nat = [%g, 1.0, 5.24]\nthrough = [1.0, 0.0, 0.0]\n\n' % x
    for kind, x, y, z, aim in [('', 1.22, 1.52, 4.98, '[0.0, -0.12, 1.0]'), ('tail', 1.36, 1.12, -6.17, '[0.0, -0.15, -1.0]'), ('backup', 1.16, 1.12, -6.17, '[0.0, -0.3, -1.0]')]:
        for s in (1, -1): M += '[[lamp]]\n%spart = "body"\nat = %s\naim = %s\n\n' % ('kind = "%s"\n' % kind if kind else '', vec((s * x, y, z)), aim)
    eye = (CAB[0], CAB[1] + 1.016, CAB[2])
    seats = SEAT_ROW % ('chassis', vec(eye)) + DRIVER + '[[passenger_seat]]\nbody = "chassis"\nat = %s\n\n' % vec((-CAB[0], eye[1] - .72, CAB[2]))
    write(out, item, HEAD.replace('@', item) % title + M + voices + seats, heavy.WHEELS)

def write(out, item, text, wheels):
    D = tomllib.loads(text)                                                     # it must read, and stay within what the game allows
    for q in D['body']: assert len(q['shape']) <= 60, item
    assert len(D.get('control', [])) <= 32 and len(D.get('joint', [])) <= 32, item
    open(f'{out}/{item}.toml', 'w').write(text)
    open(f'{out}/{item}_rig.toml', 'w').write(''.join('[[road_wheel]]\npart = "%s"\nwheel = %d\n\n' % (n, i) for i, n in enumerate(wheels)))

def running_():
    M = running(heavy.RUNNING, ['front', 'rear_a', 'rear_b'], True)
    for a, b in (('drive_c.right', 'throttle.value'), ('parked.left', 'handbrake.value'), ('turn_c.right', 'steer.value')): M = M.replace(a, b)
    return M + DRIVING

def lift(v): return ', rot_deg = [%.5g, 0, 0]' % math.degrees(math.atan2(-v[1], v[2]) if v[2] > 0 else math.atan2(v[1], -v[2]))    # a box lengthwise along v

def mixer(out):
    A, B = V(0, 2.72, .75), V(0, 3.42, -5.35); TIP = LIP
    parts = []
    def part(*a, **k): p = Part(*a, **k); parts.append(p); return p
    b = part('body'); heavy.chassis(b, part)
    ax = (B - A) / np.linalg.norm(B - A); L = np.linalg.norm(B - A); at = lambda t: A + ax * L * t
    b.cbox((0, 1.95, .95), (.55, .55, .18), DARK, .04, 0); b.tube(A - ax * .45, A, .24, STEEL, 20)
    for s in (1, -1): b.prism([(-5.30, 1.7), (-4.70, 1.7), (-4.85, 2.55), (-5.15, 2.55)], s * .78 - .05, s * .78 + .05, DARK); b.tube((s * .70, 2.50, -5.12), (s * .70, 2.52, -4.86), .13, STEEL, 16)
    b.prism([(-6.05, 3.95), (-5.35, 3.95), (-5.50, 3.35), (-5.95, 3.35)], -.55, .55, WHITE); b.prism([(-6.30, 2.20), (-5.55, 2.95), (-5.55, 3.05), (-6.38, 2.28)], -.30, .30, STEEL)
    for s in (1, -1): b.tube((s * .60, 1.45, -5.95), (s * .52, 3.6, -5.75), .035, YELLOW, 10)
    b.tube((1.15, 1.50, .95), (1.15, 2.60, .95), .26, STEEL, 24)
    d = part('drum', A, 'body')
    prof = [(0, .55), (.10, .98), (.26, 1.17), (.52, 1.17), (.72, 1.02), (.90, .70), (1.0, .52)]
    for (t0, r0), (t1, r1) in zip(prof, prof[1:]): d.tube(at(t0), at(t1), r0, OFFWHITE, 32, r1)
    u = np.cross(ax, (1, 0, 0)); u /= np.linalg.norm(u); v = V(1, 0, 0)
    for k in range(4):                                                          # stripes, which show it turning
        for i in range(24):
            t0, t1 = .12 + i * .0325, .12 + (i + 1) * .0325; f = lambda t: np.interp(t, [p[0] for p in prof], [p[1] for p in prof]) + .022
            c = lambda t, off: at(t) + f(t) * (math.cos(k * math.pi / 2 + t * 5 + off) * u + math.sin(k * math.pi / 2 + t * 5 + off) * v)
            a, e, g, h = c(t0, -.09), c(t0, .09), c(t1, .09), c(t1, -.09); d.tris += [(a, e, g, ORANGE), (a, g, h, ORANGE), (e, a, g, ORANGE), (g, a, h, ORANGE)]
    d.tube(at(.86), at(.89), .86, STEEL, 32)
    c = part('chute', POST, 'body'); w = (TIP - POST) / np.linalg.norm(TIP - POST); n = np.cross(w, (1, 0, 0)); n = n if n[1] > 0 else -n; Lc = np.linalg.norm(TIP - POST)
    c.tube(POST - (0, .45, 0), POST + (0, .06, 0), .10, DARK, 16)
    arc = [V(.24 * math.sin(a), .10 - .24 * math.cos(a), 0) for a in np.linspace(-1.35, 1.35, 9)]; P = lambda o, t: POST + w * t + (o[0], 0, 0) + n * o[1]
    for a0, a1 in zip(arc, arc[1:]):
        p0, p1, p2, p3 = P(a0, 0), P(a1, 0), P(a1, Lc), P(a0, Lc); c.tris += [(p0, p1, p2, STEEL), (p0, p2, p3, STEEL), (p0 - n * .008, p2 - n * .008, p1 - n * .008, DARK), (p0 - n * .008, p3 - n * .008, p2 - n * .008, DARK)]
    for t in (.35, Lc - .25): F = [[P((x, y), t + e) for x, y in ((-.09, -.160), (.09, -.160), (.12, -.105), (-.12, -.105))] for e in (-.03, .03)]; c.convex(F + [[F[0][i], F[0][(i + 1) % 4], F[1][(i + 1) % 4], F[1][i]] for i in range(4)], YELLOW)
    # The drum is a body of its own on a hinge without stops, well inside the box that the truck itself has there
    M = heavy.bodies(18100).replace('shape = [\n', 'shape = [\n  %s,\n  %s,\n' % (box((1.0, 1.0, 2.0), (0, 3.05, -2.3)), box((.55, .55, .18), (0, 1.95, .95))), 1)
    M += body('drum', 900, [box((.55, .55, 1.6), at(.45), lift(ax))], tuple(A)) + joint('drum', 'hinge', 'chassis', 'drum', A, ax)
    M += body('chute', 60, [box((.22, .10, Lc / 2 - .1), (POST + TIP) / 2 + (0, .02, 0), lift(w))], tuple(POST))
    M += joint('chute', 'hinge', 'chassis', 'chute', POST, (0, 1, 0), -80, 80) + '[[pump]]\nname = "pump"\nengine = "engine"\n\n'
    M += ram('chute', 30, 9000, 260, pump='hand') + ram('drum', 60, 9000, pump='hand') + running_()
    for a in (('chute', 'Swing the chute', 'axis', 'J / L', ('right', 'left')), ('pour', 'Pour / stop', 'toggle', 'E'), ('fill', 'Fill at a plant / stop', 'toggle', 'R')): M += control(*a)
    finish(out, 'conc_mixer_truck', 'Concrete Mixer Truck, 7 m3', parts, M)

# ---- the towed mixer. Its drum hangs in a cradle that tips backward about HANG, from REST degrees up to TIP_ degrees down
WR, TRACK, FY, HANG, REST, TIP_, TIPS = .40, 1.60, .60, V(0, 1.36, -.50), 25, 45, 75
_r = math.radians(REST); OUT_, UNDER = V(0, math.sin(_r), -math.cos(_r)), V(0, -math.cos(_r), -math.sin(_r))       # along the drum to its mouth; square to that, downward
MOUTH_AT, MOUTH_R = .55, .235
MOUTH = HANG + OUT_ * MOUTH_AT; SPOUT = MOUTH + UNDER * MOUTH_R      # where it is filled; the edge it pours over, both with the drum at rest
def trailer(out):
    p = Part('body')
    for s in (1, -1):
        p.cbox((s * .46, FY, .20), (.05, .07, .70), ORANGE, .012, 2); p.cbox((s * TRACK / 2, .90, 0), (.15, .020, .52), DARK, .01, 0); p.tube((s * .44, FY, .85), (s * .05, FY, 2.0), .045, ORANGE, 10)
        for z in (-.50, .50): p.box((s * TRACK / 2, .79, z), (.15, .11, .010), DARK)
        p.prism([(-.49, .66), (.24, .66), (-.41, 1.44), (-.59, 1.44)], s * .525 - .022, s * .525 + .022, ORANGE)          # what the cradle hangs between
        p.box((s * .515, .665, -.12), (.055, .012, .36), ORANGE)
        p.tube((s * .500, HANG[1], HANG[2]), (s * .552, HANG[1], HANG[2]), .085, DARK, 18)
        p.box((s * .46, FY, -.508), (.045, .05, .010), RED); p.box((s * .60, .685, 0), (.12, .03, .05), DARK); p.box((s * .46, .485, 0), (.045, .06, .22), DARK)
    for z in (-.45, .62, .85): p.cbox((0, FY, z), (.42, .05, .045), ORANGE, .01, 0)
    p.tube((-TRACK / 2 + .05, WR, 0), (TRACK / 2 - .05, WR, 0), .045, BLACK, 12)
    p.cbox((0, .58, 2.55), (.05, .05, .88), ORANGE, .01, 2); p.tube((-.025, .56, 3.46), (.025, .56, 3.46), .075, STEEL, 16)
    p.cbox((0, .92, .98), (.30, .24, .24), DARK, .04, 0); p.box((0, .665, .98), (.30, .02, .24), DARK); p.tube((.18, 1.15, 1.06), (.18, 1.42, 1.06), .028, STEEL, 10); p.box((-.305, .94, .98), (.006, .12, .15), YELLOW)       # the engine
    p.tube((0, .48, 2.72), (0, .90, 2.72), .047, DARK, 12)

    at = lambda t, k=0, x=0: HANG + OUT_ * t + UNDER * k + V(x, 0, 0); zy = lambda t, k: tuple(at(t, k)[[2, 1]])
    c = Part('cradle', HANG, 'body')
    for s in (1, -1):
        c.prism([zy(.07, -.055), zy(.07, .055), zy(-.66, .045), zy(-.66, -.045)], s * .467 - .015, s * .467 + .015, DARK)
        c.tube(at(0, 0, s * .45), at(0, 0, s * .60), .042, STEEL, 14)
    c.prism([zy(-.605, -.044), zy(-.605, .044), zy(-.659, .044), zy(-.659, -.044)], -.468, .468, DARK)
    c.prism([zy(-.655, -.10), zy(-.655, .10), zy(-.76, .10), zy(-.79, .07), zy(-.79, -.07), zy(-.76, -.10)], -.10, .10, GREY); c.tube(at(-.62), at(-.53), .085, STEEL, 16)                             # what turns the drum
    hub = at(0, 0, -.62); ring_ = [hub + .23 * V(0, math.sin(t), math.cos(t)) for t in np.linspace(0, 2 * math.pi, 21)]     # the wheel that tips it
    for a, e in zip(ring_, ring_[1:]): c.tube(a, e, .013, BLACK, 6)
    for k in range(4): c.tube(hub, hub + .23 * V(0, math.sin(k * math.pi / 2 + .5), math.cos(k * math.pi / 2 + .5)), .009, BLACK, 6)
    c.tube(hub + (.03, 0, 0), hub - (.02, 0, 0), .036, STEEL, 12)

    d = Part('drum', HANG, 'cradle'); prof = [(-.55, .10), (-.50, .24), (-.40, .355), (-.10, .405), (.14, .400), (MOUTH_AT, MOUTH_R)]
    def cone(t0, r0, t1, r1, col, inside=False, n=32, stripe=None):
        q = lambda t, r, i: at(t) + r * (math.cos(i * 2 * math.pi / n) * UNDER + math.sin(i * 2 * math.pi / n) * V(1, 0, 0))
        for i in range(n):
            a, b_, e, f = q(t0, r0, i), q(t0, r0, i + 1), q(t1, r1, i + 1), q(t1, r1, i)
            m = np.cross(b_ - a, e - a); away = np.dot(m, (a + b_) / 2 - at((t0 + t1) / 2)) > 0
            if away == inside: a, b_, e, f = b_, a, f, e
            k = stripe if stripe and i % 8 in (0, 1) else col; d.tris += [(a, b_, e, k), (a, e, f, k)]
    for (t0, r0), (t1, r1) in zip(prof, prof[1:]): cone(t0, r0, t1, r1, YELLOW, stripe=ORANGE if t0 > -.2 else None)      # stripes show it turning
    GREYCAKE = (104, 107, 106)
    cone(MOUTH_AT, .222, .12, .385, GREYCAKE, True); cone(.12, .385, -.20, .385, GREYCAKE, True)                            # it is hollow, grey with old concrete
    inner = [at(-.20) + .385 * (math.cos(i * math.pi / 16) * UNDER + math.sin(i * math.pi / 16) * V(1, 0, 0)) for i in range(32)]
    for i in range(1, 31):
        a, b_, e = inner[0], inner[i], inner[i + 1]
        d.tris.append((a, b_, e, (84, 87, 86)) if np.dot(np.cross(b_ - a, e - a), OUT_) > 0 else (a, e, b_, (84, 87, 86)))
    for k in range(3):                                                          # its paddles
        q = k * 2 * math.pi / 3 + .4; o, g = math.cos(q) * UNDER + math.sin(q) * V(1, 0, 0), -math.sin(q) * UNDER + math.cos(q) * V(1, 0, 0)
        F = [at(-.18) + o * .384, at(-.18) + o * .20 + g * .05, at(.30) + o * .20 + g * .05, at(.30) + o * .312]; T_ = [v + g * .012 for v in F]
        d.convex([F, T_] + [[F[i], F[(i + 1) % 4], T_[(i + 1) % 4], T_[i]] for i in range(4)], STEEL)
    # the rim of the mouth, rolled over
    cone(MOUTH_AT - .030, .262, MOUTH_AT + .004, .254, BLACK); cone(MOUTH_AT + .004, .254, MOUTH_AT + .005, .222, BLACK); cone(MOUTH_AT + .005, .222, MOUTH_AT - .03, .225, BLACK, True)
    cone(-.13, .400, -.13, .428, DARK, True); cone(-.13, .428, -.06, .428, DARK); cone(-.06, .428, -.0601, .400, DARK)       # the ring it is turned by
    for k in range(12):
        q = k * math.pi / 6; o = math.cos(q) * UNDER + math.sin(q) * V(1, 0, 0); d.tube(at(-.128) + o * .426, at(-.062) + o * .426, .011, STEEL, 6)

    jack = Part('jack_leg', (0, .60, 2.72), 'body'); jack.tube((0, .12, 2.72), (0, .95, 2.72), .030, STEEL, 12); jack.cbox((0, .09, 2.72), (.12, .03, .10), DARK, .01, 1)
    jack.tube((0, .955, 2.72), (.13, .955, 2.72), .012, DARK, 8); jack.tube((.13, .945, 2.72), (.13, 1.03, 2.72), .014, BLACK, 8)
    def tyre(name, x):
        q = Part(name, (x, WR, 0)); s = 1 if x > 0 else -1; q.tube((x - .09, WR, 0), (x + .09, WR, 0), WR - .012, BLACK, 32)
        q.tube((x + s * .06, WR, 0), (x + s * .098, WR, 0), .22, STEEL, 24); q.tube((x + s * .09, WR, 0), (x + s * .13, WR, 0), .06, DARK, 14)
        for k in range(5): t = k * 2 * math.pi / 5; y, z = WR + .12 * math.sin(t), .12 * math.cos(t); q.tube((x + s * .09, y, z), (x + s * .108, y, z), .016, DARK, 6)
        for k in range(24): t = k * math.pi / 12; y, z = WR + (WR - .012) * math.sin(t), (WR - .012) * math.cos(t); q.tube((x - .088, y, z), (x + .088, y, z), .014, TREAD, 5)
        return q
    item = 'conc_mixer_trailer'
    write_mesh(f'{out}/{item}.mesh', [p, c, d, jack, tyre('wheel_r', -TRACK / 2), tyre('wheel_l', TRACK / 2)])

    sh = [box((.05, .07, .70), (s * .46, FY, .20)) for s in (1, -1)] + [box((.42, .05, .045), (0, FY, z)) for z in (-.45, .85)] + [box((.30, .26, .24), (0, .92, .98)), box((.055, .055, .85), (0, .60, 2.45))]
    sh += [box((.03, .36, .15), (s * .53, 1.02, -.30)) for s in (1, -1)] + [box((.15, .02, .52), (s * TRACK / 2, .90, 0)) for s in (1, -1)]
    lean = lift(OUT_)
    M = '# Written by tools/models.py: change it there. +x left, +y up, +z forward, ground at y = 0.\nname = "Towed Concrete Mixer, 350 L"\n\n[model]\nfile = "%s.mesh"\nrig = "%s_rig.toml"\nframes = [{ body = "frame" }]\ncolor = [0.9, 0.45, 0.12]\n\n' % (item, item)
    M += '[[body]]\nname = "frame"\npart = "body"\nmass = 590\ncenter_of_mass = [0, 0.72, 0.34]\nfriction = 0.8\nroll_mass = 430\nshape = [\n  %s,\n]\n\n' % ',\n  '.join(sh)
    M += body('cradle', 40, [box((.36, .36, .28), at(-.12), lean), box((.27, .27, .13), at(.33), lean), box((.47, .05, .06), at(-.64), lean)], tuple(HANG))
    M += body('drum', 90, [box((.24, .24, .40), at(-.05), lean)], tuple(HANG))
    M += '[[body]]\nname = "jack_leg"\npart = "jack_leg"\norigin = [0, 0.6, 2.72]\nmass = 30\nfriction = 0.9\nshape = [\n  %s,\n]\n\n' % box((.12, .03, .10), (0, .09, 2.72))
    M += joint('drum_tip', 'hinge', 'frame', 'cradle', HANG, (-1, 0, 0), 0, TIPS) + joint('drum', 'hinge', 'cradle', 'drum', HANG, OUT_)
    M += joint('jack', 'slider', 'frame', 'jack_leg', (0, .6, 2.72), (0, -1, 0), 0, .5)
    M += ram('drum_tip', 25, 4000, pump='hand') + ram('drum', 150, 600, pump='hand') + '[[ram]]\nname = "jack_ram"\njoint = "jack"\npump = "hand"\nrate = 0.1\nrelief = 30000\n\n'
    M += '[tow_eye]\neye = [0, 0.56, 3.46]\nlike = "trailer"\njack = "jack"\nreach = 0.35\nreach_y = 0.54\ndraw_rate = 0.5\nyaw_max_deg = 70\npitch_max_deg = 26\nroll_max_deg = 18\n\n'
    M += '[wheels]\nradius = 0.4\nwidth = 0.18\nrim_radius = 0.22\nmass = 28\ntyre_freq = 3.2\ntyre_pressure = 220\nfriction = 1.3\nwear = 2\ncompact_depth = 0.05\nbrake_torque = 2500\n\n[[axle]]\nname = "axle"\nbody = "frame"\nz = 0\ny = 0.4\ntrack = %g\nmount = "tyre"\n\n' % TRACK
    for s, a in ((1, 'left'), (-1, 'right')):
        for z, e in ((.75, 'front'), (-.42, 'rear')): M += '[[recovery]]\nbody = "frame"\nside = "%s"\nname = "%s %s tie-down"\nat = %s\nthrough = [0, 1, 0]\ndrawn = false\n\n' % (a, a, e, vec((s * .52, FY + .08, z)))
    write(out, item, M, ('wheel_r', 'wheel_l'))

def paver(out):
    parts = []
    def part(*a, **k): p = Part(*a, **k); parts.append(p); return p
    b = part('body'); heavy.chassis(b, part, (0, 1.8, -5.0)); Z = SCREED
    b.prism([(-5.7, 1.75), (.9, 1.75), (1.05, 3.3), (-5.9, 3.3)], -1.28, 1.28, ORANGE); b.box((0, 3.31, -2.4), (1.12, .02, 3.2), BLACK)      # the hot box, its load on top
    for z in (-5.4, -3.6, -1.8, 0): b.box((0, 2.5, z), (1.31, .78, .05), DARK)
    for s in (1, -1):
        b.prism([(-7.3, .30), (-5.9, .95), (-5.9, 1.10), (-7.3, .45)], s * .95 - .06, s * .95 + .06, YELLOW)                                 # the arms that tow the screed
        b.box((s * 1.52, .30, Z), (.03, .18, .55), YELLOW)
    b.cbox((0, .32, Z - .15), (1.5, .16, .34), DARK, .03, 0); b.box((0, .10, Z - .15), (1.48, .03, .32), STEEL); b.tube((-1.45, .28, Z + .32), (1.45, .28, Z + .32), .11, STEEL, 14)
    b.box((0, .62, Z - .35), (1.3, .03, .16), GREY)
    M = heavy.bodies(17000).replace('shape = [\n', 'shape = [\n  %s,\n' % box((1.28, .78, 3.3), (0, 2.52, -2.4)), 1) + running_()
    for a in (('lay', 'Lay asphalt / stop', 'toggle', 'E'), ('fill', 'Fill at a plant / stop', 'toggle', 'R')): M += control(*a)
    finish(out, 'conc_paver', 'Asphalt Paver Truck, 12 m3', parts, M, VOICES.split('[[pump_voice]]')[0])

def plant(p):
    """Two silos, a mixer over a drive-through, and bins of gravel and sand. It stands on its own feet. Gives what is solid."""
    boxes = []
    def solid(at, half, col, c=.04): p.cbox(at, half, col, c, 1); boxes.append((half, at))
    for x in (-2.6, 2.6):
        for z in (-2.2, 2.2): solid((x, 2.35, z), (.16, 2.35, .16), YELLOW)
        p.tube((x, .9, -2.2), (x, 3.9, 2.2), .05, GREY, 8); p.tube((x, 3.9, -2.2), (x, .9, 2.2), .05, GREY, 8)
    solid((0, 4.85, 0), (2.9, .15, 2.5), DARK); solid((0, 5.75, 0), (1.5, .75, 1.4), ORANGE)
    p.tube((0, 4.7, 0), (0, 4.15, 0), .42, BLACK, 20, .28)
    for z in (-1.25, 1.25):
        p.tube((-4.9, 2.2, z), (-4.9, 8.6, z), 1.15, OFFWHITE, 28); p.tube((-4.9, 2.2, z), (-4.9, .9, z), 1.15, OFFWHITE, 28, .25); p.tube((-4.9, 8.6, z), (-4.9, 9.0, z), 1.15, GREY, 28, .4)
        for y in (3.4, 5.6, 7.8): p.tube((-4.9, y, z), (-4.9, y + .08, z), 1.17, BLUE, 28)
        boxes.append(((.95, 3.3, .95), (-4.9, 5.4, z)))
    for x in (-5.8, -4.0):
        for z in (-2.2, 0, 2.2): solid((x, 1.3, z), (.10, 1.3, .10), DARK, .02)
    p.tube((-4.9, 1.1, 0), (-1.0, 6.3, 0), .16, STEEL, 14)
    for i, col in enumerate(((150, 146, 138), (206, 184, 132))):
        z = -1.6 + i * 3.2; solid((5.6, .9, z - 1.5), (1.6, .9, .10), GREY, .02); p.prism([(z - 1.3, 0), (z + 1.3, 0), (z + .3, 1.35), (z - .3, 1.35)], 4.4, 7.0, col)
    solid((5.6, .9, 3.2), (1.6, .9, .10), GREY, .02); p.prism([(-.35, 0), (.35, 0), (.35, .1), (-.35, .1)], 2.6, 4.2, BLACK)
    solid((-7.4, 1.25, 0), (.9, 1.25, 1.4), WHITE)                                                        # the office, with windows all round
    for s in (1, -1):
        p.box((-7.4 + s * .91, 1.5, .5), (.01, .4, .5), (120, 160, 180)); p.box((-7.4 + s * .91, 1.0, -.7), (.01, .95, .4), BLUE); p.box((-7.4, 1.5, s * 1.41), (.5, .4, .01), (120, 160, 180))
    p.cbox((-7.4, 2.55, 0), (1.05, .06, 1.55), DARK, .03, 1)
    return boxes
