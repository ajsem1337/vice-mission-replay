# Makes the small pictures of the menu in the folder ui, at twice the size of a 1080p screen. Needs Pillow.
# render SHOT.txt OUT.png [BACKGROUND]: draws what fakehost.cpp wrote in build\fake, to look at a page without the game.
import os, sys
from PIL import Image, ImageChops, ImageDraw, ImageFont, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
UI = os.path.join(HERE, 'ui')
PINK, CYAN, GLASS, DARK = (255, 61, 139), (25, 180, 216), (28, 22, 30), (18, 15, 20)
S, AA = 2, 4


def mask(w, h, r, corners=(1, 1, 1, 1)):  # corners: top left, top right, bottom right, bottom left
    m = Image.new('L', (w * S * AA, h * S * AA))
    ImageDraw.Draw(m).rounded_rectangle([0, 0, m.width - 1, m.height - 1], r * S * AA, 255, corners=tuple(map(bool, corners)))
    return m.resize((w * S, h * S), Image.LANCZOS)


def across(w, h, stops):  # a gradient from left to right
    line = Image.new('RGB', (w * S, 1))
    for x in range(w * S):
        t = x / (w * S - 1) * (len(stops) - 1)
        i = min(int(t), len(stops) - 2)
        line.putpixel((x, 0), tuple(round(a + (b - a) * (t - i)) for a, b in zip(stops[i], stops[i + 1])))
    return line.resize((w * S, h * S))


def save(name, color, alpha):
    img = color.convert('RGBA')
    img.putalpha(alpha)
    img.save(os.path.join(UI, name + '.png'), optimize=True)


def plain(name, w, h, r, rgb, a, corners=(1, 1, 1, 1), edge=None):
    m = mask(w, h, r, corners)
    img = Image.new('RGB', m.size, rgb)
    alpha = m.point(lambda v: round(v * a))
    if edge:  # a line of one pixel of a 1080p screen
        inner = Image.new('L', m.size)
        inner.paste(mask(w - 1, h - 1, r - 0.5, corners).resize((w * S - 2 * S, h * S - 2 * S)), (S, S))
        ring = ImageChops.subtract(m, inner)
        img.paste(edge[0], mask=ring.point(lambda v: round(v * edge[1])))
        alpha = ImageChops.lighter(alpha, ring.point(lambda v: round(v * max(a, edge[1]))))
    save(name, img, alpha)


def make():
    plain('row', 580, 52, 9, DARK, 0.72)
    save('row_on', across(580, 52, [PINK, CYAN]), mask(580, 52, 9))
    save('pill', across(112, 28, [PINK, CYAN]), mask(112, 28, 6))
    save('dot', across(34, 34, [PINK, CYAN]), mask(34, 34, 17))
    plain('panel', 1440, 620, 16, GLASS, 0.85, (0, 1, 1, 1), ((255, 255, 255), 0.14))
    plain('card_top', 520, 40, 12, GLASS, 0.9, edge=((255, 255, 255), 0.14))
    card = Image.open(os.path.join(UI, 'card_top.png'))
    card.crop((0, 0, card.width, 14 * S)).save(os.path.join(UI, 'card_top.png'))
    card.crop((0, card.height - 14 * S, card.width, card.height)).save(os.path.join(UI, 'card_end.png'))
    save('bar', across(64, 6, [PINK, CYAN]).rotate(-90, expand=True), mask(6, 64, 3))
    plain('tabs', 914, 76, 14, GLASS, 0.62, (1, 1, 0, 0))
    plain('tabs_one', 244, 76, 14, GLASS, 0.62, (1, 1, 0, 0))
    plain('key', 64, 40, 5, (255, 255, 255), 0.24)
    plain('field', 580, 60, 9, (0, 0, 0), 0.5, edge=(PINK, 1))
    tab = across(128, 76, [PINK, CYAN, PINK])
    tab.paste(PINK, (0, 0, tab.width, 70 * S))
    fade = Image.new('L', tab.size, 255)
    for y in range(70 * S):
        fade.paste(round(255 * (0.03 + 0.39 * y / (70 * S))), (0, y, tab.width, y + 1))
    save('tab_on', tab, fade)


def render(shot, out, back=None):
    W, H = 1920, 1080
    img = ImageOps.fit(Image.open(back).convert('RGBA'), (W, H)) if back else Image.new('RGBA', (W, H), (70, 84, 98, 255))
    files = {}
    rgba = lambda c: tuple(int(c[i:i + 2], 16) for i in (0, 2, 4, 6))
    for line in open(shot, encoding='utf8'):
        p = line.rstrip('\n').split('\t')
        if p[0] == 'N':
            files[p[1]] = p[2]
            continue
        layer = Image.new('RGBA', img.size)
        if p[0] == 'R':
            x, y, w, h = (float(v) for v in p[1:5])
            layer.paste(rgba(p[5]), (round(x * W), round(y * H), round((x + w) * W), round((y + h) * H)))
        elif p[0] == 'I':
            x, y, w, h, a = (float(v) for v in p[2:7])
            pic = Image.open(files['i' + p[1]]).convert('RGBA').resize((max(1, round(w * W)), max(1, round(h * H))), Image.BILINEAR)
            pic.putalpha(pic.getchannel('A').point(lambda v: round(v * a)))
            layer.paste(pic, (round(x * W), round(y * H)))
        elif p[0] == 'T':  # x, y, size, align, color, font, text
            px = float(p[3]) * H
            own = files.get('f' + p[6])
            text = p[7] if len(p) > 7 else ''
            font = ImageFont.truetype(own or ('seguisym.ttf' if '\u2605' in text or '\u25cf' in text else 'seguisb.ttf'), round(px))
            d = ImageDraw.Draw(layer)
            d.text((float(p[1]) * W - d.textlength(text, font=font) * int(p[4]) / 2, float(p[2]) * H), text, font=font, fill=rgba(p[5]))
        img = Image.alpha_composite(img, layer)
    img.convert('RGB').save(out)


if __name__ == '__main__':
    render(*sys.argv[2:]) if sys.argv[1:2] == ['render'] else make()
