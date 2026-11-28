"""Construit la banque DFX v1 : 11 categories x 10 FX, WAV 48 kHz 24 bits, -1 dBFS."""
import os, re, subprocess, numpy as np, soundfile as sf
from scipy.signal import resample_poly
from math import gcd

U = '/mnt/user-data/uploads/FX/'
N = '/home/claude/dfx/new/'
OUT = '/home/claude/dfx/DFX_Banque'
SR = 48000

BANK = {
 'MONTEES': [('Aigle', '/home/claude/dfx/audio/out/08_Aigle_v2.wav'),
   ('Arrivee', U+'FX - ARRIVEE.wav'), ('Lev', U+'FX - LEV.wav'), ('Riser', U+'FX - RISER.wav'),
   ('Bruit Blanc', U+'Cymatics - Sanctuary FX 2 - Long White Noise Up.wav'),
   ('Synth Riser', U+'Cymatics - 808 Mob FX 2 - Synth Riser.wav'), ('Luger', U+'FX Riser 001 Lex Luger Effect.wav'),
   ('Puttin On', U+'FX Riser 003 Puttin On.wav'), ('Souffle Haut', U+'Fx-1.wav'), ('Pan', U+'FX - PAN.wav')],
 'DESCENTES': [('Bruit Blanc Bas', U+'Cymatics - Sanctuary FX 3 - White Noise Down.wav'),
   ('Downlifter', U+'Cymatics - Sanctuary FX 4 - Downlifter.wav'), ('Bombe de Verre', U+'Cymatics - Sanctuary FX 5 - Glass Bomb.wav'),
   ('Drill Chute', U+'Drill_FX.wav'), ('Drill Chute 2', U+'Drill_FX_1.wav'), ('Effondrement', U+'FX/Various FX/Cymatics - Collapse FX.wav'),
   ('Vers le Bas', U+'FX/Various FX/Cymatics - Downward FX.wav'), ('Chute 150', U+'HT - FX 02 150 BPM.wav'),
   ('Downfall', U+'Ish Sample - Downfall FX.wav'), ('Glissade', U+'TS - FX (21).wav')],
 'IMPACTS': [('Impact', U+'FX - IMPACT.wav'), ('Crash', U+'FX - CRASH.wav'), ('Efficace', U+'FX - EFFICACE.wav'),
   ('Blast', U+'FX/Impacts/Cymatics - Blast Impact.wav'), ('Stomp Geant', U+'FX/Impacts/Cymatics - Gargantuan Stomp Impact.wav'),
   ('Bande Annonce', U+'FX/Impacts/Cymatics - Trailer Impact.wav'), ('Lointain', U+'FX/Impacts/Cymatics - Distance Impact.wav'),
   ('Smack', U+'FX/Impacts/Cymatics - Smack Impact.wav'), ('Scratch Crash', U+'Cymatics - Scratch Crash FX.wav'),
   ('Crash Large', U+'UFD_Crash Fx_25_FRK.wav')],
 'SUB DROPS': [('Bass Roll', U+'Carmack Bass Roll.wav'), ('Sub Drop', U+'Cymatics - Sanctuary FX 1 - Sub Drop C.wav'),
   ('Drill Sub', U+'Drill_FX_5.wav'), ('Sub 150', U+'HT - FX 07 150 BPM.wav'), ('Sub Court', U+'HT - FX 09 150 BPM.wav'),
   ('Sub Sale', U+'HT - FX 20 150 BPM.wav'), ('Bass Drop', U+'Ish Sample - Bass Drop FX.wav'), ('Kick Drop', U+'Kick Drop.wav'),
   ('Sub Profond', U+'TS - FX (11).wav'), ('Sub Impact', U+'TS - FX (13).wav')],
 'WHOOSH': [('Swish Long', U+'ART_Bad_Habbit_Swish_FX.wav'), ('Fiou', U+'FX - FIOU.wav'), ('Swish', U+'FX - SWISH.wav'),
   ('Transition', U+'FX - TRANSITION.wav'), ('Wan', U+'FX - WAN.wav'), ('Passage', U+'Fx-2.wav'),
   ('Verre', U+'Glass Transition .wav'), ('Air', N+'WHOOSH_Air.mp3'), ('Epee', N+'WHOOSH_Epee.mp3'), ('Voiture', N+'WHOOSH_Voiture.mp3')],
 'REVERSE': [('Swish Inverse', U+'ART_Hi_Life_Rvs_Swish_FX.wav'), ('Turn Up', U+'ART_Turn_Up_Rvs FX.wav'),
   ('Approche', U+'FX/Reverse/Cymatics - Approach Reverse Impact.wav'), ('Chasse', U+'FX/Reverse/Cymatics - Hunt Reverse Impact.wav'),
   ('Chasseur', U+'FX/Reverse/Cymatics - Hunter Reverse Impact.wav'), ('Frole', U+'FX/Reverse/Cymatics - Near Miss Reverse Impact.wav'),
   ('Proximite', U+'FX/Reverse/Cymatics - Proximity Reverse Impact.wav'), ('Lame', U+'FX/Reverse/Cymatics - Slice Reverse Impact.wav'),
   ('Bruit Blanc Inverse', U+'FX/Reverse/Cymatics - White Noise Reverse Impact.wav'), ('Tonnerre Inverse', N+'REVERSE_Tonnerre.mp3')],
 'SWELLS': [('Gonfle 145', U+'AD1_145bpm_Fm_Fx.wav'), ('Drill Swell', U+'Drill_FX_2.wav'), ('Vague', U+'Fx 12.wav'),
   ('Profondeur', U+'Fx 28.wav'), ('Ondulation', U+'Fx-4.wav'), ('Eclat', U+'Fx-5.wav'), ('Souffle Bas', U+'TS - FX (16).wav'),
   ('Brume', U+'TS - FX (25).wav'), ('Masse', U+'TS - FX (4).wav'), ('Halo', U+'TS - FX (6).wav')],
 'STOPS': [('Hard Stop', U+'FX/Various FX/Cymatics - Hard Stop FX.wav'), ('Scratch', N+'STOPS_Scratch.mp3'),
   ('Bande', N+'STOPS_Bande.mp3'), ('Coupure Courant', N+'STOPS_Coupure_Courant.mp3'), ('Platine', N+'STOPS_Platine.mp3'),
   ('Aiguille', N+'STOPS_Aiguille.mp3'), ('Turbine', N+'STOPS_Turbine.mp3'), ('Gel Numerique', N+'STOPS_Gel_Numerique.mp3'),
   ('Freinage', N+'STOPS_Freinage.mp3'), ('Moto', N+'STOPS_Moto.mp3')],
 'GLITCH': [('Alarme', U+'Alarm Drop FX.wav'), ('Sirene', U+'ClubSirene-Blackbeatz.wav'),
   ('Signes Vitaux', U+'Cymatics - 808 Mob FX 8 - Vital Signs.wav'), ('Claquement', U+'FX/Various FX/Cymatics - Ghost Snap FX.wav'),
   ('Tir', U+'FX/Various FX/Cymatics - Shooter FX.wav'), ('Tranche', U+'FX/Various FX/Cymatics - Slice FX.wav'),
   ('Zap', U+'FX/Various FX/Cymatics - Zap Various FX.wav'), ('Freq Shift', U+'Freq Shifter Riser.wav'),
   ('Numerique', N+'GLITCH_Numerique.mp3'), ('Radio', N+'GLITCH_Radio.mp3')],
 'TEXTURES': [('Stade', U+'Cymatics - 808 Mob FX 13 - Stadium Rodeo.wav'), ('Eglise', U+'Cymatics - Church FX.wav'),
   ('Cobra', U+'Cymatics - Cobra Misc FX 15.wav'), ('Vinyle Chaud', U+'Cymatics - Humble FX 3 - Vinyl Warmth.wav'),
   ('Carillon RnB', U+'R&B Chime.wav'), ('Pluie sur Tole', N+'TEXTURES_Pluie_Tole.mp3'),
   ('Nuit Africaine', N+'TEXTURES_Nuit_Africaine.mp3'), ('Vinyle', N+'TEXTURES_Vinyle.mp3'),
   ('Sous l Eau', N+'TEXTURES_Sous_Leau.mp3'), ('Vent Canyon', N+'TEXTURES_Vent_Canyon.mp3')],
 'VOIX': [(n.split('.')[0].title(), U+'FX VOCAL/'+n) for n in
   ['OLE.wav', 'Oshey.wav', 'EMAJAA.wav', 'AMUJEI.wav', 'haaay.wav', 'FWEGO.wav', 'uweh.wav', 'SHABALISTICA.wav',
    'WHISTLE1.wav', 'AHHH raise.wav']],
}

