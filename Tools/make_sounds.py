"""Synthesises every Ramshackle sound from noise and simple waves. Nothing is sampled."""
import os, sys, wave
import numpy as np

OUT, RATE = sys.argv[1], 48000
rng = np.random.default_rng(7341)


def t(seconds):
    return np.arange(int(RATE * seconds)) / RATE


def noise(seconds):
    return rng.uniform(-1, 1, int(RATE * seconds))


def band(x, low, high):
    """Keep only the frequencies between low and high, with soft edges."""
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    keep = 1 / (1 + (low / np.maximum(f, 1e-3)) ** 4) / (1 + (f / high) ** 4)
    return np.fft.irfft(np.fft.rfft(x) * keep, len(x))


def decay(x, rate, attack=0.001):
    s = np.arange(len(x)) / RATE
    return x * np.exp(-s * rate) * np.minimum(s / attack, 1)


def sweep(start, end, seconds, curve=6.0):
    s = t(seconds)
    f = end + (start - end) * np.exp(-s * curve)
    return np.sin(2 * np.pi * np.cumsum(f) / RATE)


def ring(freqs, rate, seconds):
    s = t(seconds)
    return sum(np.sin(2 * np.pi * f * s + i) * np.exp(-s * rate * (1 + i * 0.35)) / (1 + i * 0.6) for i, f in enumerate(freqs))


def mix(seconds, *layers):
    """Layers are (start time, gain, sound)."""
    out = np.zeros(int(RATE * seconds))
    for start, gain, sound in layers:
        a = int(start * RATE)
        n = min(len(sound), len(out) - a)
        out[a:a + n] += sound[:n] * gain
    return out


def loop(x, fade=0.5):
    """Folds the tail over the head so the end meets the start without a click."""
    n = int(fade * RATE)
    ramp = np.linspace(0, 1, n)
    body = x[:-n].copy()
    body[:n] = body[:n] * np.sqrt(ramp) + x[-n:] * np.sqrt(1 - ramp)
    return body


def save(name, x, peak=0.85, looped=False):
    x = np.tanh(x / np.max(np.abs(x)) * 1.4)
    x = x / np.max(np.abs(x)) * peak
    if not looped:
        n = min(len(x), int(0.01 * RATE))
        x[-n:] *= np.linspace(1, 0, n)
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as f:
        f.setnchannels(1), f.setsampwidth(2), f.setframerate(RATE)
        f.writeframes((x * 32767).astype("<i2").tobytes())
    print(f"{name:14s} {len(x) / RATE:4.2f} s")


def click(pitch, seconds=0.05):
    return decay(band(noise(seconds), pitch * 0.6, pitch * 1.6), 90) + 0.4 * ring([pitch, pitch * 1.51], 80, seconds)


# Guns: a crack, a body thump and a tail, balanced differently for each.
save("Shot_Rattler", mix(0.45, (0, 1.0, decay(band(noise(0.45), 700, 7000), 34)), (0, 1.1, decay(sweep(210, 62, 0.45, 26), 17)), (0.012, 0.35, ring([840, 1310, 2140], 38, 0.3)), (0.03, 0.25, decay(band(noise(0.4), 150, 1200), 10))))
save("Shot_Stitcher", mix(0.24, (0, 1.0, decay(band(noise(0.24), 1400, 9500), 55)), (0, 0.55, decay(sweep(330, 120, 0.24, 35), 34)), (0.006, 0.4, ring([1900, 2870], 70, 0.15))))
save("Shot_Boiler", mix(0.9, (0, 1.0, decay(band(noise(0.9), 180, 4200), 13)), (0, 1.4, decay(sweep(150, 36, 0.9, 15), 8)), (0.05, 0.35, decay(band(noise(0.8), 3000, 9000), 9)), (0.42, 0.22, click(620)), (0.53, 0.26, click(900))))
save("Shot_Longcase", mix(1.4, (0, 1.2, decay(band(noise(0.5), 900, 11000), 30)), (0, 1.2, decay(sweep(180, 42, 0.8, 13), 9)), (0.05, 0.4, decay(band(noise(1.3), 200, 1600), 4)), (0.19, 0.16, decay(band(noise(1.1), 300, 1300), 5))))
save("Dry", click(2400, 0.06), 0.4)
save("Reload", mix(0.75, (0, 0.8, click(700)), (0.12, 0.4, decay(band(noise(0.12), 1200, 4200), 22)), (0.42, 1.0, click(480, 0.08)), (0.56, 0.7, click(1250))), 0.6)

