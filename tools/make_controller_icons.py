"""CTRL-IMG-1: ilustraciones de mandos para las tarjetas de Controles.

Wii U Pro y Wii Remote salen de las fotos de referencia aportadas por el
usuario (assets/references/*-reference.png): se recorta el fondo con un
relleno por inundacion desde los bordes y se guarda PNG con transparencia.
GamePad, Classic y Nunchuk se dibujan con Pillow a partir de la misma
referencia de estilo (carcasa clara, sticks y botones).

Genera assets/controles/pad_<tipo>.png (320x200 RGBA).
Uso: python tools/make_controller_icons.py
"""
from __future__ import annotations

import os
from collections import deque
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
REFS = ROOT / "assets" / "references"
OUT = ROOT / "assets" / "controles"
W, H = 320, 200
S = 4  # supermuestreo


def cutout(path: Path) -> Image.Image:
    """Recorta el mando de una foto de fondo claro con alfa suave."""
    im = Image.open(path).convert("RGB")
    w, h = im.size
    px = im.load()

    def lum(c):
        return (c[0] * 299 + c[1] * 587 + c[2] * 114) // 1000

    seen = bytearray(w * h)
    q = deque()
    for x in range(w):
        q.append((x, 0)); q.append((x, h - 1))
    for y in range(h):
        q.append((0, y)); q.append((w - 1, y))
    while q:
        x, y = q.popleft()
        i = y * w + x
        if seen[i]:
            continue
        c = lum(px[x, y])
        if c < 190:  # borde del objeto
            continue
        seen[i] = 1
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = x + dx, y + dy
            if 0 <= nx < w and 0 <= ny < h:
                j = ny * w + nx
                if not seen[j] and abs(lum(px[nx, ny]) - c) <= 10:
                    q.append((nx, ny))
    alpha = Image.frombytes("L", (w, h), bytes(255 if seen[i] else 0 for i in range(w * h)))
    # borde suavizado: difuminar solo la zona de transicion
    im.putalpha(alpha)
    bbox = im.getbbox()
    if bbox:
        im = im.crop(bbox)
    return im


def fit(im: Image.Image, box_w: int, box_h: int) -> Image.Image:
    w, h = im.size
    scale = min(box_w / w, box_h / h)
    return im.resize((max(1, int(w * scale)), max(1, int(h * scale))), Image.LANCZOS)


