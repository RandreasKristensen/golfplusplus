"""Writes the dap's slap: assets/sound/effects/dap_slap.wav, two open palms
meeting. A bright crack of noise on a short body thump, dying in a fifth of a
second. Drawn by this script from seeded noise, so the same every run: no
recorded or licensed audio. Standard library only.

    py -3 make_dap_slap.py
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
    count = int(0.2 * RATE)
    noise = [rng.uniform(-1.0, 1.0) for _ in range(count)]
    # The crack: skin on skin, bright and very short.
    crack = one_pole(one_pole(noise, 900.0, high=True), 6000.0)
    # The thump: the hands' flesh, low and a little longer.
    thump = [math.sin(2.0 * math.pi * 180.0 * i / RATE) for i in range(count)]
    samples = []
    for i in range(count):
        t = i / RATE
        attack = min(1.0, t / 0.0015)
        samples.append(attack * (crack[i] * math.exp(-t / 0.018) + 0.35 * thump[i] * math.exp(-t / 0.03)))
    top = max(abs(s) for s in samples) or 1.0
    # A soft clip, as an old tape would.
    samples = [math.tanh(1.4 * s / top) / math.tanh(1.4) * 0.85 for s in samples]
    path = os.path.join(ROOT, 'dap_slap.wav')
    with wave.open(path, 'wb') as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(b''.join(struct.pack('<h', int(max(-1.0, min(1.0, s)) * 32767)) for s in samples))
    print('wrote', path)


if __name__ == '__main__':
    main()
