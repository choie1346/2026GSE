"""Creatures and fountain; NPCs use the original SD paint/hair variant builder."""
from pathlib import Path
import sys, math, json
from math import sin,cos,pi
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT.parent/'VillageDetails'))
import bpy
import build_details as d
h=d.h
box,cyl,ball,ring=d.box,d.cylinder,d.sphere,d.ring
NPCS=('mara','toben','ilse','ren','nia','orin','sella','eda','don','juri','kade','mira','bora','yuna','hane','sori','iven','garan','bram')
CREATURES=('slime','wolf','moss-king','alpha-wolf','stone-warden','thorn-seer','final-guardian')

def joint(obj,number):obj['joint']=number;return obj
def staff(x,z=1.55,mat='Oak'):
    h.line('Walking staff',[(x,-.10,.08),(x,-.10,z)],.045,mat)

def creature(kind):
    before=set(bpy.context.scene.objects)
    if kind in (0,2):
        mat='Slime' if kind==0 else 'Moss';ball('Gel body',(0,0,.67),(.66,.56,.65),mat)
        for side in (-1,1):ball('Gel eyes',(side*.22,-.51,.82),(.11,.045,.14),'Black');ball('Eye shine',(side*.20,-.55,.88),(.035,.015,.04),'Linen')
        ball('Gel highlight',(-.28,-.40,1.03),(.14,.04,.10),'Crystal')
        if kind==2:
            for i in range(7):a=i*pi*2/7;ball('Moss crown',(cos(a)*.40,sin(a)*.32,1.23),(.15,.13,.22),'Sage');cyl('Mushroom crown',(cos(a)*.37,sin(a)*.29,1.45),.17,.14,'Gold',top=.02,vertices=12)
    elif kind in (1,3):
        fur='Wolf' if kind==1 else 'Gray';ball('Long canine body',(0,.13,.76),(.37,.69,.36),fur);ball('Wolf ruff',(0,-.32,.95),(.43,.35,.40),fur)
        ball('Wolf head',(0,-.63,1.14),(.31,.31,.31),fur);ball('Long muzzle',(0,-.90,1.03),(.21,.27,.15),'PaleFur');ball('Black nose',(0,-1.13,1.07),(.12,.06,.08),'Black')
        for side in (-1,1):
            cyl('Pointed ear',(side*.23,-.54,1.48),.15,.38,fur,top=.015,vertices=5)
            ball('Amber eye',(side*.24,-.82,1.24),(.055,.03,.05),'Gold')
            for y in (-.36,.56):joint(ball('Canine leg',(side*.25,y,.39),(.115,.13,.34),fur),3 if side<0 else 4);joint(ball('Wolf paw',(side*.25,y-.06,.12),(.14,.20,.11),'PaleFur'),3 if side<0 else 4)
        h.line('Bushy tail',[(0,.65,.82),(.10,1.0,1.0),(.15,1.25,.91)],.18,fur)
        if kind==3:
            for side in (-1,1):cyl('Long fang',(side*.14,-.94,.88),.045,.23,'Linen',top=0,vertices=6)
            for i in range(5):ball('Alpha mane',(0,-.14+i*.18,1.18),(.35,.14,.22),'Navy')
    else:
        stone=kind==4;coat='Stone' if stone else 'Plum' if kind==5 else 'Navy'
        cyl('Armoured core',(0,0,1.22),.46,.98,coat,top=.55,vertices=10)
        for side in (-1,1):
            joint(ball('Heavy greave',(side*.24,0,.44),(.20,.24,.39),'Stone' if stone else 'Steel'),3 if side<0 else 4)
            joint(ball('Massive gauntlet',(side*.67,0,1.03),(.23,.25,.36),coat),1 if side<0 else 2)
            ball('Broad shoulder',(side*.61,0,1.62),(.33,.31,.25),'Stone' if stone else 'Steel')
        ball('Masked head',(0,0,1.98),(.34,.29,.34),'Stone' if stone else coat)
        box('Glowing visor',(0,-.285,2.02),(.40,.045,.065),'Crystal')
        if kind==4:
            for x in (-.63,0,.63):cyl('Broken stone crown',(x,0,2.22),.13,.38,'Stone',top=.03,vertices=5)
            for z in (.97,1.28):box('Ancient chest rune',(0,-.45,z),(.15,.035,.20),'Crystal')
        elif kind==5:
            cyl('Tall pointed hood',(0,.04,2.37),.39,.66,'Plum',top=.03,vertices=10);staff(.92,2.47);ball('Thorn staff crystal',(.92,-.10,2.57),(.19,.12,.25),'Rose')
            for side in (-1,1):h.line('Antler branches',[(side*.30,.03,2.11),(side*.57,.06,2.42),(side*.72,.06,2.33)],.05,'Oak')
            for x in (-.30,0,.30):h.line('Trailing roots',[(x,0,.80),(x*1.7,-.10,.24),(x*2,.05,.07)],.08,'Oak')
        else:
            ring_obj=ring('Broken guardian halo',(0,.22,2.41),.56,.055,'Gold');ring_obj.rotation_euler.x=pi/2
            box('Guardian chest seal',(0,-.47,1.41),(.26,.07,.40),'Crystal')
            for side in (-1,1):
                for z in (1.37,1.86):cyl('Floating crystal wing',(side*(.93+(z-1.3)*.5),.15,z),.18,.64,'Crystal',top=.02,vertices=5)
            box('Greatsword',(.90,-.10,1.09),(.17,.12,1.85),'Steel');box('Golden crossguard',(.90,-.10,1.93),(.62,.16,.12),'Gold')
    return list(set(bpy.context.scene.objects)-before)

