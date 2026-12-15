# Draws the store banner (720 x 320). On the left, what the app opens to from
# the launcher: the notes. On the right, what Quick Launch opens to:
# dictation, and a reminder when a time is said. Screenshots at full size,
# with rounded corners (radius 14) in borders 8 wide (outer radius 22), on
# the store icon's colour, labelled above as in the 3 Tasks banner
# (notes/preferences.md).
# Run from the repository root: python3 design/draw-banner.py
from PIL import Image, ImageDraw, ImageFont

BACKGROUND = '#FFAA00'  # Chrome Yellow, as the store icons
BORDER = '#AA5500'      # Windsor Tan, a darker shade of it
SHOTS = ['screenshots/emery_8_list_3_lines.png',  # 3 lines, no dates
         'design/banner-dictation.png',  # the watch's dictation screen, emery, 10:30
         'screenshots/emery_3_reminder.png']
# Each label: its text, and the screenshots it spans.
LABELS = [('Open the app: notes', 0, 0),
          ('Quick Launch: dictate a note or a reminder', 1, 2)]
FONT = ImageFont.truetype('design/fonts/BarlowSemiCondensed-Medium.ttf', 23)  # OFL
W, H, BORDER_W, RADIUS, TOP, GAP, LABEL_Y = 720, 320, 8, 14, 58, 18, 30
S = 4  # draw the curves 4 times larger, then shrink them, for smooth edges

banner = Image.new('RGB', (W, H), BACKGROUND)
lefts = []
for i, path in enumerate(SHOTS):
    shot = Image.open(path).convert('RGB')
    w, h = shot.size
    x = GAP + i * (w + 2 * BORDER_W + GAP)
    lefts.append((x, x + w + 2 * BORDER_W))
    frame = Image.new('L', ((w + 2 * BORDER_W) * S, (h + 2 * BORDER_W) * S), 0)
    ImageDraw.Draw(frame).rounded_rectangle(
        (0, 0, frame.width - 1, frame.height - 1), (RADIUS + BORDER_W) * S, fill=255)
    frame = frame.resize((w + 2 * BORDER_W, h + 2 * BORDER_W), Image.LANCZOS)
    banner.paste(BORDER, (x, TOP, x + w + 2 * BORDER_W, TOP + h + 2 * BORDER_W), frame)
    mask = Image.new('L', (w * S, h * S), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, w * S - 1, h * S - 1), RADIUS * S, fill=255)
    banner.paste(shot, (x + BORDER_W, TOP + BORDER_W), mask.resize((w, h), Image.LANCZOS))
draw = ImageDraw.Draw(banner)
for text, first, last in LABELS:
    centre = (lefts[first][0] + lefts[last][1]) / 2
    draw.text((centre, LABEL_Y), text, font=FONT, fill='black', anchor='mm')
banner.save('design/banner-720x320.png')
