#!/usr/bin/env python3
"""Generate deterministic PCM fixtures for the suite's DAW review. No playback."""
import argparse
import math
from pathlib import Path
import random
import struct
import wave

RATE = 48000
SECONDS = 10


def tone(hz, t):
    return math.sin(math.tau * hz * t)


def phrase(t):
    # Short voiced notes with two different spectral peaks and real gaps.
    step = int(t * 2)
    u = t - step * 0.5
    if not 6 <= step < 18 or u >= 0.35 or step in (9, 14):
        return 0.0
    envelope = min(1, u / 0.015, (0.35 - u) / 0.06)
    root = (120, 135, 160, 145)[step % 4]
    return envelope * (0.18 * tone(root, u) + 0.09 * tone(root * 5, u) + 0.04 * tone(root * 17, u))


def hits(t, noise):
    u = t % 0.5
    if t >= 8:
        return 0.0
    # The weaker hit follows each main beat by 250 ms.
    amp = 0.5 if u < 0.25 else 0.035
    u %= 0.25
    return amp * (tone(150, u) * math.exp(-35 * u) + noise * math.exp(-75 * u))


def fixtures():
    rng = random.Random(455)
    for i in range(RATE * SECONDS):
        t = i / RATE
        noise = rng.uniform(-1, 1)
        voice = phrase(t)
        drum = hits(t, noise)
        bass = 0.30 * tone(60, t) if t < 8 else 0
        room = 0.012 * noise + 0.04 * tone(50, t) + 0.018 * tone(100, t)
        yield ((voice,), (voice + room,), (drum,), (bass + drum * 0.40 + voice, bass + drum * 0.55 - voice),
               (0.5 if i == RATE else 0, 0.5 if i == 2 * RATE else 0))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="New folder for the five 48 kHz WAV files")
    directory = parser.parse_args().directory
    names = ["voiced", "voiced-hum", "ghost-notes", "bass-stereo", "impulses"]
    data = [bytearray() for _ in names]
    for frame in fixtures():
        for samples, channels in zip(data, frame):
            for sample in channels:
                samples.extend(struct.pack("<h", round(sample * 32767)))
    directory.mkdir(parents=True, exist_ok=False)
    for name, samples in zip(names, data):
        with wave.open(str(directory / (name + ".wav")), "wb") as writer:
            writer.setparams((len(samples) // (RATE * SECONDS * 2), 2, RATE, 0, "NONE", ""))
            writer.writeframes(samples)


if __name__ == "__main__":
    main()