def canvas(size=(W, H)) -> tuple[Image.Image, ImageDraw.ImageDraw]:
    im = Image.new("RGBA", (size[0] * S, size[1] * S), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def rr(d, box, r, fill, outline=None, width=2):
    d.rounded_rectangle([int(v * S) for v in box], radius=int(r * S), fill=fill,
                        outline=outline, width=int(width * S))


def el(d, box, fill, outline=None, width=2):
    d.ellipse([int(v * S) for v in box], fill=fill, outline=outline, width=int(width * S))


def finish(im: Image.Image) -> Image.Image:
    return im.resize((im.width // S, im.height // S), Image.LANCZOS)


WHITE = (232, 235, 242, 255)
WHITE_DARK = (203, 208, 220, 255)
LINE = (140, 147, 164, 255)
DARK = (52, 57, 70, 255)
DARKER = (28, 32, 42, 255)
SCREEN = (12, 17, 27, 255)
BTN = (228, 232, 241, 255)


def draw_gamepad() -> Image.Image:
    im, d = canvas()
    # hombros/gatillos tras la carcasa
    rr(d, (18, 40, 98, 84), 14, WHITE_DARK, LINE, 2)
    rr(d, (222, 40, 302, 84), 14, WHITE_DARK, LINE, 2)
    # carcasa de tableta
    rr(d, (8, 52, 312, 176), 34, WHITE, LINE, 3)
    # pantalla
    rr(d, (104, 62, 216, 162), 8, SCREEN, (86, 95, 116, 255), 3)
    rr(d, (112, 70, 182, 74), 2, (40, 52, 74, 255))
    # stick izquierdo
    el(d, (42, 120, 78, 156), WHITE_DARK, LINE, 2)
    el(d, (49, 127, 71, 149), DARK)
    el(d, (56, 134, 64, 142), DARKER)
    # cruceta izquierda
    rr(d, (50, 78, 70, 102), 5, DARK)
    rr(d, (40, 84, 80, 96), 5, DARK)
    # botones derecho
    for cx, cy in ((262, 82), (250, 94), (274, 94), (262, 106)):
        el(d, (cx - 9, cy - 9, cx + 9, cy + 9), BTN, LINE, 2)
        el(d, (cx - 4, cy - 4, cx + 4, cy + 4), WHITE_DARK)
    # stick derecho
    el(d, (242, 120, 278, 156), WHITE_DARK, LINE, 2)
    el(d, (249, 127, 271, 149), DARK)
    el(d, (256, 134, 264, 142), DARKER)
    # inicio y +/- discretos
    el(d, (150, 158, 170, 168), WHITE_DARK, LINE, 1)
    rr(d, (108, 55, 122, 60), 2, WHITE_DARK)
    rr(d, (198, 55, 212, 60), 2, WHITE_DARK)
    return finish(im)


def draw_classic() -> Image.Image:
    im, d = canvas()
    # lobulos superiores
    el(d, (26, 46, 130, 150), WHITE, LINE, 3)
    el(d, (190, 46, 294, 150), WHITE, LINE, 3)
    rr(d, (40, 84, 280, 172), 42, WHITE, LINE, 3)
    # cruceta izquierda
    rr(d, (64, 88, 82, 114), 4, DARK)
    rr(d, (55, 94, 91, 108), 4, DARK)
    # botones A/B/X/Y en rombo
    for (cx, cy, col) in ((258, 86, (86, 196, 120, 255)), (244, 100, (230, 96, 96, 255)),
                          (272, 100, (96, 146, 236, 255)), (258, 114, (240, 200, 86, 255))):
        el(d, (cx - 10, cy - 10, cx + 10, cy + 10), col, LINE, 2)
    # sticks centrales
    for cx in (128, 192):
        el(d, (cx - 17, 128, cx + 17, 162), WHITE_DARK, LINE, 2)
        el(d, (cx - 11, 134, cx + 11, 156), DARK)
        el(d, (cx - 4, 141, cx + 4, 149), DARKER)
    # Select/Start/Home
    rr(d, (140, 94, 154, 100), 3, WHITE_DARK)
    rr(d, (164, 94, 178, 100), 3, WHITE_DARK)
    el(d, (153, 108, 169, 122), WHITE_DARK, LINE, 1)
    return finish(im)


def combine_nunchuk(wiimote: Image.Image) -> Image.Image:
    im, d = canvas()
    # nunchuk dibujado a la derecha
    rr(d, (206, 52, 288, 170), 34, WHITE, LINE, 3)
    rr(d, (214, 60, 280, 96), 22, WHITE_DARK, None, 1)
    el(d, (222, 60, 258, 96), WHITE_DARK, LINE, 2)
    el(d, (229, 67, 251, 89), DARK)
    el(d, (236, 74, 244, 82), DARKER)
    el(d, (252, 118, 270, 134), BTN, LINE, 2)
    el(d, (254, 146, 272, 162), (96, 146, 236, 255), LINE, 2)
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    # mando Wii a la izquierda, mas pequeno
    small = fit(wiimote, 118, 176)
    layer.alpha_composite(small, (10, (H - small.height) // 2))
    layer.alpha_composite(finish(im))
    return layer


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    gamepad = draw_gamepad()
    classic = draw_classic()
    pro = fit(cutout(REFS / "wiiupro-reference.png"), 300, 176)
    wiimote = fit(cutout(REFS / "wiimote-reference.png"), 250, 180)

    def save(name: str, im: Image.Image) -> None:
        layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        layer.alpha_composite(im, ((W - im.width) // 2, (H - im.height) // 2))
        layer.save(OUT / name)
        print(name, layer.size, layer.getbbox())

    save("pad_gamepad.png", gamepad)
    save("pad_classic.png", classic)
    save("pad_pro.png", pro)
    save("pad_wiimote.png", wiimote)
    save("pad_nunchuk.png", combine_nunchuk(wiimote))


if __name__ == "__main__":
    main()
