# Second round of launcher icon candidates for Notes++: a notepad with a
# black top band and lines (in the spirit of Apple Notes), and a pencil.
# 25x25, black outlines, white fill, transparent outside.
import sys
from PIL import Image

# Usage: python3 draw-round-2.py OUTPUT_FOLDER
OUT = sys.argv[1]

def grid():
    return [[' '] * 25 for _ in range(25)]

def fill(g, x0, y0, x1, y1, c='#'):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            if 0 <= x < 25 and 0 <= y < 25:
                g[y][x] = c

def pad(g, x0=1, x1=23):
    fill(g, x0, 1, x1, 23)
    fill(g, x0 + 2, 3, x1 - 2, 21, '.')
    fill(g, x0, 1, x1, 7)            # the black band at the top

def notes_text_lines():
    g = grid(); pad(g)
    fill(g, 6, 11, 18, 12)
    fill(g, 6, 15, 18, 16)
    fill(g, 6, 19, 13, 20)
    return g

def notes_ruled():
    g = grid(); pad(g)
    for y in (11, 15, 19):
        fill(g, 3, y, 21, y)        # thin ruled lines, edge to edge
    return g

def draw_pencil(g, tip, length, half, tip_len, halo=False):
    """A pencil along the diagonal, tip at bottom left, pointing up and right.
    t: distance along the pencil from the tip; s: distance across it."""
    x0, y0 = tip
    def inside(x, y):
        t = (x - x0) - (y - y0)
        s = (x - x0) + (y - y0)
        if t < 0 or t > length:
            return False
        if t < tip_len:
            return abs(s) <= half * t / tip_len
        return abs(s) <= half
    cells = [(x, y) for y in range(25) for x in range(25) if inside(x, y)]
    if halo:
        for (x, y) in cells:
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < 25 and 0 <= ny < 25 and not inside(nx, ny) and g[ny][nx] != ' ':
                        g[ny][nx] = '.'
    for (x, y) in cells:
        t = (x - x0) - (y - y0)
        edge = any(not inside(x + dx, y + dy)
                   for dx in (-1, 0, 1) for dy in (-1, 0, 1))
        if edge or t <= tip_len * 0.4 or t in (tip_len, tip_len + 1) \
                or t in (length - 7, length - 6):
            g[y][x] = '#'
        else:
            g[y][x] = '.'

def pencil():
    g = grid()
    draw_pencil(g, (2, 22), 38, 5, 11)
    return g

def pad_and_pencil():
    # The notepad, with a small pencil writing the last line.
    g = grid()
    fill(g, 1, 1, 23, 23)
    fill(g, 3, 3, 21, 21, '.')
    fill(g, 1, 1, 23, 5)
    fill(g, 6, 9, 18, 10)
    fill(g, 6, 13, 18, 14)
    fill(g, 6, 17, 9, 18)
    draw_pencil(g, (10, 19), 18, 3, 5, halo=True)
    return g

def notes_band5():
    g = grid()
    fill(g, 1, 1, 23, 23)
    fill(g, 3, 3, 21, 21, '.')
    fill(g, 1, 1, 23, 5)
    fill(g, 6, 9, 18, 10)
    fill(g, 6, 13, 18, 14)
    fill(g, 6, 17, 13, 18)
    return g

candidates = [
    ('F', notes_text_lines()),
    ('G', notes_ruled()),
    ('H', pencil()),
    ('I', pad_and_pencil()),
    ('J', notes_band5()),
]

def to_image(g):
    im = Image.new('RGBA', (25, 25), (0, 0, 0, 0))
    for y in range(25):
        for x in range(25):
            if g[y][x] == '#':
                im.putpixel((x, y), (0, 0, 0, 255))
            elif g[y][x] == '.':
                im.putpixel((x, y), (255, 255, 255, 255))
    return im

for name, g in candidates:
    to_image(g).save(f'{OUT}/icon_{name}.png')
    print(name)
    print('\n'.join(''.join(r) for r in g))
