"""DFX - moteur de synthese des FX (Montees)."""
import numpy as np
from numba import njit
from scipy.signal import fftconvolve

SR = 48000
rng = np.random.default_rng(2026)

def bars_to_sec(bars, bpm=120.0):
    return bars * 4 * 60.0 / bpm

def tvec(dur):
    return np.arange(int(round(dur * SR))) / SR

def note(n):  # midi -> Hz
    return 440.0 * 2 ** ((n - 69) / 12)

# ---------- filters (time-varying state variable, TPT) ----------
@njit(cache=True)
def svf(x, cutoff, q, mode):
    y = np.zeros_like(x)
    ic1 = 0.0; ic2 = 0.0
    k = 1.0 / q
    for i in range(x.shape[0]):
        fc = cutoff[i]
        if fc > 20000.0: fc = 20000.0
        if fc < 20.0: fc = 20.0
        g = np.tan(np.pi * fc / 48000.0)
        a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2
        v3 = x[i] - ic2
        v1 = a1 * ic1 + a2 * v3
        v2 = ic2 + a2 * ic1 + a3 * v3
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2
        if mode == 0: y[i] = v2                      # LP
        elif mode == 1: y[i] = v1 * k                # BP (normalised)
        else: y[i] = x[i] - k * v1 - v2              # HP
    return y

def filt(x, cutoff, q=0.707, mode='lp'):
    m = {'lp': 0, 'bp': 1, 'hp': 2}[mode]
    cutoff = np.broadcast_to(np.asarray(cutoff, dtype=np.float64), (x.shape[-1],)).copy()
    if x.ndim == 1:
        return svf(x.astype(np.float64), cutoff, q, m)
    return np.stack([svf(c.astype(np.float64), cutoff, q, m) for c in x])

# ---------- oscillators ----------
@njit(cache=True)
def _polyblep(t, dt):
    if t < dt:
        t /= dt; return t + t - t * t - 1.0
    if t > 1.0 - dt:
        t = (t - 1.0) / dt; return t * t + t + t + 1.0
    return 0.0

@njit(cache=True)
def saw(freq, phase0):
    n = freq.shape[0]; y = np.zeros(n); ph = phase0
    for i in range(n):
        dt = freq[i] / 48000.0
        y[i] = 2.0 * ph - 1.0 - _polyblep(ph, dt)
        ph += dt
        if ph >= 1.0: ph -= 1.0
    return y

def sine(freq, phase0=0.0):
    freq = np.broadcast_to(freq, freq.shape)
    return np.sin(2 * np.pi * np.cumsum(freq) / SR + phase0)

def supersaw(freq, voices=7, detune=0.18, width=1.0):
    """freq: array(Hz). returns stereo"""
    out = np.zeros((2, freq.shape[0]))
    offs = np.linspace(-1, 1, voices)
    for j, o in enumerate(offs):
        cents = o * detune * 100 * (1 + 0.15 * rng.standard_normal())
        f = freq * 2 ** (cents / 1200)
        s = saw(f.astype(np.float64), rng.random())
        pan = 0.5 + 0.5 * o * width
        out[0] += s * np.cos(pan * np.pi / 2)
        out[1] += s * np.sin(pan * np.pi / 2)
    return out / np.sqrt(voices)

def noise(n, stereo=True):
    return rng.standard_normal((2, n) if stereo else n)

# ---------- envelopes ----------
def ramp(n, a, b, curve=1.0):
    x = np.linspace(0, 1, n) ** curve
    return a + (b - a) * x

def expramp(n, a, b, curve=1.0):
    x = np.linspace(0, 1, n) ** curve
    return a * (b / a) ** x

# ---------- space ----------
def reverb(x, decay=2.8, mix=0.35, damp=6000, predelay=0.02, size=1.0):
    L = int(SR * decay * 1.4)
    t = np.arange(L) / SR
    ir = rng.standard_normal((2, L)) * np.exp(-6.9 * t / decay)
    ir = filt(ir, expramp(L, damp * size, damp * 0.25), 0.6, 'lp')
    ir[:, : int(0.004 * SR)] *= np.linspace(0, 1, int(0.004 * SR))
    pd = int(predelay * SR)
    ir = np.concatenate([np.zeros((2, pd)), ir], axis=1)
    ir /= np.sqrt((ir ** 2).sum(axis=1, keepdims=True))
    if x.ndim == 1: x = np.stack([x, x])
    wet = np.stack([fftconvolve(x[0], ir[0])[: x.shape[1]], fftconvolve(x[1], ir[1])[: x.shape[1]]])
    return (1 - mix) * x + mix * wet

def finish(x, peak_db=-1.0, drive=1.3, fade_in=0.01, fade_out=0.004):
    """saturation douce, normalisation, fin nette pile sur le temps."""
    if x.ndim == 1: x = np.stack([x, x])
    x = x - x.mean(axis=1, keepdims=True)
    x = np.tanh(drive * x / (np.abs(x).max() + 1e-9)) / np.tanh(drive)
    n = x.shape[1]
    fi = int(fade_in * SR); fo = int(fade_out * SR)
    x[:, :fi] *= np.linspace(0, 1, fi)
    x[:, n - fo:] *= np.linspace(1, 0, fo)
    return x / np.abs(x).max() * 10 ** (peak_db / 20)
