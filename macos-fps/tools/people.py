# Makes assets/people.bin (meshes, weights) and assets/people_NN.jpg (pictures) from MakeHuman's CC0 assets. Runs anywhere with numpy, pillow, scipy and
# meshoptimizer; the sources are fetched by hand, see CREDITS.md:   people.py MAKEHUMAN_REPO SYSTEM_ASSETS OUT
# Bodies differ in sex, origin, age and weight. Suits, shoes and hair are fitted to every body and can be combined freely; their colours come from the game.
import sys, os, json, glob, struct, zlib, re
import numpy as np
from PIL import Image
from scipy import ndimage
import meshoptimizer as mo
import ctypes as C, meshoptimizer.simplifier as _m
_f, _u = C.POINTER(C.c_float), C.POINTER(C.c_uint)  # the package declares this function without its argument vertex_lock
_m.lib.meshopt_simplifyWithAttributes.argtypes = [_u, _u, C.c_size_t, _f, C.c_size_t, C.c_size_t, _f, C.c_size_t, _f, C.c_size_t, C.POINTER(C.c_ubyte), C.c_size_t, C.c_float, C.c_uint, _f]
_m.lib.meshopt_simplifyWithAttributes.restype = C.c_size_t
MH, SYS, OUT = sys.argv[1:4]
D = MH + '/makehuman/data/'

def obj(p):
    v, vt, f, g = [], [], [], ''
    for l in open(p):
        a = l.split()
        if not a: continue
        if a[0] == 'v': v.append([float(x) for x in a[1:4]])
        elif a[0] == 'vt': vt.append([float(x) for x in a[1:3]])
        elif a[0] == 'g': g = a[1]
        elif a[0] == 'f': f.append((g, [tuple(int(x or 0) - 1 for x in (q.split('/') + ['0'])[:2]) for q in a[1:]]))
    return np.array(v), np.array(vt), f
BV, BT, BF = obj(D + '3dobjs/base.obj')
BF = [q for g, q in BF if g == 'body']
def target(p, k=1.):
    d = np.zeros_like(BV)
    for l in open(D + 'targets/' + p + '.target'):
        a = l.split()
        if len(a) == 4 and a[0][0] != '#': d[int(a[0])] = [float(x) for x in a[1:]]
    return d * k

# ---- bones: the game's 23 joints give 51 of them ----
S = ['UARM', 'FARM', 'FARM2', 'HAND'] + ['F%d%d' % (i, j) for i in range(5) for j in range(3)] + ['THIGH', 'SHIN', 'FOOT', 'TOE']
BONES = ['PELVIS', 'SPINE', 'CHEST', 'NECK', 'HEAD'] + [s + e for e in 'LR' for s in S]
BI = {b: i for i, b in enumerate(BONES)}
RIG = json.load(open(D + 'rigs/default.mhskel'))
def bone(n):
    e = n[-1] if n[-2:] in ('.L', '.R') else ''
    b = n[:-2] if e else n
    m = re.match(r'finger(\d)-(\d)', b)
    if m: return 'F%d%d%s' % (int(m[1]) - 1, int(m[2]) - 1, e)
    for k, r in (('upperarm', 'UARM'), ('shoulder', 'UARM'), ('lowerarm01', 'FARM'), ('lowerarm02', 'FARM2'), ('wrist', 'HAND'), ('metacarpal', 'HAND'), ('upperleg', 'THIGH'), ('lowerleg', 'SHIN'), ('foot', 'FOOT'), ('toe', 'TOE')):
        if b.startswith(k): return r + e
    if b in ('root', 'pelvis', 'spine05'): return 'PELVIS'
    if b in ('spine04', 'spine03'): return 'SPINE'
    if b in ('spine02', 'spine01', 'clavicle', 'breast'): return 'CHEST'
    if b.startswith('neck'): return 'NECK'
    return 'HEAD'
BW = np.zeros((len(BV), len(BONES)))
for n, l in json.load(open(D + 'rigs/default_weights.mhw'))['weights'].items():
    for i, w in l: BW[i, BI[bone(n)]] += w
BW /= np.maximum(BW.sum(1, keepdims=True), 1e-9)
def joint(v, n): return v[RIG['joints'][n]].mean(0)

