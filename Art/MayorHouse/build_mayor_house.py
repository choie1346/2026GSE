"""Editable, ceramic mayor's manor and its playable cutaway interior."""
from pathlib import Path
import sys, json
from math import pi, sin, cos

ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT.parent/'VillageDetails'))
import bpy
import build_details as d
h=d.h
box,cyl,ball,ring=d.box,d.cylinder,d.sphere,d.ring
ASSETS=('mayor-house','mayor-room-floor','mayor-room-walls','mayor-desk',
        'mayor-bookshelf','mayor-chair','mayor-fireplace','mayor-exit')

def moon(x,y,z,r=.24):
    ring('Village moon crest',(x,y,z),r,.045,'Gold').rotation_euler.x=pi/2
    ball('Moon heart',(x,y-.035,z),(.085,.025,.11),'Gold')

def pitched(name,x,y,z,w,depth,rise,mat='Roof'):
    h.roof(name+' front',(x-w,y-depth,z),(x+w,y-depth,z),(x+w,y,z+rise),(x-w,y,z+rise))
    h.roof(name+' rear',(x-w,y,z+rise),(x+w,y,z+rise),(x+w,y+depth,z),(x-w,y+depth,z))
    h.line('Gilded ridge',[(x-w,y,z+rise+.035),(x+w,y,z+rise+.035)],.045,'Gold')
    for side in (-1,1):
        h.line('Roof fascia',[(x+side*w,y-depth,z),(x+side*w,y,z+rise),(x+side*w,y+depth,z)],.045,'Trim')
    for i in range(int(w*5)):
        a=x-w+.12+i*.4
        for side in (-1,1):h.line('Subtle tile seams',[(a,y,z+rise+.008),(a,y+side*depth,z+.008)],.009,'Rooflight')

def pane(x,y,z,w=.48,height=.80):
    box('Warm recessed glass',(x,y,z),(w,.055,height),'Glass')
    for dx in (-w/2,w/2):box('Window jamb',(x+dx,y-.045,z),(.055,.09,height+.10),'Trim')
    for dz in (-height/2,0,height/2):box('Window crossbar',(x,y-.05,z+dz),(w+.08,.09,.045),'Trim')
    box('Window sill',(x,y-.11,z-height/2-.03),(w+.20,.25,.08),'Stone')

