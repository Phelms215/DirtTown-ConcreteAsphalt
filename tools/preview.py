"""Draws the built models as PNG pictures, to look at them without the game. usage: preview.py <models folder> <items folder> <folder for the pictures> [name ...]"""
import os, struct, sys, zlib
import numpy as np

def rot(axis, deg):
    a = np.array(axis, float); a /= np.linalg.norm(a); t = np.radians(deg); K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + np.sin(t) * K + (1 - np.cos(t)) * K @ K

def load(path, turn={}):
    """The triangles of a .mesh file and their colours. turn: a part's name to its rotation."""
    b = open(path, 'rb').read(); _, _, n, ns, nv, ni = struct.unpack_from('<4s5I', b); o = 24; P = []
    for _ in range(n): P.append((b[o:o + 32].split(b'\0')[0].decode(), *struct.unpack_from('<i7f', b, o + 32))); o += 64
    S = [struct.unpack_from('<5I', b, o + 20 * i) for i in range(ns)]; o += 20 * ns
    W = np.frombuffer(b, np.dtype([('p', '<3f4'), ('n', '<3f4'), ('c', 'u1', 4)]), nv, o); I = np.frombuffer(b, '<u4', ni, o + 28 * nv)
    at, T, C = {}, [], []
    for i, (name, parent, x, y, z, *_) in enumerate(P):
        R, t = at[parent] if parent >= 0 else (np.eye(3), np.zeros(3)); at[i] = (R @ turn.get(name, np.eye(3)), R @ (x, y, z) + t)
    for part, _, first, count, _ in S:
        q = W[I[first:first + count]]; T.append((q['p'] @ at[part][0].T + at[part][1]).reshape(-1, 3, 3)); C.append(q['c'][::3, :3])
    return np.concatenate(T).astype(float), np.concatenate(C).astype(float)

def put(mesh, at=(0, 0, 0), yaw=0, scale=(1, 1, 1), pitch=0): R = rot((0, 1, 0), yaw) @ rot((1, 0, 0), pitch); return (mesh[0] * scale) @ R.T + at, mesh[1]
def ground(x0, x1, z0, z1, n=1.0, y=-.002):
    T, C = [], []
    for i, x in enumerate(np.arange(x0, x1, n)):
        for k, z in enumerate(np.arange(z0, z1, n)):
            a, b, c, d = (x, y, z), (x, y, z + n), (x + n, y, z + n), (x + n, y, z); T += [(a, b, c), (a, c, d)]; C += [(146, 120, 88) if (i + k) % 2 else (140, 114, 83)] * 2
    return np.array(T, float), np.array(C, float)

def draw(meshes, eye, at, w=900, h=640, f=2.1, fine=2):
    T = np.concatenate([m[0] for m in meshes]); C = np.concatenate([m[1] for m in meshes]); W, H = w * fine, h * fine
    eye, at = np.array(eye, float), np.array(at, float); z = at - eye; z /= np.linalg.norm(z); x = np.cross(z, (0, 1, 0)); x /= np.linalg.norm(x); y = np.cross(x, z)
    N = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); N /= np.linalg.norm(N, axis=1)[:, None] + 1e-12; keep = ((T - eye) @ z > .02).all(1) & (np.einsum('ij,ij->i', N, T[:, 0] - eye) < 0)
    T, C, N = T[keep], C[keep], N[keep]; L = np.array([.45, .8, .4]); L /= np.linalg.norm(L); col = C * (.45 + .55 * np.clip(N @ L, 0, 1))[:, None]
    Q = T - eye; cz = Q @ z; X = W / 2 + Q @ x / cz * f * H / 2; Y = H / 2 - Q @ y / cz * f * H / 2; img = np.full((H, W, 3), (176, 198, 214), float); zb = np.zeros((H, W))
    for i in range(len(T)):
        px, py, iz = X[i], Y[i], 1 / cz[i]; x0, x1, y0, y1 = max(int(px.min()), 0), min(int(px.max()) + 1, W - 1), max(int(py.min()), 0), min(int(py.max()) + 1, H - 1)
        if x0 > x1 or y0 > y1: continue
        d = (px[1] - px[0]) * (py[2] - py[0]) - (px[2] - px[0]) * (py[1] - py[0])
        if abs(d) < 1e-9: continue
        gx, gy = np.arange(x0, x1 + 1)[None] + .5, np.arange(y0, y1 + 1)[:, None] + .5
        u = ((gx - px[0]) * (py[2] - py[0]) - (px[2] - px[0]) * (gy - py[0])) / d; v = ((px[1] - px[0]) * (gy - py[0]) - (gx - px[0]) * (py[1] - py[0])) / d
        q = iz[0] + u * (iz[1] - iz[0]) + v * (iz[2] - iz[0]); zz = zb[y0:y1 + 1, x0:x1 + 1]; m = (u >= 0) & (v >= 0) & (u + v <= 1) & (q > zz); zz[m] = q[m]; img[y0:y1 + 1, x0:x1 + 1][m] = col[i]
    return img.reshape(h, fine, w, fine, 3).mean((1, 3)).clip(0, 255).astype('u1')

