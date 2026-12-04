"""Writes a page of the golfer's book turning: assets/sound/effects/book_page.wav.
A short dry flick of paper: band-passed noise that swells and fades over
about a sixth of a second, fluttering as the sheet bends. Drawn by this
script from seeded noise, so the same every run: no recorded or licensed
audio. Standard library only.

    py -3 make_book_page.py
"""

import math
import os
import random
import struct
import wave

RATE = 22050
ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), '..', '..', 'assets', 'sound', 'effects'))


def one_pole(samples, cutoff_hz, high=False):
    """A one-pole low-pass at `cutoff_hz`, or what it removes with `high`."""
    a = 1.0 - math.exp(-2.0 * math.pi * cutoff_hz / RATE)
    out = []
    y = 0.0
    for x in samples:
        y += a * (x - y)
        out.append(x - y if high else y)
    return out


def main():
    rng = random.Random(1989)
    length = 0.16
    count = int(length * RATE)
    noise = [rng.uniform(-1.0, 1.0) for _ in range(count)]
    # Paper: no low thump, a soft top.
    paper = one_pole(one_pole(noise, 1200.0, high=True), 5000.0)
    samples = []
    for i in range(count):
        t = i / count
        swell = math.sin(math.pi * min(1.0, t * 1.6)) * (1.0 - t) ** 1.5
        flutter = 0.65 + 0.35 * math.sin(2.0 * math.pi * 38.0 * t * length)
        samples.append(paper[i] * swell * flutter)
    top = max(abs(s) for s in samples) or 1.0
    samples = [math.tanh(1.2 * s / top) / math.tanh(1.2) * 0.7 for s in samples]
    path = os.path.join(ROOT, 'book_page.wav')
    with wave.open(path, 'wb') as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(b''.join(struct.pack('<h', int(max(-1.0, min(1.0, s)) * 32767)) for s in samples))
    print('wrote', path)


if __name__ == '__main__':
    main()
