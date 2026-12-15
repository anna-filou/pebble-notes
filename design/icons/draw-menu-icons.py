# Draws candidate 25x25 launcher icons for Notes++: black outlines, white fill,
# transparent outside, 2 px strokes, matching the 3 Tasks and Dial Timer icons.
import sys
from PIL import Image

# Usage: python3 draw-menu-icons.py OUTPUT_FOLDER
OUT = sys.argv[1]

def grid():
    return [[' '] * 25 for _ in range(25)]

def fill(g, x0, y0, x1, y1, c='#'):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            g[y][x] = c

def plus(g, x0, y0, size, t):
    mid = (size - t) // 2
    fill(g, x0, y0 + mid, x0 + size - 1, y0 + mid + t - 1)
    fill(g, x0 + mid, y0, x0 + mid + t - 1, y0 + size - 1)

def page(g):
    # A page 19 wide (x 3..21), full height (y 1..23), top-right corner folded.
    fill(g, 3, 1, 21, 23, '#')
    fill(g, 5, 3, 19, 21, '.')
    # Cut the corner: transparent above the diagonal.
    for i in range(7):
        for x in range(15 + i + 1, 22):
            g[1 + i][x] = ' '
    # Diagonal edge, 2 px thick.
    for i in range(7):
        for dx in (0, 1):
            x = 15 + i + dx
            if x <= 21:
                g[1 + i][x] = '#'
        if 15 + i <= 21 and 2 + i <= 23:
            g[2 + i][15 + i] = '#'
    # The fold: an L under the cut.
    fill(g, 13, 1, 14, 9)
    fill(g, 13, 8, 21, 9)

def square_plusplus(size, t, y0):
    g = grid()
    fill(g, 1, 1, 23, 23)
    fill(g, 3, 3, 21, 21, '.')
    x1 = 3 + (19 - (2 * size + 3)) // 2
    plus(g, x1, y0, size, t)
    plus(g, x1 + size + 3, y0, size, t)
    return g

def page_lines():
    g = grid(); page(g)
    for y, x1 in ((12, 17), (16, 17), (20 - 0, 13)):
        fill(g, 7, y - 1, x1, y)
    return g

def page_plusplus():
    g = grid(); page(g)
    plus(g, 6, 13, 6, 2)
    plus(g, 13, 13, 6, 2)
    return g

def bubble():
    g = grid()
    fill(g, 1, 2, 23, 18)
    fill(g, 3, 4, 21, 16, '.')
    for (x, y) in ((1, 2), (23, 2), (1, 18), (23, 18)):
        g[y][x] = ' '
    # tail, bottom left
    fill(g, 5, 19, 8, 19); fill(g, 5, 20, 7, 20); fill(g, 5, 21, 6, 21); fill(g, 5, 22, 5, 22)
    fill(g, 6, 7, 18, 8)
    fill(g, 6, 11, 14, 12)
    return g

candidates = [
    ('A', square_plusplus(6, 2, 10)),
    ('B', square_plusplus(7, 3, 9)),
    ('C', page_plusplus()),
    ('D', page_lines()),
    ('E', bubble()),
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
