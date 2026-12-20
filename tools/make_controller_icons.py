"""CTRL-IMG-1: ilustraciones de mandos para las tarjetas de Controles.

Las cinco ilustraciones salen de las fotos de referencia aportadas por el
usuario (assets/references/*.png), ya recortadas con fondo transparente.
Se normaliza el alfa (cercano a opaco -> opaco), se recorta al contenido y se
escala con LANCZOS para encajar centrado en un lienzo 320x200 RGBA.

Genera assets/controles/pad_<tipo>.png (320x200 RGBA).
Uso: python tools/make_controller_icons.py
"""
from __future__ import annotations

from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
REFS = ROOT / "assets" / "references"
OUT = ROOT / "assets" / "controles"
W, H = 320, 200

# tipo -> (referencia, caja maxima dentro del lienzo)
ICONS = {
    "gamepad": ("gamepad-reference.png", 308, 190),
    "pro": ("wiiupro-reference.png", 290, 184),
    "classic": ("classic-reference.png", 290, 184),
    "wiimote": ("wiimote-reference.png", 250, 186),
    "nunchuk": ("nunchuk-reference.png", 290, 186),
}


def cutout(path: Path) -> Image.Image:
    """Carga la referencia RGBA, normaliza el alfa y recorta al contenido."""
    im = Image.open(path).convert("RGBA")
    alpha = im.getchannel("A")
    # El GamePad venia con alfa 254 en todo el mando: dejar opaco lo casi opaco
    # y transparente lo casi transparente.
    alpha = alpha.point(lambda v: 255 if v >= 250 else (0 if v <= 2 else v))
    im.putalpha(alpha)
    bbox = alpha.getbbox()
    if bbox:
        im = im.crop(bbox)
    return im


def fit(im: Image.Image, box_w: int, box_h: int) -> Image.Image:
    w, h = im.size
    scale = min(box_w / w, box_h / h)
    return im.resize((max(1, round(w * scale)), max(1, round(h * scale))), Image.LANCZOS)


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    for kind, (ref_name, box_w, box_h) in ICONS.items():
        cut = cutout(REFS / ref_name)
        icon = fit(cut, box_w, box_h)
        layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        layer.alpha_composite(icon, ((W - icon.width) // 2, (H - icon.height) // 2))
        layer.save(OUT / f"pad_{kind}.png")
        print(f"pad_{kind}.png from {ref_name}: {icon.size}")


if __name__ == "__main__":
    main()
