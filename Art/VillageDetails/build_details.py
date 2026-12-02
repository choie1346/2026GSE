"""Editable ceramic village furnishings; exports the same meshes used in game."""
from pathlib import Path
from math import sin, cos, pi
import sys
import json

ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT.parent/'VillageHouse'))
import bpy
import build_house as h

ASSETS=('village-well','ruin-arch','market-stall','park-bench','street-lantern',
        'village-fountain','garden-pavilion','traders-cart','notice-board',
        'windmill','flower-planter','village-gate','garden-fence','moon-shrine','storage-shed','broken-pillar',
        'blacksmith-forge','herbalist-stall')

def box(name,p,size,mat='Oak',bevel=.035):return h.box(name,p,size,mat,bevel)
def cylinder(name,p,r,d,mat='Stone',top=None,vertices=20):
    bpy.ops.mesh.primitive_cone_add(vertices=vertices,radius1=r,radius2=r if top is None else top,depth=d,location=p)
    obj=h.finish(bpy.context.object,name,mat,.025)
    for face in obj.data.polygons:face.use_smooth=True
    return obj
def sphere(name,p,size,mat):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=12,ring_count=8,location=p)
    obj=bpy.context.object;obj.scale=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    h.finish(obj,name,mat,0)
    for face in obj.data.polygons:face.use_smooth=True
    return obj
def ring(name,p,r,tube,mat='Stone'):
    bpy.ops.mesh.primitive_torus_add(major_segments=24,minor_segments=8,location=p,major_radius=r,minor_radius=tube)
    obj=h.finish(bpy.context.object,name,mat,0)
    for face in obj.data.polygons:face.use_smooth=True
    return obj
def roof(width=1.5,depth=1.1,z=2.5,rise=.75):
    h.roof('Front roof',(-width,-depth,z),(width,-depth,z),(width,0,z+rise),(-width,0,z+rise))
    h.roof('Rear roof',(-width,0,z+rise),(width,0,z+rise),(width,depth,z),(-width,depth,z))
    h.line('Golden roof ridge',[(-width,0,z+rise+.03),(width,0,z+rise+.03)],.05,'Trim')
def crate(p,s=.65):
    x,y,z=p;box('Wooden crate',(x,y,z+s*.5),(s,s,s),'Oak')
    for dz in (.10,s-.10):box('Crate strap',(x,y-s*.51,z+dz),(s,.035,.055),'Trim',.01)
def barrel(p,s=1):
    x,y,z=p;cylinder('Oak barrel',(x,y,z+.40*s),.32*s,.80*s,'Oak',vertices=16)
    for dz in (.13,.65):ring('Barrel iron hoop',(x,y,z+dz*s),.325*s,.028*s,'Metal')
    cylinder('Barrel lid',(x,y,z+.81*s),.29*s,.035*s,'Trim')

