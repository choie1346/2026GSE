"""Author villager material variants and the shared-mesh runtime texture bank."""
from copy import copy
import struct

import bpy
import numpy as np
from PIL import Image
from mathutils import Vector

import build_sd as sd


# Targets are sRGB paint colors. Original texture luminance retains cloth weave,
# contact shadows, skin shading and the sculpted hair highlights.
PALETTES = (
    ('ochre', (220,157,105), (125,84,46), (180,126,49), (114,83,57)),
    ('teal', (183,116,77), (58,44,35), (58,113,120), (106,72,48)),
    ('sage', (243,190,142), (187,144,76), (108,135,94), (123,87,58)),
    ('rose', (233,166,126), (131,65,42), (161,91,103), (94,66,55)),
    ('indigo', (143,88,61), (51,40,35), (77,95,139), (112,84,62)),
    ('plum', (233,183,145), (153,147,136), (124,87,139), (95,75,66)),
    ('rust', (205,139,91), (99,66,40), (169,87,53), (88,66,48)),
    ('ivory', (165,107,76), (99,92,83), (199,187,149), (93,96,77)),
)
OUT = sd.OUT / 'villager-variants'


def smooth(a, b, values):
    return sd.smoothstep(a, b, values)


def recolor(sheet, palette):
    """Paint each source view before its UV projection, including profile paint."""
    _, skin_target, hair_target, cloth_target, leather_target = palette
    rgb = sheet.rgb.astype(np.float32)
    red, green, blue = np.moveaxis(rgb, -1, 0)
    rows = np.arange(rgb.shape[0])[:, None]
    head = rows < sheet.spec.neck
    skin_region = np.broadcast_to(head,red.shape).copy()
    for view,(lo,hi) in enumerate(sheet.crops):
        xx = np.arange(lo,hi)[None,:]
        cx = sheet.spec.center[view]
        neck = (rows<619)&(abs(xx-cx)<43)
        if view==1:
            hands = (rows>664)&(rows<775)
        else:
            hands = (rows>660)&(rows<775)&(abs(xx-cx)>111)
        skin_region[:,lo:hi] |= neck | hands
    # The skin is brighter and more orange than the brown facial hair.
    skin = smooth(139, 183, red) * smooth(26, 43, red-green) * smooth(18, 33, green-blue)
    skin *= 1-smooth(.79, .87, green/np.maximum(red, 1))
    skin *= (1-smooth(.255,.30,(green-blue)/np.maximum(red,1))) * skin_region
    foreground = sheet.paint_mask.astype(float)
    hair = (1-skin) * head * smooth(52, 83, red) * foreground
    hair *= 1-smooth(195, 222, red)
    # Preserve eyes and mouth. Eyebrows follow the hair color.
    for view, (lo, hi) in enumerate(sheet.crops):
        cx = sheet.spec.center[view]
        xx = np.arange(lo, hi)[None, :]
        if view == 0:
            feature = ((rows>354)&(rows<430)&(abs(xx-cx)<108)) | ((rows>478)&(rows<506)&(abs(xx-cx)<42))
        elif view == 1:
            feature = ((rows>331)&(rows<410)&(xx<637)) | ((rows>480)&(rows<508)&(xx<604))
        else:
            feature = np.zeros((1024,hi-lo),dtype=bool)
        hair[:,lo:hi] *= ~feature

    cloth = (1-head) * np.maximum(smooth(.255,.32,(green-blue)/np.maximum(red,1)),smooth(173,208,red))
    cloth *= (1-skin) * foreground
    # Leather, the belt and apron have their own subdued palette.
    leather = (1-head) * (1-cloth) * (1-skin) * foreground
    leather *= smooth(65, 97, red) * (1-smooth(175,205,red))
    result = rgb.copy()
    targets = ((skin,skin_target,(238,171,116)), (hair,hair_target,(129,87,49)),
               (cloth,cloth_target,(181,131,62)), (leather,leather_target,(115,85,59)))
    luma_weights = np.array((.2126,.7152,.0722))
    luminance = rgb@luma_weights
    for index,(mask,target,reference) in enumerate(targets):
        tint = rgb * (np.array(target)/np.array(reference))
        if index>0:
            tint = luminance[...,None]/(np.array(reference)@luma_weights)*np.array(target)
        result = result*(1-mask[...,None]) + np.clip(tint,0,255)*mask[...,None]
    return np.round(result).clip(0,255).astype(np.uint8)


