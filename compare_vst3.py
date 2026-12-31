"""Run from project root with pedalboard, numpy and scipy. Outputs go under build/."""
from pathlib import Path

import numpy as np
from pedalboard import load_plugin
from scipy.io import wavfile
from scipy.signal import butter, sosfilt, welch

from match import BANDS

SR = 44100
WINDOW = SR // 4
PLUGIN = Path("dist/Drowning in Fuzz.vst3/Contents/x86_64-win/Drowning in Fuzz.vst3").resolve()
PRESETS = Path("dist/Presets").resolve()


def read_right(path):
    rate, data = wavfile.read(path)
    assert rate == SR and data.dtype == np.int16 and data.shape[1] == 2
    # The DI is hard right. Downmixing would halve the drive into the fuzz.
    return data[:, 1].astype("f") / 32768


def render(di, voice, breakup=0, crackle=0):
    plugin = load_plugin(str(PLUGIN))
    # Keep previous pedal measurements comparable across factory default changes.
    plugin.load_preset(str(PRESETS / "Original.vstpreset"))
    plugin.voicing_mk_ii = voice == 2
    plugin.mk_iii = voice == 3
    plugin.breakup = breakup
    plugin.crackle = crackle
    assert round(float(plugin.crackle)) == crackle
    assert plugin.breakup == breakup
    assert bool(plugin.voicing_mk_ii) == (voice == 2)
    assert bool(plugin.mk_iii) == (voice == 3)
    left, out = plugin(np.stack([di, di]), SR, buffer_size=512)
    assert np.array_equal(left, out), "Dual mono input should stay centred"
    assert out.shape == di.shape and np.isfinite(out).all() and out.any()
    return out


def rms(x, axis=None):
    return np.sqrt(np.mean(x * x, axis=axis))


def db(x):
    return 20 * np.log10(np.maximum(x, 1e-12))


def frames(x):
    return x[:len(x) // WINDOW * WINDOW].reshape(-1, WINDOW)


def measure(x, mask):
    active = frames(x)[mask]
    level = rms(active)
    f, power = welch(active / level, SR, nperseg=8192)
    power = power.mean(axis=0)
    # match.py scores mean log power. Also report total energy per band.
    bands = [power[(f >= lo) & (f < hi)] for lo, hi in BANDS]
    shape = np.array([np.mean(10 * np.log10(b + 1e-12)) for b in bands])
    energy = 10 * np.log10([b.sum() for b in bands])
    spread = np.diff(np.percentile(db(rms(active, 1)), [10, 90]))[0]
    return shape - shape.mean(), energy, db(level), spread


def treble_spread(x, mask):
    # Measure how far 4-6 kHz falls away within active passages (~23 ms frames).
    blocks = frames(x)[mask, :10240].reshape(-1, 1024)
    f = np.fft.rfftfreq(1024, 1 / SR)
    spectrum = np.fft.rfft(blocks * np.hanning(1024))
    levels = db(rms(np.abs(spectrum[:, (f >= 4000) & (f < 6000)]), 1))
    return np.diff(np.percentile(levels, [10, 90]))[0]


def treble_crest(x, mask):
    # Short treble bursts can have the same average level as steady fuzz.
    band = butter(4, [4000, 6700], btype="bandpass", fs=SR, output="sos")
    active = frames(sosfilt(band, x))[mask]
    return np.median(db(np.max(np.abs(active), axis=1) / rms(active, 1)))


def main():
    silent = load_plugin(str(PLUGIN))
    defaults = {k: getattr(silent, k) for k in silent.parameters}
    silent.load_preset(str(PRESETS / "Drown.vstpreset"))
    assert all(getattr(silent, k) == v for k, v in defaults.items()), "Drown default mismatch"
    silent.mk_iii = True
    silent.breakup = 100
    silent.crackle = 100
    assert not silent(np.zeros((2, SR), dtype="f"), SR).any()
    di = read_right("Gtr_without_fuzz.wav")
    pedal = read_right("Gtr_with_fuzz.wav")
    assert di.shape == pedal.shape
    takes = {"Pedal": pedal, "Mk I": render(di, 1), "Mk II": render(di, 2),
             "Mk III": render(di, 3), "Breakup": render(di, 3, 100),
             "Crackle": render(di, 3, 100, 65)}
    middle = render(di[:3 * SR], 3, 50)
    for endpoint in ("Mk III", "Breakup"):
        assert not np.array_equal(middle, takes[endpoint][:len(middle)])
    print("Bands (Hz)", BANDS)
    for threshold, start in [(-50, 0), (-50, 120), (-60, 0), (-45, 0)]:
        mask = (db(rms(frames(di), 1)) > threshold) & (db(rms(frames(pedal), 1)) > -50)
        mask[:start * SR // WINDOW] = False
        print("DI threshold", threshold, "start", start, "seconds", mask.sum() / 4)
        ref, base, *_ = measure(pedal, mask)
        for name, take in takes.items():
            shape, energy, level, spread = measure(take, mask)
            diff = shape - ref
            print(f"{name} RMS {level:.2f} dBFS, 10-90 spread {spread:.2f} dB, "
                  f"shape error {rms(diff):.2f} dB, 4-6 kHz spread {treble_spread(take, mask):.2f} dB, "
                  f"treble crest {treble_crest(take, mask):.2f} dB")
            print("Level-matched band deltas (dB)", (energy - base).round(1))

    clips = [takes[name][140 * SR:148 * SR].copy() for name in ("Pedal", "Breakup", "Crackle")]
    fade = np.linspace(0, 1, 441)
    for clip in clips:
        clip[:441] *= fade
        clip[-441:] *= fade[::-1]
        clip /= rms(clip)
    audio = np.concatenate([np.pad(c, (0, SR // 2)) for c in clips])
    audio *= 0.85 / np.max(np.abs(audio))
    Path("build").mkdir(exist_ok=True)
    wavfile.write("build/Pedal-Breakup-Crackle.wav", SR, np.round(audio * 32767).astype(np.int16))


if __name__ == "__main__":
    main()