# Feedback
save("Hit", mix(0.12, (0, 1, ring([1480, 2220], 48, 0.12)), (0, 0.3, decay(band(noise(0.05), 2500, 8000), 90))), 0.5)
save("Hit_Head", mix(0.28, (0, 1, ring([1980, 2970, 4400], 22, 0.28)), (0.04, 0.6, ring([2640], 24, 0.2))), 0.55)
save("Knockout", mix(0.7, (0, 0.8, ring([392, 784], 7, 0.6)), (0.09, 0.8, ring([523, 1046], 7, 0.6)), (0.18, 1, ring([698, 1396], 6, 0.52)), (0, 0.5, decay(sweep(170, 50, 0.4, 16), 11))), 0.65)
save("Hurt", mix(0.25, (0, 1, decay(sweep(260, 85, 0.25, 18), 17)), (0, 0.5, decay(band(noise(0.2), 250, 1500), 26))), 0.6)

# Building and harvesting: each material keeps one voice when struck, placed or broken.
voices = dict(Wood=([210, 333, 505], 24, (250, 2600)), Stone=([430, 690, 1180], 46, (500, 5200)), Metal=([520, 1373, 2210, 3390], 9, (1300, 8000)))
for kind, (tones, rate, (low, high)) in voices.items():
    knock = lambda s=0.5: ring(tones, rate, s) * 0.7 + decay(band(noise(s), low, high), 38)
    save(f"Strike_{kind}", knock(0.4), 0.7)
    save(f"Place_{kind}", mix(0.42, (0, 0.55, knock(0.3)), (0.075, 0.8, knock(0.3)), (0.075, 0.6, decay(sweep(140, 60, 0.3, 14), 15))), 0.65)
    save(f"Break_{kind}", mix(0.95, *[(0.075 * i * rng.uniform(0.7, 1.2), 0.9 ** i, knock(0.32) * rng.uniform(0.5, 1)) for i in range(8)], (0, 0.8, decay(sweep(120, 40, 0.6, 9), 8))), 0.75)

# Items, movement and menus
save("Pickup", mix(0.22, (0, 0.8, ring([660, 990], 22, 0.2)), (0.055, 1, ring([880, 1320], 22, 0.16))), 0.45)
save("Drum_Open", mix(1.1, (0, 1, click(320, 0.12)), (0.09, 0.7, decay(band(noise(0.7), 1800, 8000), 5, 0.02)), (0.32, 0.7, ring([440, 660, 880], 6, 0.75)), (0.44, 0.7, ring([554, 831], 6, 0.65))), 0.7)
save("Drink", mix(1.0, *[(0.05 + 0.2 * i, 1, decay(sweep(240 + 45 * i, 520 + 50 * i, 0.12, 20), 24, 0.01)) for i in range(4)], (0.75, 0.6, decay(band(noise(0.25), 3500, 10000), 14))), 0.45)
save("Bandage", mix(0.8, *[(0.24 * i, 1, decay(band(noise(0.2), 900, 5200), 14, 0.05)) for i in range(3)]), 0.4)
for i in range(3):
    save(f"Step_{i + 1}", mix(0.14, (0, 1, decay(band(noise(0.14), 160, 1000 + 250 * i), 42)), (0, 0.7, decay(sweep(115 - 9 * i, 55, 0.14, 30), 38))), 0.35)
save("Jump", decay(band(noise(0.18), 400, 2200), 20, 0.02), 0.3)
save("Land", mix(0.3, (0, 1, decay(sweep(125, 42, 0.3, 20), 16)), (0, 0.6, decay(band(noise(0.25), 200, 1700), 24))), 0.55)
save("Glider_Open", mix(0.7, (0, 1, decay(band(noise(0.5), 250, 2600), 9, 0.05)), (0.17, 0.9, decay(band(noise(0.3), 120, 900), 18)), (0.17, 0.4, decay(sweep(150, 70, 0.3, 12), 14))), 0.6)
save("Button", click(1100, 0.08), 0.4)
save("Ash_Warning", mix(1.9, *[(0.62 * i, 1, decay(ring([174, 261, 349], 2.2, 0.75), 1.2, 0.05)) for i in range(2)], (0, 0.35, decay(band(noise(1.8), 70, 420), 1.4, 0.2))), 0.7)
save("Victory", mix(3.0, *[(0.21 * i, 0.8, ring([f, f * 2, f * 3], 2.4, 1.8)) for i, f in enumerate([294, 370, 440, 554, 659])], *[(1.15, 0.7, ring([f, f * 2], 1.5, 1.8)) for f in (294, 440, 740)]), 0.75)

# Loops
s = t(4.5)
gust = 0.65 + 0.35 * np.sin(2 * np.pi * s / 4.0) * np.sin(2 * np.pi * s / 2.0 + 1)
save("Loop_Wind", loop(band(noise(4.5), 180, 1500) * gust), 0.6, looped=True)
save("Loop_Magpie", loop(band(noise(4.5), 60, 520) * (0.55 + 0.45 * np.sin(2 * np.pi * 11 * s) ** 3) + 0.35 * np.sin(2 * np.pi * 55 * s) + 0.2 * np.sin(2 * np.pi * 82.5 * s)), 0.6, looped=True)
save("Loop_Ash", loop(band(noise(4.5), 45, 380) * gust + 0.25 * band(noise(4.5), 2200, 6000) * gust ** 3), 0.6, looped=True)
