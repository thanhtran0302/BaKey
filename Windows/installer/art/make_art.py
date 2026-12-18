#!/usr/bin/env python3
"""Draws the BaKey installer's page backgrounds (Windows/installer/art/*.png).

The installer (Inno Setup 7, ../BaKey.iss) paints one of these images behind each page with WizardSetBackImage and puts
its translated text on top as transparent labels. So the images hold only what needs no translation: the logo and
wordmark, the step bar, the cards, the icons, the keycaps and the progress track. Every position is in design units of a
646 x 540 window (the wizard's client area at 100 % DPI, WizardSizePercent=130,150); the [Code] section of BaKey.iss uses
the same numbers, so change both together.

    python3 Windows/installer/art/make_art.py      (needs Pillow; uses Inter if installed, else DejaVu Sans)

Writes <page>-<theme>-<scale>.png for page in welcome, inner, installing, finished; theme light/dark; scale 100/150/200,
and logo-58/97/124.png.
"""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
DW, DH = 646, 540          # design units (= pixels at 100 % DPI)
SS = 3                     # supersampling for smooth edges

# Brand colors (design/BRAND.md) and the app's own window palette (Windows/App/Settings.cpp)
THEMES = {
    "light": dict(bg=(255, 255, 255), card=(247, 247, 249), line=(228, 228, 232), ink=(17, 19, 24), muted=(91, 100, 114),
                  brand=(79, 70, 229), tint=(232, 233, 252), off=(232, 232, 236), key=(255, 255, 255), keyedge=(206, 208, 216),
                  footer=(250, 250, 251), taskbar=(238, 238, 242)),
    "dark": dict(bg=(32, 32, 34), card=(44, 44, 47), line=(58, 58, 62), ink=(245, 245, 247), muted=(176, 180, 190),
                 brand=(140, 135, 255), tint=(52, 51, 72), off=(58, 58, 62), key=(58, 58, 62), keyedge=(84, 84, 90),
                 footer=(38, 38, 40), taskbar=(28, 28, 30)),
}

# Layout (design units). Mirrored in BaKey.iss [Code]: keep in sync.
M = 28                                  # side margin
LOGO = (28, 22, 44)                     # x, y, size
STEP_Y, STEP_H, STEP_GAP = 86, 4, 8     # step bar
FOOTER_Y = 476                          # line above the buttons
WELCOME_CARD = (28, 210, 618, 352)      # three rows of 42 from y=220
WELCOME_ROWS = [220, 262, 304]
INSTALL_KEYS_Y = 216                    # VI / EN / FR keycaps
TRACK = (28, 330, 618, 336)             # progress track
FINISH_CARD = (28, 204, 618, 352)       # two rows of 74
FINISH_ROWS = [204, 278]


def font(weight, px):
    names = {"bold": ["Inter-Bold.otf", "DejaVuSans-Bold.ttf"], "semibold": ["Inter-SemiBold.otf", "DejaVuSans-Bold.ttf"],
             "regular": ["Inter-Regular.otf", "DejaVuSans.ttf"], "medium": ["Inter-Medium.otf", "DejaVuSans.ttf"]}[weight]
    for n in names:
        for d in ["/usr/share/fonts/opentype/inter", "/usr/share/fonts/truetype/dejavu", os.path.expanduser("~/.fonts"),
                  "C:/Windows/Fonts"]:
            p = os.path.join(d, n)
            if os.path.exists(p):
                return ImageFont.truetype(p, px)
    return ImageFont.load_default()