# ---- bodies ----
#        sex      origin (caucasian, african, asian)  how old  muscle weight  skin
BODIES = [('male', (1, 0, 0), .0, 'average', 'average', 'young_caucasian_male', 3), ('male', (.8, .2, 0), .55, 'average', 'max', 'middleage_caucasian_male', 11),
          ('male', (0, 1, 0), .0, 'max', 'average', 'young_african_male', 5), ('male', (.1, 0, .9), .15, 'average', 'average', 'young_asian_male', 7),
          ('male', (.55, .45, 0), .35, 'max', 'max', 'middleage_african_male', 23),
          ('female', (1, 0, 0), .0, 'average', 'average', 'young_caucasian_female', 13), ('female', (.9, 0, .1), .6, 'average', 'max', 'middleage_caucasian_female', 17),
          ('female', (0, 1, 0), .1, 'average', 'average', 'young_african_female', 19), ('female', (0, 0, 1), .0, 'average', 'average', 'young_asian_female', 29),
          ('female', (.5, .5, 0), .4, 'average', 'average', 'middleage_african_female', 31)]
FACE = ['nose/nose-scale-horiz', 'nose/nose-scale-vert', 'nose/nose-hump', 'chin/chin-width', 'chin/chin-prominent', 'head/head-square', 'head/head-oval', 'head/head-round', 'cheek/l-cheek-bones', 'mouth/mouth-scale-horiz',
        'eyes/l-eye-scale', 'forehead/forehead-scale-vert', 'mouth/mouth-upperlip-height', 'mouth/mouth-lowerlip-height']
def body(b):
    sex, org, old, mus, wt, skin, seed = b
    v = BV.copy()
    for age, k in (('young', 1 - old), ('old', old)):
        if k <= 0: continue
        for r, q in zip(('caucasian', 'african', 'asian'), org):
            if q: v += target(f'macrodetails/{r}-{sex}-{age}', k * q)
        for w, q in ((wt, .55 if wt == 'max' else 1), ('average', .45 if wt == 'max' else 0)):
            if q: v += target(f'macrodetails/universal-{sex}-{age}-{mus}muscle-{w}weight', k * q)
    r = np.random.RandomState(seed)
    for n in FACE:
        c = sorted(glob.glob(D + 'targets/' + n + '-*.target'))
        if not c: continue
        p = c[r.randint(len(c))][len(D + 'targets/'):-7]; k = r.uniform(.1, .5)
        v += target(p, k)
        if '/l-' in p: v += target(p.replace('/l-', '/r-'), k)
    return v

# ---- clothes ----
class Clo:
    def __init__(s, d):
        n = d.split('/')[-1]
        s.v, s.vt, f = obj(SYS + '/' + d + '/' + n + '.obj'); s.f = [q for _, q in f]
        s.map, s.dele, s.sc, m = [], set(), {}, ''
        for l in open(SYS + '/' + d + '/' + n + '.mhclo'):
            a = l.split()
            if not a or a[0][0] == '#': continue
            if a[0] in ('verts', 'delete_verts', 'weights'): m = a[0]; continue
            if a[0].endswith('_scale'): s.sc['xyz'.index(a[0][0])] = (int(a[1]), int(a[2]), float(a[3])); continue
            if m == 'verts' and re.match(r'^\d+$', a[0]):
                s.map.append((int(a[0]),) * 3 + (1, 0, 0, 0, 0, 0) if len(a) == 1 else tuple(int(x) for x in a[:3]) + tuple(float(x) for x in a[3:9]))
            elif m == 'delete_verts':
                i = 0
                while i < len(a):
                    if i + 2 < len(a) and a[i + 1] == '-': s.dele.update(range(int(a[i]), int(a[i + 2]) + 1)); i += 3
                    else: s.dele.add(int(a[i])); i += 1
        a = np.array(s.map); s.i = a[:, :3].astype(int); s.w = a[:, 3:6]; s.d = a[:, 6:9]
    def fit(s, v):
        k = np.ones(3)
        for ax, (a, b, den) in s.sc.items(): k[ax] = abs(v[a, ax] - v[b, ax]) / den
        return (v[s.i] * s.w[:, :, None]).sum(1) + s.d * k
    def weights(s): return (BW[s.i] * np.abs(s.w)[:, :, None]).sum(1)