def build(name):
    before=set(bpy.context.scene.objects)
    if name=='mayor-house':
        box('Grand manor foundation',(0,0,.12),(6.6,4.4,.24),'Stone')
        box('Wide ivory main hall',(0,0,1.65),(5.8,3.5,3.2),'Plaster')
        for z in (.35,1.72,3.12):box('Honey stone cornice',(0,0,z),(6.0,3.66,.16),'Trim')
        for x in (-2.85,2.85):
            for y in (-1.73,1.73):box('Corner pilaster',(x,y,1.7),(.20,.20,3.15),'Trim')
        pitched('Main roof',0,0,3.30,3.25,2.04,1.15)
        # A tall civic tower, double entrance, and village crest distinguish the manor.
        box('Mayor tower',(-1.94,.42,2.35),(1.40,1.6,4.7),'Plaster')
        for z in (3.65,4.55):box('Tower cornice',(-1.94,.42,z),(1.58,1.78,.13),'Trim')
        cyl('Tower roof',(-1.94,.42,5.02),1.25,.94,'Roof',top=.04,vertices=4).rotation_euler.z=pi/4
        ball('Tower gold finial',(-1.94,.42,5.58),(.10,.10,.18),'Gold')
        pane(-1.94,-.41,3.98,.50,.69)
        box('Central portico',(0,-1.92,1.72),(1.62,.65,3.35),'Plaster')
        pitched('Entrance gable',0,-1.80,3.32,1.03,.77,.82)
        moon(0,-2.61,3.56,.25)
        for x in (-.73,.73):box('Portico columns',(x,-2.30,1.32),(.18,.18,2.64),'Trim')
        box('Double oak entrance',(0,-2.265,.96),(1.13,.09,1.84),'Oak')
        for x in (-.29,.29):
            for z in (.49,1.24):box('Carved door panel',(x,-2.32,z),(.44,.035,.58),'Darkwood')
            ball('Brass door handle',(x*.32,-2.36,.90),(.045,.035,.045),'Gold')
        box('Village name plate',(0,-2.40,2.42),(1.28,.12,.35),'Navy')
        for x in (-.45,0,.45):moon(x,-2.48,2.43,.085)
        for y,z,w in ((-2.45,.16,1.75),(-2.69,.10,2.05),(-2.91,.04,2.32)):
            box('Broad entrance steps',(0,y,z),(w,.42,.12),'Stone')
        for x in (-2.25,-1.20,1.25,2.25):
            for z in (.94,2.45):pane(x,-1.78,z,.47,.77)
        for x in (-2.55,2.55):
            box('Civic banner',(x,-1.88,2.11),(.46,.08,.95),'Navy');moon(x,-1.95,2.22,.14)
        for x in (-1.52,1.52):
            box('Lantern bracket',(x,-2.04,1.70),(.09,.35,.10),'Gold')
            box('Amber entrance lantern',(x,-2.20,1.50),(.24,.24,.40),'Glass')
            cyl('Lantern hood',(x,-2.20,1.79),.23,.20,'Roof',top=.025,vertices=6)
        for x in (-2.73,2.73):
            box('Hydrangea planter',(x,-2.02,.24),(.62,.60,.42),'Stone')
            for i in range(6):
                a=i*pi/3;ball('Round blue flowers',(x+cos(a)*.18,-2.02+sin(a)*.18,.66),(.18,.18,.19),'Blueflower')
    elif name=='mayor-room-floor':
        box('Room stone foundation',(0,0,-.12),(9.8,8.6,.24),'Stone')
        for i in range(16):
            box('Warm oak floorboards',(-4.5+i*.60,0,.003),(.585,8.4,.025),'Floor' if i%3 else 'Floorlight',.005)
        box('Plum reception carpet',(0,-.65,.034),(3.60,4.8,.025),'Rug',.015)
        for x in (-1.73,1.73):box('Carpet gold border',(x,-.65,.051),(.055,4.68,.012),'Gold',.002)
        for y in (-2.96,1.66):box('Carpet gold border',(0,y,.051),(3.47,.055,.012),'Gold',.002)
        for i in range(7):ball('Carpet stitched diamonds',(0,-2.3+i*.53,.055),(.085,.085,.008),'Gold')
    elif name=='mayor-room-walls':
        # Roof and camera-facing walls are removed so movement and dialogue remain visible.
        box('Rear ivory wall',(0,4.24,1.60),(9.8,.18,3.2),'Plaster')
        box('Left ivory wall',(-4.84,0,1.60),(.18,8.6,3.2),'Plaster')
        for z in (.13,.83,3.12):
            box('Rear wall oak trim',(0,4.10,z),(9.65,.12,.13),'Trim')
            box('Left wall oak trim',(-4.70,0,z),(.12,8.45,.13),'Trim')
        for x in (-4.6,-2.0,.7,4.6):box('Exposed rear beams',(x,4.1,1.6),(.14,.14,3.1),'Oak')
        for x in (-3,3.0):
            pane(x,4.12,2.06,1.18,1.43)
            for side in (-1,1):box('Plum window curtains',(x+side*.79,4.0,2.01),(.32,.14,1.7),'Rug')
        box('Village crest plaque',(-.45,4.03,2.07),(1.02,.15,1.15),'Navy')
        moon(-.45,3.91,2.16,.31)
        box('Framed old village map',(-4.69,-.90,1.96),(.13,1.85,1.22),'Gold')
        box('Map parchment',(-4.60,-.90,1.96),(.03,1.65,1.02),'Paper')
        for i in range(5):box('Map ink paths',(-4.57,-1.51+i*.31,1.96),(.015,.025,.78 if i%2 else .54),'Mapink',.003)
    elif name=='mayor-desk':
        box('Mayor carved desktop',(0,0,.82),(2.45,1.18,.16),'Oak')
        for x in (-.91,.91):
            box('Desk drawer pedestals',(x,.04,.41),(.48,.92,.77),'Darkwood')
            for z in (.24,.50,.70):
                box('Paneled desk drawer',(x,-.44,z),(.39,.045,.15),'Oak')
                ball('Drawer pull',(x,-.48,z),(.045,.025,.028),'Gold')
        box('Writing pad',(-.12,-.08,.915),(1.0,.68,.028),'Navy')
        for i in range(3):box('Signed parchment',(-.15+i*.06,-.07,.94+i*.012),(.54,.43,.012),'Paper',.002)
        cyl('Ink pot',(.47,.15,.99),.08,.14,'Mapink',vertices=12)
        h.line('White quill',[(.48,.16,1.03),(.60,.18,1.35)],.018,'Paper')
        for i in range(3):box('Ledger stack',(-.83,.18,.97+i*.11),(.37,.46,.10),'Rug' if i%2 else 'Navy')
        cyl('Candle holder',(.92,.17,.97),.12,.12,'Gold')
        cyl('Candle',(.92,.17,1.13),.055,.29,'Paper');ball('Candle flame',(.92,.17,1.32),(.035,.035,.075),'Glass')
    elif name=='mayor-bookshelf':
        box('Bookshelf back',(0,.24,1.16),(2.20,.13,2.32),'Darkwood')
        for x in (-1.06,1.06):box('Bookshelf upright',(x,0,1.17),(.12,.65,2.34),'Oak')
        for z in (.10,.76,1.43,2.24):box('Bookshelf shelf',(0,-.02,z),(2.25,.69,.12),'Oak')
        for row in range(3):
            for i in range(10):
                z=.16+row*.67;ht=.38+(i%3)*.07
                box('Individual bound books',(-.91+i*.20,-.08,z+ht/2),(.15,.43,ht),('Rug','Navy','Moss','Paper')[i%4],.008)
    elif name=='mayor-chair':
        box('Chair padded seat',(0,0,.47),(.68,.65,.15),'Rug')
        for x in (-.25,.25):
            for y in (-.22,.22):box('Chair legs',(x,y,.23),(.08,.08,.46),'Oak')
        box('High carved chair back',(0,.26,.94),(.71,.13,.88),'Oak')
        box('Chair back cushion',(0,.18,.94),(.54,.06,.64),'Rug')
    elif name=='mayor-fireplace':
        box('Stone fireplace',(0,.16,.75),(1.72,.72,1.5),'Stone')
        box('Dark hearth',(0,-.215,.57),(1.27,.035,.90),'Darkwood')
        for x in (-.74,.74):box('Hearth columns',(x,-.24,.66),(.25,.35,1.32),'Trim')
        box('Mantel',(0,-.12,1.43),(2.0,.96,.17),'Trim')
        for i in range(4):ball('Warm glowing coals',(-.39+i*.26,-.30,.19),(.20,.17,.12),'Glass')
        for x in (-.26,.26):box('Fire logs',(x,-.22,.27),(.14,.50,.15),'Oak')
        cyl('Mantel vase',(.55,-.10,1.72),.15,.43,'Navy',top=.095)
        moon(-.34,-.13,1.88,.20)
    elif name=='mayor-exit':
        # A low threshold at the omitted front wall marks the usable exit.
        box('Exit stone threshold',(0,0,.025),(1.72,.52,.05),'Stone')
        box('Exit welcome mat',(0,.46,.036),(1.30,.62,.03),'Navy')
        for x in (-.81,.81):
            box('Cutaway door posts',(x,0,.58),(.14,.18,1.16),'Trim')
            ball('Exit post cap',(x,0,1.20),(.12,.12,.10),'Gold')
    return list(set(bpy.context.scene.objects)-before)