def png(path, a):
    h, w, _ = a.shape; raw = b''.join(b'\0' + a[i].tobytes() for i in range(h)); c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    with open(path, 'wb') as f: f.write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>2I5B', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw)) + c(b'IEND', b''))
def sheet(path, pictures, across=2):
    rows = [np.concatenate(pictures[i:i + across], 1) for i in range(0, len(pictures), across)]; png(path, np.concatenate([r for r in rows if r.shape == rows[0].shape], 0))

def flicker(meshes, near=.0012):
    """Pairs of faces that look the same way, lie in one plane, overlap, and differ in colour: those shimmer in the game."""
    T = np.concatenate([m[0] for m in meshes]); C = np.concatenate([m[1] for m in meshes]); N = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); A = np.linalg.norm(N, axis=1); ok = A > 1e-8; T, C, N = T[ok], C[ok], N[ok] / A[ok][:, None]
    D = np.einsum('ij,ij->i', N, T[:, 0]); order = np.argsort(D); bad = []
    for a_, i in enumerate(order):
        for j in order[a_ + 1:]:
            if D[j] - D[i] > near: break
            if N[i] @ N[j] < .9999 or np.abs(C[i] - C[j]).max() < 1: continue
            u = T[i][1] - T[i][0]; u /= np.linalg.norm(u); v = np.cross(N[i], u); a, b = [np.stack([t @ u, t @ v], 1) for t in (T[i], T[j])]; apart = False
            for s, o in ((a, b), (b, a)):                                       # do they overlap by more than a millimetre?
                for k in range(3):
                    e = s[(k + 1) % 3] - s[k]; m = np.array([-e[1], e[0]]) / (np.linalg.norm(e) + 1e-12); p, q = s @ m, o @ m
                    apart |= p.max() < q.min() + .001 or q.max() < p.min() + .001
            if not apart: bad.append((T[i].mean(0).round(3).tolist(), C[i].tolist(), C[j].tolist()))
    return bad