class Canvas:
    def __init__(self, theme, scale):
        self.c = THEMES[theme]
        self.k = scale * SS
        self.img = Image.new("RGB", (round(DW * self.k), round(DH * self.k)), self.c["bg"])
        self.d = ImageDraw.Draw(self.img)

    def u(self, v):
        return round(v * self.k)

    def box(self, x0, y0, x1, y1):
        return [self.u(x0), self.u(y0), self.u(x1) - 1, self.u(y1) - 1]

    def rrect(self, x0, y0, x1, y1, r, fill, outline=None, width=1):
        self.d.rounded_rectangle(self.box(x0, y0, x1, y1), radius=self.u(r), fill=fill,
                                 outline=outline, width=self.u(width) if outline else 0)

    def line(self, x0, y0, x1, y1, color, width=1):
        self.d.rectangle(self.box(x0, y0, x1, y0 + width) if y0 == y1 else self.box(x0, y0, x0 + width, y1), fill=color)

    def text(self, x, y, s, weight, px, color, anchor="la"):
        self.d.text((self.u(x), self.u(y)), s, font=font(weight, self.u(px)), fill=color, anchor=anchor)

    def text_width(self, s, weight, px):
        return self.d.textlength(s, font=font(weight, self.u(px))) / self.k

    def keycap(self, x, y, w, h, label, px=15):
        c = self.c
        self.rrect(x, y + 2, x + w, y + h + 2, 7, c["keyedge"])               # the key's lower edge
        self.rrect(x, y, x + w, y + h, 7, c["key"], outline=c["keyedge"])
        self.text(x + w / 2, y + h / 2, label, "semibold", px, c["ink"], anchor="mm")

    def finish(self, scale):
        return self.img.resize((round(DW * scale), round(DH * scale)), Image.LANCZOS)


def chrome(cv, step):
    """Header (logo, wordmark, tagline), step bar with `step` (1-3) current, footer line."""
    c = cv.c
    x, y, s = LOGO
    # logo: pasted after downscaling (see paste_logo)
    cv.text(84, 22, "Ba", "bold", 22, c["ink"])
    cv.text(84 + cv.text_width("Ba", "bold", 22), 22, "Key", "bold", 22, c["brand"])
    cv.text(84, 51, "Français · English · Tiếng Việt", "regular", 12, c["muted"])
    seg = (DW - 2 * M - 2 * STEP_GAP) / 3
    for i in range(3):
        x0 = M + i * (seg + STEP_GAP)
        cv.rrect(x0, STEP_Y, x0 + seg, STEP_Y + STEP_H, 2, c["brand"] if i < step else c["off"])
    cv.d.rectangle(cv.box(0, FOOTER_Y, DW, DH), fill=c["footer"])
    cv.line(0, FOOTER_Y, DW, FOOTER_Y, c["line"])


def icon_tile(cv, x, y, kind):
    """32 x 32 tinted tile with a small brand-colored glyph."""
    c = cv.c
    cv.rrect(x, y, x + 32, y + 32, 8, c["tint"])
    b = c["brand"]
    if kind == "lang":        # "ê": Vietnamese letters, English and French words
        cv.text(x + 16, y + 16, "Aê", "bold", 13, b, anchor="mm")
    elif kind == "switch":    # two arrows going opposite ways
        w = 1.7
        cv.line(x + 9, y + 12, x + 23, y + 12, b, w); cv.line(x + 9, y + 20, x + 23, y + 20, b, w)
        d = cv.d
        d.polygon([(cv.u(x + 24), cv.u(y + 12.8)), (cv.u(x + 20), cv.u(y + 9)), (cv.u(x + 20), cv.u(y + 16.6))], fill=b)
        d.polygon([(cv.u(x + 8), cv.u(y + 20.8)), (cv.u(x + 12), cv.u(y + 17)), (cv.u(x + 12), cv.u(y + 24.6))], fill=b)
    elif kind == "update":    # circular arrow
        d = cv.d
        r = 7.5
        d.arc([cv.u(x + 16 - r), cv.u(y + 16 - r), cv.u(x + 16 + r), cv.u(y + 16 + r)], start=-60, end=230, fill=b, width=cv.u(1.9))
        ax, ay = x + 16 + r * 0.5, y + 16 - r * 0.866
        d.polygon([(cv.u(ax + 4.2), cv.u(ay - 1.2)), (cv.u(ax - 1.4), cv.u(ay - 3.8)), (cv.u(ax + 0.6), cv.u(ay + 3.4))], fill=b)


def welcome(cv):
    c = cv.c
    chrome(cv, 1)
    x0, y0, x1, y1 = WELCOME_CARD
    cv.rrect(x0, y0, x1, y1, 8, c["card"], outline=c["line"])
    for y, kind in zip(WELCOME_ROWS, ["lang", "switch", "update"]):
        icon_tile(cv, 44, y + 1, kind)