# ---- pictures: 1024 x 1024 each. Colours are divided by their average, so that the game can paint them; alpha is relief, or cover for hair ----
N = 1024
def lin(a): return np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4)
def srgb(a): a = np.clip(a, 0, 1); return np.where(a <= .0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - .055)
def pic(p, size): return np.asarray(Image.open(p).convert('RGBA').resize((size, size), Image.LANCZOS)).astype(float) / 255
def relief(p, size):  # height out of a normal map
    n = np.asarray(Image.open(p).convert('RGB').resize((size, size), Image.BOX)).astype(float) / 127.5 - 1
    gx, gy = -n[..., 0], n[..., 1]
    kx, ky = np.meshgrid(np.fft.fftfreq(size), np.fft.fftfreq(size)); q = kx ** 2 + ky ** 2; q[0, 0] = 1
    h = np.real(np.fft.ifft2((-1j * kx * np.fft.fft2(gx) - 1j * ky * np.fft.fft2(gy)) / q / (2 * np.pi)))
    h -= ndimage.gaussian_filter(h, size / 40)
    return np.clip(.5 + h / (6 * h.std() + 1e-9), 0, 1)
def one(d, k): return sorted(glob.glob(SYS + '/' + d + '/' + k))[0]
def save(i, rgb, a):
    im = Image.fromarray((np.clip(rgb, 0, 1) * 255 + .5).astype(np.uint8)); im.save(f'{OUT}/people_{i:02d}.jpg', quality=88, subsampling=0)
    Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(f'{OUT}/people_{i:02d}a.jpg', quality=82)

# a skin picture is packed anew: (u0, v0, u1, v1) of MakeHuman's, v downwards -> place in ours
PACK = [((.632, .17, 1., .875), (0, 0, .52, 1.)), ((.36, .795, .765, 1.), (.53, 0, 1., .24)), ((0., .0, .66, .88), (.53, .25, 1., .87))]
EYE, BROW, LASH = (.53, .88, .65, 1.), (.66, .88, .82, .96), (.83, .88, .99, .96)
def pack(uv, part):
    a, b = PACK[part]
    return np.stack([b[0] + (uv[:, 0] - a[0]) / (a[2] - a[0]) * (b[2] - b[0]), b[1] + (1 - uv[:, 1] - a[1]) / (a[3] - a[1]) * (b[3] - b[1])], 1)
def into(uv, r): return np.stack([r[0] + (uv[:, 0] % 1.0001) * (r[2] - r[0]), r[1] + (1 - uv[:, 1] % 1.0001) * (r[3] - r[1])], 1)
def paste(dst, src, r):
    x0, y0, x1, y1 = [int(round(q * N)) for q in r]
    dst[y0:y1, x0:x1] = np.asarray(Image.fromarray((np.clip(src, 0, 1) * 255).astype(np.uint8)).resize((x1 - x0, y1 - y0), Image.LANCZOS)).astype(float) / 255
def skinPic(i, b):
    s = pic(one('skins/' + b[5], '*diffuse*.png'), 2048); out = np.full((N, N, 4), .5)
    c = lin(s[..., :3]); m = np.median(c[int(.49 * 2048):int(.56 * 2048), int(.78 * 2048):int(.82 * 2048)].reshape(-1, 3), 0)
    c = np.clip(c / m * .5, 0, 1); l = c.mean(2); h = np.clip(.5 + (l - ndimage.gaussian_filter(l, 7)) * 2.2, 0, 1)
    t = np.dstack([srgb(c), h])
    for a, r in PACK:
        x0, y0, x1, y1 = [int(q * 2048) for q in a]; paste(out, t[y0:y1, x0:x1], r)
    e = pic(D + 'eyes/materials/brown_eye.png', 256); paste(out, np.dstack([e[..., :3], np.ones((256, 256))]), EYE)
    for d, k, r in (('eyebrows/eyebrow%03d' % (1 + (i * 5) % 12), 'eyebrow*.png', BROW), ('eyelashes/eyelashes01', '*.png', LASH)):
        a = pic(one(d, k), 256); a[..., :3] = .55; paste(out, a, r)
    save(i, out[..., :3], out[..., 3])

SUITS = {'male': ['male_casualsuit04', 'male_casualsuit06', 'male_casualsuit02', 'male_casualsuit03', 'male_casualsuit05', 'male_casualsuit01', 'male_elegantsuit01', 'male_worksuit01'],
         'female': ['female_casualsuit01', 'female_casualsuit02', 'female_elegantsuit01', 'female_sportsuit01', 'male_casualsuit02', 'male_casualsuit03', 'male_casualsuit05']}
