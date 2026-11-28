"""Aigle v2 : montee de 2 mesures (120 BPM = 4,0 s) puis cri de l'aigle pile sur le temps 1."""
import numpy as np, soundfile as sf
from scipy.signal import butter, sosfiltfilt
from fit_el import load, stretch
from engine import filt, expramp, ramp, noise, reverb, rng

SR = 48000; RISE = 4.0
x = load('/home/claude/dfx/audio/el_raw/08_Aigle.mp3')
on = int(np.load('/tmp/aigle_on.npy'))

# 1. la montee d'origine (vent + drone), etiree tres legerement a 4,0 s
rise = stretch(x[:, :on], RISE)
n = rise.shape[1]

# 2. souffle qui monte (bruit filtre, sans aucune note) pour plus d'energie
air = filt(noise(n), expramp(n, 400, 9000, 1.6), 1.3, 'bp') * ramp(n, 0.0, 1.0, 2.6)
air = filt(air, expramp(n, 60, 500, 2.0), 0.7, 'hp')
rise = rise + 0.45 * air * np.abs(rise).max() / (np.abs(air).max() + 1e-9)

# 3. aspiration inversee du cri juste avant le temps 1 (reverse reverb)
cry = x[:, on:].copy()
head = cry[:, : int(0.45 * SR)]
tail = reverb(np.pad(head, ((0, 0), (0, int(2.0 * SR)))), decay=2.2, mix=1.0, predelay=0.0)
suck = tail[:, ::-1][:, -int(1.2 * SR):]
suck *= np.linspace(0, 1, suck.shape[1]) ** 2
rise[:, -suck.shape[1]:] += 0.6 * suck * np.abs(rise).max() / (np.abs(suck).max() + 1e-9)
fo = int(0.03 * SR); rise[:, -fo:] *= np.linspace(1, 0.6, fo)

# 4. le cri, avec un echo de canyon
cry_wet = reverb(np.pad(cry, ((0, 0), (0, int(1.5 * SR)))), decay=2.6, mix=0.22, predelay=0.06, damp=7000)

# 5. coup grave sur le temps 1 (sans note : grondement + souffle)
L = int(1.6 * SR); t = np.arange(L) / SR
f = 42 * (1 + 2.5 * np.exp(-t * 18))
boom = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t * 2.6)
thump = filt(rng.standard_normal(L), 900.0, 0.7, 'lp') * np.exp(-t * 22) * 0.6
hit = np.tanh(1.5 * (boom + thump))
hit = np.stack([hit, hit]) * 0.55 * np.abs(cry).max()

out_len = n + cry_wet.shape[1]
y = np.zeros((2, out_len))
y[:, :n] += rise
y[:, n:n + cry_wet.shape[1]] += cry_wet
y[:, n:n + L] += hit[:, : min(L, out_len - n)]

# 6. finition : coupe le grave inutile, limite doucement, -1 dBFS
sos = butter(2, 28, 'hp', fs=SR, output='sos'); y = sosfiltfilt(sos, y, axis=1)
nz = np.nonzero(np.abs(y).max(0) > 1e-4)[0]; y = y[:, : nz[-1] + int(0.05 * SR)]
f2 = int(0.4 * SR); y[:, -f2:] *= np.linspace(1, 0, f2)
fi = int(0.01 * SR); y[:, :fi] *= np.linspace(0, 1, fi)
y = y / np.abs(y).max(); y = np.tanh(1.4 * y) / np.tanh(1.4)
y = y / np.abs(y).max() * 10 ** (-1 / 20)
sf.write('/home/claude/dfx/audio/out/08_Aigle_v2.wav', y.T, SR, subtype='PCM_24')
print('duree', round(y.shape[1] / SR, 2), 's ; cri a', RISE, 's')
