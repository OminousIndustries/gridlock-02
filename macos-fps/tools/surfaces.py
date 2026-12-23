# Makes the pictures of streets and walls from Poly Haven's CC0 photo textures:   surfaces.py OUT FIRST_LAYER NAME...
# Colour around a mean of one half (the game paints it), alpha = relief. They tile, and large blotches are taken out so that the tiling does not show.
import sys, json, io, urllib.request
import numpy as np
from PIL import Image
OUT, FIRST, NAMES = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
N = 1024
def get(u): return urllib.request.urlopen(urllib.request.Request(u, headers={'User-Agent': 'texture-tool/1.0'}), timeout=60).read()
kx, ky = np.meshgrid(np.fft.fftfreq(N), np.fft.fftfreq(N)); q = kx ** 2 + ky ** 2
def low(a, waves): return np.real(np.fft.ifft2(np.fft.fft2(a) * np.exp(-q * (N / waves) ** 2 / 2)))
def relief(n):
    d = np.where(q == 0, 1, q)
    h = np.real(np.fft.ifft2((1j * kx * np.fft.fft2(n[..., 0]) - 1j * ky * np.fft.fft2(n[..., 1])) / d / (2 * np.pi)))
    h -= low(h, 3); return np.clip(.5 + h / (6 * h.std()), 0, 1)
for k, name in enumerate(NAMES):
    f = json.loads(get(f'https://api.polyhaven.com/files/{name}')); pic = lambda m: np.asarray(Image.open(io.BytesIO(get(f[m]['2k']['jpg']['url']))).convert('RGB').resize((N, N), Image.LANCZOS)).astype(float) / 255
    c = pic('Diffuse') ** 2.2
    for i in range(3): c[..., i] *= c[..., i].mean() / np.maximum(low(c[..., i], 2), 1e-3)
    c = np.clip(c / c.mean((0, 1)) * .2, 0, 1) ** (1 / 2.2)  # a mean of .2 in linear light leaves room for five times brighter grains
    p = f'{OUT}/people_{FIRST + k:02d}'; print(name, p, 'contrast', c.std())
    Image.fromarray((c * 255).astype(np.uint8)).save(p + '.jpg', quality=88, subsampling=0); Image.fromarray((relief(pic('nor_gl') * 2 - 1) * 255).astype(np.uint8)).save(p + 'a.jpg', quality=85)
