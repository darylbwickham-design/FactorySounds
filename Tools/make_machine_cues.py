"""Generate the original Constructor motor and relay sounds as mono PCM."""

from array import array
from math import cos, exp, pi, sin
from pathlib import Path
import sys
import wave

RATE = 24000


def tone(time, speed):
    return (0.47 * sin(2 * pi * speed * time)
            + 0.18 * sin(4 * pi * speed * time)
            + 0.11 * sin(10 * pi * speed * time))


def start(time):
    return .60 * exp(-4 * time) * (tone(time, 70.) + .35 * sin(2 * pi * 470. * time))


def run(time):
    return .42 * (0.77 + 0.23 * cos(2 * pi * 2 * time)) * tone(time, 70.)


def stop(time):
    return .55 * exp(-7 * time) * (tone(time, 56.) - .28 * sin(2 * pi * 310. * time))


def render(folder, name, seconds, signal, loop=False):
    count = round(RATE * seconds)
    samples = array("h")
    for index in range(count):
        time = index / RATE
        envelope = 1. if loop else min(1., time / .012, (seconds - time) / .045)
        samples.append(round(18000 * envelope * signal(time)))
    if sys.byteorder != "little":
        samples.byteswap()
    with wave.open(str(folder / f"{name}.wav"), "wb") as output:
        output.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        output.writeframes(samples.tobytes())


if __name__ == "__main__":
    folder = Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    render(folder, "ConstructorStart", .42, start)
    render(folder, "ConstructorRun", 2., run, loop=True)
    render(folder, "ConstructorStop", .39, stop)
