"""The asphalt paver and the grinder, both of our own design, on two axles. Neither has a script: the mod's own code reads their levers and
drives their rams. models.py calls it."""
import math
from meshkit import Part, write_mesh
from kit import *
from machines import write, lift
V = lambda *a: np.array(a, float)
SAFETY, COAL, BELT = (242, 142, 30), (30, 31, 33), (44, 46, 50)

# ---- what both have
def axles(z0, z1, track):
    row = '[[axle]]\nname = "%s"\nbody = "chassis"\nz = %g\ny = 0.73\ntrack = %g\n\n'
    return row % ('front', z0, track) + row % ('rear', z1, track)
def running_(z0, z1, track):
    M = running(axles(z0, z1, track), ['front', 'rear'], True).replace('max_speed = 32', 'max_speed = 2.8')     # full throttle is how fast it lays and grinds: a key knows no half
    for a, b in (('drive_c.right', 'throttle.value'), ('parked.left', 'handbrake.value'), ('turn_c.right', 'steer.value')): M = M.replace(a, b)
    return M + DRIVING
def wheels(part, z0, z1, track):
    for n, z in enumerate((z0, z1)):
        for s, side in ((-1, 'r'), (1, 'l')): wheel(part, 'wheel_%d%s' % (n, side), s * track / 2, z, False)
WHEELS = ['wheel_%d%s' % (n, s) for n in range(2) for s in 'rl']

# ---- small things both are dressed with. u, v, n: along, up and out of the face they sit on
X, Y, Z_ = V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)
def loft(b, A, B, col):
    """A solid between two outlines with the same number of points."""
    n = len(A); b.convex([A, B] + [[A[i], A[(i + 1) % n], B[(i + 1) % n], B[i]] for i in range(n)], col)
def hull(z, wide, low, top, c): return [(-wide, low, z), (wide, low, z), (wide, top - c, z), (wide - c, top, z), (c - wide, top, z), (-wide, top - c, z)]      # an outline across the machine, its upper edges cut
def plate(b, loop, n, t, col):
    """A thin plate on a face, without the side nobody sees."""
    loop = [V(*p) for p in loop]; k = len(loop)
    if np.dot(sum(np.cross(loop[i] - loop[0], loop[i + 1] - loop[0]) for i in range(1, k - 1)), n) < 0: loop = loop[::-1]
    up = [p + n * t for p in loop]
    for i in range(1, k - 1): b.tris.append((up[0], up[i], up[i + 1], col))
    for i in range(k): b.quad(loop[i], loop[(i + 1) % k], up[(i + 1) % k], up[i], col)
def panel(b, at, u, v, n, hu, hv, t, col): at = V(*at); plate(b, [at + u * (i * hu) + v * (k * hv) for i, k in ((-1, -1), (1, -1), (1, 1), (-1, 1))], n, t, col)
def stripes(b, at, u, v, n, hu, hv, count):
    """Yellow and black, for what one must not walk into."""
    at = V(*at); panel(b, at, u, v, n, hu, hv, .006, YELLOW); p = 2 * hu / count; w = hv - .004
    for i in range(count): x = -hu + i * p; plate(b, [at + u * a + v * c for a, c in ((x + .004, -w), (x + p / 2, -w), (x + p - .004, w), (x + p / 2, w))], n, .012, BLACK)
def louvres(b, at, u, v, n, hu, hv, count, col, deep=.03):
    """A dark opening with slats that lean over it."""
    at = V(*at); panel(b, at, u, v, n, hu, hv, .006, BLACK); p = 2 * hv / count
    for i in range(count): c = at + v * (-hv + (i + .2) * p); loft(b, *[[c + u * e, c + v * (p * .62) + u * e, c + v * (p * .15) + n * deep + u * e] for e in (.012 - hu, hu - .012)], col)
def cylinder(b, a, c, r, share=.55, col=DARK):
    """A hydraulic ram: its barrel, its rod, and an eye at either end."""
    a, c = V(*a), V(*c); m = a + (c - a) * share; b.tube(a, m, r, col, 12); b.tube(m, c, r * .55, CHROME, 10)
    b.tube(m - (c - a) / np.linalg.norm(c - a) * .03, m + (c - a) / np.linalg.norm(c - a) * .02, r * 1.18, STEEL, 12)
    for q in (a, c): b.tube(q - X * r * 1.2, q + X * r * 1.2, r * 1.1, STEEL, 10)
def hose(b, *points):
    for a, c in zip(points, points[1:]): b.tube(a, c, .018, BLACK, 6)
def stack(b, x, y, z, top):
    """The exhaust: a foot, a guard with slots round the muffler, a pipe and a cap that lifts."""
    b.tube((x, y, z), (x, y + .05, z), .14, DARK, 14); b.tube((x, y + .05, z), (x, y + .62, z), .105, DARK, 14); b.tube((x, y + .62, z), (x, y + .66, z), .105, STEEL, 14, .062); b.tube((x, y + .66, z), (x, top, z), .06, CHROME, 14)
    for k in range(4): b.tube((x, y + .13 + k * .12, z), (x, y + .17 + k * .12, z), .110, BLACK, 14)
    b.tube((x, top - .005, z - .075), (x, top + .02, z - .075), .022, DARK, 6); a = V(0, .36, .93); q = V(x, top + .022, z - .065) + .078 * a; m = V(0, .93, -.36); b.tube(q, q + m * .012, .074, DARK, 12)       # the cap

def console(b, at, wheel):
    """What an operator has before him: a foot, a slanting board with a screen and levers. at: on the floor before the seat, z at the middle of the foot."""
    x, y, z = at; w = .40; o = V(0, .664, .748)                                  # square to the board
    b.prism([(z - .02, y), (z + .13, y), (z + .13, y + .30), (z - .02, y + .30)], x - .30, x + .30, BLACK)
    b.prism([(z - .10, y + .30), (z + .15, y + .30), (z + .15, y + .60), (z + .09, y + .65), (z - .10, y + .48)], x - w, x + w, DARK)
    v = V(0, .17, .19) / math.hypot(.17, .19); n = V(0, v[2], -v[1]); face = V(x, y + .565, z - .005)
    for k in ((-.27, .27) if wheel else (0,)): panel(b, face + X * k, X, v, n, .10, .085, .008, BLACK); panel(b, face + X * k + n * .008, X, v, n, .08, .065, .004, (96, 150, 170))
    for k in ((-.13, .13) if wheel else (-.27, -.20, .20, .27)):
        p = face + X * k; b.tube(p, p + n * .11, .008, STEEL, 6); b.tube(p + n * .10, p + n * .15, .020, BLACK, 8)
