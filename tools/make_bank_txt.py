"""Ecrit bank.txt (lu par le plugin) a partir de bank.json."""
import json, sys
d = json.load(open(sys.argv[1]))
ACC = {'Arrivee': 'Arrivée', 'Montee': 'Montée', 'Eglise': 'Église', 'Epee': 'Épée', 'Robot S Eteint': "Robot s'Éteint",
       'Metal': 'Métal', 'Mecanique': 'Mécanique', 'Geant': 'Géant', 'Accelerent': 'Accélèrent', 'Numerique': 'Numérique',
       'Proximite': 'Proximité', 'Frole': 'Frôle', 'Tole': 'Tôle', 'Sous l Eau': "Sous l'Eau", 'Lointain': 'Lointain',
       'Bande Annonce': 'Bande-annonce', 'Stomp Geant': 'Stomp Géant', 'Signes Vitaux': 'Signes Vitaux', 'Carillon RnB': 'Carillon RnB'}
def nice(n):
    n = __import__('re').sub(r'^Descente Ralenti \d+ - ', 'Ralenti ', n)
    n = n.replace('Claps Gospel Shuffle + Foule', 'Claps Shuffle + Foule').replace('Claps qui Accelerent + Explosion', 'Claps Accélérés + Cris')
    for a, b in sorted(ACC.items(), key=lambda kv: -len(kv[0])):
        n = __import__('re').sub(r'\b' + __import__('re').escape(a) + r'\b', b, n)
    return n
T = {'evolue': 'E', 'frappe': 'F', 'rythme': 'R', 'ambiance': 'A'}
P = {'pre': 'pre', 'post': 'post', 'peak': 'peak', 'none': 'none', 'loop': 'loop', 'pattern': 'pattern'}
with open(sys.argv[2], 'w') as f:
    f.write('# DFX bank v1 : categorie | nom | fichier | type | partie | impact(s) | duree(s) | claps | foule | foule_dB\n')
    for c in d['claps']: f.write(f'CLAP\t{c}\n')
    for it in d['items']:
        p = it.get('pattern', {})
        hits = ','.join(f'{b}:{v}' for b, v in p.get('hits', []))
        f.write('\t'.join(['ITEM', it['category'], nice(it['name']), it['file'], T[it['type']], P[it['stretch']],
                           f"{it['impact']:.4f}", f"{it['duration']:.4f}", hits, p.get('bed', ''), str(p.get('bed_db', 0))]) + '\n')
print('ok', len(d['items']))
