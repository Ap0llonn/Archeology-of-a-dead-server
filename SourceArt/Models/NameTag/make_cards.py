"""Prints the insert card of every desk nameplate: T_NameTag_<Name>.png, 2048x512 (the card is 4:1).

    python3 SourceArt/Models/NameTag/make_cards.py

Needs Pillow. The fonts are Inter (SIL Open Font License, see OFL.txt), kept next to this file.
To add an employee, add a row to STAFF, run this, then import_ue.py and place_ue.py.
"""
import os

try:
    from PIL import Image, ImageDraw, ImageFilter, ImageFont
except ImportError:     # Unreal's Python has no Pillow; import_ue.py and place_ue.py only read STAFF
    pass

HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 2048, 512

# Name: (role, station). The station is the ComputerId of the screen on that desk (Computer.<station>).
STAFF = {
    'Dan': ('Senior Systems Administrator', 'Dan'),
    'Dave': ('Systems Administrator', 'Dave'),
    'Alex': ('Developer, Project Lift', 'Alex'),
    'Ludovick': ('Database Administrator', 'Ludovick'),
    'Jeremy': ('Network & Security', 'Jeremy'),
    'Nicolas': ('IT Manager', 'Nicolas'),
    'William': ('Help Desk', 'William'),
    'Amino': ('IT Support, New Hire', 'Player'),
}

PAPER = (233, 229, 218)     # slightly yellowed office card stock
INK = (28, 30, 34)
GREY = (92, 96, 102)
BAND = (34, 74, 112)        # BCL blue, a thin band on the left


def font(name, size):
    return ImageFont.truetype(os.path.join(HERE, name), size)


def card(name, role, fresh):
    img = Image.new('RGB', (W, H), PAPER)
    # A little paper grain so it doesn't read as a flat UI colour under the flashlight.
    noise = Image.effect_noise((W, H), 9).filter(ImageFilter.GaussianBlur(.6))
    img = Image.composite(img, Image.new('RGB', (W, H), (214, 209, 197)), noise.point(lambda v: 255 if v > 118 else 225))
    d = ImageDraw.Draw(img)

    d.rectangle((0, 0, 70, H), fill=BAND)
    logo = font('Inter-Bold.otf', 44)
    # "BCL" written up the band
    tag = Image.new('RGBA', (300, 70), (0, 0, 0, 0))
    ImageDraw.Draw(tag).text((150, 35), 'B C L', font=logo, fill=PAPER, anchor='mm')
    tag = tag.rotate(90, expand=True)
    img.paste(tag, (0, H // 2 - 150), tag)

    left = 150
    big = font('Inter-Bold.otf', 250)
    while d.textlength(name, font=big) > W - left - 120:
        big = font('Inter-Bold.otf', big.size - 10)
    d.text((left, 300), name, font=big, fill=INK, anchor='ls')
    small = font('Inter-Medium.otf', 82)
    d.text((left + 6, 420), role.upper(), font=small, fill=GREY, anchor='ls')
    d.line((left, 345, W - 120, 345), fill=(170, 166, 156), width=4)
    if fresh:   # the new hire's card was printed this morning: a 'WELCOME!' stamp in the corner
        stamp = Image.new('RGBA', (560, 160), (0, 0, 0, 0))
        s = ImageDraw.Draw(stamp)
        s.rounded_rectangle((8, 8, 552, 152), 24, outline=(178, 52, 48, 210), width=10)
        s.text((280, 82), 'WELCOME!', font=font('Inter-Bold.otf', 96), fill=(178, 52, 48, 210), anchor='mm')
        stamp = stamp.rotate(8, expand=True, resample=Image.BICUBIC)
        img.paste(stamp, (W - stamp.width - 70, 40), stamp)
    return img


if __name__ == '__main__':
    for name, (role, _) in STAFF.items():
        out = os.path.join(HERE, 'T_NameTag_%s.png' % name)
        card(name, role, name == 'Amino').save(out)
        print(out)