def inner(cv):
    chrome(cv, 2)


def installing(cv):
    c = cv.c
    chrome(cv, 2)
    # three keycaps, the middle one "lit": the three languages BaKey types
    w, h, gap = 64, 52, 18
    x = (DW - (3 * w + 2 * gap)) / 2
    for i, lab in enumerate(["VI", "EN", "FR"]):
        kx = x + i * (w + gap)
        if i == 0:
            cv.rrect(kx, INSTALL_KEYS_Y + 2, kx + w, INSTALL_KEYS_Y + h + 2, 9, tuple(max(0, v - 40) for v in c["brand"]))
            cv.rrect(kx, INSTALL_KEYS_Y, kx + w, INSTALL_KEYS_Y + h, 9, c["brand"])
            cv.text(kx + w / 2, INSTALL_KEYS_Y + h / 2, lab, "bold", 18, (255, 255, 255), anchor="mm")
        else:
            cv.keycap(kx, INSTALL_KEYS_Y, w, h, lab, 18)
    x0, y0, x1, y1 = TRACK
    cv.rrect(x0, y0, x1, y1, 3, c["off"])


def finished(cv):
    c = cv.c
    chrome(cv, 3)
    x0, y0, x1, y1 = FINISH_CARD
    cv.rrect(x0, y0, x1, y1, 8, c["card"], outline=c["line"])
    cv.line(x0 + 1, FINISH_ROWS[1], x1 - 1, FINISH_ROWS[1], c["line"])
    # row 1: Alt + Z keycaps
    ky = FINISH_ROWS[0] + 20
    cv.keycap(44, ky, 50, 32, "Alt", 13)
    cv.text(104, ky + 16, "+", "semibold", 15, c["muted"], anchor="mm")
    cv.keycap(114, ky, 34, 32, "Z", 14)
    # row 2: the notification area, BaKey's "VI" key next to the clock
    ty = FINISH_ROWS[1] + 19
    cv.rrect(44, ty, 150, ty + 36, 7, c["taskbar"], outline=c["line"])
    cv.text(58, ty + 18, "^", "semibold", 12, c["muted"], anchor="mm")
    cv.rrect(70, ty + 8, 90, ty + 28, 5, c["brand"])
    cv.text(80, ty + 18.5, "VI", "bold", 9, (255, 255, 255), anchor="mm")
    cv.text(98, ty + 11, "12:48", "medium", 9.5, c["ink"])
    cv.text(98, ty + 22, "18/12", "regular", 8.5, c["muted"])
    # highlight ring around the VI icon
    cv.d.rounded_rectangle(cv.box(67, ty + 5, 93, ty + 31), radius=cv.u(7), outline=c["brand"], width=cv.u(1.3))


def paste_logo(img, scale):
    src = Image.open(os.path.join(ROOT, "design", "BaKey-1024.png")).convert("RGBA")
    x, y, s = LOGO
    logo = src.resize((round(s * scale), round(s * scale)), Image.LANCZOS)
    img.paste(logo, (round(x * scale), round(y * scale)), logo)


def logos():
    """WizardSmallImageFile: the logo in the Uninstall window's header, at 100 / 150 / 200 % DPI."""
    src = Image.open(os.path.join(ROOT, "design", "BaKey-1024.png")).convert("RGBA")
    for n in (58, 97, 124):
        src.resize((n, n), Image.LANCZOS).save(os.path.join(HERE, f"logo-{n}.png"))


def main():
    logos()
    pages = {"welcome": welcome, "inner": inner, "installing": installing, "finished": finished}
    for theme in THEMES:
        for name, draw in pages.items():
            for pct in (100, 150, 200):
                scale = pct / 100
                cv = Canvas(theme, scale)
                draw(cv)
                img = cv.finish(scale)
                paste_logo(img, scale)
                out = os.path.join(HERE, f"{name}-{theme}-{pct}.png")
                img.convert("RGB").quantize(colors=256, method=Image.MEDIANCUT, dither=Image.NONE).save(out)
                print(out, img.size, os.path.getsize(out))


if __name__ == "__main__":
    main()
