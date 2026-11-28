import bpy, bmesh, math, sys
from mathutils import Vector

PCT = int(sys.argv[sys.argv.index('--pct')+1]) if '--pct' in sys.argv else 50
SAMPLES = int(sys.argv[sys.argv.index('--samples')+1]) if '--samples' in sys.argv else 32
SKIN = '--skin' in sys.argv
OUT = sys.argv[sys.argv.index('--out')+1] if '--out' in sys.argv else '/home/claude/dfx/base.png'

bpy.ops.wm.read_factory_settings(use_empty=True)
scn = bpy.context.scene
W, H = 2000, 1280

def P(px, py):
    return (px/100 - 10, 6.4 - py/100)

EMERALD = (0.004, 0.62, 0.22, 1)

# ---------------- materials ----------------
def mat(name):
    m = bpy.data.materials.new(name); m.use_nodes = True
    return m, m.node_tree.nodes, m.node_tree.links, m.node_tree.nodes['Principled BSDF']

def set_in(b, k, v):
    if k in b.inputs: b.inputs[k].default_value = v

# black obsidian glass with smudges
m_glass, n, l, b = mat('obsidian')
set_in(b, 'Base Color', (0.0025, 0.0028, 0.003, 1))
set_in(b, 'Roughness', 0.05); set_in(b, 'IOR', 1.52)
set_in(b, 'Coat Weight', 1.0); set_in(b, 'Coat Roughness', 0.025)
noise = n.new('ShaderNodeTexNoise'); noise.inputs['Scale'].default_value = 2.2
noise.inputs['Detail'].default_value = 10; noise.inputs['Roughness'].default_value = 0.62
ramp = n.new('ShaderNodeMapRange')
ramp.inputs['From Min'].default_value = 0.42; ramp.inputs['From Max'].default_value = 0.72
ramp.inputs['To Min'].default_value = 0.015; ramp.inputs['To Max'].default_value = 0.11
l.new(noise.outputs['Fac'], ramp.inputs['Value']); l.new(ramp.outputs['Result'], b.inputs['Coat Roughness'])

# glass keys (slightly satin)
m_key, n, l, b = mat('key')
set_in(b, 'Base Color', (0.006, 0.007, 0.008, 1)); set_in(b, 'Roughness', 0.18)
set_in(b, 'Coat Weight', 1.0); set_in(b, 'Coat Roughness', 0.06)

# brushed gunmetal
def brushed(name, col, rough, radial=False):
    m, n, l, b = mat(name)
    set_in(b, 'Base Color', col); set_in(b, 'Metallic', 1.0); set_in(b, 'Roughness', rough)
    set_in(b, 'Anisotropic', 0.85)
    t = n.new('ShaderNodeTangent')
    if radial:
        t.direction_type = 'RADIAL'; t.axis = 'Z'
    else:
        t.direction_type = 'UV_MAP'
        t.direction_type = 'RADIAL'; t.axis = 'X'
    l.new(t.outputs['Tangent'], b.inputs['Tangent'])
    return m
m_metal = brushed('gunmetal', (0.05, 0.052, 0.055, 1), 0.32)
m_cap = brushed('cap', (0.12, 0.125, 0.13, 1), 0.22, radial=True)
m_knob, n, l, b = mat('knobbody')
set_in(b, 'Base Color', (0.012, 0.012, 0.013, 1)); set_in(b, 'Metallic', 0.9); set_in(b, 'Roughness', 0.28)

m_chrome, n, l, b = mat('chrome')
set_in(b, 'Base Color', (0.62, 0.64, 0.66, 1)); set_in(b, 'Metallic', 1.0); set_in(b, 'Roughness', 0.34)

def emit(name, strength, col=EMERALD):
    m, n, l, b = mat(name)
    set_in(b, 'Base Color', (0, 0, 0, 1)); set_in(b, 'Emission Color', col)
    set_in(b, 'Emission Strength', strength); set_in(b, 'Roughness', 0.2)
    return m
m_led = emit('led', 9)
m_led_soft = emit('led_soft', 2.5)

# screen: deep green-black, glossy
m_screen, n, l, b = mat('screen')
set_in(b, 'Base Color', (0.0, 0.0, 0.0, 1)); set_in(b, 'Roughness', 0.08)
set_in(b, 'Specular IOR Level', 0.12); set_in(b, 'Coat Weight', 0.35); set_in(b, 'Coat Roughness', 0.05)
set_in(b, 'Emission Color', (0.002, 0.03, 0.014, 1)); set_in(b, 'Emission Strength', 1.0)

# ---------------- geometry ----------------
def rrect_pts(x0, y0, x1, y1, r, seg=10):
    (ax, ay), (bx, by) = P(x0, y1), P(x1, y0)   # ax<bx, ay<by
    r = r/100
    cs = [(bx-r, by-r, 0), (ax+r, by-r, 90), (ax+r, ay+r, 180), (bx-r, ay+r, 270)]
    pts = []
    for cx, cy, a0 in cs:
        for i in range(seg+1):
            a = math.radians(a0 + 90*i/seg)
            pts.append((cx + r*math.cos(a), cy + r*math.sin(a)))
    return pts

