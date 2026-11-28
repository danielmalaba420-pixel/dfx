"""Fabrique la facade de DFX (Assets/skin_bg.png) : rendu 3D + textes fixes.
Ce qui bouge (categories, liste, forme d'onde, anneaux, voyants, valeurs) est dessine par le plugin."""
import math, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops

base = Image.open(sys.argv[1] if len(sys.argv) > 1 else 'skin_base.png').convert('RGB')
OUT = sys.argv[2] if len(sys.argv) > 2 else '../../Assets/skin_bg.png'
W, H = base.size
FD = '/usr/share/fonts/opentype/inter/'
def F(n, s): return ImageFont.truetype(FD + n, s)
DIM = (120, 128, 126); INK = (190, 196, 194)

glow = Image.new('RGB', (W, H), 0); sharp = Image.new('RGBA', (W, H), (0, 0, 0, 0))
g = ImageDraw.Draw(glow); s = ImageDraw.Draw(sharp)

def text(d, xy, t, font, fill, anchor='la', spacing=0):
    widths = [font.getlength(c) for c in t]; total = sum(widths) + spacing * (len(t) - 1)
    x, y = xy
    if anchor[0] == 'm': x -= total / 2
    elif anchor[0] == 'r': x -= total
    for c, w in zip(t, widths):
        d.text((x, y), c, font=font, fill=fill, anchor='l' + anchor[1]); x += w + spacing

# en-tete
text(s, (340, 66), 'STUDIO DANOVA', F('Inter-SemiBold.otf', 21), (170, 176, 174, 255), 'lm', 4)
text(s, (340, 98), 'BANQUE DE FX  ·  SYNC TEMPO  ·  GLISSER-DÉPOSER', F('Inter-Medium.otf', 17), DIM + (255,), 'lm', 2.5)
for x0, lab in [(1448, 'TEMPO'), (1688, 'BANQUE')]:
    text(s, (x0 + 18, 80), lab, F('Inter-SemiBold.otf', 14), (90, 150, 120, 255), 'lm', 3)

# ecran : teinte verte interieure
tint = Image.new('RGB', (W, H), 0); ImageDraw.Draw(tint).rounded_rectangle((480, 192, 1920, 808), 20, fill=(0, 26, 14))
base = ImageChops.add(base, tint.filter(ImageFilter.GaussianBlur(40)))
s.line((520, 272, 1880, 272), fill=(30, 90, 62, 255), width=2)
s.line((892, 290, 892, 790), fill=(26, 70, 50, 255), width=2)

# boutons rotatifs : graduations, anneau eteint, noms
KN = [(620, 'TAILLE'), (850, 'BRILLANCE'), (1080, 'ESPACE'), (1310, 'VOLUME')]; KY = 1035
for kx, lab in KN:
    R = 100; s.arc((kx - R, KY - R, kx + R, KY + R), 135, 405, fill=(32, 44, 40, 255), width=5)
    for k in range(11):
        a = math.radians(135 + 27 * k); r1, r2 = R + 9, R + 16
        s.line((kx + r1 * math.cos(a), KY + r1 * math.sin(a), kx + r2 * math.cos(a), KY + r2 * math.sin(a)), fill=(95, 102, 100, 255), width=2)
    text(s, (kx, KY + 140), lab, F('Inter-SemiBold.otf', 19), INK + (255,), 'mm', 4)

text(s, (1420, 878), 'LONGUEUR  (MESURES)', F('Inter-SemiBold.otf', 16), DIM + (255,), 'lm', 3)
text(s, (1508, 1052), 'ÉCOUTER', F('Inter-Bold.otf', 21), (215, 222, 220, 255), 'lm', 3)
text(s, (1762, 1052), 'FAVORIS', F('Inter-Bold.otf', 21), (215, 222, 220, 255), 'lm', 3)
text(s, (94, 1057), 'SYNC TEMPO', F('Inter-SemiBold.otf', 19), INK + (255,), 'lm', 3)
text(s, (94, 1212), 'D-PLUGINS  ·  v1.0', F('Inter-Medium.otf', 15), (85, 92, 90, 255), 'lm', 3)

gl = glow.filter(ImageFilter.GaussianBlur(9))
base = ImageChops.add(base, Image.eval(gl, lambda v: int(v * 0.75))).convert('RGBA')
base.alpha_composite(sharp)
base.convert('RGB').save(OUT, optimize=True)
print('ok', OUT, base.size)