if __name__ == '__main__':
    M, S, OUT = sys.argv[1:4]; only = sys.argv[4:]; os.makedirs(OUT, exist_ok=True); m = lambda n, **k: load(f'{M}/{n}.mesh', **k); s = lambda n, **k: load(f'{S}/{n}.mesh', **k); want = lambda n: not only or n in only
    if want('boards'):
        a, b = [], []; x = 0
        for n in ('15_50', '15_100', '15_200', '15_300', '30_100', '30_200', '30_300', '60_100', '60_200'):
            h, l = map(int, n.split('_')); x += h / 200 + .12; a.append(put(m('board_' + n), (x, .03, 0))); x += h / 200
            b.append(put(m('form_' + n), (len(b) * .9, 0, 0)))
        g = ground(-2, 10, -3, 3); sheet(f'{OUT}/boards.png', [draw([g] + a, (1.8, 3.2, 4.2), (1.8, 0, 0)), draw([g] + a, (4.2, 1.2, -2.6), (2.2, 0, 0)), draw([g] + b, (9, 2.6, 4.2), (3.7, .1, -.2)), draw([g] + b, (-1.6, 1.8, 3.2), (3.4, .1, -.2))])
    def outline(h, sides):                                                      # sides: (corner x, z, yaw, lengths) with the boards' inner faces on the line
        out = []
        for x, z, yaw, ls in sides:
            d = rot((0, 1, 0), yaw) @ (0, 0, 1); p = np.array((x, 0, z), float)
            for l in ls: out.append(put(m(f'form_{h}_{l}'), p + d * l / 200, yaw)); p = p + d * l / 100
        return out
    if want('pads'):
        # a pad of 3 x 3 m and an L with a corner that points inward; braces are at +x of a board that runs along +z
        square = lambda h, x, a: [(x + 3, 0, 0, a), (x + 3, 3, -90, a), (x, 3, 180, a), (x, 0, 90, a)]
        bent = lambda x: [(x + 3, 0, 0, (100,)), (x + 3, 1, -90, (100, 50)), (x + 1.5, 1, 0, (200,)), (x + 1.5, 3, -90, (100, 50)), (x, 3, 180, (300,)), (x, 0, 90, (200, 100))]
        for name, h, sides in (('pad_15', 15, square(15, 0, (200, 100))), ('pad_30', 30, square(30, 0, (300,))), ('pad_60', 60, square(60, 0, (200, 100))), ('pad_bent_15', 15, bent(0)), ('pad_bent_30', 30, None)):
            if sides is None: sides = [(3, 0, 0, (100,)), (3, 1, -90, (100,)), (2, 1, 0, (200,)), (2, 3, -90, (200,)), (0, 3, 180, (300,)), (0, 0, 90, (300,))]
            F = outline(h, sides); g = ground(-3, 7, -3, 7); bad = flicker(F); print(name, len(F), 'boards, faces that would flicker:', len(bad), bad[:4])
            sheet(f'{OUT}/{name}.png', [draw([g] + F, (6.2, 2.6, 6.0), (1.5, .1, 1.5)), draw([g] + F, (-1.6, 1.9, -2.2), (1.4, .1, 1.3)), draw([g] + F, (4.0, .75, 4.0), (2.9, h / 200, 2.9)), draw([g] + F, (1.6, 1.0, 1.9), (3.0, .1, .9))])
        F = [put(m('wet_rough'), (1.5, .15, .75), 0, (3, 1, 1.5)), put(m('wet_stiff'), (.75, .15, 2.25), 0, (1.5, 1, 1.5)), put(m('wet_smooth'), (2.25, .15, 2.25), 0, (1.5, 1, 1.5))] + outline(15, square(15, 0, (200, 100))); g = ground(-3, 7, -3, 7)
        print('wet', flicker(F)[:3]); sheet(f'{OUT}/wet.png', [draw([g] + F, (5.4, 2.6, 5.2), (1.5, .1, 1.5)), draw([g] + F, (-1.2, 1.3, .6), (1.4, .1, 1.5))])
        bars = [put(m('rebar_200'), (.25 + .5 * i, .06, 1.02), 0) for i in range(6)] + [put(m('rebar_100'), (.25 + .5 * i, .06, 2.4), 0) for i in range(6)] + [put(m('rebar_200'), (1.1, .08, .25 + .5 * i), 90) for i in range(6)] + [put(m('rebar_100'), (2.4, .08, .25 + .5 * i), 90) for i in range(6)]
        F = bars + outline(15, square(15, 0, (300,))); sheet(f'{OUT}/rebar.png', [draw([g] + F, (5.0, 2.2, 4.6), (1.5, .1, 1.5)), draw([g] + F, (1.0, .7, 1.0), (2.0, .05, 2.0))])
    if want('tools'):
        g = ground(-3, 4, -3, 3); P = [m('float'), put(m('screed'), (-.9, 0, 0)), put(m('cement_bag'), (.8, 0, 0))]
        g2 = (g[0] - (0, .1, 0), g[1]); use = [put(m('float'), -rot((1, 0, 0), 35) @ np.array((0, -.03, .82)), 0, (1, 1, 1), 35)]
        sheet(f'{OUT}/tools.png', [draw([g2] + P, (1.8, 1.3, 2.2), (-.1, 0, .1)), draw([g2] + P, (-2.0, 1.0, -1.8), (-.1, 0, 0)), draw([g] + use, (1.9, 1.0, .6), (0, .45, -.7)), draw([m('cement_bag')], (.6, .5, .7), (0, 0, 0))])
    two = lambda name, F, a, b, at, **k: sheet(f'{OUT}/{name}.png', [draw(F, a, at, **k), draw(F, b, at, **k)])
    if want('piles'):
        g = ground(-3, 9, -3, 3); F = [put(s(n), (x, 0, 0)) for n, x in (('conc_boards_15cm', 0), ('conc_boards_30cm', 1.1), ('conc_plywood_60cm', 2.3), ('conc_rebar', 3.2), ('conc_cement', 4.2), ('conc_float', 5.2), ('conc_screed', 5.9))]
        two('piles', [g] + F, (6.2, 2.4, 4.6), (-.8, 2.2, -4.4), (2.8, .2, 0)); two('piles_near', [g] + F, (2.4, 1.0, 2.6), (5.2, 1.0, 1.8), (3.5, .15, .4))
        two('cement', [g, s('conc_cement')], (1.3, 1.1, 1.5), (-1.4, .8, -1.2), (0, .3, 0))
        for n in ('conc_boards_15cm', 'conc_boards_30cm', 'conc_plywood_60cm', 'conc_rebar'): print(n, 'flicker', len(flicker([s(n)])))
    if want('trailer'):
        lean = np.radians(25); drum = (0, np.sin(lean), -np.cos(lean)); g = ground(-4, 4, -5, 6); pose = lambda tip, spin: s('conc_mixer_trailer', turn={'cradle': rot((-1, 0, 0), tip), 'drum': rot(drum, spin)})
        barrow = [put(load(x), (0, 0, z)) for x, z in ((os.environ['BARROW'], -.72),)] if 'BARROW' in os.environ else []
        rest, tipped = pose(0, 0), pose(70, 40)
        sheet(f'{OUT}/trailer.png', [draw([g, rest], (3.6, 2.2, 3.4), (0, .9, .8)), draw([g, rest], (-2.6, 2.2, -3.4), (0, .9, 0)), draw([g, tipped] + barrow, (3.0, 1.6, -2.6), (0, .8, -.6)), draw([g, tipped] + barrow, (6.0, 1.0, -.9), (0, .85, -.6), f=3.2)])
        sheet(f'{OUT}/trailer_near.png', [draw([g, rest], (.7, 2.2, -2.6), (0, 1.35, -.5)), draw([g, pose(35, 90)], (-2.4, 1.9, -1.6), (0, 1.2, -.2))])
        print('trailer flicker', flicker([rest])[:4])
    for n, eyes, at in (('mixer_truck', ((8.5, 4.6, 8), (-7.5, 4.2, -12), (5.5, 2.6, -12.5), (13, 3, -2)), (0, 1.9, -2)), ('paver', ((7, 4.2, 9), (-6.5, 3.8, -8.5), (4.5, 5.2, 9.5), (9, 2.2, -.5)), (0, 1.4, .5)), ('grinder', ((8, 4.6, 9), (-6.5, 4.2, -8.5), (10, 1.6, .5), (3.4, .8, 2.4)), (0, 1.6, 1.5)), ('batch_plant', ((14, 8, 15), (-15, 7, -13)), (0, 3.6, 0))):
        if want(n):
            F = [ground(-9, 9, -12, 9), s('conc_' + n)]
            if n == 'mixer_truck': F[1] = s('conc_mixer_truck', turn={'chute': rot((0, 1, 0), 0), 'drum': rot((0, .7, -6.1), 25)})
            if n == 'paver': F.append(put(m('mix_heap'), (0, .74, 3.75), 0, (3.04, 1.25, 2.72)))
            print(n, 'flicker', flicker(F[1:])[:4]); sheet(f'{OUT}/{n}.png', [draw(F, e, at) for e in eyes])
    if want('pump_truck'):
        g = ground(-9, 9, -20, 9); X = (1, 0, 0); pose = lambda slew=0, a=0, b=0, c=0: s('conc_pump_truck', turn={'turret': rot((0, 1, 0), slew), 'arm_a': rot(X, a), 'arm_b': rot(X, -b), 'arm_c': rot(X, c)})
        t = pose(); print('pump_truck flicker', flicker([t])[:4]); out = pose(60, 40, 120, 100)
        sheet(f'{OUT}/pump_truck.png', [draw([g, t], e, at) for e, at in (((8.5, 4.6, 8), (0, 1.9, -1.5)), ((-7.5, 4.2, -12), (0, 1.9, -2)), ((3.6, 2.6, -10.5), (0, 1.2, -6)), ((13, 3, -2), (0, 2, -1.5)))])
        sheet(f'{OUT}/pump_out.png', [draw([g, out], e, at) for e, at in (((16, 6, 14), (-3, 4, -2)), ((-16, 5, 10), (-5, 4, -2)), ((3, 4.5, -6), (-1, 3.4, -1)), ((-10, 9, -8), (-6, 7, -3)))])
        two('remote', [m('remote')], (.4, .4, -.5), (-.3, .3, .5), (0, .02, 0))
    if want('bridge'):
        g = ground(-9, 9, -6, 6); up = [s('conc_footing')] + [put(s('conc_column'), (0, .45 + 2.5 * i, 0)) for i in (0, 1)] + [put(s('conc_cap'), (0, 5.45, 0))]
        one = [put(s(n), (x, 0, 0)) for n, x in (('conc_footing', -2.6), ('conc_column', -4.6), ('conc_cap', 3.4), ('conc_column_form', -6.2))]; print('bridge flicker', flicker(up)[:3], [n for n in ('conc_footing', 'conc_column', 'conc_cap', 'conc_column_form') if flicker([s(n)])])
        sheet(f'{OUT}/bridge.png', [draw([g] + up + one, (5, 4.5, 11), (-1, 2.4, 0)), draw([g] + up + one, (-9, 6.5, -7), (-1.5, 2.2, 0)), draw([g] + one, (-7.4, 4.4, 2.6), (-5.6, 1.6, 0)), draw([g] + one, (4.4, 2.4, 3.4), (3.4, .5, 0))])
    if want('deck'):                                                            # the upper parts one by one, and a bridge of 10 and 15 m
        g = ground(-9, 9, -9, 9); row = ('conc_abutment', 'conc_beam_10m', 'conc_deck_panel', 'conc_barrier', 'conc_approach', 'conc_column_short'); print('deck flicker', [(n, flicker([s(n)])[:2]) for n in row if flicker([s(n)])])
        sheet(f'{OUT}/deck_parts.png', [draw([g, s(n)], e, at) for n, e, at in (('conc_abutment', (4, 3, 5), (0, .9, 0)), ('conc_abutment', (-3.5, 3.2, -4.5), (0, .9, 0)), ('conc_beam_10m', (4, 2, 7.5), (0, .4, 2)), ('conc_deck_panel', (6, 2.6, 4), (1, .1, 0)), ('conc_barrier', (2.4, 1.6, 3.6), (0, .4, .3)), ('conc_approach', (3.6, 2.4, 2.4), (0, 0, -1.3)))])
        F, wet = [ground(-14, 14, -8, 0, y=5.52), ground(-14, 14, 0, 25, y=0), ground(-14, 14, 25, 33, y=5.52)], m('hard_rough'); X = (-2, 2); H = .45 + 2.5 + .766
        H += 1.0                                                                # a column of 2.5 and one of 1 m on the pier
        for x in X:
            F += [put(s('conc_footing'), (x, 0, 10)), put(s('conc_column'), (x, .45, 10)), put(s('conc_column_short'), (x, 2.95, 10)), put(s('conc_cap'), (x, 3.95, 10))]
            for z, yaw in ((0, 0), (25, 180)): F += [put(s('conc_footing'), (x, H - 1.2, z)), put(s('conc_abutment'), (x, H - .75, z), yaw), put(s('conc_approach'), (x, H + .85, z - .3 * np.cos(np.radians(yaw))), yaw)]
        for x in (-3.35, -.65, .65, 3.35): F += [put(s('conc_beam_10m'), (x, H, 5)), put(s('conc_beam_15m'), (x, H, 17.5))]
        for i in range(10):
            F.append(put(s('conc_deck_panel'), (0, H + .8, 1.25 + 2.5 * i)))
            if i < 7: F.append(put(wet, (0, H + 1.044, 1.25 + 2.5 * i), 0, (7.8, 1, 2.49)))
        for i in range(4): F += [put(s('conc_barrier'), (x, H + 1.05, 2.5 + 5 * i)) for x in (-4.1, 4.1)]
        sheet(f'{OUT}/deck.png', [draw(F, e, at) for e, at in (((22, 9, -6), (0, 3, 12)), ((3, 8.2, -9), (0, 4.6, 12)), ((14, 2.2, 12), (0, 4, 9)), ((-1.5, 7.3, 21), (1, 5.4, 12)))])
    if want('asphalt'):
        g = ground(-3, 9, -3, 3); F = [put(m(k), (i * 1.6, .06, 0), 0, (1.5, 1, 3)) for i, k in enumerate(('mix_hot', 'road_black', 'road_dark', 'road_gray', 'lump_black'))]
        two('asphalt', [g] + F, (6.2, 3.4, 4.6), (-.8, 2.2, -4.4), (3, 0, 0))
    if want('road'):                                                            # barriers in a bend, the bundle, the clamp on one, the striper, its paint, and lines
        g = ground(-9, 9, -9, 12); J = lambda x, z, yaw: put(m('jersey'), (x, 0, z), yaw); row = []; x, z, a = 2.0, -4.0, 0.
        for i in range(5): row.append(J(x, z, a)); t0 = np.radians(a); a -= 7; t1 = np.radians(a); k = 1.5 + .0215; x += k * (np.sin(t0) + np.sin(t1)); z += k * (np.cos(t0) + np.cos(t1))
        print('road flicker', [(n, flicker([s(n)])[:3]) for n in ('conc_jersey', 'conc_jersey_bundle', 'conc_barrier_clamp', 'conc_striper', 'conc_paint_white') if flicker([s(n)])])
        pads = lambda d, y: [put(m('clamp_pad'), (sx * (.268 - d), y, sz * .7), 0 if sx > 0 else 180) for sx in (1, -1) for sz in (1, -1)]
        grip = [J(0, 0, 0), put(s('conc_barrier_clamp'), (0, .20, 0))] + pads(.143, .36)
        sheet(f'{OUT}/road_barriers.png', [draw([g] + row, (5.5, 1.9, -6.5), (1.6, .3, 1)), draw([g] + row, (-2.5, 2.4, 6), (2, .3, 1)), draw([g, s('conc_jersey')], (1.6, 1.3, 2.8), (0, .35, .6)), draw([g, s('conc_jersey_bundle')], (3.4, 2.2, 3.6), (0, .4, 0))])
        sheet(f'{OUT}/road_clamp.png', [draw([g, s('conc_barrier_clamp')] + pads(0, .16), (1.6, 1.3, 1.9), (0, .4, 0)), draw([g] + grip, (1.8, 1.5, 2.6), (0, .55, 0)), draw([g] + grip, (.2, .7, 3.0), (0, .5, 0)), draw([g] + grip, (-2.2, .8, .3), (0, .5, 0))])
        sheet(f'{OUT}/road_striper.png', [draw([g, s('conc_striper')], e, (0, .4, 0)) for e in ((1.7, 1.4, 1.8), (-1.5, 1.5, -1.9), (0, 1.1, 2.3))] + [draw([g, s('conc_paint_white'), put(s('conc_paint_yellow'), (1.3, 0, 0)), put(m('paint_yellow'), (-.9, .19, .3))], (1.6, 1.3, 2.0), (.3, .2, 0))])
        B = (ground(-9, 9, -9, 20)[0], np.full((ground(-9, 9, -9, 20)[0].shape[0], 3), 62.)); L = lambda c, x, z0, z1, w: put(m('line_' + c), (x, .014, (z0 + z1) / 2), 0, (w, 1, z1 - z0))
        F = [B] + [L('yellow', x, -9, 20, .10) for x in (-.1, .1)] + [L('white', x, -9, 20, .15) for x in (-7.05, 7.05)] + [L('white', x, z, z + 3, .10) for x in (-3.6, 3.6) for z in (-6, 6, 18)] + [put(m('arrow_' + n), (x, .014, z), yaw) for n, x, z, yaw in (('straight', -5.3, 2, 0), ('left', -1.8, 2, 0), ('right', -5.3, 7, 0), ('straight_left', -1.8, 7, 0), ('straight_right', 1.8, 2, 0))]
        sheet(f'{OUT}/road_lines.png', [draw(F, (-3, 2.0, -7), (-2.5, 0, 4)), draw(F, (0, 14, -2), (-2, 0, 4))])