def prism(name, pts, z0, z1, m, bevel=0.03, bseg=5):
    me = bpy.data.meshes.new(name); bm = bmesh.new()
    bot = [bm.verts.new((x, y, z0)) for x, y in pts]
    top = [bm.verts.new((x, y, z1)) for x, y in pts]
    bm.faces.new(list(reversed(bot))); bm.faces.new(top)
    k = len(pts)
    for i in range(k):
        j = (i+1) % k
        bm.faces.new([bot[i], bot[j], top[j], top[i]])
    bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = True
    ob = bpy.data.objects.new(name, me); scn.collection.objects.link(ob)
    ob.data.materials.append(m)
    if bevel > 0:
        md = ob.modifiers.new('bev', 'BEVEL'); md.width = bevel; md.segments = bseg
        md.limit_method = 'ANGLE'; md.angle_limit = math.radians(50); md.harden_normals = True
        md.profile = 0.6
    return ob

def rbox(name, x0, y0, x1, y1, r, z0, z1, m, bevel=0.03, bseg=5):
    return prism(name, rrect_pts(x0, y0, x1, y1, r), z0, z1, m, bevel, bseg)

def disc_pts(cx, cy, r, n=128, knurl=0.0):
    pts = []
    for i in range(n):
        a = 2*math.pi*i/n
        rr = r*(1 - (knurl if i % 2 else 0))
        pts.append((cx + rr*math.cos(a), cy + rr*math.sin(a)))
    return pts

# base plate + slab
rbox('plate', -40, -40, W+40, H+40, 10, -0.6, 0.0, m_metal, 0)
rbox('slab', 22, 22, W-22, H-22, 64, 0.0, 0.5, m_glass, 0.14, 8)

ZT = 0.5
# header mini displays
for x0, x1 in [(1440, 1650), (1680, 1890)]:
    rbox('mbez', x0, 52, x1, 138, 16, ZT, ZT+0.06, m_metal, 0.02, 4)
    rbox('mscr', x0+8, 60, x1-8, 130, 11, ZT, ZT+0.045, m_screen, 0.01, 3)

# logo
font = bpy.data.fonts.load('/usr/share/fonts/opentype/inter/InterDisplay-Black.otf')
cu = bpy.data.curves.new('logo', 'FONT'); cu.body = 'DFX'; cu.font = font
cu.size = 1.05; cu.extrude = 0.05; cu.bevel_depth = 0.012; cu.bevel_resolution = 4
cu.space_character = 1.02
lg = bpy.data.objects.new('logo', cu); scn.collection.objects.link(lg)
x, y = P(78, 132); lg.location = (x, y, ZT); lg.data.materials.append(m_chrome)
# small led beside logo
x, y = P(312, 70)
prism('logoled', disc_pts(x, y, 0.07, 48), ZT, ZT+0.03, m_led, 0.01, 3)

# category keys (13)
for i in range(13):
    y0 = 188 + i * 62
    rbox(f'cat{i}', 70, y0, 430, y0+54, 13, ZT, ZT+0.11, m_key, 0.032, 5)
    if i == 0 and not SKIN:
        rbox('catled', 86, y0+14, 93, y0+40, 3.4, ZT+0.11, ZT+0.125, m_led, 0.005, 2)

# sync tempo toggle
y0 = 1022
rbox('tog0', 70, y0, 430, y0+70, 14, ZT, ZT+0.12, m_key, 0.035, 5)
x, y = P(398, y0+35)
if not SKIN: prism('togled0', disc_pts(x, y, 0.07, 40), ZT+0.12, ZT+0.14, m_led, 0.01, 2)

# main screen
rbox('sbez', 466, 178, 1934, 822, 30, ZT, ZT+0.08, m_metal, 0.03, 5)
rbox('screen', 480, 192, 1920, 808, 20, ZT, ZT+0.06, m_screen, 0.012, 3)

# knobs
KN = [(620, 'TAILLE', 0.72), (850, 'BRILLANCE', 0.55), (1080, 'ESPACE', 0.38), (1310, 'VOLUME', 0.80)]
for i, (kx, lab, val) in enumerate(KN):
    cx, cy = P(kx, 1035)
    # recessed collar ring
    prism(f'collar{i}', disc_pts(cx, cy, 0.86, 128), ZT, ZT+0.03, m_metal, 0.012, 3)
    prism(f'knob{i}', disc_pts(cx, cy, 0.74, 144, knurl=0.012), ZT, ZT+0.42, m_knob, 0.02, 3)
    prism(f'cap{i}', disc_pts(cx, cy, 0.61, 128), ZT+0.42, ZT+0.46, m_cap, 0.025, 4)
    th = math.radians(-135 + 270*val)
    ix, iy = math.sin(th), math.cos(th)
    pts = []
    # indicator: small rounded bar from r=0.30 to r=0.54
    for (a, b_) in [(-1, 0.30), (1, 0.30), (1, 0.54), (-1, 0.54)]:
        px = cx + ix*b_ + a*0.022*iy
        py = cy + iy*b_ - a*0.022*ix
        pts.append((px, py))
    oc = (255, 120, 30); rc = (232, 32, 28)
    cc = [((oc[k] + (rc[k]-oc[k])*val)/255)**2.2 for k in range(3)]
    m_ind = emit(f'ind{i}', 9, (cc[0], cc[1], cc[2], 1))
    if not SKIN: prism(f'ind{i}', pts, ZT+0.46, ZT+0.475, m_ind, 0.004, 2)