HAIR = {'male': ['short01', 'short02', 'short04', 'afro01'], 'female': ['bob01', 'bob02', 'long01', 'ponytail01', 'braid01', 'short03', 'afro01']}
SHOES = ['shoes01', 'shoes04', 'shoes05', 'shoes06']
ALLS = SUITS['male'] + SUITS['female'][:4]; ALLH = sorted(set(HAIR['male'] + HAIR['female']))
L_SUIT = len(BODIES); L_SHOE = L_SUIT + len(ALLS); L_HAIR = L_SHOE + 1; LAYERS = L_HAIR + (len(ALLH) + 3) // 4
T_SKIN, T_TOP, T_PANTS, T_SHOE, T_HAIR, T_FIXED, T_EYE, T_BROW, T_LASH, T_TOP2 = range(10)
def raster(uvs, size):  # which texels the faces cover
    from PIL import ImageDraw
    im = Image.new('L', (size, size)); d = ImageDraw.Draw(im)
    for q in uvs: d.polygon([(u * size, (1 - v) * size) for u, v in q], fill=255)
    return np.asarray(im) > 0
def parts(c):  # which piece of a garment every vertex belongs to, by connection
    p = np.arange(len(c.v))
    def root(i):
        while p[i] != i: p[i] = p[p[i]]; i = p[i]
        return i
    for q in c.f:
        for a in q[1:]: p[root(a[0])] = root(q[0][0])
    return np.array([root(i) for i in range(len(c.v))])
def suitSlots(name, c):
    rt = parts(c); y = c.v[:, 1]; img = lin(pic(one('clothes/' + name, '*diffuse.png'), N)[..., :3]); slot = np.zeros(len(c.v), int); hip = -.2
    vuv = np.zeros((len(c.v), 2))
    for q in c.f:
        for a, t in q: vuv[a] = c.vt[t]
    px = img[np.clip(((1 - vuv[:, 1]) * N).astype(int), 0, N - 1), np.clip((vuv[:, 0] * N).astype(int), 0, N - 1)]
    if name == 'male_casualsuit01': rt = np.where(y < 1.35, 0, 1)  # shirt and trousers hang together
    for r in np.unique(rt):
        m = rt == r; col = px[m].mean(0); lo, hi, mid = y[m].min(), y[m].max(), y[m].mean()
        slot[m] = T_PANTS if mid < hip + .6 and lo < -1 or name == 'male_worksuit01' and col[2] < .8 else T_TOP
        if 'elegantsuit01' in name and name[0] == 'm' and (col.mean() > .15): slot[m] = T_FIXED
        if name in ('male_casualsuit05',) and col[0] > 1.6 * col[1]: slot[m] = T_TOP2
        if m.sum() > 60: print(name, 'piece', m.sum(), 'y %.1f..%.1f' % (lo, hi), 'colour', col.round(2), 'slot', slot[m][0])
    return slot
