"""Draw native resolution input layers for the 1254px hyw canvas."""
import json
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFont

ART = Path(__file__).parent / 'art'
INK, EDGE, BASE, LIGHT = '#21172d', '#c69bdb', '#392d45', '#eed5ff'
PINK = '#b85e91'
FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'


def label(draw: ImageDraw.ImageDraw, x: int, y: int, text: str, size: int, active: bool) -> None:
    """Center by visible glyph bounds."""
    font = ImageFont.truetype(FONT, size)
    l, t, r, b = font.getbbox(text)
    draw.text((x-(l+r)/2, y-(t+b)/2), text, font=font, fill='white' if active else LIGHT)


def keyboard(active: str) -> Image.Image:
    """Render the three rows on a common surface."""
    im = Image.new('RGBA', (1100, 516))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((2, 2, 1097, 513), 82, INK)
    box = (14, 14, 1085, 501)
    d.rounded_rectangle(box, 70, BASE)
    rows = [('Tab Q W E R', [14, 310, 504, 698, 892, 1085]),
            ('Shift A S D F', [14, 310, 504, 698, 892, 1085]),
            ('Ctrl Alt Space', [14, 310, 504, 1085])]
    for i, (names, edges) in enumerate(rows):
        y = 14 + i*163
        for key, left, right in zip(names.split(), edges, edges[1:]):
            if key == active:
                d.rectangle((left, y, right, y+163), PINK)
            if left > 14:
                d.line((left, y, left, y+163), EDGE, 6)
            label(d, (left+right)//2, y+81, 'SPACE' if key=='Space' else key,
                  111 if len(key)==1 else 80 if key!='Alt' else 76, key==active)
        if i:
            d.line((14, y, 1085, y), EDGE, 6)
    mask = Image.new('L', im.size)
    ImageDraw.Draw(mask).rounded_rectangle(box, 70, 255)
    shell = Image.new('RGBA', im.size)
    ImageDraw.Draw(shell).rounded_rectangle((2, 2, 1097, 513), 82, INK)
    shell.paste(im, mask=mask)
    ImageDraw.Draw(shell).rounded_rectangle(box, 70, outline=EDGE, width=12)
    return shell


def mouse(active: str) -> Image.Image:
    """Keep the wheel and palm unchanged when buttons light up."""
    im = Image.new('RGBA', (378, 562))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((2, 2, 375, 559), 168, INK)
    box = (14, 14, 363, 547)
    d.rounded_rectangle(box, 156, BASE)
    for key, x in [('MouseLeft', 14), ('MouseRight', 189)]:
        if key == active:
            mask = Image.new('L', im.size)
            ImageDraw.Draw(mask).rounded_rectangle(box, 156, 255)
            im.paste(PINK, (x, 14, x+175, 258), mask.crop((x, 14, x+175, 258)))
        label(d, x+86, 157, key[5], 98, active==key)
    d.line((14, 258, 363, 258), EDGE, 7)
    d.line((189, 14, 189, 258), EDGE, 7)
    d.rounded_rectangle(box, 156, outline=EDGE, width=12)
    d.rounded_rectangle((159, 92, 219, 212), 28, INK, EDGE, 5)
    for x in range(174, 211, 10):
        d.line((x, 117, x, 187), '#554266', 4)
    return im


def main() -> None:
    """Crop registered transparent overlays and record model-space rectangles."""
    layers = []
    for render, angle, cx, cy, keys in [
        (keyboard, 6, 380, 1074, 'Tab Q W E R Shift A S D F Ctrl Alt Space'),
        (mouse, -17, 948, 995, 'MouseLeft MouseRight')]:
        idle = render('')
        for key in ['', *keys.split()]:
            im = render(key)
            if key:
                # Only replace the active cell, never cover another pressed key.
                mask = ImageChops.difference(im, idle).convert('RGB').convert('L').point(lambda x: 255 if x else 0)
                im.putalpha(mask)
            im = im.rotate(angle, Image.Resampling.BICUBIC, expand=True)
            l, t, r, b = im.getbbox()
            l, t, r, b = l//2*2, t//2*2, (r+1)//2*2, (b+1)//2*2
            name = (key or render.__name__)+'.png'
            im.crop((l,t,r,b)).save(ART/name)
            layers.append(dict(file=name, param='ParamKey'+key if key else None,
                               x=cx-im.width//4+l//2, y=cy-im.height//4+t//2,
                               w=(r-l)//2, h=(b-t)//2))
    (ART/'layers.json').write_text(json.dumps(layers, indent=2)+'\n')


if __name__ == '__main__':
    main()
