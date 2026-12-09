#!/usr/bin/env python3
"""Generates the app icon, launch image and repository icon (PIL). Output is committed."""
import sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter

def font(size, bold=True):
    for name in ("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf", "LiberationSans-Bold.ttf"):
        for d in ("/usr/share/fonts/truetype/dejavu/", "/usr/share/fonts/truetype/liberation/"):
            try:
                return ImageFont.truetype(d + name, size)
            except OSError:
                pass
    return ImageFont.load_default()

def vgrad(w, h, top, bottom):
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    for y in range(h):
        t = y / max(1, h - 1)
        d.line([(0, y), (w, y)], fill=tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)))
    return im

def icon(size):
    S = 512
    im = vgrad(S, S, (238, 238, 242), (150, 152, 158))          # brushed silver
    d = ImageDraw.Draw(im)
    for y in range(0, S, 3):
        d.line([(0, y), (S, y)], fill=(255, 255, 255) if y % 9 == 0 else (200, 200, 205), width=1)
    im = Image.blend(im, vgrad(S, S, (236, 236, 240), (140, 142, 148)), 0.75)
    d = ImageDraw.Draw(im)
    # black LCD
    lcd = (46, 46, S - 46, 300)
    d.rounded_rectangle(lcd, radius=34, fill=(12, 14, 18), outline=(40, 40, 44), width=6)
    d.text((S // 2, 142), "FM", font=font(150), fill=(200, 232, 255), anchor="mm")
    # tuning scale with red needle
    for i in range(17):
        x = 86 + i * (S - 172) / 16
        h = 34 if i % 4 == 0 else 18
        d.line([(x, 268 - h), (x, 268)], fill=(170, 190, 210), width=5)
    d.line([(318, 210), (318, 282)], fill=(240, 40, 30), width=9)
    # click wheel
    cx, cy, R = S // 2, 410, 92
    d.ellipse((cx - R, cy - R, cx + R, cy + R), fill=(228, 228, 232), outline=(90, 90, 96), width=6)
    d.ellipse((cx - 34, cy - 34, cx + 34, cy + 34), fill=(246, 246, 248), outline=(120, 120, 126), width=4)
    im = im.filter(ImageFilter.SMOOTH)
    return im.resize((size, size), Image.LANCZOS)

def launch():
    W, H = 320, 480
    im = vgrad(W, H, (40, 40, 42), (6, 6, 8))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, W, 20), fill=(0, 0, 0))                    # status bar area
    hb = vgrad(W, 44, (237, 237, 237), (158, 158, 158))
    im.paste(hb, (0, 20))
    d.text((W // 2, 42), "Radio", font=font(19), fill=(38, 38, 43), anchor="mm")
    d.rounded_rectangle((8, 72, 312, 238), radius=12, fill=(150, 150, 154))
    d.rounded_rectangle((13, 77, 307, 233), radius=9, fill=(10, 12, 16))
    d.rounded_rectangle((8, 246, 312, 290), radius=6, fill=(20, 20, 24), outline=(140, 140, 148))
    d.ellipse((72, 300, 248, 476), fill=(205, 205, 210), outline=(80, 80, 84), width=2)
    d.ellipse((128, 356, 192, 420), fill=(236, 236, 240), outline=(115, 115, 120))
    return im

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "Resources"
    icon(57).save(f"{out}/Icon.png")
    icon(29).save(f"{out}/Icon-Small.png")
    launch().save(f"{out}/Default.png")
    icon(64).save("site/CydiaIcon.png")
    icon(256).save("site/icon-256.png")
    print("art generated")