def suitPic(i, name, c, slot):
    d = 'clothes/' + name; a = pic(one(d, '*diffuse.png'), N); g = lin(a[..., :3]); out = np.full((N, N, 3), .5)
    if any(k in name for k in ('casualsuit04', 'casualsuit02', 'casualsuit01', 'sportsuit')):  # paint the maker's emblem over
        o = (g[..., 0] > 1.25 * g[..., 2]) & (g[..., 0] > .15); o |= (np.abs(g[..., 0] - g[..., 2]) < .10) & (g[..., 0] > .17)
        lab, n = ndimage.label(ndimage.binary_dilation(o, iterations=5))
        for k, s in enumerate(ndimage.find_objects(lab)):
            hh, ww = s[0].stop - s[0].start, s[1].stop - s[1].start
            if .9 < hh / ww < 1.12 and 120 < hh < 160:
                p = 6; s = (slice(s[0].start - p, s[0].stop + p), slice(s[1].start - p, s[1].stop + p)); w = g[s]
                g[s] = np.median(np.concatenate([w[:6].reshape(-1, 3), w[-6:].reshape(-1, 3)]), 0) * (1 + .10 * (np.random.RandomState(1).rand(*w.shape[:2], 1) - .5)); print(name, 'emblem removed', hh, ww)
    if name == 'male_casualsuit06':  # a printed emblem, front and back
        for x0, y0, x1, y1 in ((176, 108, 336, 188), (440, 112, 656, 220)): g[y0:y1, x0:x1] = g[y0 + 130:y1 + 130, x0:x1]
    done = np.zeros((N, N), bool)
    for s in np.unique(slot):
        m = raster([[c.vt[t] for _, t in q] for q in c.f if slot[q[0][0]] == s], N)
        if s == T_FIXED: out[m] = np.clip(g[m] * .5 / .5, 0, 1)
        else:
            l = g @ np.array([.25, .60, .15]); k = l[m].mean() + 1e-4
            x = l / k; x = np.clip(x, 0, None) ** (.75 if s == T_PANTS else .4 if s == T_TOP2 or name in ('male_casualsuit03', 'female_elegantsuit01') else .9); out[m] = np.clip(x[m][:, None] * .5, 0, 1)
        done |= m
    ix = ndimage.distance_transform_edt(~done, return_distances=False, return_indices=True); out = out[ix[0], ix[1]]
    nm = glob.glob(SYS + '/' + d + '/*normal.png')
    h = relief(nm[0], N) if nm else np.clip(.5 + (lambda l: l - ndimage.gaussian_filter(l, 6))(g.mean(2)) * 3, 0, 1)
    if name == 'male_casualsuit06':
        for x0, y0, x1, y1 in ((176, 108, 336, 188), (440, 112, 656, 220)): h[y0:y1, x0:x1] = h[y0 + 130:y1 + 130, x0:x1]
    save(i, srgb(out), h)
