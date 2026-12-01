"""Generates the room and board textures (tileable PNGs) and the sound effects (WAV).

numpy + Pillow on the system Python. Output goes to Assets/Generated (outside git). Fixed seeds,
so every run gives the same files.
Usage: python Tools/make_assets.py
"""
import wave
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parent.parent / "Assets" / "Generated"
SIZE = 1024


def tile_noise(rng, size, cells_x, cells_y=None):
    """Tileable smooth noise in [0, 1]: a random grid upsampled bicubically with wrap-around."""
    cells_y = cells_y or cells_x
    grid = rng.random((cells_y, cells_x)).astype(np.float32)
    big = np.tile(grid, (3, 3))
    img = Image.fromarray(big, mode="F").resize((size * 3, size * 3), Image.BICUBIC)
    arr = np.asarray(img)[size:2 * size, size:2 * size]
    lo, hi = arr.min(), arr.max()
    return (arr - lo) / max(hi - lo, 1e-6)


def fractal(rng, size, base_cells, octaves=5, cells_y=None):
    total = np.zeros((size, size), np.float32)
    amp, norm = 1.0, 0.0
    for o in range(octaves):
        cx = base_cells * 2 ** o
        cy = (cells_y or base_cells) * 2 ** o
        total += amp * tile_noise(rng, size, min(cx, size), min(cy, size))
        norm += amp
        amp *= 0.5
    return total / norm


def colorize(t, stops):
    """t in [0,1] -> RGB from a list of (position, (r, g, b)) stops."""
    pos = np.array([p for p, _ in stops], np.float32)
    cols = np.array([c for _, c in stops], np.float32)
    out = np.empty(t.shape + (3,), np.float32)
    for ch in range(3):
        out[..., ch] = np.interp(t, pos, cols[:, ch])
    return out


def wood(rng, light, dark, ring_density=26.0, stretch=10):
    """Straight-grain wood running along X; tileable in both directions."""
    warp = fractal(rng, SIZE, 3, 4, cells_y=3 * stretch)
    fine = fractal(rng, SIZE, 8, 3, cells_y=8 * stretch)
    y = np.linspace(0, 1, SIZE, endpoint=False, dtype=np.float32)[:, None]
    rings = np.sin(2 * np.pi * (y * ring_density + warp * 3.0))
    t = 0.5 + 0.5 * rings
    t = np.clip(0.55 * t ** 2.2 + 0.30 * fine + 0.15 * warp, 0, 1)
    return colorize(t, [(0.0, light), (0.55, tuple(0.5 * (a + b) for a, b in zip(light, dark))), (1.0, dark)])