def main():
    ROOT.mkdir(parents=True,exist_ok=True);h.OUT=ROOT;h.RUNTIME=ROOT.parents[1]/'SimpleGame/Assets/Environment'
    bpy.ops.wm.read_factory_settings(use_empty=True)
    palette={'Stone':(.46,.48,.44),'Plaster':(.78,.73,.57),'Trim':(.51,.34,.14),
             'Roof':(.12,.22,.32),'Rooflight':(.21,.33,.43),'Oak':(.36,.20,.09),'Darkwood':(.18,.10,.055),
             'Glass':(.98,.72,.29),'Gold':(.77,.55,.20),'Navy':(.15,.25,.36),'Blueflower':(.47,.60,.83),
             'Floor':(.47,.31,.16),'Floorlight':(.53,.36,.20),'Rug':(.37,.17,.29),'Paper':(.83,.78,.60),
             'Mapink':(.22,.32,.29),'Moss':(.25,.39,.23)}
    for name,color in palette.items():h.material(name,color,.64)
    for i,name in enumerate(ASSETS):
        objects=build(name);h.export(name,objects)
        root=bpy.data.objects.new(name,None);bpy.context.collection.objects.link(root)
        for obj in objects:obj.parent=root
        root.location=((i%4)*16,(i//4)*16,0)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Mayor-House.blend'))
    (ROOT/'assets.json').write_text(json.dumps({'assets':list(ASSETS),'style':'original ceramic village; enterable civic manor'},indent=2))
    print('MAYOR_HOUSE_COMPLETE',len(ASSETS),flush=True)

if __name__=='__main__':main()