def quads(names, kind, first):
    for p in range(0, len(names), 4):
        rgb, al = np.full((N, N, 3), .5), np.zeros((N, N))
        for k, n in enumerate(names[p:p + 4]):
            a = pic(one(kind + '/' + n, '*diffuse.png'), N // 2); g = lin(a[..., :3]); y, x = k // 2 * N // 2, k % 2 * N // 2
            if kind == 'hair':
                l = g.mean(2); m = a[..., 3] > .5; l = np.clip(l / (l[m].mean() + 1e-4), 0, 3) ** .8 * .5
                ix = ndimage.distance_transform_edt(~m, return_distances=False, return_indices=True); g = np.repeat(l[ix[0], ix[1]][..., None], 3, 2); q = a[..., 3]
            else: q = np.clip(.5 + (g.mean(2) - ndimage.gaussian_filter(g.mean(2), 5)) * 3, 0, 1); g = np.clip(g, 0, 1)
            rgb[y:y + N // 2, x:x + N // 2] = srgb(g); al[y:y + N // 2, x:x + N // 2] = q
        save(first + p // 4, rgb, al)

# ---- meshes ----
def mesh(v, faces, uvf, w, layer, slot):  # faces: [(vertex, uv)]; one record for every pair that occurs
    ids, tri = {}, []
    for q in faces:
        k = [ids.setdefault(a, len(ids)) for a in q]
        for i in range(1, len(k) - 1): tri.append((k[0], k[i], k[i + 1]))
    key = np.array(list(ids)); tri = np.array(tri)
    p = v[key[:, 0]]; nn = np.zeros_like(v); t = key[tri][:, :, 0]
    fn = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    for k in range(3): np.add.at(nn, t[:, k], fn)
    nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-12)
    return dict(p=p, n=nn[key[:, 0]], uv=uvf(key[:, 1]), w=w[key[:, 0]], layer=np.full(len(key), layer), slot=slot[key[:, 0]] if hasattr(slot, '__len__') else np.full(len(key), slot), tri=tri)
def join(ms):
    o, b = {k: np.concatenate([m[k] for m in ms]) for k in ms[0] if k != 'tri'}, 0; t = []
    for m in ms: t.append(m['tri'] + b); b += len(m['p'])
    o['tri'] = np.concatenate(t); return o
def less(m, n, keep=None):  # fewer triangles; vertices stay what they are
    if len(m['tri']) <= n: return m
    p = np.ascontiguousarray(m['p'], dtype=np.float32); idx = np.ascontiguousarray(m['tri'].reshape(-1), dtype=np.uint32)
    at = np.ascontiguousarray(np.hstack([m['n'] * 1., m['uv'] * 2.]), dtype=np.float32); wt = np.array([.5, .5, .5, 1., 1.], dtype=np.float32)
    out = np.zeros_like(idx)
    c = mo.simplify_with_attributes(out, idx, p, at, wt, target_index_count=n * 3, target_error=1.)
    t = out[:c].reshape(-1, 3)
    if len(t) > n * 1.6: c = mo.simplify_sloppy(out, idx, p, target_index_count=n * 3, target_error=1.); t = out[:c].reshape(-1, 3)
    u, inv = np.unique(t, return_inverse=True); o = {k: m[k][u] for k in m if k != 'tri'}; o['tri'] = inv.reshape(-1, 3); return o
def blob(m, org):
    p = (m['p'] - org) * .1; p = np.stack([p[:, 2], p[:, 1], -p[:, 0]], 1); n = np.stack([m['n'][:, 2], m['n'][:, 1], -m['n'][:, 0]], 1)
    k = np.argsort(-m['w'], 1)[:, :4]; w = np.take_along_axis(m['w'], k, 1); w[w < .04] = 0; w /= w.sum(1, keepdims=True); q = np.floor(w * 255 + .5).astype(int); q[:, 0] += 255 - q.sum(1)
    r = np.zeros(len(p), dtype=[('p', '<i2', 3), ('uv', '<u2', 2), ('n', 'i1', 3), ('layer', 'u1'), ('slot', 'u1'), ('pad', 'u1'), ('b', 'u1', 4), ('w', 'u1', 4)])
    r['p'] = np.clip(np.round(p * 20000), -32767, 32767); r['uv'] = np.clip(np.round(m['uv'] * 65535), 0, 65535); r['n'] = np.round(n * 127); r['layer'] = m['layer']; r['slot'] = m['slot']; r['b'] = k; r['w'] = q
    t = m['tri'].astype('<u2'); return struct.pack('<II', len(r), t.size) + r.tobytes() + t.tobytes()

def main():
    os.makedirs(OUT, exist_ok=True)
    suits = {n: Clo('clothes/' + n) for n in ALLS}; hairs = {n: Clo('hair/' + n) for n in ALLH}; shoes = {n: Clo('clothes/' + n) for n in SHOES}
    slots = {n: suitSlots(n, c) for n, c in suits.items()}
    eye, lash = Clo('eyes/low-poly'), Clo('eyelashes/eyelashes01')
    if '--meshes' not in sys.argv:
        for i, b in enumerate(BODIES): skinPic(i, b)
        for i, n in enumerate(ALLS): suitPic(L_SUIT + i, n, suits[n], slots[n])
        quads(SHOES, 'clothes', L_SHOE); quads(ALLH, 'hair', L_HAIR)
    if '--pictures' in sys.argv: return
    armed = np.isin(BW.argmax(1), [i for b, i in BI.items() if b[:-1] in S[:19]])
    def part(q):  # where in the skin picture a face of the body lies
        u, v = np.mean([BT[t] for _, t in q], 0)
        return 0 if u > .632 and v > .125 else 1 if .36 < u < .765 and v < .21 else 2
    fp = [part(q) for q in BF]
    out = [struct.pack('<4sIIIII', b'PPL1', len(BODIES), len(BONES), LAYERS, len(SHOES), 3)]
    LOD = [(5200, 4200, 420, 1500), (1100, 1000, 90, 420), (170, 210, 20, 60)]
    for bi, b in enumerate(BODIES):
        v = body(b); J = lambda n: joint(v, n); org = (J('upperleg01.L____head') + J('upperleg01.R____head')) / 2
        eyes = (J('eye.L____head') + J('eye.R____head')) / 2
        def rest(n):  # head and tail of a bone
            e = '.' + n[-1]; k = n[:-1]
            a = {'UARM': ('upperarm01', 'lowerarm01'), 'FARM': ('lowerarm01', 'wrist'), 'FARM2': ('lowerarm01', 'wrist'), 'HAND': ('wrist', 'finger3-1'), 'THIGH': ('upperleg01', 'lowerleg01'), 'SHIN': ('lowerleg01', 'foot'), 'FOOT': ('foot', 'toe2-1'), 'TOE': ('toe2-1', 'toe2-3')}
            if n == 'PELVIS': return org, org + [0, 1, 0]
            if n in ('SPINE', 'CHEST', 'NECK', 'HEAD'):
                s = {'SPINE': 'spine04', 'CHEST': 'spine02', 'NECK': 'neck01', 'HEAD': 'head'}[n]; return J(s + '____head'), eyes if n == 'HEAD' else J(s + '____tail')
            if k in a: return J(a[k][0] + e + '____head'), J(a[k][1] + e + '____head')
            f = 'finger%d-%d%s' % (int(k[1]) + 1, int(k[2]) + 1, e); return J(f + '____head'), J(f + '____tail')
        sex = b[0]; hs, ss = HAIR[sex], SUITS[sex]
        out.append(struct.pack('<III', sex == 'female', len(ss), len(hs)))
        for n in BONES:
            for q in rest(n): q = (q - org) * .1; out.append(struct.pack('<3f', q[2], q[1], -q[0]))
        ev, lv = eye.fit(v), lash.fit(v); brow = Clo('eyebrows/eyebrow%03d' % (1 + (bi * 5) % 12));
        face = join([mesh(ev, eye.f, lambda t: into(eye.vt[t], EYE), eye.weights(), bi, T_EYE)])
        hairy = join([mesh(brow.fit(v), brow.f, lambda t: into(brow.vt[t], BROW), brow.weights(), bi, T_BROW), mesh(lv, lash.f, lambda t: into(lash.vt[t], LASH), lash.weights(), bi, T_LASH)])
        def skins(keep):  # the faces of the body that pass, one mesh for each piece of the picture
            fs = [[q for q, k in zip(BF, fp) if k == p and keep(q)] for p in range(3)]
            bs = [mesh(v, f, lambda t, p=p: pack(BT[t], p), BW, bi, T_SKIN) for p, f in enumerate(fs) if f]
            # normals across the seams of the picture
            key = {}
            for m in bs:
                for i, p in enumerate(np.round(m['p'], 4)): key.setdefault(tuple(p), []).append((m, i))
            for l in key.values():
                if len(l) > 1:
                    s = sum(m['n'][i] for m, i in l); s /= np.linalg.norm(s) + 1e-9
                    for m, i in l: m['n'][i] = s
            return bs
        for n in ss:
            c = suits[n]; hide = c.dele | shoes['shoes01'].dele; bs = skins(lambda q: not all(a in hide for a, _ in q))
            su = mesh(c.fit(v), c.f, lambda t: np.stack([c.vt[t][:, 0], 1 - c.vt[t][:, 1]], 1), c.weights(), L_SUIT + ALLS.index(n), slots[n])
            hd = bs[0]; rest_ = bs[1:]; out.append(struct.pack('<I', ALLS.index(n)))
            for l in range(3):
                k = LOD[l][0] / (len(hd['tri']) + sum(len(m['tri']) for m in rest_))
                ms = [less(hd, int(len(hd['tri']) * min(1, k * 1.15)))] + [less(m, int(len(m['tri']) * min(1, k * .8))) for m in rest_] + [less(su, LOD[l][1])]
                if l < 2: ms.append(less(face, 172 if l == 0 else 60))
                m = join(ms); out.append(blob(m, org))
                if n == ss[0]: print(b[5], n, 'lod', l, len(m['p']), len(m['tri']))
        for n in SHOES:
            c = shoes[n]; k = SHOES.index(n)
            m = mesh(c.fit(v), c.f, lambda t: np.stack([(c.vt[t][:, 0] + k % 2) / 2, (1 - c.vt[t][:, 1] + k // 2) / 2], 1), c.weights(), L_SHOE, T_SHOE)
            for l in range(3): out.append(blob(less(m, LOD[l][2] * 2), org))
        for n in hs:
            c = hairs[n]; k = ALLH.index(n); out.append(struct.pack('<I', k))
            m = mesh(c.fit(v), c.f, lambda t: np.stack([(np.clip(c.vt[t][:, 0], 0, 1) + k % 4 % 2) / 2, (1 - np.clip(c.vt[t][:, 1], 0, 1) + k % 4 // 2) / 2], 1), c.weights(), L_HAIR + k // 4, T_HAIR)
            for l in range(3): out.append(blob(less(m, LOD[l][3] * (1 if l else 1)), org))
        out.append(blob(hairy, org))
        out.append(blob(join(skins(lambda q: all(armed[a] for a, _ in q))), org))  # both arms in full, for the first person
    raw = b''.join(out); z = zlib.compress(raw, 9); open(OUT + '/people.bin', 'wb').write(struct.pack('<I', len(raw)) + z); print('people.bin', len(raw), '->', len(z), 'layers', LAYERS)
main()