def load(path):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-f', 'f32le', '-ac', '2', '-ar', str(SR), '-'],
                         capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).reshape(-1, 2).astype(np.float64)

def clean(x):
    a = np.abs(x).max(1)
    i0 = max(0, int(np.argmax(a > 0.003)) - int(0.005 * SR))      # coupe le silence du debut
    nz = np.nonzero(a > 0.0005)[0]
    i1 = min(len(x), nz[-1] + int(0.05 * SR)) if len(nz) else len(x)  # et la fin
    x = x[i0:i1].copy()
    f = min(len(x) // 4, int(0.02 * SR)); x[-f:] *= np.linspace(1, 0, f)[:, None]
    return x / np.abs(x).max() * 10 ** (-1 / 20)

if __name__ == '__main__':
    total = 0
    for ci, (cat, items) in enumerate(BANK.items(), 1):
        d = f'{OUT}/{ci:02d} {cat}'; os.makedirs(d, exist_ok=True)
        for i, (name, path) in enumerate(items, 1):
            x = load(path) if not path.endswith('Aigle_v2.wav') else sf.read(path)[0]
            x = x if path.endswith('Aigle_v2.wav') else clean(x)
            sf.write(f'{d}/{cat.title()} {i:02d} - {name}.wav', x, SR, subtype='PCM_24'); total += 1
        print(cat, len(items))
    print('total', total)