def paint_atlas(base, parts, palette):
    sheet = copy(base)
    sheet.rgb = recolor(base,palette)
    sheet.bleed = sheet.make_bleed()
    atlas = np.zeros((sd.ATLAS_HEIGHT,sd.ATLAS_WIDTH,3),dtype=np.uint8)
    for part in parts:
        x,y,w,h = part.atlas
        atlas[y-2:y+h+2,x-2:x+w+2] = np.pad(part.paint(sheet),((2,2),(2,2),(0,0)),mode='edge')
    s = sheet.spec
    x,y = np.meshgrid(np.arange(*s.split),np.arange(s.top,s.sole+1))
    profile = np.round(sheet.sample(1,x,y)).astype(np.uint8)
    h,w = profile.shape[:2]
    x,y = sd.PROFILE_X,sd.PROFILE_Y
    atlas[y-2:y+h+2,x-2:x+w+2] = np.pad(profile,((2,2),(2,2),(0,0)),mode='edge')
    return atlas


def main():
    OUT.mkdir(exist_ok=True)
    base = sd.Turnaround('villager',sd.SHEETS['villager'])
    parts = sd.work_parts('villager',base)
    bpy.ops.wm.open_mainfile(filepath=str(sd.OUT/'Moonlit-SD-Characters.blend'))
    template = bpy.data.objects['Villager']
    templates = list(template.children)
    for obj in list(bpy.context.scene.objects):
        if obj not in templates:
            bpy.data.objects.remove(obj,do_unlink=True)
    scene = bpy.context.scene
    bank = sd.OUT.parents[1]/'SimpleGame/Assets/Characters/villager.vct'
    staging = bank.with_suffix('.vct.tmp')
    with staging.open('wb') as handle:
        handle.write(struct.pack('<5I',0x31544356,1,len(PALETTES),sd.ATLAS_WIDTH,sd.ATLAS_HEIGHT))
        for index,palette in enumerate(PALETTES):
            atlas = paint_atlas(base,parts,palette)
            handle.write(atlas[::-1].tobytes())
            path = OUT/(palette[0]+'.png')
            Image.fromarray(atlas).save(path)
            image = bpy.data.images.load(str(path))
            image.pack()
            material = sd.node_material(palette[0],image)
            sd.add_profile_nodes(material,image,base)
            root = bpy.data.objects.new(palette[0].capitalize(),None)
            scene.collection.objects.link(root)
            root.location = ((index%4-1.5)*1.55,0,-(index//4)*2.65)
            root['runtime_variant'] = index
            for original in templates:
                if index==0:
                    original.data.materials[0]=material
                obj = bpy.data.objects.new(original.name,original.data)
                obj.material_slots[0].link='OBJECT'
                obj.material_slots[0].material=material
                obj['joint'] = original.get('joint',0)
                obj.parent = root
                scene.collection.objects.link(obj)
            print('VILLAGER_VARIANT',index,palette[0],flush=True)
    staging.replace(bank)
    for obj in templates:
        bpy.data.objects.remove(obj,do_unlink=True)
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    lens = bpy.data.cameras.new('Villager variants')
    lens.type = 'ORTHO'
    lens.ortho_scale = 6.7
    camera = bpy.data.objects.new('Villager variants camera',lens)
    scene.collection.objects.link(camera)
    target = Vector((0,0,-.23))
    camera.location = target+Vector((0,-12,0))
    camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
    scene.camera = camera
    scene.render.resolution_x = 1600
    scene.render.resolution_y = 1360
    scene.cycles.samples = 8
    scene.render.filepath = str(OUT/'blender-variants.png')
    bpy.ops.object.select_all(action='DESELECT')
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                area.spaces.active.region_3d.view_distance=8
                area.spaces.active.region_3d.view_location=target
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Villager-Variants.blend'))
    bpy.ops.render.render(write_still=True)


if __name__=='__main__':
    main()