# length selector
for i in range(4):
    x0 = 1420 + i*126
    rbox(f'len{i}', x0, 900, x0+110, 968, 14, ZT, ZT+0.11, m_key, 0.032, 5)
    if i == 1 and not SKIN:
        rbox('lenled', x0+35, 950, x0+75, 956, 3, ZT+0.11, ZT+0.122, m_led, 0.004, 2)

# action buttons
rbox('play', 1420, 1005, 1652, 1100, 18, ZT, ZT+0.15, m_key, 0.04, 6)
rbox('newv', 1678, 1005, 1910, 1100, 18, ZT, ZT+0.15, m_key, 0.04, 6)

# ---------------- lighting ----------------
world = bpy.data.worlds.new('w'); scn.world = world; world.use_nodes = True
world.node_tree.nodes['Background'].inputs['Color'].default_value = (0.0012, 0.0013, 0.0015, 1)

# reflection sky plane with soft diagonal streaks
me = bpy.data.meshes.new('sky'); bm = bmesh.new()
S = 120
vs = [bm.verts.new(v) for v in [(-S, -S, 40), (S, -S, 40), (S, S, 40), (-S, S, 40)]]
bm.faces.new(list(reversed(vs))); bm.to_mesh(me); bm.free()
sky = bpy.data.objects.new('sky', me); scn.collection.objects.link(sky)
ms = bpy.data.materials.new('skym'); ms.use_nodes = True
nt = ms.node_tree; nn = nt.nodes; ll = nt.links
for nd in list(nn):
    if nd.type == 'BSDF_PRINCIPLED': nn.remove(nd)
tc = nn.new('ShaderNodeTexCoord'); sep = nn.new('ShaderNodeSeparateXYZ'); ll.new(tc.outputs['Object'], sep.inputs[0])
def mth(op, a=None, b=None, v1=None, v2=None):
    m_ = nn.new('ShaderNodeMath'); m_.operation = op
    if a is not None: ll.new(a, m_.inputs[0])
    elif v1 is not None: m_.inputs[0].default_value = v1
    if b is not None: ll.new(b, m_.inputs[1])
    elif v2 is not None: m_.inputs[1].default_value = v2
    return m_.outputs[0]
d = mth('ADD', mth('MULTIPLY', sep.outputs['X'], v2=0.62), mth('MULTIPLY', sep.outputs['Y'], v2=0.78))
def band(c, w, amp):
    t = mth('DIVIDE', mth('SUBTRACT', d, v2=c), v2=w)
    g = mth('EXPONENT', mth('MULTIPLY', mth('MULTIPLY', t, t), v2=-1.0))
    return mth('MULTIPLY', g, v2=amp)
tot = mth('ADD', mth('ADD', band(3.0, 2.0, 1.4), band(-4.8, 0.45, 1.4)), v2=0.12)
em = nn.new('ShaderNodeEmission'); em.inputs['Color'].default_value = (0.9, 0.95, 1.0, 1)
ll.new(tot, em.inputs['Strength'])
ll.new(em.outputs[0], nn['Material Output'].inputs['Surface'])
sky.data.materials.append(ms)
sky.visible_camera = False; sky.visible_diffuse = False; sky.visible_shadow = False

def area(name, loc, size, energy, col=(1, 1, 1)):
    ld = bpy.data.lights.new(name, 'AREA'); ld.size = size; ld.energy = energy; ld.color = col
    ob = bpy.data.objects.new(name, ld); scn.collection.objects.link(ob); ob.location = loc
    dvec = Vector((0, 0, 0.5)) - Vector(loc)
    ob.rotation_euler = dvec.to_track_quat('-Z', 'Y').to_euler()
    ob.visible_camera = False
    return ob
area('key', (-16, 12, 9), 10, 4200, (1.0, 0.97, 0.94))
area('rim', (16, -11, 4), 8, 900, (0.85, 0.92, 1.0))

# camera
cd = bpy.data.cameras.new('cam'); cd.type = 'ORTHO'; cd.ortho_scale = 20
cam = bpy.data.objects.new('cam', cd); scn.collection.objects.link(cam); cam.location = (0, 0, 20)
scn.camera = cam

r = scn.render; r.engine = 'CYCLES'; r.resolution_x = W; r.resolution_y = H
r.resolution_percentage = PCT; r.filepath = OUT; r.image_settings.file_format = 'PNG'
scn.cycles.samples = SAMPLES; scn.cycles.use_denoising = True; scn.cycles.device = 'CPU'
scn.cycles.max_bounces = 6
try:
    scn.view_settings.view_transform = 'AgX'; scn.view_settings.look = 'AgX - Medium High Contrast'
except Exception as e:
    print('cm', e)
bpy.ops.render.render(write_still=True)
print('DONE')
