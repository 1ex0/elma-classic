#!/usr/bin/env python3
# Draws the icons of the console ports without any graphics of the game:
#   python3 port/icon.py        (needs ffmpeg)
import math, os, subprocess

def paint(u, v):
    """Color of a point, 0..1, y down"""
    ground = 0.76 + 0.05 * math.sin(u * 7.0)
    c = (70 + 60 * v, 140 + 50 * v, 215 + 20 * v)
    if v > ground:
        c = (60, 190, 60) if v < ground + 0.045 else (40, 34, 74)
    def seg(ax, ay, bx, by, w):
        dx, dy = bx - ax, by - ay
        t = max(0, min(1, ((u - ax) * dx + (v - ay) * dy) / (dx * dx + dy * dy)))
        return math.hypot(u - ax - t * dx, v - ay - t * dy) < w
    wheels = ((0.27, 0.60), (0.73, 0.57))
    for x, y in wheels:
        r = math.hypot(u - x, v - y)
        a = math.atan2(v - y, u - x)
        if 0.105 < r < 0.15 or r < 0.025 or (r < 0.11 and abs(math.sin(a * 2.5)) * r < 0.014):
            c = (28, 28, 32)
    if seg(0.27, 0.60, 0.36, 0.36, 0.017) or seg(0.73, 0.57, 0.52, 0.50, 0.017):
        c = (150, 155, 165)
    if seg(0.38, 0.42, 0.52, 0.50, 0.055) or seg(0.52, 0.50, 0.68, 0.38, 0.035):
        c = (235, 190, 40)
    return c

def icon(size, name, options):
    data = bytearray()
    for y in range(size):
        for x in range(size):
            s = [paint((x + (i + .5) / 3) / size, (y + (j + .5) / 3) / size) for i in range(3) for j in range(3)]
            data += bytes(int(sum(p[k] for p in s) / 9) for k in range(3))
    ppm = b"P6 %d %d 255\n" % (size, size) + bytes(data)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "ppm_pipe", "-i", "-"] + options + [name], input=ppm, check=True)

here = os.path.dirname(os.path.abspath(__file__))
icon(256, here + "/../console/switch/icon.jpg", ["-q:v", "2", "-pix_fmt", "yuvj420p"])
# The Vita only takes pictures with a palette:
icon(128, here + "/../console/vita/icon0.png", ["-filter_complex",
     "[0]split[a][b];[a]palettegen=reserve_transparent=0[p];[b][p]paletteuse", "-pix_fmt", "pal8"])
icon(48, here + "/../console/3ds/icon.png", [])
