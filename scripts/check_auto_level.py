"""Run with one or more Windows VST3 bundle paths, NumPy and Pedalboard."""
from pathlib import Path
import sys
import numpy as np
from pedalboard import load_plugin

if len(sys.argv) < 2:
    raise SystemExit("Pass a Windows VST3 bundle path")
for path in map(Path, sys.argv[1:]):
    p = load_plugin(str(path / "Contents/x86_64-win" / path.name))
    assert not p.auto_level
    p.auto_level = True
    state = p.raw_state
    p.auto_level = False
    p.raw_state = state
    assert p.auto_level
    errors = []
    for rate, size in [(44100, 64), (48000, 127), (96000, 512)]:
        t = np.arange(rate * 4) / rate
        x = (.08 * np.sin(2 * np.pi * 220 * t)).astype("f")
        if size != 127:
            x = np.stack([x, .5 * x])
        y = p(x, rate, buffer_size=size)
        assert np.isfinite(y).all()
        rms = lambda a: np.mean(a[..., -rate:] ** 2) ** .5
        error = 20 * np.log10(rms(y) / rms(x))
        errors.append(round(float(error), 3))
        assert abs(error) < .25, (p.name, rate, error)
    print(p.name, "settled RMS error in dB", errors)
