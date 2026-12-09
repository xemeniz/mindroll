#!/usr/bin/env python3
"""STATION · fondo base (degradados + grano) de cada plugin, en oscuro y en claro.
Uso: python3 make_bg.py PLUGIN ALTO_PX CARPETA_SALIDA   (PLUGIN = rise | key | roll | verse | breath)
El mismo JPG lo pinta el editor nativo (detrás de la barra de arrastre) y la web (html background), así no hay cortes."""
import sys, numpy as np
from PIL import Image

def hexc(h): h = h.lstrip('#'); return np.array([int(h[i:i+2], 16) for i in (0, 2, 4)], float)

# radial: (centro x %, centro y %, radio x %, radio y %, color, alfa, fin 0-1)
DARK = {
 'rise':   (('#141015', '#1a1220'), [(100, 100, 90, 80, '#4a1a52', 1, .6), (85, 95, 60, 60, '#ff8a6b', .22, .7)]),
 'key':    (('#101213', '#141420'), [(0, 100, 90, 80, '#173a33', 1, .6), (100, 0, 70, 70, '#2a1a5e', 1, .65)]),
 'roll':   (('#151222', '#110f17'), [(0, 0, 90, 90, '#3a2380', 1, .6), (100, 100, 60, 60, '#c9b5ff', .16, .7)]),
 'verse':  (('#0f1118', '#10141c'), [(100, 100, 90, 80, '#123a5c', 1, .6), (0, 0, 60, 70, '#2a1660', 1, .65)]),
 'breath': (('#141113', '#16121c'), [(0, 100, 90, 80, '#4a2c12', 1, .6), (100, 0, 70, 70, '#2e1868', 1, .65)]),
}
ACC = {'rise': '#ff8a6b', 'key': '#c6f06b', 'roll': '#c9b5ff', 'verse': '#7ee3f0', 'breath': '#ffd25e'}

def render(w, h, base, rads, grain, seed):
    y, x = np.mgrid[0:h, 0:w].astype(float)
    # lineal a 160 grados (de arriba-izquierda a abajo-derecha, casi vertical)
    a = np.deg2rad(160 - 90); d = (x * np.cos(a) + y * np.sin(a)); d = (d - d.min()) / (d.max() - d.min())
    img = hexc(base[0]) * (1 - d)[..., None] + hexc(base[1]) * d[..., None]
    for cx, cy, rx, ry, col, al, end in rads:
        t = np.sqrt(((x - cx / 100 * w) / (rx / 100 * w)) ** 2 + ((y - cy / 100 * h) / (ry / 100 * h)) ** 2)
        k = np.clip(1 - t / end, 0, 1); k = k * k * (3 - 2 * k) * al
        img = img * (1 - k[..., None]) + hexc(col) * k[..., None]
    rng = np.random.default_rng(seed)
    n = rng.normal(0, grain, (h, w))
    img = img + n[..., None]
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8))

if __name__ == '__main__':
    p, H, out = sys.argv[1], int(sys.argv[2]), sys.argv[3]
    S = 2; W = 1038
    base, rads = DARK[p]
    render(W * S, H * S, base, rads, 7.0, 1).save(f'{out}/station-bg.jpg', quality=86, optimize=True, progressive=True)
    acc = ACC[p]
    light = (('#f6f3f9', '#ece7f3'), [(100, 100, 90, 80, acc, .30, .6), (0, 0, 70, 70, '#cfc2f2', .45, .65)])
    render(W * S, H * S, *light, 4.0, 2).save(f'{out}/station-bg-light.jpg', quality=86, optimize=True, progressive=True)
