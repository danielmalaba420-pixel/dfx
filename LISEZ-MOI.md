# DFX by Danova — code source

Banque de 136 FX (13 catégories) en plugin instrument : Audio Unit, VST3 et application autonome.
Chaque FX est rendu au tempo du projet, son point d'impact pile sur le temps, puis glissé en WAV sur la piste.

## Où est quoi

| Dossier / fichier | Contenu |
|---|---|
| `Banque/` | Les 136 FX en FLAC (sans perte), les claps et foules des Acclamations (`_assets/`), et `bank.txt` (la fiche de chaque FX : type, point d'impact, motif de claps). |
| `Source/Engine/DFXEngine.h` | Le moteur : étirement au tempo (Signalsmith Stretch, licence MIT), point d'impact, claps rejoués, boucles d'ambiance, TAILLE / BRILLANCE / ESPACE / VOLUME. |
| `Source/Engine/BankIndex.h` | Lecture de `bank.txt`. |
| `Source/PluginProcessor.cpp` | Le lien avec Logic : tempo, lecture, rendu en arrière-plan, favoris, export WAV. |
| `Source/PluginEditor.cpp` | L'interface Obsidienne : la façade 3D vient de `Assets/skin_bg.png`, le code dessine ce qui bouge. |
| `tools/skin/` | Fabrique la façade (rendu Blender `scene.py --skin`, puis `make_skin.py`). |
| `tools/bank/` | Scripts qui ont préparé la banque (fiche des FX, Aigle, Acclamations…). |
| `tools/make_bank_txt.py` | Régénère `Banque/bank.txt` à partir de `tools/bank/bank.json`. |
| `tools/render_test.cpp` | Teste le moteur sur toute la banque à 75, 90, 120 et 140 BPM. |
| `packaging/` | Licence (2 ordinateurs, pas de revente) et installateur Mac. |
| `.github/workflows/build.yml` | Fabrication automatique Mac (Apple Silicon + Intel), test de l'installateur, `auval`. |

## Types de sons

- **Évolue** (montées, descentes, reverse, swells, descentes Transformers) : étiré pour durer 1, 2, 4 ou 8 mesures (entre ×0,5 et ×2, sinon le bouton est grisé).
- **Frappe** (impacts, sub drops, stops, glitch, voix, whoosh…) : jamais étiré, posé sur le temps ; LONGUEUR règle la queue.
- **Rythme** (claps des Acclamations) : claps rejoués au tempo + foule.
- **Ambiance** (textures) : prolongée en boucle douce.

## Licences

JUCE 8 (licence Starter jusqu'à 20 000 $ de revenus par an), Signalsmith Stretch et Linear (MIT), police Inter (SIL OFL).
