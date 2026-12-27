#!/usr/bin/env python3
"""Generate the XMB artwork (ICON0, PIC0, PIC1) with Pillow.

Requires: pip install pillow
Run from the repository root:  python tools/gen_xmb.py
"""
from __future__ import annotations

import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "pkgfiles")
FONT_DIR = os.path.join(ROOT, "data")


def font(weight: int, size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(os.path.join(FONT_DIR, f"font_{weight}.ttf"), size)


def lerp(a: tuple[int, int, int], b: tuple[int, int, int], t: float) -> tuple[int, int, int]:
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def gradient(size: tuple[int, int], top: tuple[int, int, int], bottom: tuple[int, int, int]) -> Image.Image:
    w, h = size
    img = Image.new("RGB", size)
    px = img.load()
    for y in range(h):
        c = lerp(top, bottom, y / max(1, h - 1))
        for x in range(w):
            px[x, y] = c
    return img


def add_glow(base: Image.Image, center: tuple[int, int], radius: int, color: tuple[int, int, int], alpha: int) -> None:
    w, h = base.size
    glow = Image.new("RGBA", base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(glow)
    cx, cy = center
    d.ellipse((cx - radius, cy - radius, cx + radius, cy + radius), fill=color + (alpha,))
    glow = glow.filter(ImageFilter.GaussianBlur(radius // 2))
    base.alpha_composite(glow)


def draw_cloud(d: ImageDraw.ImageDraw, cx: float, cy: float, s: float, fill: tuple[int, int, int, int]) -> None:
    """A compact cloud silhouette, scaled by s (roughly half-width)."""
    d.ellipse((cx - s * 0.95, cy - s * 0.22, cx - s * 0.02, cy + s * 0.72), fill=fill)
    d.ellipse((cx - s * 0.52, cy - s * 0.62, cx + s * 0.28, cy + s * 0.36), fill=fill)
    d.ellipse((cx - s * 0.12, cy - s * 0.86, cx + s * 0.66, cy + s * 0.10), fill=fill)
    d.ellipse((cx + s * 0.02, cy - s * 0.32, cx + s * 0.96, cy + s * 0.72), fill=fill)
    d.rounded_rectangle((cx - s * 0.84, cy + s * 0.08, cx + s * 0.84, cy + s * 0.72), radius=s * 0.3, fill=fill)


def draw_logo_tile(img: Image.Image, x: int, y: int, size: int) -> None:
    """Rounded square gradient tile with a white cloud and a play triangle."""
    s = size
    tile = Image.new("RGBA", (s * 2, s * 2), (0, 0, 0, 0))
    # vertical gradient inside a rounded mask
    grad = gradient((s, s), (47, 140, 255), (12, 82, 255)).convert("RGBA")
    mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, s - 1, s - 1), radius=int(s * 0.27), fill=255)
    tile.paste(grad, (0, 0), mask)
    d = ImageDraw.Draw(tile)
    draw_cloud(d, s / 2, s / 2 + s * 0.02, s * 0.27, (255, 255, 255, 255))
    # play triangle in the accent blue
    tri = [(s * 0.45, s * 0.38), (s * 0.45, s * 0.62), (s * 0.64, s * 0.50)]
    ImageDraw.Draw(tile).polygon(tri, fill=(10, 78, 232, 255))
    tile = tile.resize((s, s), Image.LANCZOS)
    img.alpha_composite(tile, (x, y))


def draw_pill(d: ImageDraw.ImageDraw, x: int, y: int, text: str, fnt: ImageFont.FreeTypeFont, color, fill, pad_x=18, pad_y=9):
    bbox = d.textbbox((0, 0), text, font=fnt)
    w = bbox[2] - bbox[0] + pad_x * 2
    h = bbox[3] - bbox[1] + pad_y * 2
    d.rounded_rectangle((x, y, x + w, y + h), radius=h // 2, fill=fill)
    d.text((x + pad_x - bbox[0], y + pad_y - bbox[1]), text, font=fnt, fill=color)
    return w, h


def artwork(w: int, h: int, icon_only: bool = False) -> Image.Image:
    """Render the XMB artwork at 2x and downsample for clean edges."""
    S = 2
    W, H = w * S, h * S
    img = gradient((W, H), (7, 11, 24), (11, 17, 40)).convert("RGBA")

    add_glow(img, (int(W * 0.16), int(H * 0.12)), int(H * 0.55), (38, 118, 255), 95)
    add_glow(img, (int(W * 0.86), int(H * 0.90)), int(H * 0.55), (255, 62, 100), 60)
    add_glow(img, (int(W * 0.62), int(H * 0.08)), int(H * 0.30), (86, 210, 255), 30)

    d = ImageDraw.Draw(img, "RGBA")

    # subtle grid
    step = int(H / 12)
    for x in range(0, W, step):
        d.line((x, 0, x, H), fill=(255, 255, 255, 8), width=S)
    for y in range(0, H, step):
        d.line((0, y, W, y), fill=(255, 255, 255, 8), width=S)

    if icon_only:
        # ICON0: compact tile + wordmark, readable at 320x176
        tile = int(H * 0.40)
        tx = int(W * 0.07)
        draw_logo_tile(img, tx, (H - tile) // 2, tile)
        x = tx + tile + int(W * 0.045)
        f1 = font(800, int(H * 0.20))
        f2 = font(600, int(H * 0.070))
        d.text((x, int(H * 0.27)), "PS CLOUD", font=f1, fill=(247, 249, 255, 255))
        d.text((x + 2, int(H * 0.53)), "VK CLOUD  •  ИГРОМИР", font=f2, fill=(158, 190, 255, 235))
        # two accent bars
        bw = int(W * 0.15)
        by = int(H * 0.75)
        d.rounded_rectangle((x + 2, by, x + 2 + bw, by + int(H * 0.028)), radius=int(H * 0.014), fill=(47, 140, 255, 255))
        d.rounded_rectangle((x + 2 + bw + int(W * 0.012), by, x + 2 + bw * 2 + int(W * 0.012), by + int(H * 0.028)), radius=int(H * 0.014), fill=(255, 75, 90, 255))
    else:
        # PIC0 / PIC1: big splash art
        tile = int(H * 0.30)
        tx = int(W * 0.085)
        ty = int(H * 0.17)
        draw_logo_tile(img, tx, ty, tile)

        # thin decorative arcs
        d.arc((int(W * 0.62), int(H * 0.02), int(W * 0.62) + int(H * 0.9), int(H * 0.02) + int(H * 0.9)), 150, 300,
              fill=(90, 160, 255, 45), width=S * 2)
        d.arc((int(W * 0.55), int(H * 0.14), int(W * 0.55) + int(H * 0.8), int(H * 0.14) + int(H * 0.8)), 160, 285,
              fill=(255, 90, 120, 35), width=S * 2)

        x = tx + tile + int(W * 0.035)
        f_small = font(700, int(H * 0.032))
        f_title = font(800, int(H * 0.15))
        f_sub = font(500, int(H * 0.046))
        d.text((x, int(H * 0.20)), "ОБЛАЧНЫЕ СЕРВИСЫ НА PLAYSTATION 3", font=f_small, fill=(122, 178, 255, 245))
        d.text((x, int(H * 0.27)), "PS CLOUD", font=f_title, fill=(247, 249, 255, 255))
        d.text((x + int(W * 0.004), int(H * 0.46)), "VK Cloud Gaming  •  Яндекс Игромир", font=f_sub, fill=(190, 202, 228, 245))

        # service chips
        cy = int(H * 0.61)
        f_chip = font(600, int(H * 0.036))
        w1, h1 = draw_pill(d, x, cy, "VK PLAY CLOUD", f_chip, (255, 255, 255, 255), (20, 112, 255, 255), int(W * 0.014), int(H * 0.017))
        draw_pill(d, x + w1 + int(W * 0.012), cy, "ЯНДЕКС ИГРОМИР", f_chip, (255, 255, 255, 255), (240, 62, 74, 255), int(W * 0.014), int(H * 0.017))

        f_foot = font(500, int(H * 0.028))
        d.text((int(W * 0.085), int(H * 0.86)), "Неофициальный homebrew-лаунчер  •  PS3  •  webMAN MOD", font=f_foot, fill=(124, 136, 166, 235))

        # two small gamepad-ish blocks on the right, blurred for depth
        for i, (col, yy) in enumerate((((38, 118, 255), 0.30), ((255, 74, 92), 0.54))):
            bx = int(W * (0.79 - i * 0.035))
            by = int(H * yy)
            bw = int(W * 0.13)
            bh = int(H * 0.16)
            d.rounded_rectangle((bx, by, bx + bw, by + bh), radius=int(H * 0.035), fill=col + (38,), outline=(255, 255, 255, 45), width=S * 2)
            d.ellipse((bx + bw * 0.18, by + bh * 0.28, bx + bw * 0.18 + bh * 0.42, by + bh * 0.28 + bh * 0.42), fill=(255, 255, 255, 70))
            d.rounded_rectangle((bx + bw * 0.58, by + bh * 0.42, bx + bw * 0.82, by + bh * 0.52), radius=int(bh * 0.05), fill=(255, 255, 255, 70))
            d.rounded_rectangle((bx + bw * 0.65, by + bh * 0.35, bx + bw * 0.75, by + bh * 0.59), radius=int(bh * 0.05), fill=(255, 255, 255, 70))

    img = img.resize((w, h), Image.LANCZOS).convert("RGB")
    return img


def main() -> None:
    os.makedirs(OUT, exist_ok=True)
    specs = [
        ("ICON0.PNG", 320, 176, True),
        ("PIC0.PNG", 1280, 720, False),
        ("PIC1.PNG", 1920, 1080, False),
    ]
    for name, w, h, icon_only in specs:
        path = os.path.join(OUT, name)
        artwork(w, h, icon_only).save(path, "PNG", optimize=True)
        print("wrote", path, w, "x", h)


if __name__ == "__main__":
    main()