def fountain():
    before=set(bpy.context.scene.objects)
    for radius,z,height in ((2.85,.10,.20),(2.65,.26,.16),(2.43,.42,.18)):cyl('Broad marble step',(0,0,z),radius,height,'Stone',vertices=32)
    cyl('Memory pool water',(0,0,.54),2.19,.07,'Water');ring('Pool coping',(0,0,.65),2.28,.19,'PaleFur')
    cyl('Central carved pillar',(0,0,1.38),.48,1.76,'Stone',top=.35,vertices=12)
    for z,r in ((1.52,1.18),(2.42,.76)):
        cyl('Tiered fountain bowl',(0,0,z),r,.21,'Stone',top=r*.90);ring('Bowl gold rim',(0,0,z+.12),r*.91,.07,'Gold')
        for i in range(12):a=i*pi/6;h.line('Cascading water',[(cos(a)*(r*.78+.26*t),sin(a)*(r*.78+.26*t),z+.14-(z-.57)*t*t) for t in (0,.25,.5,.75,1)],.028,'Crystal')
    cyl('Memory obelisk',(0,0,2.84),.28,1.08,'Crystal',top=.03,vertices=6)
    moon=ring('Large silver memory moon',(0,.08,3.62),.66,.105,'Gold');moon.rotation_euler.x=pi/2
    ball('Moon heart',(0,-.02,3.62),(.24,.15,.31),'Crystal')
    for i in range(8):a=i*pi/4;cyl('Inscribed memory stone',(cos(a)*2.48,sin(a)*2.48,.90),.20,.59,'Stone',top=.16,vertices=8);ball('Memory light',(cos(a)*2.48,sin(a)*2.48,1.23),(.09,.09,.11),'Crystal')
    return list(set(bpy.context.scene.objects)-before)

def main():
    ROOT.mkdir(parents=True,exist_ok=True);h.OUT=ROOT
    bpy.ops.wm.read_factory_settings(use_empty=True)
    colors={'Stone':(.42,.47,.50),'Oak':(.25,.13,.06),'Gold':(.78,.60,.23),'Steel':(.40,.53,.63),'Linen':(.87,.83,.68),'Leather':(.26,.13,.07),'Hair':(.25,.12,.07),'Black':(.025,.035,.055),'Gray':(.62,.67,.69),'Blond':(.73,.53,.24),'Skin':(.82,.55,.39),'Blush':(.77,.31,.28),'Mouth':(.35,.12,.12),'Plum':(.32,.18,.37),'Blue':(.16,.36,.49),'Rose':(.62,.26,.35),'Red':(.49,.13,.16),'Sage':(.23,.42,.27),'Navy':(.13,.21,.30),'Earth':(.40,.30,.18),'Straw':(.65,.48,.23),'Bread':(.76,.46,.17),'Crystal':(.28,.76,.85),'Slime':(.16,.65,.44),'Moss':(.28,.47,.17),'Wolf':(.30,.36,.43),'PaleFur':(.74,.80,.76),'Water':(.10,.40,.54)}
    for name,color in colors.items():
        h.material(name,tuple(c**2.2 for c in color),.55);bs=h.MATERIALS[name].node_tree.nodes.get('Principled BSDF');bs.inputs['Coat Weight'].default_value=.10
    entries=[]
    for index,name in enumerate(CREATURES+('memory-fountain',)):
        if name=='memory-fountain':
            for mat,color in colors.items():
                h.material('Fountain '+mat,color,.46);h.MATERIALS[mat]=h.MATERIALS['Fountain '+mat]
        objects=creature(index) if index<len(CREATURES) else fountain()
        h.RUNTIME=ROOT.parents[1]/'SimpleGame/Assets'/('Environment' if name=='memory-fountain' else 'Actors')
        h.export(name,objects);entries.append(name)
        root=bpy.data.objects.new(name,None);bpy.context.collection.objects.link(root)
        for obj in objects:obj.parent=root
        root.location=((index%6)*6,(index//6)*7,0)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Living-World.blend'))
    (ROOT/'assets.json').write_text(json.dumps({'npcs':NPCS,'creatures':CREATURES,'environment':['memory-fountain']},indent=2))
    print('LIVING_WORLD_COMPLETE',len(entries),flush=True)
    import build_npc_styles
    build_npc_styles.main()
if __name__=='__main__':main()