def build(name):
    before=set(bpy.context.scene.objects)
    if name=='village-well':
        cylinder('Octagonal foundation',(0,0,.10),1.42,.20,'Stone',vertices=8)
        cylinder('Deep blue well water',(0,0,.25),.80,.08,'Water')
        for row in range(3):
            for i in range(12):
                a=(i+(row%2)*.5)*pi/6;obj=box('Rounded well masonry',(cos(a)*.95,sin(a)*.95,.30+row*.23),(.48,.27,.23),'Stone');obj.rotation_euler.z=a+pi/2
        ring('Well rim',(0,0,.96),.96,.12)
        for x in (-1.23,1.23):box('Roof support',(x,0,1.55),(.16,.18,2.9),'Oak')
        box('Windlass axle',(0,0,1.82),(2.60,.15,.15),'Trim')
        h.line('Hanging rope',[(0,0,1.82),(0,0,.56)],.022,'Rope')
        cylinder('Water bucket',(0,0,.57),.23,.36,'Oak',top=.28)
        roof(1.54,1.20,2.72,.70)
    elif name=='ruin-arch':
        box('Ancient terrace',(0,0,.07),(5.3,2.5,.14),'Stone')
        for side in (-1,1):
            for row in range(5):box('Ancient column block',(side*1.66,0,.31+row*.57),(.63,.80,.55),'Stone')
            box('Column capital',(side*1.66,0,2.87),(.83,.96,.21),'Trim')
        for i in range(11):
            a=i*pi/10;obj=box('Arch voussoir',(cos(a)*1.66,0,2.87+sin(a)*1.66),(.57,.84,.61),'Stone');obj.rotation_euler.y=pi/2-a
        for i,z in enumerate((.38,.88,1.38)):box('Broken side pillar',(2.38,.66,z),(.63,.70,.48),'Stone')
        for i in range(5):sphere('Soft moss',(-1.80,.44,.35+i*.36),(.14,.16,.18),'Moss')
        box('Inscribed stone',(-2.05,-.90,.50),(.68,.22,.86),'Stone')
        for z in (.30,.48,.66):box('Faded inscription',(-2.05,-1.02,z),(.35,.018,.025),'Metal',.005)
    elif name=='market-stall':
        for x in (-1.30,1.30):
            for y in (-.65,.75):box('Market post',(x,y,1.27),(.13,.13,2.54),'Oak')
        box('Oak counter',(0,-.43,.78),(2.80,.78,.15),'Oak')
        box('Counter front',(0,-.77,.43),(2.65,.10,.65),'Oak')
        for i in range(8):
            x=-1.53+i*.437
            h.mesh('Striped awning',[(x,-1.06,2.34),(x+.43,-1.06,2.34),(x+.43,.87,2.73),(x,.87,2.73)],[(0,1,2,3)],'Canvas' if i%2 else 'Plum',.012)
            box('Awning scalloped edge',(x+.215,-1.04,2.27),(.43,.07,.20),'Canvas' if i%2 else 'Plum')
        for i in range(9):sphere('Fresh produce',(-1.03+i*.255,-.48,.94),(.11,.11,.12),'Apple' if i%3 else 'Pumpkin')
        crate((1.06,.34,0),.55);barrel((-.99,.27,0),.70)
    elif name=='park-bench':
        for x in (-.85,.85):
            box('Bench leg',(x,0,.26),(.13,.68,.52),'Metal')
            box('Bench back support',(x,.28,.66),(.12,.12,1.32),'Oak')
        for y in (-.24,0,.24):box('Rounded seat plank',(0,y,.56),(2.12,.21,.12),'Oak')
        for z in (.90,1.16):box('Backrest plank',(0,.30,z),(2.12,.11,.20),'Oak')
        for x in (-1,1):box('Bench arm rest',(x,0,.86),(.12,.70,.10),'Trim')
    elif name=='street-lantern':
        cylinder('Lantern stone foot',(0,0,.13),.40,.26,'Stone',vertices=8)
        cylinder('Lantern pole',(0,0,1.46),.075,2.70,'Metal')
        box('Amber lantern glass',(0,0,2.88),(.44,.44,.65),'Glow')
        for x in (-.24,.24):
            for y in (-.24,.24):box('Lantern cage',(x,y,2.88),(.035,.035,.76),'Metal',.008)
        cylinder('Lantern hood',(0,0,3.33),.41,.30,'Roof',top=.08,vertices=8)
        cylinder('Lantern base',(0,0,2.48),.33,.10,'Trim',vertices=8)
    elif name=='village-fountain':
        cylinder('Fountain base',(0,0,.10),1.72,.20,'Stone')
        cylinder('Fountain pool',(0,0,.28),1.42,.15,'Water');ring('Basin coping',(0,0,.43),1.47,.18)
        cylinder('Central pedestal',(0,0,.88),.25,1.25,'Stone')
        cylinder('Upper dish',(0,0,1.48),.73,.17,'Stone');ring('Upper dish rim',(0,0,1.57),.64,.11,'Trim')
        sphere('Fountain finial',(0,0,1.97),(.16,.16,.30),'Stone')
        for i in range(8):
            a=i*pi/4;h.line('Falling silver water',[(cos(a)*(.52+.38*t),sin(a)*(.52+.38*t),1.53-1.12*t*t) for t in (0,.2,.4,.6,.8,1)],.024,'Waterlight')
    elif name=='garden-pavilion':
        cylinder('Pavilion plinth',(0,0,.13),2.15,.26,'Stone',vertices=6)
        for i in range(6):
            a=i*pi/3;box('Pavilion column',(cos(a)*1.68,sin(a)*1.68,1.57),(.15,.15,2.90),'Oak')
        cylinder('Six sided roof',(0,0,3.36),2.36,1.12,'Roof',top=.06,vertices=6)
        cylinder('Roof rim',(0,0,2.83),2.36,.12,'Trim',vertices=6)
        for i in range(2,6):
            a=i*pi/3;b=(i+1)*pi/3
            h.line('Pavilion balustrade',[(cos(a)*1.68,sin(a)*1.68,1.0),(cos(b)*1.68,sin(b)*1.68,1.0)],.065,'Oak')
    elif name=='traders-cart':
        box('Cart bed',(0,0,.65),(2.2,1.30,.16),'Oak')
        for x in (-1.10,1.10):
            wheel=ring('Wagon wheel',(x,0,.48),.43,.08,'Oak');wheel.rotation_euler.y=pi/2
            for angle in (0,pi/2):h.line('Wheel spoke',[(x,-cos(angle)*.39,.48-sin(angle)*.39),(x,cos(angle)*.39,.48+sin(angle)*.39)],.035,'Trim')
        for y in (-.66,.66):box('Cart side',(0,y,.94),(2.3,.10,.53),'Oak')
        for x in (-.54,.54):box('Cart handles',(x,-1.30,.58),(.10,1.8,.10),'Oak')
        barrel((-.45,0,.74),.70);crate((.39,0,.74),.59)
    elif name=='notice-board':
        for x in (-.82,.82):box('Noticeboard post',(x,0,1.05),(.16,.17,2.1),'Oak')
        box('Timber notice frame',(0,0,1.65),(2.05,.23,1.33),'Trim')
        box('Dark notice board',(0,-.14,1.65),(1.84,.08,1.12),'Oak')
        for x in (-.55,0,.55):box('Pinned parchment',(x,-.20,1.66),(.39,.035,.65),'Canvas',.01)
        roof(1.15,.38,2.40,.25)
    elif name=='windmill':
        cylinder('Tapered windmill tower',(0,0,2.0),1.18,4.0,'Plaster',top=.82,vertices=16)
        cylinder('Windmill roof',(0,0,4.55),1.27,1.15,'Roof',top=.05,vertices=12)
        box('Mill door',(0,-1.15,.70),(.58,.08,1.35),'Oak')
        for z in (1.8,2.9):box('Mill window',(0,-.99,z),(.35,.09,.48),'Glow')
        sphere('Rotor hub',(0,-1.34,4.10),(.20,.18,.20),'Trim')
        for i in range(4):
            a=pi/4+i*pi/2;dx,dz=sin(a),cos(a)
            h.line('Windmill arm',[(0,-1.32,4.10),(dx*2.34,-1.32,4.10+dz*2.34)],.055,'Oak')
            blade=box('Canvas sail',(dx*1.65,-1.33,4.10+dz*1.65),(.43,.10,1.25),'Canvas');blade.rotation_euler.y=a
    elif name=='flower-planter':
        box('Rounded planter',(0,0,.23),(1.6,.72,.46),'Oak');box('Planter soil',(0,0,.45),(1.44,.57,.06),'Earth')
        for i in range(5):
            x=-.6+i*.3;h.line('Flower stalk',[(x,0,.45),(x,0,.91)],.022,'Moss')
            for j in range(5):sphere('Flower petal',(x+cos(j*pi*.4)*.09,sin(j*pi*.4)*.09,.93),(.075,.075,.065),'Plum' if i%2 else 'Waterlight')
            sphere('Flower centre',(x,0,.96),(.045,.045,.04),'Pumpkin')
    elif name=='village-gate':
        for x in (-1.7,1.7):
            box('Gateway stone foot',(x,0,.20),(.70,.80,.40),'Stone')
            box('Gateway timber pillar',(x,0,1.85),(.25,.30,3.4),'Oak')
        box('Gate lintel',(0,0,3.5),(3.9,.45,.28),'Oak');roof(2.3,.64,3.68,.55)
        box('Village sign',(0,-.30,2.97),(1.45,.14,.65),'Trim')
        for i in (-1,0,1):sphere('Sign moon inlay',(i*.35,-.39,2.98),(.08,.025,.17),'Waterlight')
    elif name=='garden-fence':
        for x in (-1.22,0,1.22):box('Fence post',(x,0,.60),(.14,.16,1.2),'Oak')
        for z in (.35,.85):box('Fence rail',(0,0,z),(2.55,.11,.14),'Oak')
    elif name=='moon-shrine':
        for z,size in ((.12,1.7),(.34,1.35),(.56,1.05)):box('Shrine step',(0,0,z),(size,size,.22),'Stone')
        cylinder('Crystal socket',(0,0,.79),.40,.32,'Trim',vertices=8)
        cylinder('Lower crystal',(0,0,1.23),.02,.64,'Crystal',top=.44,vertices=6)
        cylinder('Upper crystal',(0,0,1.95),.44,.80,'Crystal',top=0,vertices=6)
        for x in (-.86,.86):cylinder('Shrine candle plinth',(x,0,.54),.16,.95,'Stone',vertices=8);sphere('Shrine candle',(x,0,1.07),(.10,.10,.15),'Glow')
    elif name=='storage-shed':
        box('Shed foundation',(0,0,.12),(2.8,1.9,.24),'Stone')
        for x in (-1.2,1.2):
            for y in (-.74,.74):box('Shed post',(x,y,1.2),(.14,.14,2.2),'Oak')
        box('Rear timber wall',(0,.82,1.12),(2.55,.10,1.9),'Oak');roof(1.6,1.10,2.3,.55)
        barrel((-.70,.10,.24),1);barrel((.06,.18,.24),.80);crate((.84,.14,.24),.66)
    elif name=='broken-pillar':
        box('Weathered pillar footing',(0,0,.13),(1.12,1.12,.26),'Stone')
        cylinder('Ancient column drum',(0,0,1.35),.38,2.34,'Stone',vertices=12)
        box('Broken capital',(0,0,2.58),(.90,.90,.25),'Stone')
        for z in (.38,2.30):ring('Carved column band',(0,0,z),.40,.055,'Trim')
        box('Fallen marble fragment',(.63,.20,.14),(.38,.42,.28),'Stone')
        sphere('Column moss',(-.32,.24,.32),(.20,.18,.18),'Moss')
    elif name=='blacksmith-forge':
        box('Forge foundation',(0,0,.10),(3.4,2.5,.20),'Stone')
        for x in (-1.45,1.45):box('Forge awning post',(x,-.92,1.43),(.16,.16,2.70),'Oak')
        box('Forge rear wall',(0,.98,1.25),(3.10,.18,2.4),'Stone');roof(1.8,1.35,2.78,.66)
        box('Brick hearth',(-.73,.46,.58),(1.45,1.02,.94),'Stone')
        box('Soot black opening',(-.73,-.065,.77),(1.12,.04,.55),'Metal')
        box('Glowing forge coals',(-.73,-.11,.55),(.91,.18,.13),'Glow')
        for x in (-1.35,-.11):box('Hearth arch pier',(x,-.06,.92),(.17,.20,.75),'Stone')
        box('Hearth lintel',(-.73,-.08,1.34),(1.52,.26,.20),'Stone')
        for row in range(6):box('Forge chimney',(-.73,.60,1.65+row*.35),(.64,.66,.33),'Stone')
        box('Chimney crown',(-.73,.60,3.68),(.83,.85,.18),'Trim')
        cylinder('Anvil oak stump',(.83,-.66,.43),.37,.64,'Oak',vertices=12)
        box('Anvil foot',(.83,-.66,.81),(.77,.46,.13),'Metal')
        box('Anvil waist',(.83,-.66,.99),(.43,.33,.30),'Metal')
        box('Polished anvil face',(.83,-.66,1.17),(.97,.45,.15),'Metal')
        horn=cylinder('Anvil horn',(1.47,-.66,1.13),.19,.55,'Metal',top=.025,vertices=12);horn.rotation_euler.y=pi/2
        box('Smith hammer handle',(.84,-.60,1.35),(.09,.66,.09),'Oak')
        box('Smith hammer head',(.84,-.88,1.43),(.38,.20,.20),'Metal')
        for x in (.22,.69,1.16):
            box('Blade on wall',(x,.86,1.63),(.09,.07,1.05),'Metal')
            box('Sword crossguard',(x,.82,1.14),(.37,.11,.07),'Trim')
            box('Sword grip',(x,.82,.99),(.075,.10,.27),'Oak')
        barrel((-1.32,-.64,.20),.67)
    elif name=='herbalist-stall':
        for x in (-1.35,1.35):
            for y in (-.72,.82):box('Herbalist stall post',(x,y,1.3),(.13,.13,2.6),'Oak')
        box('Herb counter',(0,-.48,.81),(2.92,.82,.16),'Oak')
        box('Herb counter front',(0,-.86,.44),(2.78,.12,.64),'Oak')
        box('Apothecary shelf',(0,.76,1.16),(2.52,.26,.14),'Oak')
        for i in range(8):
            x=-1.59+i*.455
            h.mesh('Sage striped canopy',[(x,-1.1,2.40),(x+.45,-1.1,2.40),(x+.45,.96,2.87),(x,.96,2.87)],[(0,1,2,3)],'Canvas' if i%2 else 'Moss',.012)
            box('Green canopy edge',(x+.225,-1.08,2.31),(.45,.07,.22),'Canvas' if i%2 else 'Moss')
        for i in range(7):
            x=-1.04+i*.34;sphere('Potion flask',(x,-.48,1.05),(.11,.11,.15),'Waterlight' if i%2 else 'Plum')
            cylinder('Potion cork',(x,-.48,1.23),.047,.09,'Trim',vertices=8)
            cylinder('Herb jar',(x,.74,1.42),.13,.38,'Stone' if i%2 else 'Water',vertices=12)
        for x in (-.85,0,.85):
            h.line('Drying herb string',[(x,.25,2.65),(x,.25,2.12)],.015,'Rope')
            for i in range(5):sphere('Hanging herb bundle',(x+cos(i*pi*.4)*.10,.25+sin(i*pi*.4)*.09,2.11),(.065,.08,.26),'Moss')
        box('Herb planter',(-1.48,-.70,.23),(.42,.66,.46),'Oak')
        for z in (.55,.75,.95):sphere('Moon herb leaves',(-1.48,-.70,z),(.19,.17,.12),'Moss')
        sphere('Moon herb flower',(-1.48,-.70,1.12),(.15,.15,.14),'Waterlight')
    return list(set(bpy.context.scene.objects)-before)