def seat(b, O):
    at = lambda *a: V(*O) + V(*a)
    b.cbox(at(0, .37, 0), (.27, .10, .27), SEAT, .05, 0); b.cbox(at(0, .79, -.32), (.26, .40, .08), SEAT, .05, 1); b.cbox(at(0, 1.25, -.335), (.14, .08, .05), SEAT, .03, 0)
    b.box(at(0, .245, -.02), (.22, .025, .22), DARK); b.cbox(at(0, .12, -.04), (.17, .10, .17), BLACK, .04, 1); b.box(at(0, .012, -.04), (.235, .012, .235), DARK)

def station(b, O, roof, trim):
    """Where the operator sits: an open stand with a seat, a wheel on a column and a roof on four posts. O: the seat, the eye is 1.016 over it."""
    O = V(*O); at = lambda *a: O + V(*a); seat(b, O)
    hub = at(0, .687, .332); wa = V(0, -.39, .92) / math.hypot(.39, .92); wu = V(0, .92, .39) / math.hypot(.39, .92)
    ring = [hub + .19 * (math.cos(t) * V(1, 0, 0) + math.sin(t) * wu) for t in np.linspace(0, 2 * math.pi, 25)]
    for a, c in zip(ring, ring[1:]): b.tube(a, c, .016, BLACK, 8)
    for t in (90, 210, 330): b.tube(hub + .02 * wa, hub + .19 * (math.cos(math.radians(t)) * V(1, 0, 0) + math.sin(math.radians(t)) * wu), .014, DARK, 6)
    b.tube(hub, hub + .36 * wa, .035, BLACK, 12); console(b, at(0, -.02, .66), True)
    x0, x1, z0, z1, top = roof; mx, mz, hx, hz = (x0 + x1) / 2, (z0 + z1) / 2, (x1 - x0) / 2 + .12, (z1 - z0) / 2 + .15
    for i, x in ((1, x0 + .06), (-1, x1 - .06)):
        for k, z in ((1, z0 + .08), (-1, z1 - .08)):
            b.cbox((x, (O[1] + top) / 2 + .005, z), (.04, (top - O[1]) / 2, .04), DARK, .012, 1); b.box((x, O[1] + .015, z), (.075, .015, .075), BLACK)
            b.tube((x, top - .30, z), (x + i * .28, top - .01, z), .018, DARK, 6); b.tube((x, top - .30, z), (x, top - .01, z + k * .28), .018, DARK, 6)      # braces
    # the roof: a frame with a coloured edge, a skin that rises to the middle, work lamps under its front and back
    b.box((mx, top + .005, mz), (hx - .05, .025, hz - .05), GREY); b.cbox((mx, top + .045, mz), (hx, .032, hz), trim, .012, 0)
    lid = lambda y, e: [(mx + i * (hx - e), y, mz + k * (hz - e)) for i, k in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; loft(b, lid(top + .077, .03), lid(top + .11, .17), OFFWHITE)
    for s in (1, -1):
        for x in (mx - .72 * hx, mx + .72 * hx): b.box((x, top - .06, mz + s * (hz - .10)), (.09, .05, .04), BLACK); b.box((x, top - .06, mz + s * (hz - .055)), (.075, .038, .006), LAMP)

def beacon_(b, at): x, y, z = at; b.tube((x, y - .065, z), (x, y - .040, z), .085, DARK, 14); b.tube((x, y - .040, z), (x, y - .010, z), .070, YELLOW, 14, .058)      # on the roof, just under where its light is

def rail(b, points, high=.95, gap=1.05):
    """A handrail along these points, with a post at each and more where it is long."""
    P = [V(*p) for p in points]; up = Y * high; posts = [P[0]]
    for a, c in zip(P, P[1:]):
        n = max(1, math.ceil(np.linalg.norm(c - a) / gap)); posts += [a + (c - a) * i / n for i in range(1, n + 1)]
        for k in (.5, 1): b.tube(a + up * k, c + up * k, .022, YELLOW, 8)
    for q in posts: b.tube(q, q + up, .022, YELLOW, 8); b.box(q + Y * .012, (.045, .008, .045), YELLOW)

def finish(out, item, title, parts, M, O, beacon, front, back):
    """front, back: where the left lamp of either pair is."""
    speck = lambda name, at, parent: (parts.append(Part(name, at, parent)), parts[-1].box(at, (.00001,) * 3, BLACK))
    O = V(*O); speck('cab_seat', O - (0, .52, 0), 'body'); speck('cab_wheel', O + (0, .687, .332), 'body')
    for k, e in (('axis', (0, -.045, .107)), ('grip_l', (.177, .097, .041)), ('grip_r', (-.177, .097, .041))): speck('cab_wheel_' + k, O + (0, .687, .332) + V(*e), 'cab_wheel')
    write_mesh(f'{out}/{item}.mesh', parts)
    for x in (.8, -.8): M += '[[recovery]]\nbody = "chassis"\nside = "rear"\nat = [%g, 0.75, %g]\nthrough = [1.0, 0.0, 0.0]\n\n' % (x, back[2])
    for kind, (wide, y, z), aim in (('', front, '[0.0, -0.18, 1.0]'), ('tail', back, '[0.0, -0.15, -1.0]')):
        for s in (1, -1): M += '[[lamp]]\n%spart = "body"\nat = %s\naim = %s\n\n' % ('kind = "%s"\n' % kind if kind else '', vec((s * wide, y, z)), aim)
    seat = (SEAT_ROW % ('chassis', vec(O + (0, 1.016, 0)))).replace('at = [0.0, 3.0, -0.6]', 'at = [0.0, 2.2, 0.0]')
    write(out, item, HEAD.replace('@', item) % title + M + VOICES.replace('at = [0.62, 3.76, 2.35]', 'at = %s' % vec(beacon)) + seat + DRIVER, WHEELS)

def slider(name, parent, child, at, axis, most): return joint(name, 'slider', parent, child, at, axis, 0, most)

# ---- the paver: a hopper in front that a dump truck tips into, a screed behind whose two ends slide out
P_AXLES, P_TRACK, P_SEAT = (1.05, -1.75), 2.30, (.62, 1.95, -1.05)
SCREED, HOPPER, HEAP = -3.55, V(0, .74, 3.75), (1.52, 1.25, 1.36)         # where it lays; the middle of the hopper's floor; half of what lies in it when it is full, and how high
P_BEACON, P_LAMP = (-1.0, 4.22, -.2), (1.60, 1.30, 5.15)                    # the lamps sit on the front ends of the hopper's wings
MAIN = 1.25                                                                # half the screed without its ends
def paver(out):
    parts = []
    def part(*a, **k): p = Part(*a, **k); parts.append(p); return p
    b = part('body'); top = lambda z: 2.02 - .1154 * (z + .10)                                                              # the hood falls toward the hopper, so that the operator sees into it
    # frame: wide behind, narrow between the front wheels so that they can steer, and two rails on under the hopper
    b.box((0, 1.08, -1.03), (.88, .38, 1.39), DARK); b.box((0, 1.08, 1.25), (.56, .38, .90), DARK); b.box((0, 1.12, 1.94), (1.38, .32, .20), DARK)
    for z, e in zip(P_AXLES, (.83, .93)): b.tube((-e, HUB, z), (e, HUB, z), .11, BLACK, 14); b.tube((-1.05, HUB, z), (1.05, HUB, z), .065, DARK, 10); b.cbox((0, HUB + .02, z), (.24, .15, .20), BLACK, .05, 0)
    for s in (1, -1):
        b.box((s * .45, .55, 3.66), (.07, .08, 1.55), DARK)
        b.cbox((s * 1.13, 1.17, -.36), (.27, .28, .70), DARK, .04, 2)                                                       # a tank and a tool box between the wheels
        for z in (-.70, -.02): panel(b, (s * 1.40, 1.18, z), Z_, Y, X * s, .30, .21, .012, GREY if s > 0 else SAFETY); b.box((s * 1.418, 1.30, z), (.010, .02, .06), BLACK)
        b.box((s * 1.15, 1.13, -2.46), (.27, .32, .035), DARK); b.box((s * 1.20, 1.10, -2.505), (.13, .13, .012), BLACK); b.box((s * 1.20, 1.10, -2.52), (.10, .10, .02), RED)      # behind the rear wheels, with the tail lamps
        b.box((s * .80, .76, -2.47), (.025, .08, .07), YELLOW)                                                              # towing eyes
    # engine hood
    loft(b, hull(-.10, 1.42, 1.45, top(-.10), .14), hull(1.98, 1.42, 1.45, top(1.98), .14), SAFETY); b.box((0, 1.60, 2.05), (1.36, .145, .09), DARK)
    hv, hn = V(0, -.1146, .9934), V(0, .9934, .1146); on = lambda x, z: V(x, top(z), z)
    louvres(b, on(.10, 1.30), X, hv, hn, .92, .44, 9, DARK); panel(b, on(.22, .36), X, hv, hn, .80, .30, .018, SAFETY)      # the cooler's grille; a lid
    for x in (-.30, .74): b.box(on(x, .60) + hn * .022, (.06, .012, .025), BLACK)
    b.tube(on(1.12, .10), on(1.12, .10) + hn * .05, .06, BLACK, 12); stack(b, -1.05, top(.55) - .02, .55, 3.05)
    b.tube((-1.05, 1.80, 1.05), (-1.05, 2.12, 1.05), .055, DARK, 12); b.tube((-1.05, 2.10, 1.05), (-1.05, 2.22, 1.05), .11, BLACK, 14, .09)       # the air intake
    for s in (1, -1):
        louvres(b, (s * 1.42, 1.62, .46), Z_, Y, X * s, .48, .10, 5, DARK, .025); panel(b, (s * 1.42, 1.56, 1.47), Z_, Y, X * s, .42, .065, .012, OFFWHITE)
        for z in (.30, .62): b.box((s * 1.427, 1.765, z), (.008, .015, .05), BLACK)
    # the platform, its deck, its rail and the way up from the screed
    b.cbox((0, 1.69, -1.31), (1.42, .24, 1.17), SAFETY, .05, 2); b.box((0, 1.69, -.12), (1.39, .22, .06), DARK)
    b.box((0, 1.94, -1.30), (1.44, .015, 1.20), DARK)
    for i in range(9): b.box((0, 1.957, -2.35 + i * .26), (1.40, .004, .02), BLACK)
    for s in (1, -1):
        panel(b, (s * 1.42, 1.76, -1.30), Z_, Y, X * s, 1.10, .045, .008, OFFWHITE); panel(b, (s * 1.42, 1.58, -.72), Z_, Y, X * s, .46, .085, .012, SAFETY); panel(b, (s * 1.42, 1.58, -1.80), Z_, Y, X * s, .46, .085, .012, SAFETY)
        for z in (-.72, -1.80): b.box((s * 1.436, 1.62, z), (.008, .015, .06), BLACK)
    station(b, P_SEAT, (-1.35, 1.35, -2.35, .05, 4.05), SAFETY); beacon_(b, P_BEACON); seat(b, (-.62, 1.95, -1.05)); console(b, (-.62, 1.93, -.39), False)      # a second seat, for either side of the road
    rail(b, [(-.22, 1.95, -2.44), (1.40, 1.95, -2.44), (1.40, 1.95, -.14)]); rail(b, [(-.86, 1.95, -2.44), (-1.40, 1.95, -2.44), (-1.40, 1.95, -.14)])
    b.tube((-.86, 2.86, -2.44), (-.54, 2.72, -2.44), .010, DARK, 6); b.tube((-.54, 2.72, -2.44), (-.22, 2.86, -2.44), .010, DARK, 6)                     # a chain across the gap
    for x in (-.80, -.28): b.prism([(-2.46, 1.84), (-2.46, .76), (-2.66, .76), (-2.66, 1.02)], x - .015, x + .015, YELLOW)
    for y, z in ((.82, -2.60), (1.17, -2.58), (1.51, -2.545)): b.box((-.54, y, z), (.245, .015, .065), STEEL)
    stripes(b, (.60, 1.68, -2.48), X, Y, -Z_, .74, .06, 8); b.tube((1.22, 1.97, -2.28), (1.22, 2.36, -2.28), .075, RED, 12); b.tube((1.22, 2.36, -2.28), (1.22, 2.44, -2.28), .03, BLACK, 8)       # a fire extinguisher
    # the hopper: a floor, two wings that lean out, a back wall, and a rubber apron the truck's tail hangs over
    b.box((0, .68, 3.70), (1.42, .05, 1.49), COAL)
    for z in (2.42, 3.55, 4.65): b.box((0, .57, z), (1.46, .055, .07), DARK)
    ix = lambda y: 1.40 + .2105 * (y - .66)                                                                                 # the inside of a wing at a height; it is .13 thick, so that a full heap stays in it
    side = [(2.02, .66), (5.13, .66), (5.13, 1.42), (4.80, 1.80), (2.02, 1.80)]
    for s in (1, -1):
        loft(b, [(s * ix(y), y, z) for z, y in side], [(s * (ix(y) + .13), y, z) for z, y in side], SAFETY)
        b.box((s * 1.705, 1.805, 3.40), (.085, .022, 1.385), DARK); b.tube((s * 1.50, .615, 2.10), (s * 1.50, .615, 5.04), .040, STEEL, 10)                 # a wear strip on its edge; the pin it folds up about
        for z in (2.42, 3.55, 4.65): b.box((s * 1.50, .615, z), (.055, .055, .09), DARK)
        for z in (3.05, 3.95, 4.62): loft(b, *[[(s * (ix(y) + d), y, z + e) for y, d in ((.70, .12), (.70, .21), (1.66, .165), (1.66, .12))] for e in (-.045, .045)], DARK)
        loft(b, *[[(s * (ix(y) + d), y, z) for y, d in ((1.20, .115), (1.20, .165), (1.29, .165), (1.29, .115))] for z in (2.72, 4.96)], SAFETY)
        cylinder(b, (s * 1.60, .56, 2.42), (s * 1.755, 1.36, 2.42), .055); b.box((s * 1.70, 1.36, 2.42), (.06, .05, .035), DARK); b.box((s * 1.52, .545, 2.42), (.10, .045, .035), DARK)       # what folds it
        b.box((s * P_LAMP[0], 1.30, 5.13), (.058, .085, .008), BLACK); b.box((s * P_LAMP[0], 1.30, 5.142), (.045, .07, .008), LAMP)
        plate(b, [(s * (ix(y) + .02), y, 5.13) for y in (.78, 1.18)] + [(s * (ix(y) + .11), y, 5.13) for y in (1.18, .78)], Z_, .006, YELLOW)
        for i in range(2): plate(b, [(s * (ix(.80 + i * .2 + e) + d), .80 + i * .2 + e, 5.13) for e, d in ((0, .024), (.09, .024), (.16, .106), (.07, .106))], Z_, .012, BLACK)
        b.box((s * .42, .75, 3.75), (.24, .018, 1.40), STEEL)                                                               # the slats that carry the mix back, and the tunnel they go into
        for i in range(12): b.box((s * .42, .772, 2.45 + i * .235), (.232, .008, .022), DARK)
        for x in (.17, .67): b.box((s * x, .765, 3.75), (.012, .028, 1.41), DARK)
        b.box((s * .42, .95, 2.215), (.25, .20, .012), BLACK); b.box((s * .42, 1.27, 2.230), (.29, .13, .022), STEEL); cylinder(b, (s * .42, 1.68, 2.25), (s * .42, 1.34, 2.25), .030)
        b.tube((s * .16, .79, -2.44), (s * .70, .79, -2.44), .075, STEEL, 12); b.box((s * .43, 1.02, -2.425), (.27, .15, .012), BLACK)                     # and where they come out again, over the auger
        # what pushes the truck's wheels: two rollers on a beam across the ends of the rails
        b.tube((s * .74, .60, 5.42), (s * 1.30, .60, 5.42), .11, STEEL, 18); b.tube((s * .66, .60, 5.42), (s * 1.38, .60, 5.42), .035, DARK, 10)
        for x in (.70, 1.34): b.prism([(5.24, .47), (5.24, .62), (5.40, .67), (5.48, .64), (5.48, .56), (5.38, .49)], s * x - .018, s * x + .018, YELLOW)
        # the arms that tow the screed: from a point before the rear wheel, which a ram raises and lowers, outside the wheel and in to the screed
        b.prism([(-3.24, .64), (-2.60, .70), (.24, .72), (.32, .78), (.32, .90), (.24, .96), (-.10, .96), (-.30, .88), (-3.24, .86)], s * 1.495 - .040, s * 1.495 + .040, YELLOW)
        b.box((s * 1.25, .75, -3.18), (.28, .10, .055), YELLOW); b.prism([(-3.32, .57), (-3.14, .57), (-3.13, .80), (-3.23, .84)], s * 1.10 - .10, s * 1.10 + .10, YELLOW)
        b.box((s * 1.46, 1.40, .14), (.055, .05, .06), DARK); cylinder(b, (s * 1.495, 1.38, .14), (s * 1.495, .88, .14), .050); b.tube((s * 1.44, .84, .14), (s * 1.56, .84, .14), .045, STEEL, 12)
        b.box((s * 1.02, 1.55, -2.51), (.07, .07, .05), DARK); cylinder(b, (s * 1.02, 1.53, -2.56), (s * 1.02, .88, -3.17), .050)                         # and the ram that lifts the screed for the road
        hose(b, (s * .30, 1.55, -2.47), (s * .30, 1.44, -2.72), (s * .32, 1.05, -3.20), (s * .34, .60, -3.36))
    loft(b, *[[(-1.41, .68, z), (1.41, .68, z), (1.647, 1.80, z), (-1.647, 1.80, z)] for z in (2.13, 2.21)], SAFETY)
    loft(b, *[[(-.13, .73, z), (.13, .73, z), (.03, .86, z), (-.03, .86, z)] for z in (2.20, 5.08)], SAFETY)               # the ridge between the two belts of slats
    b.box((0, .535, 5.22), (1.40, .062, .055), DARK); b.box((0, .70, 5.15), (1.40, .075, .05), SAFETY)
    for i in range(5): b.prism([(5.17, .70), (5.205, .69), (5.34, 1.00), (5.305, 1.01)], -1.392 + i * .558, -1.392 + i * .558 + .552, COAL); b.box((-1.116 + i * .558, .735, 5.205), (.22, .018, .010), STEEL)
    Z = SCREED; A = Z + .62
    # the auger that spreads the mix: a shaft, a screw to either side, and the case of its chain in the middle
    b.tube((-1.29, .42, A), (1.29, .42, A), .055, STEEL, 12); b.cbox((0, .62, A), (.075, .36, .15), SAFETY, .05, 0); b.box((0, .88, -2.62), (.06, .07, .22), DARK)
    for s in (1, -1):
        q = [(s * (.09 + 1.12 * i / 48), 2 * math.pi * i / 12) for i in range(49)]; e = lambda k, r, off=0: (q[k][0] + off, .42 + r * math.cos(q[k][1]), A + r * math.sin(q[k][1]))
        for k in range(48): b.quad(e(k, .05), e(k, .215), e(k + 1, .215), e(k + 1, .05), GREY); b.quad(e(k + 1, .05), e(k + 1, .215), e(k, .215), e(k, .05), GREY)
        b.prism([(A - .06, .34), (A + .06, .34), (-2.47, .82), (-2.47, .945), (-2.55, .945)], s * 1.255 - .015, s * 1.255 + .015, DARK)
    # the screed: its box, its sole, the walk on top of it with the burners' boxes, and the block its ends slide in
    b.cbox((0, .34, Z + .12), (MAIN - .03, .24, .30), DARK, .04, 0); b.box((0, .085, Z + .12), (MAIN - .04, .025, .28), STEEL); b.box((0, .60, Z + .02), (MAIN - .03, .02, .22), GREY)
    for i in range(3): b.box((0, .622, Z - .14 + i * .14), (MAIN - .07, .005, .018), DARK)
    for x in (-.62, .62): b.cbox((x, .66, Z + .33), (.26, .08, .085), SAFETY, .025, 0); b.box((x, .67, Z + .238), (.14, .035, .008), BLACK); b.tube((x + .20, .70, Z + .33), (x + .20, .79, Z + .33), .028, STEEL, 8)
    b.tube((-.36, .66, Z + .36), (.36, .66, Z + .36), .020, YELLOW, 8); b.box((0, .33, Z - .33), (.045, .20, .15), DARK)
    for s, name in ((1, 'wing_l'), (-1, 'wing_r')):                                                                         # tucked in behind the screed, they slide out by MAIN
        w = part(name, (s * MAIN / 2, .34, Z - .34), 'body'); m = s * (MAIN / 2 + .015)
        w.cbox((m, .32, Z - .34), (MAIN / 2 - .035, .22, .14), SAFETY, .03, 0); w.box((m, .085, Z - .34), (MAIN / 2 - .025, .025, .13), STEEL)
        for y in (.24, .43): w.tube((s * .07, y, Z - .34 - s * .05), (-s * 1.205, y, Z - .34 - s * .05), .035, CHROME, 10)     # the bars it slides on, which go through the block and into its brother
        w.box((m, .555, Z - .46), (MAIN / 2 - .035, .015, .16), GREY)                                                       # a step, with what holds it up
        for i in range(2): w.box((m, .573, Z - .54 + i * .12), (MAIN / 2 - .06, .004, .014), DARK)
        for x in (.25, .65, 1.05): w.prism([(Z - .47, .30), (Z - .47, .541), (Z - .61, .541), (Z - .61, .50)], s * x - .015, s * x + .015, DARK)
        stripes(w, (m, .20, Z - .48), X, Y, -Z_, .52, .045, 8)
        g = s * (MAIN + .005); w.prism([(Z + .20, .04), (Z + .28, .12), (Z + .28, .56), (Z - .60, .56), (Z - .60, .08), (Z - .56, .04)], g - .02, g + .02, YELLOW)       # its end gate, on two screws
        stripes(w, (g + s * .02, .47, Z - .16), Z_, Y, X * s, .40, .05, 7)
        for z in (Z - .50, Z + .10): w.box((g, .58, z), (.030, .035, .035), DARK); w.tube((g, .60, z), (g, .78, z), .016, CHROME, 8); w.tube((g, .775, z), (g, .80, z), .055, BLACK, 10)
        w.tube((s * 1.05, .56, Z - .52), (s * 1.05, 1.02, Z - .52), .018, DARK, 8); w.cbox((s * 1.05, 1.08, Z - .52), (.12, .075, .05), BLACK, .02, 0); w.box((s * 1.05, 1.10, Z - .572), (.07, .03, .004), LAMP)     # its own little board
    wheels(part, *P_AXLES, P_TRACK)
    # Nose and tail hang far out over its axles: what can touch the ground there slopes up and slides, or it would hang on every bump
    nose = V(0, .32, 3.04)
    shapes = [box((.80, .30, 2.35), (0, 1.02, -.20)), box((1.42, .30, 1.05), (0, 1.62, .95)), box((1.42, .27, 1.18), (0, 1.66, -1.30)), box((1.42, .05, 1.52), (0, .84, 3.75), lift(nose)),
              box((.05, .43, 1.46), (1.61, 1.39, 3.65), ', rot_deg = [0, 0, -11.9]'), box((.05, .43, 1.46), (-1.61, 1.39, 3.65), ', rot_deg = [0, 0, 11.9]'), box((1.66, .56, .05), (0, 1.24, 2.17)),
              box((1.30, .09, .10), (0, 1.02, 5.36)), box((1.47, .06, 1.35), (0, 4.10, -1.15)), box((MAIN, .08, .28), (0, .62, SCREED + .12))]
    M = body('chassis', 16500, shapes, extra='center_of_mass = [0.0, 1.0, 0.1]\ninertia_box = [1.4, 0.9, 3.8]\nfriction = 0.15\ndamping = { linear = 0.0, angular = 0.2 }\nhull = true\ngrains = true\n' + FIRM)
    for s, name in ((1, 'wing_l'), (-1, 'wing_r')): M += body(name, 180, [box((MAIN / 2 - .03, .06, .12), (s * MAIN / 2, .62, SCREED - .34))], (s * MAIN / 2, .34, SCREED - .34), 'friction = 0.15\n')
    for s, name in ((1, 'wing_l'), (-1, 'wing_r')): M += slider(name, 'chassis', name, (s * MAIN / 2, .34, SCREED - .34), (s, 0, 0), MAIN)
    M += '[[pump]]\nname = "pump"\nengine = "engine"\n\n' + ram('wing_l', .25, 40000, deg=False, pump='hand') + ram('wing_r', .25, 40000, deg=False, pump='hand') + running_(*P_AXLES, P_TRACK)
    for a in (('lay', 'Lay asphalt / stop', 'toggle', 'E'), ('fill', 'Fill at a plant / stop', 'toggle', 'R'), ('wider', 'Screed wider', 'press', 'L'), ('narrower', 'Screed narrower', 'press', 'J'),
              ('deeper', 'Lay thicker', 'press', 'K'), ('thinner', 'Lay thinner', 'press', 'I')): M += control(*a)
    finish(out, 'conc_paver', 'Asphalt Paver, 12 m3 hopper', parts, M, P_SEAT, P_BEACON, P_LAMP, (1.20, 1.10, -2.55))

# ---- the grinder: a drum with teeth under its middle, and a belt that throws what comes off into the truck ahead
G_AXLES, G_TRACK, G_SEAT = (2.15, -2.15), 2.10, (.60, 2.22, -1.55)
G_BEACON = (-.8, 4.52, -1.4)
DRUM, DRUM_UP, DRUM_DOWN, DRUM_R = -.10, .88, .44, .44                     # along the machine; the middle of the drum when it is up; how far it comes down; its radius
POST, BELT_END = V(0, 1.75, 3.10), V(0, 4.05, 8.60)                        # the foot of the belt, and where it throws off
def grinder(out):
    parts = []
    def part(*a, **k): p = Part(*a, **k); parts.append(p); return p
    b = part('body')
    # frame: two rails close together so that the wheels can steer, on four legs over the axles, and the housing of the drum hung between them
    for s in (1, -1):
        for z0, z1 in ((.70, 2.90), (-2.90, -.90)): b.box((s * .46, 1.28, (z0 + z1) / 2), (.08, .20, (z1 - z0) / 2), DARK)
        for z in G_AXLES: b.tube((s * .46, 1.09, z), (s * .46, .84, z), .105, DARK, 14); b.tube((s * .46, .85, z), (s * .46, HUB, z), .075, CHROME, 14)
        b.cbox((s * .87, 1.26, 1.12), (.28, .23, .31), DARK, .04, 2); b.cbox((s * .87, 1.26, -1.21), (.28, .23, .24), DARK, .04, 2)                 # tanks before and behind the housing
        panel(b, (s * 1.15, 1.27, 1.12), Z_, Y, X * s, .24, .15, .010, GREY); panel(b, (s * 1.15, 1.27, -1.21), Z_, Y, X * s, .17, .15, .010, GREY)
        for z in (1.12, -1.21): b.box((s * 1.166, 1.36, z), (.010, .018, .05), BLACK)
    for z in G_AXLES: b.cbox((0, HUB, z), (.62, .10, .12), BLACK, .03, 0); b.tube((-.74, HUB, z), (.74, HUB, z), .085, BLACK, 14); b.tube((-.93, HUB, z), (.93, HUB, z), .06, DARK, 10)
    b.box((0, 1.43, DRUM), (1.18, .06, .845), DARK)
    for z, h in ((DRUM + .81, .03), (DRUM - .81, .03)): b.box((0, 1.12, z), (1.13, .28, h), BLUE)
    for s in (1, -1):
        b.cbox((s * 1.17, 1.185, DRUM), (.05, .335, .85), BLUE, .03, 0); stripes(b, (s * 1.22, .95, DRUM), Z_, Y, X * s, .80, .055, 12); panel(b, (s * 1.22, 1.24, DRUM), Z_, Y, X * s, .42, .16, .012, BLUE)
        b.box((s * 1.238, 1.34, DRUM), (.010, .018, .08), BLACK)
        for z in (DRUM + .64, DRUM - .64): b.tube((s * 1.275, 1.00, z), (s * 1.275, 1.54, z), .052, DARK, 12); b.tube((s * 1.275, .985, z), (s * 1.275, 1.02, z), .060, STEEL, 12); b.box((s * 1.24, 1.42, z), (.035, .06, .075), YELLOW)      # the barrels of what lets it down
    # hood: straight over the engine, then a nose that falls and narrows, out of which the first belt comes
    loft(b, hull(-1.21, 1.15, 1.48, 2.32, .12), hull(1.30, 1.15, 1.48, 2.32, .12), BLUE); loft(b, hull(1.30, 1.15, 1.48, 2.32, .12), hull(2.46, 1.02, 1.48, 2.16, .12), BLUE)
    nv, nn = V(0, -.16, 1.16) / math.hypot(.16, 1.16), V(0, 1.16, .16) / math.hypot(.16, 1.16)
    louvres(b, (.10, 2.32, .62), X, Z_, Y, .80, .50, 10, DARK); panel(b, (0, 2.32 - .16 / 1.16 * .56, 1.86), X, nv, nn, .74, .42, .018, BLUE)      # the cooler's grille, and a lid
    for x in (-.45, .45): b.box((x, 2.32 - .16 / 1.16 * .90 + .022, 2.20), (.07, .012, .025), BLACK)
    for x in (-.45, .35): b.tube((x, 2.32, -.38), (x, 2.40, -.38), .13, YELLOW, 14); b.tube((x, 2.40, -.38), (x, 2.425, -.38), .15, BLACK, 14)        # here the water goes in
    for s in (1, -1):
        louvres(b, (s * 1.15, 1.94, .55), Z_, Y, X * s, .62, .20, 7, DARK, .025); panel(b, (s * 1.15, 1.92, -.66), Z_, Y, X * s, .42, .19, .012, BLUE); b.box((s * 1.166, 2.02, -.36), (.010, .02, .05), BLACK)
        panel(b, (s * 1.15, 1.59, .045), Z_, Y, X * s, 1.24, .045, .008, YELLOW); panel(b, (s * 1.15, 1.92, -2.04), Z_, Y, X * s, .56, .17, .012, BLUE); b.box((s * 1.166, 2.02, -1.60), (.010, .02, .05), BLACK)
        panel(b, (s * 1.15, 1.63, -2.05), Z_, Y, X * s, .80, .045, .008, YELLOW)
    stack(b, -.96, 2.28, .10, 3.35)
    # the front: a deck, a bumper with the lamps, and two lugs that hold the post of the belt
    b.box((0, 1.455, 2.66), (1.10, .020, .24), DARK); b.cbox((0, 1.38, 2.95), (1.15, .105, .07), BLUE, .03, 0); b.box((0, 1.17, 2.94), (.55, .13, .06), BLUE)
    for s in (1, -1):
        b.cbox((s * 1.02, 1.48, 2.955), (.16, .10, .062), BLUE, .03, 2); b.box((s * 1.02, 1.48, 3.019), (.135, .075, .006), BLACK); b.box((s * 1.02, 1.48, 3.03), (.12, .06, .01), LAMP); stripes(b, (s * .55, 1.38, 3.02), X, Y, Z_, .30, .06, 4)
    for y in (1.13, 1.455): b.tube((0, y - .035, POST[2]), (0, y + .035, POST[2]), .17, DARK, 18); b.box((0, y, 3.02), (.17, .034, .09), DARK)
    # the platform, its deck and rail, and behind it the radiator, the bumper with the tail lamps and the ladder
    b.cbox((0, 1.86, -2.05), (1.15, .34, .82), BLUE, .06, 0); b.box((0, 2.215, -2.05), (1.17, .015, .84), DARK)
    for i in range(6): b.box((0, 2.232, -2.76 + i * .27), (1.12, .004, .02), BLACK)
    station(b, G_SEAT, (-1.05, 1.05, -2.80, -1.15, 4.35), BLUE); beacon_(b, G_BEACON)
    rail(b, [(.80, 2.22, -2.85), (1.12, 2.22, -2.85), (1.12, 2.22, -1.26)]); rail(b, [(.20, 2.22, -2.85), (-1.12, 2.22, -2.85), (-1.12, 2.22, -1.26)])
    louvres(b, (-.42, 1.86, -2.87), X, Y, -Z_, .56, .25, 8, DARK)
    b.cbox((0, 1.36, -2.95), (1.15, .17, .11), BLUE, .03, 0)
    for s in (1, -1):
        b.box((s * 1.02, 1.35, -3.065), (.12, .12, .012), BLACK); b.box((s * 1.02, 1.35, -3.09), (.10, .10, .016), RED); b.prism([(-3.10, .69), (-3.02, .69), (-2.92, 1.22), (-3.05, 1.22)], s * .80 - .03, s * .80 + .03, YELLOW)     # a towing eye
    stripes(b, (-.34, 1.36, -3.06), X, Y, -Z_, .42, .08, 6)
    for x in (.24, .76):
        b.tube((x, .50, -3.15), (x, 3.17, -3.15), .022, YELLOW, 8); b.tube((x, 3.17, -3.15), (x, 3.17, -2.85), .022, YELLOW, 8); b.box((x, 1.36, -3.10), (.03, .05, .055), DARK); b.box((x, 2.15, -3.01), (.022, .035, .15), DARK)
    for y in (.56, .88, 1.20, 1.52, 1.84): b.box((.50, y, -3.15), (.245, .014, .06), STEEL)
    b.box((.50, 2.16, -3.02), (.245, .014, .15), STEEL)
    # the first belt, from the drum's housing up through the hood, in a closed box
    f0, f1 = V(0, .832, .98), V(0, 2.20, 2.88); fw = (f1 - f0) / np.linalg.norm(f1 - f0); fn = V(0, fw[2], -fw[1]); F = float(np.linalg.norm(f1 - f0))
    def box_(p, t0, t1, wide, u0, u1, col): loft(p, *[[f0 + fw * t + fn * u + X * x for x, u in ((-wide, u0), (wide, u0), (wide, u1), (-wide, u1))] for t in (t0, t1)], col)
    box_(b, 0, F - .10, .33, -.11, .10, BELT)
    for s in (1, -1): loft(b, *[[f0 + fw * t + fn * u + X * s * x for x, u in ((.33, -.12), (.37, -.12), (.37, .12), (.33, .12))] for t in (0, F)], YELLOW)
    box_(b, F - .95, F, .33, .10, .12, YELLOW); b.tube(f1 - X * .34 - fw * .10, f1 + X * .34 - fw * .10, .095, STEEL, 16)
    for t in np.arange(.30, 1.5, .28): box_(b, t - .02, t + .02, .345, -.135, -.11, DARK)
    b.prism([(.74, .60), (1.02, .64), (1.16, .86), (1.00, 1.14), (.74, 1.14)], -.42, .42, BLUE)
    for x, w_, y0, y1 in ((0, .46, 1.68, 1.73), (0, .46, 2.06, 2.11), (.42, .04, 1.73, 2.06), (-.42, .04, 1.73, 2.06)): b.box((x, (y0 + y1) / 2, 2.462), (w_, (y1 - y0) / 2, .022), BLACK)
    # the drum in its own box, which comes down and turns. The box's sides slide on shoes just over the road
    m = part('mill', (0, DRUM_UP, DRUM), 'body')
    for s in (1, -1):
        m.box((s * 1.06, .94, DRUM), (.04, .40, .75), GREY); m.prism([(DRUM - .70, .50), (DRUM + .64, .50), (DRUM + .76, .57), (DRUM + .76, .60), (DRUM - .76, .60), (DRUM - .76, .55)], s * 1.08 - .055, s * 1.08 + .055, BLACK)
        for z in (DRUM + .64, DRUM - .64): m.tube((s * 1.275, .60, z), (s * 1.275, 1.475, z), .030, CHROME, 10); m.box((s * 1.20, .64, z), (.11, .045, .055), YELLOW)
    m.box((0, .97, DRUM + .60), (1.02, .33, .02), GREY); m.box((0, .97, DRUM - .60), (1.02, .33, .02), GREY); m.box((0, .65, DRUM - .625), (1.00, .05, .012), BLACK)
    d = part('drum', (0, DRUM_UP, DRUM), 'mill'); d.tube((-1.0, DRUM_UP, DRUM), (1.0, DRUM_UP, DRUM), DRUM_R - .10, COAL, 28)
    for i in range(78):                                                         # the teeth wind round it from both ends to the middle, each in a holder
        x = -.975 + i * .0253; t = (abs(x) * 5.2 + (i % 3) * 2 * math.pi / 3); o = V(0, math.cos(t), math.sin(t)); c = V(x, DRUM_UP, DRUM)
        d.tube(c + o * (DRUM_R - .11), c + o * (DRUM_R - .055), .034, DARK, 5, .024); d.tube(c + o * (DRUM_R - .06), c + o * DRUM_R, .019, STEEL, 6, .008)
    # the belt that throws into the truck: it swings about its post, folds in the middle and hangs on cables from a mast
    w = (BELT_END - POST) / np.linalg.norm(BELT_END - POST); L = float(np.linalg.norm(BELT_END - POST)); n = np.cross(w, (1, 0, 0)); n = n if n[1] > 0 else -n
    a = part('belt', POST, 'body'); at = lambda t, up=0, x=0: POST + w * t + n * up + V(x, 0, 0)
    def beam(x, up, wide, high, t0, t1, col): loft(a, *[[at(t, up + e * high, x + q * wide) for q, e in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for t in (t0, t1)], col)
    H = 2.95                                                                                                                # where it folds
    beam(0, .080, .39, .010, -.24, L - .08, BELT); beam(0, -.080, .39, .010, -.24, L - .08, BELT)
    for t in np.arange(.10, L - .2, .42): beam(0, .094, .36, .006, t - .012, t + .012, BLACK)
    for s in (1, -1):
        for t0, t1 in ((-.28, H - .015), (H + .015, L - .05)): beam(s * .44, .03, .030, .12, t0, t1, YELLOW)
        for t in (.75, 1.45, 2.15, 3.75, 4.45): beam(s * .478, .03, .008, .10, t - .03, t + .03, DARK)
        beam(s * .482, .06, .012, .11, H - .16, H + .16, DARK); a.tube(at(H, .14, s * .46), at(H, .14, s * .515), .045, STEEL, 12)
        stripes(a, at(L - .55, .03, s * .47), w, n, X * s, .42, .085, 6)
        beam(s * .30, -.135, .03, .035, H - .75, H - .60, DARK); beam(s * .30, -.135, .03, .035, H + .60, H + .75, DARK); cylinder(a, at(H - .66, -.17, s * .30), at(H + .66, -.17, s * .30), .040)
    beam(0, -.145, .47, .018, -.12, .22, YELLOW)
    for s in (1, -1): beam(s * .455, -.11, .015, .05, -.12, .22, YELLOW)
    for t in np.arange(.6, L - .2, .60): a.tube(at(t, -.117, -.42), at(t, -.117, .42), .022, DARK, 6)
    a.tube(at(L - .08, 0, -.43), at(L - .08, 0, .43), .088, STEEL, 16); a.tube(at(-.20, 0, -.42), at(-.20, 0, .42), .068, STEEL, 14)
    # a cover over its upper half, on hoops, and a hood over the end
    arch = [(-.455, .15), (-.455, .25), (-.31, .37), (.31, .37), (.455, .25), (.455, .15)]
    def cover(t0, t1, col, e=0):
        for (x0, u0), (x1, u1) in zip(arch, arch[1:]):
            g = V(u0 - u1, x1 - x0) / math.hypot(u0 - u1, x1 - x0); o = X * g[0] * e + n * g[1] * e; i = X * g[0] * (e - .012) + n * g[1] * (e - .012); p, q, r, s_ = at(t0, u0, x0), at(t0, u1, x1), at(t1, u1, x1), at(t1, u0, x0)
            a.convex([[p + o, q + o, r + o, s_ + o], [p + i, q + i, r + i, s_ + i], [p + o, q + o, q + i, p + i], [s_ + o, r + o, r + i, s_ + i], [p + o, s_ + o, s_ + i, p + i], [q + o, r + o, r + i, q + i]], col)
    cover(H + .22, L - .50, OFFWHITE); cover(L - .50, L - .02, YELLOW, .014)
    for t in (H + .24, 4.02, 4.80): cover(t - .02, t + .02, DARK, .012)
    a.box(at(L - .30, .44), (.10, .035, .05), BLACK); a.box(at(L - .30, .44) + Z_ * .054, (.085, .025, .006), LAMP)
    # its post, the rams under it, the mast and its cables
    p0 = V(0, 0, POST[2]); a.tube(p0 + Y * 1.17, p0 + Y * 1.415, .11, STEEL, 16); a.tube(p0 + Y * 1.495, p0 + Y * 1.60, .15, DARK, 16); a.tube(p0 + Y * 1.40, p0 + Y * 1.51, .07, STEEL, 12)
    loft(a, *[[p0 + V(x, y, z) for x, z in ((-.10, .04), (.10, .04), (.27, .32), (.27, .38), (-.27, .38), (-.27, .32))] for y in (1.24, 1.35)], YELLOW)
    for s in (1, -1):
        beam(s * .20, -.12, .03, .035, 1.86, 2.02, DARK); cylinder(a, p0 + V(s * .20, 1.375, .34), at(1.94, -.16, s * .20), .045)
        foot, head = at(.50, .02, s * .50), POST + V(s * .50, 1.22, .34)
        a.box(foot, (.038, .10, .07), DARK); a.tube(foot, head, .032, YELLOW, 10); a.tube(head, at(1.55, .10, s * .50), .022, YELLOW, 8); a.box(at(1.55, .06, s * .485), (.028, .07, .06), DARK)
        for t in (3.95, 5.15): a.tube(head, at(t, .12, s * .50), .010, STEEL, 5); a.box(at(t, .08, s * .485), (.028, .05, .04), DARK)
    a.tube(POST + V(-.54, 1.22, .34), POST + V(.54, 1.22, .34), .035, YELLOW, 10)
    wheels(part, *G_AXLES, G_TRACK)
    shapes = [box((.72, .20, 2.95), (0, 1.30, 0)), box((.05, .42, .85), (1.17, 1.10, DRUM)), box((.05, .42, .85), (-1.17, 1.10, DRUM)), box((1.15, .42, 2.05), (0, 1.90, .85)), box((1.15, .34, .82), (0, 1.86, -2.05)), box((1.17, .06, .97), (0, 4.40, -1.97))]
    M = body('chassis', 17000, shapes, extra='center_of_mass = [0.0, 1.05, -0.2]\ninertia_box = [1.2, 0.9, 3.0]\nfriction = 0.15\ndamping = { linear = 0.0, angular = 0.2 }\nhull = true\ngrains = true\n' + FIRM)
    M += body('mill', 500, [box((1.0, .08, .20), (0, DRUM_UP + .26, DRUM))], (0, DRUM_UP, DRUM), 'friction = 0.15\n') + body('drum', 900, [box((.95, .08, .14), (0, DRUM_UP + .08, DRUM))], (0, DRUM_UP, DRUM), 'friction = 0.15\n')
    M += body('belt', 420, [box((.46, .10, L / 2), (POST + BELT_END) / 2, lift(w))], tuple(POST))
    M += slider('mill', 'chassis', 'mill', (0, DRUM_UP, DRUM), (0, -1, 0), DRUM_DOWN) + joint('drum', 'hinge', 'mill', 'drum', (0, DRUM_UP, DRUM), (1, 0, 0)) + joint('belt', 'hinge', 'chassis', 'belt', POST, (0, 1, 0), -40, 40)
    M += '[[pump]]\nname = "pump"\nengine = "engine"\n\n' + ram('mill', .4, 90000, deg=False, pump='hand') + ram('drum', 300, 9000, pump='hand') + ram('belt', 12, 90000, 5500, pump='hand') + running_(*G_AXLES, G_TRACK)
    for a_ in (('cut', 'Grind / stop', 'toggle', 'E'), ('belt', 'Swing the belt', 'axis', 'J / L', ('right', 'left')), ('deeper', 'Grind deeper', 'press', 'K'), ('thinner', 'Grind less deep', 'press', 'I')): M += control(*a_)
    finish(out, 'conc_grinder', 'Asphalt Grinder, 2 m', parts, M, G_SEAT, G_BEACON, (1.02, 1.48, 3.05), (1.02, 1.35, -3.11))
