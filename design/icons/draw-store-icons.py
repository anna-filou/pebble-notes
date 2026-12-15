# Draws the store icons from the launcher icon (resources/images/menu_icon.png):
# its 23 x 23 drawing scaled x2 (80 x 80) and x4 (144 x 144) in whole pixels,
# centred on one flat light colour from the Pebble palette.
# Run from the repository root: python3 design/icons/draw-store-icons.py [hex]
import sys
from PIL import Image

BACKGROUND = '#' + (sys.argv[1] if len(sys.argv) > 1 else 'FFAA00')  # Chrome Yellow

icon = Image.open('resources/images/menu_icon.png').convert('RGBA').crop((1, 1, 24, 24))
for size, scale in ((80, 2), (144, 4)):
    big = icon.resize((23 * scale, 23 * scale), Image.NEAREST)
    out = Image.new('RGB', (size, size), BACKGROUND)
    offset = (size - 23 * scale) // 2
    out.paste(big, (offset, offset), big)
    out.save('design/icons/store-icon-%d.png' % size)
