#!/usr/bin/env python3
"""Makes a GIF from film.raw of port/console_test.h or from numbered PNGs of
console/gba/tools/play.lua. Needs ffmpeg.

  gif.py <film.raw> <first frame> <last frame> <output.gif> [every n-th frame [width [colors]]]
  gif.py <folder/prefix> <first> <last> <output.gif> [every n-th frame [width [colors]]]

Films have 20 frames in a second, and so has the GIF. Two screens are put below
each other. A last frame of -1 is the end.
"""
import os, struct, subprocess, sys

def readfilm(name):
    frames = {}
    with open(name, "rb") as f:
        while True:
            head = f.read(16)
            if len(head) < 16:
                break
            number, screen, w, h = struct.unpack("<4I", head)
            pos = f.tell()
            frames.setdefault(number, {})[screen] = (pos, w, h)
            f.seek(w * h * 3, 1)
    return frames

def picture(f, parts):
    """One RGB picture of all screens, centered"""
    width = max(w for _, w, _ in parts.values())
    data = b""
    height = 0
    for screen in sorted(parts):
        pos, w, h = parts[screen]
        f.seek(pos)
        p = f.read(w * h * 3)
        left = (width - w) // 2
        right = width - w - left
        for y in range(h):
            data += bytes(left * 3) + p[y * w * 3:(y + 1) * w * 3] + bytes(right * 3)
        height += h
    return width, height, data

def main():
    source, first, last, output = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    every = int(sys.argv[5]) if len(sys.argv) > 5 else 1
    # Few colors change between frames of these games, so no dithering:
    scale = "scale=%s:-2:flags=area," % sys.argv[6] if len(sys.argv) > 6 else ""
    colors = scale + "split[a][b];[a]palettegen=max_colors=%s:stats_mode=full[p];[b][p]paletteuse=dither=none:diff_mode=rectangle"
    colors = colors % (sys.argv[7] if len(sys.argv) > 7 else "256")
    end = ["-filter_complex", colors, "-loop", "0", output]
    command = ["ffmpeg", "-v", "error", "-y"]
    rate = "20/%d" % every
    if not source.endswith(".raw"):
        names = ["%s%d.png" % (source, i) for i in range(first, last + 1, every)]
        data = b"".join(open(n, "rb").read() for n in names if os.path.exists(n))
        subprocess.run(command + ["-f", "image2pipe", "-c:v", "png", "-r", rate, "-i", "-"] + end, input=data, check=True)
        return
    frames = readfilm(source)
    if last < 0:
        last = max(frames)
    with open(source, "rb") as f:
        pipe = None
        now = None
        for i in range(min(frames), last + 1):
            now = frames.get(i, now)  # Nothing was drawn: the same again
            if i < first or (i - first) % every:
                continue
            w, h, data = picture(f, now)
            if not pipe:
                pipe = subprocess.Popen(command + ["-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (w, h),
                    "-r", rate, "-i", "-"] + end, stdin=subprocess.PIPE)
            pipe.stdin.write(data)
        pipe.stdin.close()
        sys.exit(pipe.wait())

main()