def planks(rng):
    """Oak floor: rows of planks with staggered ends, each plank its own tone."""
    rows = 8
    plank_h = SIZE // rows
    img = np.zeros((SIZE, SIZE, 3), np.float32)
    for r in range(rows):
        board = wood(np.random.default_rng(100 + r), (0.62, 0.45, 0.29), (0.38, 0.25, 0.14), ring_density=18)
        tone = 0.85 + 0.3 * rng.random()
        img[r * plank_h:(r + 1) * plank_h] = board[r * plank_h:(r + 1) * plank_h] * tone
        # Seam between rows and two staggered butt joints per row.
        img[r * plank_h:r * plank_h + 3] *= 0.45
        offset = int(rng.random() * SIZE)
        for joint in (offset, (offset + SIZE // 2) % SIZE):
            img[r * plank_h:(r + 1) * plank_h, max(joint - 2, 0):joint + 2] *= 0.5
    return img


def plaster(rng):
    base = np.array((0.50, 0.56, 0.50), np.float32)  # muted sage
    n = fractal(rng, SIZE, 6, 6)
    return base * (0.92 + 0.16 * n[..., None])


def rug(rng):
    """Woven wool rug: deep red with a fine weave and a darker border band pattern."""
    x = np.arange(SIZE)[None, :]
    y = np.arange(SIZE)[:, None]
    weave = 0.5 + 0.5 * np.sin(x * np.pi / 2.0) * np.sin(y * np.pi / 2.0)
    n = fractal(rng, SIZE, 16, 4)
    base = np.array((0.42, 0.08, 0.07), np.float32)
    img = base * (0.80 + 0.12 * weave[..., None] + 0.20 * n[..., None])
    # Simple geometric motif: concentric diamonds in a darker indigo.
    u = (x % 256) - 128
    v = (y % 256) - 128
    diamond = (np.abs(u) + np.abs(v)) % 64 < 6
    img[diamond] = img[diamond] * 0.35 + np.array((0.10, 0.10, 0.25), np.float32) * 0.65
    return img


def save(name, rgb):
    arr = np.clip(rgb * 255.0 + 0.5, 0, 255).astype(np.uint8)
    Image.fromarray(arr, "RGB").save(OUT / f"{name}.png", optimize=True)
    print(f"textures: {name}.png")


RATE = 48000


def modal(freqs, decays, amps, length, noise_ms=4.0, noise_amp=0.5, seed=0):
    """Damped sinusoids plus a short noise click: a hard object hitting wood."""
    t = np.arange(int(RATE * length)) / RATE
    out = np.zeros_like(t)
    for f, d, a in zip(freqs, decays, amps):
        out += a * np.sin(2 * np.pi * f * t) * np.exp(-t / d)
    rng = np.random.default_rng(seed)
    click = rng.standard_normal(t.shape) * np.exp(-t / (noise_ms / 1000.0)) * noise_amp
    out += click
    attack = np.minimum(1.0, t / 0.0008)
    return out * attack


def save_wav(name, samples, peak=0.7):
    samples = samples / max(np.abs(samples).max(), 1e-9) * peak
    pcm = (samples * 32767).astype(np.int16)
    with wave.open(str(OUT / f"{name}.wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(pcm.tobytes())
    print(f"sounds: {name}.wav")


def chime(notes, length):
    t = np.arange(int(RATE * length)) / RATE
    out = np.zeros_like(t)
    for start, f in notes:
        tt = np.clip(t - start, 0, None)
        env = np.where(t >= start, np.exp(-tt / 0.35) * np.minimum(1.0, tt / 0.004), 0.0)
        out += env * (np.sin(2 * np.pi * f * tt) + 0.3 * np.sin(2 * np.pi * 2 * f * tt) + 0.1 * np.sin(2 * np.pi * 3 * f * tt))
    return out


def main_sounds():
    save_wav("S_Place", modal([520, 1310, 2650, 4100], [0.030, 0.018, 0.010, 0.006], [1.0, 0.6, 0.35, 0.2], 0.25, seed=1), 0.55)
    save_wav("S_Capture", modal([380, 950, 2100, 3300], [0.045, 0.025, 0.012, 0.008], [1.0, 0.7, 0.4, 0.25], 0.35,
                                noise_amp=0.8, seed=2), 0.7)
    save_wav("S_Pick", modal([900, 2300], [0.010, 0.006], [0.6, 0.4], 0.1, noise_amp=0.3, seed=3), 0.3)
    save_wav("S_Check", chime([(0.0, 660.0), (0.12, 880.0)], 1.0), 0.45)
    save_wav("S_End", chime([(0.0, 523.25), (0.16, 659.25), (0.32, 783.99)], 1.6), 0.45)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    save("T_Maple", wood(np.random.default_rng(1), (0.86, 0.72, 0.52), (0.68, 0.50, 0.32)))
    save("T_Walnut", wood(np.random.default_rng(2), (0.36, 0.22, 0.13), (0.16, 0.09, 0.05)))
    save("T_TableWood", wood(np.random.default_rng(3), (0.30, 0.17, 0.09), (0.13, 0.07, 0.04), ring_density=14))
    save("T_FloorPlanks", planks(np.random.default_rng(4)))
    save("T_Plaster", plaster(np.random.default_rng(5)))
    save("T_Rug", rug(np.random.default_rng(6)))
    main_sounds()


if __name__ == "__main__":
    main()
