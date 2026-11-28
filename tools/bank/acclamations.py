"""DFX - categorie 13 ACCLAMATIONS (claps en rythme + cheering, au tempo), a partir des sons D-LIVE."""
import glob, os, subprocess, sys, numpy as np, soundfile as sf
sys.path.insert(0, '/home/claude/dfx/audio')
from engine import reverb, filt

def stretch(x, out_len):
    tempo = (x.shape[1] / SR) / out_len
    sf.write('/tmp/in.wav', x.T, SR, subtype='FLOAT')
    subprocess.run(['ffmpeg', '-y', '-v', 'error', '-i', '/tmp/in.wav', '-af',
                    f'rubberband=tempo={tempo:.6f}:transients=crisp', '/tmp/st.wav'], check=True)
    y, _ = sf.read('/tmp/st.wav'); y = y.T; n = int(round(out_len * SR))
    if y.shape[1] < n: y = np.pad(y, ((0, 0), (0, n - y.shape[1])))
    return y[:, :n]

SR = 48000; BPM = 120.0; BEAT = 60 / BPM; BAR = 4 * BEAT
D = '/mnt/user-data/uploads/D-LIVE sauvegarde 26-10-2026/'
OUT = '/home/claude/dfx/DFX_Banque/13 ACCLAMATIONS'; os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(13)

def rd(p):
    x, sr = sf.read(D + p, always_2d=True); assert sr == SR; return x
claps = [rd(p[len(D):]) for p in sorted(glob.glob(D + '04 Claps + cheering meme salle/claps_salle/*.wav'))]
bed = rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_05_Louange_intense_boucle.wav')
stade = rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_07_Stade_boucle.wav')
rms = lambda x: np.sqrt(np.mean(x ** 2)) + 1e-12

def clap_track(n, hits):
    """hits = liste de (temps en beats, velocite). Petites variations humaines."""
    y = np.zeros((n, 2))
    for t, v in hits:
        h = claps[rng.integers(len(claps))] * v * 10 ** (rng.uniform(-1.2, 0) / 20)
        s = max(0, int((t * BEAT + rng.normal(0, 0.003)) * SR))
        if s >= n: continue
        e = min(n, s + len(h)); y[s:e] += h[: e - s]
    return y

def pattern(bars, beats_per_bar_pos):
    return [(b * 4 + p, v) for b in range(bars) for p, v in beats_per_bar_pos]

def bed_seg(src, n, start=None):
    s = rng.integers(0, len(src) - n) if start is None else start
    return src[s:s + n].copy()

def room(x, send=0.18):
    w = reverb(x.T, decay=1.8, mix=1.0, predelay=0.02, damp=6500).T
    return x + send * w

def finish(x, fade_out=0.25, fade_in=0.02):
    fi = int(fade_in * SR); x[:fi] *= np.linspace(0, 1, fi)[:, None]
    fo = int(fade_out * SR); x[-fo:] *= np.linspace(1, 0, fo)[:, None]
    x = x / np.abs(x).max(); x = np.tanh(1.2 * x) / np.tanh(1.2)
    return x / np.abs(x).max() * 10 ** (-1 / 20)

def mix_claps_bed(cl, bd, bed_db=-4):
    bd = bd * rms(cl) / rms(bd) * 10 ** (bed_db / 20)
    return room(cl + bd)

def save(i, name, y):
    sf.write(f'{OUT}/Acclamations {i:02d} - {name}.wav', y, SR, subtype='PCM_24')
    print(i, name, round(len(y) / SR, 2), 's')

N2 = int(2 * BAR * SR); N4 = int(4 * BAR * SR)

# 1-3 : claps en rythme + cheering, 2 mesures
save(1, 'Claps 2 et 4 + Foule', finish(mix_claps_bed(clap_track(N2, pattern(2, [(1, 1), (3, 1)])), bed_seg(bed, N2))))
save(2, 'Claps 4 Temps + Foule', finish(mix_claps_bed(clap_track(N2, pattern(2, [(0, .8), (1, 1), (2, .8), (3, 1)])), bed_seg(bed, N2))))
save(3, 'Claps Gospel Shuffle + Foule', finish(mix_claps_bed(
    clap_track(N2, pattern(2, [(1, 1), (1 + 2 / 3, .55), (3, 1), (3 + 2 / 3, .55)])), bed_seg(bed, N2))))

# 4 : claps qui accelerent + foule qui monte -> explosion sur le temps 1 (4 mesures + retombee)
hits = []
for bar, div in enumerate([1, 2, 4, 8]):
    for k in range(4 * div):
        p = (bar * 4 + k / div) / 16
        hits.append((bar * 4 + k / div, 0.45 + 0.55 * p))
cl = clap_track(N4, hits)
rise = stretch(rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_15_Montee_excitation.wav').T, 4 * BAR).T
rise *= np.linspace(0.3, 1, len(rise))[:, None] ** 1.5
build = mix_claps_bed(cl, rise, -2)
cri = rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_12_Cri_de_joie_collectif.wav')
cri = cri * np.abs(build).max() / np.abs(cri).max() * 1.1
y = np.concatenate([build, np.zeros((len(cri), 2))]); y[N4:N4 + len(cri)] += cri[: len(y) - N4]
save(4, 'Claps qui Accelerent + Explosion', finish(y[: N4 + len(cri)], 0.6))

# 5 : la foule qui monte jusqu'au temps 1 (4 mesures)
src = rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_11_Applaudissements_qui_montent.wav')
w = int(0.05 * SR); e = np.convolve((src ** 2).mean(1), np.ones(w) / w, 'same')
pk = int(np.argmax(e))                          # on coupe au sommet : la foule ne doit pas retomber
up = stretch(src[:pk].T, 4 * BAR).T
up *= np.linspace(0.25, 1, len(up))[:, None] ** 1.3
save(5, 'Foule qui Monte', finish(room(up), 0.03))

# 6 : explosion de cris (pour poser sur le temps 1)
ex = rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_12_Cri_de_joie_collectif.wav')
ov = rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_13_Ovation.wav')[: len(ex)]
save(6, 'Explosion de Cris', finish(room(ex + 0.5 * ov * rms(ex) / rms(ov)), 0.8))

# 7 : ovation qui retombe apres le refrain
save(7, 'Ovation qui Retombe', finish(room(rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_13_Ovation.wav')), 1.5))

# 8 : stade - claps 4 temps + foule de stade, 2 mesures
save(8, 'Stade + Claps', finish(mix_claps_bed(clap_track(N2, pattern(2, [(0, 1), (1, 1), (2, 1), (3, 1)])), bed_seg(stade, N2), -1)))

# 9 : youyou sur la foule
yy = rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_20_Youyou.wav')
bd = bed_seg(bed, len(yy)); bd *= rms(yy) / rms(bd) * 10 ** (-6 / 20)
save(9, 'Youyou + Foule', finish(room(yy + bd), 1.0))

# 10 : sifflets + acclamation
sif = rd('01 Sons ElevenLabs prepares (v2)/D-LIVE_14_Sifflets.wav')
bd = bed_seg(stade, len(sif)); bd *= rms(sif) / rms(bd) * 10 ** (-5 / 20)
save(10, 'Sifflets + Acclamation', finish(room(sif + bd), 1.0))