def main():
    ROOT.mkdir(parents=True,exist_ok=True);h.OUT=ROOT;h.RUNTIME=ROOT.parents[1]/'SimpleGame/Assets/Environment'
    bpy.ops.wm.read_factory_settings(use_empty=True)
    colors={'Stone':(.39,.43,.44),'Oak':(.25,.125,.05),'Trim':(.52,.36,.15),'Roof':(.06,.25,.28),'Metal':(.10,.15,.18),'Water':(.08,.36,.48),'Waterlight':(.54,.84,.91),'Canvas':(.77,.66,.43),'Plum':(.40,.12,.29),'Apple':(.63,.16,.12),'Pumpkin':(.84,.46,.09),'Moss':(.20,.40,.14),'Earth':(.19,.12,.06),'Rope':(.50,.39,.20),'Glow':(.98,.68,.20),'Plaster':(.67,.65,.48),'Crystal':(.22,.73,.80)}
    for name,color in colors.items():
        h.material(name,color,.38)
        bs=h.MATERIALS[name].node_tree.nodes.get('Principled BSDF');bs.inputs['Coat Weight'].default_value=.20
        for link in list(h.MATERIALS[name].node_tree.links):
            if link.to_socket==bs.inputs['Normal']:h.MATERIALS[name].node_tree.links.remove(link)
    entries=[]
    for index,name in enumerate(ASSETS):
        objects=build(name);h.export(name,objects);entries.append((name,objects))
        root=bpy.data.objects.new(name,None);bpy.context.collection.objects.link(root)
        for obj in objects:obj.parent=root
        root.location=((index%5)*8,(index//5)*9,0)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Village-Details.blend'))
    (ROOT/'assets.json').write_text(json.dumps({'assets':list(ASSETS),'style':'rounded ceramic village furnishings'},indent=2))
    print('VILLAGE_DETAILS_COMPLETE',len(entries),flush=True)

if __name__=='__main__':main()
