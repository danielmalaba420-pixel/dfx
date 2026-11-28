"""Fiche de chaque FX de DFX : type de son, point d'impact, partie a etirer, duree naturelle."""
import glob, json, os, re, numpy as np, soundfile as sf

BANK = '/home/claude/dfx/DFX_Banque'
SR = 48000; REF_BPM = 120.0; BAR120 = 2.0

# type par categorie (les exceptions sont reglees plus bas)
CAT_TYPE = {
    'MONTEES': ('evolue', 'pre'),     # monte jusqu'au point d'impact (fin) -> on etire ce qui precede
    'REVERSE': ('evolue', 'pre'),
    'SWELLS': ('evolue', 'pre'),
    'WHOOSH': ('frappe', 'peak'),     # trop court pour etre etire : on cale son sommet sur le temps
    'DESCENTES': ('evolue', 'post'),  # frappe puis descend -> on etire ce qui suit l'impact
    'IMPACTS': ('frappe', 'none'), 'SUB DROPS': ('frappe', 'none'), 'STOPS': ('frappe', 'none'),
    'GLITCH': ('frappe', 'none'), 'VOIX': ('frappe', 'none'),
    'TEXTURES': ('ambiance', 'loop'),
    'TRANSFORMERS': ('frappe', 'none'), 'ACCLAMATIONS': ('frappe', 'none'),
}

def env_db(m, win=0.01):
    w = max(1, int(win * SR)); e = np.sqrt(np.convolve(m ** 2, np.ones(w) / w, 'same'))
    return 20 * np.log10(e + 1e-9)

def onset(m):
    e = env_db(m, 0.005); return float(np.argmax(e > e.max() - 20) / SR)

def peak(m):
    e = env_db(m, 0.05); i = int(np.argmax(e))
    while i + 1 < len(e) and e[i + 1] > e.max() - 1.5: i += 1      # fin du plateau
    return float(i / SR)

# motifs de claps (temps dans la mesure, velocite) + foule de fond, rejoues au tempo du projet
PATTERNS = {
    'Claps 2 et 4 + Foule': dict(hits=[[1, 1.0], [3, 1.0]], bed='beds/louange.wav', bed_db=-4),
    'Claps 4 Temps + Foule': dict(hits=[[0, .8], [1, 1.0], [2, .8], [3, 1.0]], bed='beds/louange.wav', bed_db=-4),
    'Claps Gospel Shuffle + Foule': dict(hits=[[1, 1.0], [1.6667, .55], [3, 1.0], [3.6667, .55]], bed='beds/louange.wav', bed_db=-4),
    'Stade + Claps': dict(hits=[[0, 1.0], [1, 1.0], [2, 1.0], [3, 1.0]], bed='beds/stade.wav', bed_db=-1),
}
items = []
for d in sorted(glob.glob(BANK + '/*/')):
    cat = re.sub(r'^\d+ ', '', os.path.basename(d.rstrip('/')))
    for f in sorted(glob.glob(d + '*.wav')):
        name = os.path.basename(f)[:-4].split(' - ', 1)[1]
        x, sr = sf.read(f); m = x.mean(1); dur = len(m) / sr
        typ, part = CAT_TYPE[cat]
        it = dict(category=cat, name=name, file=os.path.relpath(f, BANK), duration=round(dur, 4))

        if cat == 'MONTEES' and name == 'Aigle':
            impact = 4.0                                     # le cri est place a 4,0 s
        elif part == 'pre':
            impact = peak(m)
        elif part == 'peak':
            impact = peak(m)
        elif part == 'post':
            impact = onset(m)
        else:
            impact = onset(m)

        # cas particuliers
        if cat == 'TRANSFORMERS' and name.startswith('Descente'):
            typ, part, impact = 'evolue', 'post', onset(m)
        if cat == 'TRANSFORMERS' and name == 'Montee Transformation':
            typ, part, impact = 'evolue', 'pre', peak(m)
        if cat == 'ACCLAMATIONS' and name.startswith('Claps') and 'Explosion' not in name:
            typ, part = 'rythme', 'pattern'; impact = 0.0
        if cat == 'ACCLAMATIONS' and 'Explosion' in name and 'Claps' in name:
            typ, part, impact = 'evolue', 'pre', 8.0                # 4 mesures qui montent puis explosion
        if cat == 'ACCLAMATIONS' and name.startswith('Stade'):
            typ, part, impact = 'rythme', 'pattern', 0.0

        stretch_len = impact if part == 'pre' else (dur - impact if part == 'post' else dur)
        if typ == 'rythme':
            it['pattern'] = PATTERNS[name]
        it.update(type=typ, stretch=part, impact=round(impact, 4),
                  natural_bars=round(stretch_len / BAR120, 3))
        items.append(it)

json.dump(dict(version=1, ref_bpm=REF_BPM, sample_rate=SR,
               max_stretch=2.0, min_stretch=0.5,
               claps=[f'claps/clap_{i:02d}.wav' for i in range(1, 9)], items=items),
          open('/home/claude/dfx/bank.json', 'w'), ensure_ascii=False, indent=1)

from collections import Counter
print(len(items), 'FX'); print(Counter(i['type'] for i in items))
for i in items:
    if i['category'] in ('MONTEES', 'DESCENTES', 'TRANSFORMERS', 'ACCLAMATIONS', 'WHOOSH'):
        print(f"{i['category']:13s} {i['name'][:30]:30s} {i['type']:8s} {i['stretch']:11s} impact {i['impact']:6} dur {i['duration']:6} bars {i['natural_bars']}")
