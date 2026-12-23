# Makes assets/guns.bin and two pictures for each weapon from Poly Haven's CC0 models service_pistol and baseball_bat:   guns.py FOLDER_OF_BOTH OUT FIRST_LAYER
# Picture A: colour, alpha = roughness / 2, plus one half where it is metal. Picture B: alpha = relief.
import sys, json, struct, zlib
import numpy as np
from PIL import Image
G, OUT, FIRST = sys.argv[1], sys.argv[2], int(sys.argv[3])
N = 1024
def model(n):
    j = json.load(open(f'{G}/{n}/{n}.gltf')); B = open(f'{G}/{n}/' + j['buffers'][0]['uri'], 'rb').read(); o = {}
    def acc(i):
        a = j['accessors'][i]; v = j['bufferViews'][a['bufferView']]; t = {5126: np.float32, 5123: np.uint16, 5125: np.uint32}[a['componentType']]; k = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]
        return np.frombuffer(B, t, a['count'] * k, v.get('byteOffset', 0) + a.get('byteOffset', 0)).reshape(-1, k)
    for nd in j['nodes']:
        pr = j['meshes'][nd['mesh']]['primitives'][0]; a = pr['attributes']
        o[nd['name'].replace(n + '_', '')] = acc(a['POSITION']) + np.array(nd.get('translation', [0, 0, 0])), acc(a['NORMAL']), acc(a['TEXCOORD_0']), acc(pr['indices']).reshape(-1, 3)
    return o
def blob(p, n, uv, tri, layer, slot):
    r = np.zeros(len(p), dtype=[('p', '<i2', 3), ('uv', '<u2', 2), ('n', 'i1', 3), ('layer', 'u1'), ('slot', 'u1'), ('pad', 'u1'), ('b', 'u1', 4), ('w', 'u1', 4)])
    r['p'] = np.round(p * 20000); r['uv'] = np.round(np.clip(uv, 0, 1) * 65535); r['n'] = np.round(n * 127); r['layer'] = layer; r['slot'] = slot; r['w'][:, 0] = 255
    return struct.pack('<II', len(r), tri.size) + r.tobytes() + tri.astype('<u2').tobytes()
def relief(p):
    n = np.asarray(Image.open(p).convert('RGB').resize((N, N), Image.BOX)).astype(float) / 127.5 - 1
    kx, ky = np.meshgrid(np.fft.fftfreq(N), np.fft.fftfreq(N)); q = kx ** 2 + ky ** 2; q[0, 0] = 1
    h = np.real(np.fft.ifft2((1j * kx * np.fft.fft2(n[..., 0]) - 1j * ky * np.fft.fft2(n[..., 1])) / q / (2 * np.pi) * np.minimum(1, np.sqrt(q) * 40)))
    return np.clip(.5 + h / (8 * h.std()), 0, 1)
def pictures(n, layer):
    t = f'{G}/{n}/textures/{n}_'; rgb = Image.open(t + 'diff_2k.jpg').convert('RGB').resize((N, N), Image.LANCZOS)
    a = np.asarray(Image.open(t + 'arm_2k.jpg').convert('RGB').resize((N, N), Image.BOX)).astype(float) / 255
    c = np.asarray(rgb).astype(float) * (.45 + .55 * a[..., :1])  # dirt and shade in the corners belong to the picture
    al = np.clip(a[..., 1], .02, .98) * .5 + .5 * (a[..., 2] > .5); print(n, 'rough', a[..., 1].mean(), 'metal', a[..., 2].mean(), 'colour', c.mean((0, 1)))
    Image.fromarray(c.astype(np.uint8)).save(f'{OUT}/people_{layer:02d}.jpg', quality=90, subsampling=0); Image.fromarray((al * 255).astype(np.uint8)).save(f'{OUT}/people_{layer:02d}a.jpg', quality=92)
    Image.new('RGB', (N, N), (128,) * 3).save(f'{OUT}/people_{layer + 1:02d}.jpg'); Image.fromarray((relief(t + 'nor_gl_2k.jpg') * 255).astype(np.uint8)).save(f'{OUT}/people_{layer + 1:02d}a.jpg', quality=88)
pictures('service_pistol', FIRST); pictures('baseball_bat', FIRST + 2)
m = model('service_pistol'); out = [struct.pack('<4sI', b'GUN1', 6)]
for k in ('pistol_a', 'slide_a', 'magazine_loaded', 'hammer_a', 'trigger_a'):
    p, n, uv, tri = m[k]
    if k == 'magazine_loaded': p = p + [.1, 0, 0]
    out.append(blob(p, n, uv, tri, FIRST, 10))
p, n, uv, tri = model('baseball_bat')['baseball_bat']; turn = lambda v: np.stack([-v[:, 2], v[:, 1], v[:, 0]], 1)
out.append(blob(turn(p) + [.119, 0, 0], turn(n), uv, tri, FIRST + 2, 10))
raw = b''.join(out); open(OUT + '/guns.bin', 'wb').write(struct.pack('<I', len(raw)) + zlib.compress(raw, 9)); print('guns.bin', len(raw))
