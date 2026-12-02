"""Build editable, UV-painted Blender meshes from the character turnarounds."""
from dataclasses import dataclass
from math import pi
from pathlib import Path
import struct

import bpy
import numpy as np
from PIL import Image, ImageFilter


OUT = Path(__file__).resolve().parent
REFERENCES = OUT / 'references'
ATLAS_WIDTH, ATLAS_HEIGHT = 2560, 1024
PROFILE_X, PROFILE_Y = 2050, 4


@dataclass
class Sheet:
    split: tuple
    center: tuple
    top: int
    sole: int
    chin: int
    neck: int
    nose: int
    shoulder: int
    hand: int
    inseam: int
    # (image row, left silhouette, right silhouette, front depth, rear depth).
    body: tuple
    # (image row, projected left arm x, right arm x, profile center, half depth).
    arms: tuple


SHEETS = {
    'hero': Sheet((539,1015), (305,748,1253), 75,954,546,553,439,577,741,800,
        ((540,256,354,703,801),(563,212,398,683,821),(600,192,410,662,838),
         (640,194,411,647,846),(680,192,413,635,845),(734,178,437,648,863),
         (799,170,434,668,846),(823,206,400,696,822)),
        ((563,223,386,748,16),(608,167,432,768,49),(661,141,464,783,52),
         (700,111,492,787,49),(729,97,506,797,32),(741,99,507,798,7))),
    'villager': Sheet((542,1011), (286,752,1260), 106,958,570,570,430,597,768,852,
        ((561,226,350,695,805),(582,160,413,666,829),(620,156,419,649,846),
         (665,150,417,636,857),(708,157,420,621,871),(770,136,444,619,890),
         (847,141,439,667,863),(879,183,400,707,840)),
        ((583,183,393,749,17),(629,143,432,763,56),(687,117,463,786,57),
         (731,88,492,792,52),(755,71,505,802,34),(768,72,505,805,5))),
    'herbalist': Sheet((535,1012), (277,748,1259), 80,962,528,537,416,566,717,874,
        ((521,231,326,700,800),(548,159,395,673,814),(584,146,408,645,825),
         (627,145,408,635,826),(675,128,408,630,872),(731,125,425,625,872),
         (825,129,427,622,859),(853,158,403,667,829),(883,181,386,702,814)),
        ((549,181,377,750,15),(592,147,413,760,51),(637,111,448,764,53),
         (678,86,469,764,45),(701,76,478,762,29),(717,72,479,763,5))),
    'elder': Sheet((514,1003), (264,750,1260), 133,944,594,570,444,609,784,849,
        ((558,218,311,692,795),(577,145,382,657,823),(613,131,395,639,847),
         (663,123,403,621,860),(716,119,409,604,871),(780,106,422,612,888),
         (827,96,431,609,895),(847,117,407,637,862),(875,154,384,704,828)),
        ((591,159,366,747,14),(634,116,410,767,51),(682,84,444,777,50),
         (729,62,469,783,48),(765,47,482,792,32),(784,43,480,792,5))),
    'knight': Sheet((524,1021), (262,749,1268), 96,941,525,517,410,553,754,856,
        ((510,199,326,681,806),(543,128,398,639,841),(576,154,375,622,848),
         (624,152,371,614,841),(669,149,377,609,844),(708,119,408,613,858),
         (768,109,420,608,865),(809,127,402,606,868),(856,136,405,655,860)),
        ((521,145,380,748,18),(566,122,403,762,67),(613,98,428,773,55),
         (668,74,454,768,56),(703,46,477,759,48),(738,33,486,757,30),
         (754,34,487,755,5))),
}


def smoothstep(a, b, x):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def interpolate(rows, table):
    table = np.asarray(table)
    return np.stack([np.interp(rows, table[:,0], v) for v in table[:,1:].T], axis=-1)


def filtered(values, sigma):
    radius = round(sigma*3)
    n = np.arange(-radius, radius+1)
    kernel = np.exp(-.5*(n/sigma)**2)
    return np.convolve(np.pad(values, radius, mode='edge'), kernel/kernel.sum(), 'valid')


class Turnaround:
    def __init__(self, name, spec):
        self.spec = spec
        source = 'village-chief' if name == 'elder' else name
        self.reference = REFERENCES / f'{source}-sd-cartoon.png'
        self.rgb = np.asarray(Image.open(self.reference).convert('RGB'))
        bg = np.median(self.rgb[35:67, 70:1470], axis=(0,1))
        delta = self.rgb.astype(np.float32) - bg
        # White hair can lie close to the warm gray backdrop in luminance.
        threshold = 10 if name == 'elder' else 18
        mask = np.max(abs(delta), axis=-1) > threshold
        mask[:spec.top] = False
        mask[spec.sole-3:] = False
        self.crops = tuple(zip((0,*spec.split), (*spec.split,1536)))
        self.mask = np.asarray(Image.fromarray(mask).filter(ImageFilter.MedianFilter(5)))
        self.paint_mask = self.mask & mask
        if name != 'elder':
            head = (slice(spec.top,spec.chin+1),slice(None))
            minimum=self.rgb[head].min(axis=-1)
            # Exclude warm gray background while keeping the white eye dots.
            bright_neutral = (minimum>140) & (minimum<234) & (np.ptp(self.rgb[head],axis=-1)<47)
            self.paint_mask[head] &= ~bright_neutral
        self.crowns = [next(y for y in range(spec.top,spec.chin) if self.mask[y,lo:hi].sum()>12)
                       for lo,hi in self.crops]
        self.scale = 2.20 / (spec.sole-spec.top)
        self.bleed = self.make_bleed()

    def make_bleed(self):
        """Extend the nearest foreground colors across the source background."""
        atlas = self.rgb.copy()
        for lo, hi in self.crops:
            mouse = np.arange(lo,hi)
            for row in range(self.spec.top,self.spec.sole+1):
                active = self.paint_mask[row,lo:hi]
                valid = mouse[active]
                if not len(valid):
                    continue
                idx = np.searchsorted(valid,mouse)
                left = valid[np.maximum(idx-1,0)]
                right = valid[np.minimum(idx,len(valid)-1)]
                near = np.where(mouse-left < right-mouse,left,right)
                patch = ~active
                atlas[row,mouse[patch]] = self.rgb[row,near[patch]]
            reliable=np.flatnonzero(self.paint_mask[:,lo:hi].sum(axis=1)>12)
            atlas[:reliable[0],lo:hi]=atlas[reliable[0],lo:hi]
            atlas[reliable[-1]+1:,lo:hi]=atlas[reliable[-1],lo:hi]
        return atlas

    def crown_row(self, view, row):
        """Register small vertical camera offsets at the crown and collar."""
        s=self.spec
        return row+(self.crowns[view]-s.top)*np.clip((s.neck-row)/(s.neck-s.top),0,1)

    def extent(self, view, y, limits=None):
        lo, hi = limits or self.crops[view]
        valid = np.flatnonzero(self.mask[y,lo:hi])+lo
        return (valid[0],valid[-1]) if len(valid) >= 5 else (np.nan,np.nan)

    def sample(self, view, x, y):
        lo, hi = self.crops[view]
        x = np.clip(x,lo,hi-1.01)
        y = np.clip(self.crown_row(view,y),self.spec.top+2,self.spec.sole-4.01)
        ix, iy = x.astype(int), y.astype(int)
        fx, fy = (x-ix)[...,None], (y-iy)[...,None]
        upper = self.bleed[iy,ix]*(1-fx)+self.bleed[iy,ix+1]*fx
        lower = self.bleed[iy+1,ix]*(1-fx)+self.bleed[iy+1,ix+1]*fx
        return upper*(1-fy)+lower*fy

    def head(self, name):
        s = self.spec
        rows = np.arange(s.top,s.chin+1)
        raw = []
        for y in rows:
            yf,ys,yr = [round(self.crown_row(view,y)) for view in range(3)]
            front = self.extent(0,yf)
            side = self.extent(1,ys)
            rear = self.extent(2,yr)
            if name == 'herbalist' and y > 460:
                front = self.extent(0,y,(112,445))
                side = self.extent(1,y,(545,839))
                rear = self.extent(2,y,(1090,1430))
            raw.append((*front,*side,*rear))
        raw = np.asarray(raw)
        # Separate the jaw from the collar where their silhouettes touch.
        # The beard projects in front of the collar on the chief.
        ends = {
            'hero': ((490,131,478,590,945,1071,1439),(520,150,452,605,916,1113,1398),(546,276,333,682,808,1221,1288)),
            'villager': ((521,104,451,573,946,1091,1438),(548,145,426,579,912,1134,1384),(570,260,313,632,807,1220,1296)),
            'herbalist': ((490,125,425,582,847,1099,1415),(508,157,404,604,832,1139,1380),(528,246,316,661,787,1211,1305)),
            'elder': ((532,91,437,548,926,1090,1437),(559,127,407,545,876,1131,1394),(576,160,368,552,810,1190,1332),(594,248,279,598,671,1241,1280)),
            'knight': ((480,110,409,562,897,1121,1420),(503,123,394,574,863,1137,1403),(525,235,288,634,790,1241,1297)),
        }[name]
        start = ends[0][0]
        raw[rows>=start] = interpolate(rows[rows>=start],ends)
        for index in range(6):
            column = raw[:,index]
            known = np.isfinite(column)
            interpolated = np.interp(rows,rows[known],column[known])
            windows = np.lib.stride_tricks.sliding_window_view(np.pad(interpolated,5,mode='edge'),11)
            column[:] = filtered(np.median(windows,axis=-1),3.5)
        # Close the crown at its highest point rather than cutting a flat disk.
        for a,b in ((0,1),(2,3),(4,5)):
            midpoint=(raw[:,a]+raw[:,b])/2
            width=(raw[:,b]-raw[:,a])/2
            taper=.07+.93*np.sqrt(np.clip((rows-s.top)/17,0,1))
            raw[:,a],raw[:,b]=midpoint-width*taper,midpoint+width*taper
        # Remove the narrow nose from the depth envelope. Reintroduce it as a local bump.
        profile = raw[:,2].copy()
        nose_band = (rows >= s.nose-14) & (rows <= s.nose+14)
        raw[nose_band,2] = np.interp(rows[nose_band], rows[~nose_band],profile[~nose_band])
        bump = np.maximum(0,raw[:,2]-profile)
        return np.column_stack((rows,raw,bump))


@dataclass
class Part:
    name: str
    table: np.ndarray
    atlas: tuple
    joint: int = 0
    exponent: float = .92

    def coords(self, u, v):
        values = interpolate(v,self.table)
        left,right,front,back,rear_left,rear_right,nose = np.moveaxis(values,-1,0)
        sn,cs = np.sin(u),np.cos(u)
        sx = np.sign(sn)*abs(sn)**self.exponent
        sy = np.sign(cs)*abs(cs)**self.exponent
        x = (right+left)/2 + (right-left)/2*sx
        side = (front+back)/2 - (back-front)/2*sy
        side -= nose*np.exp(-((sx-.01)/.13)**2)*np.maximum(cs,0)**8
        rear_x = (rear_right+rear_left)/2 - (rear_right-rear_left)/2*sx
        return x,side,rear_x

    def paint(self, sheet):
        _,_,width,height = self.atlas
        u = np.linspace(0,2*pi,width)[None,:]
        v = np.linspace(self.table[0,0],self.table[-1,0],height)[:,None]
        x,depth,rear = self.coords(u,v)
        front_color = sheet.sample(0,x,v+np.zeros_like(x))
        back_color = sheet.sample(2,rear,v+np.zeros_like(x))
        side_color = sheet.sample(1,depth,v+np.zeros_like(depth))
        front = np.cos(u) >= 0
        cardinal = np.where(front[...,None],front_color,back_color)
        # Keep the recognizable face and clothing on the main views. Profile
        # paint spans a smooth band centred on either side of the actual mesh.
        angle = np.arccos(np.abs(np.cos(u)))
        feather = smoothstep(.89,1.52,angle)
        if self.name == 'Head':
            feather = smoothstep(.99,1.52,angle)
        if self.name == 'Ponytail':
            feather = np.where(front,.86,feather)
        if self.name == 'Coat and torso':
            # The arm occludes the torso in the painted profile. Keep that skin
            # on the arm by declining those profile observations on the coat.
            skin = (side_color[...,0]-side_color[...,1]>27)&(side_color[...,1]-side_color[...,2]>26)&(side_color[...,0]>155)
            feather = np.where(skin & (v>sheet.spec.shoulder),feather*.02,feather*.34)
        if self.joint >= 3:
            feather *= .49
        color = cardinal*(1-feather[...,None])+side_color*feather[...,None]
        return np.round(color).clip(0,255).astype(np.uint8)


def work_parts(name, sheet):
    spec = sheet.spec
    front_center,_,back_center = spec.center

    def table(rows):
        rows = np.asarray(rows)
        return np.column_stack((rows,front_center+back_center-rows[:,2],
                                front_center+back_center-rows[:,1],np.zeros(len(rows))))

    parts = [
        Part('Head',sheet.head(name),(2,2,1280,498),exponent=.83),
        Part('Coat and torso',table(spec.body),(2,504,1018,288),exponent=.75),
    ]
    for index, direction in enumerate((-1,1)):
        arm = []
        for y in range(spec.arms[0][0],spec.hand+1,2):
            left,right,cy,depth = interpolate(y,spec.arms)
            x = (left,right)[index]
            lo,hi = sheet.extent(0,y,(0,round(front_center-83)) if index==0 else (round(front_center+82),spec.split[0]))
            width = np.interp(y,[spec.arms[0][0],spec.shoulder+28,spec.hand-45,spec.hand],[17,58,51,5])
            a,b = (min(x-width*.67,lo) if np.isfinite(lo) else x-width,x+width) if index==0 else (x-width,max(x+width*.67,hi) if np.isfinite(hi) else x+width)
            a,b = np.clip([a,b],0,spec.split[0]-1)
            if y > spec.hand-55:
                gap = 47 if name=='elder' else 38
                a,b = (max(a,lo-2),min(b,lo+gap+max(0,spec.hand-y)*.66)) if index==0 and np.isfinite(lo) else (max(a,hi-gap-max(0,spec.hand-y)*.66),min(b,hi+2)) if np.isfinite(hi) else (a,b)
            if y > spec.hand-13:
                shrink = max(.20,(spec.hand-y)/13)
                a,b = (a+b)/2+(a-(a+b)/2)*shrink,(a+b)/2+(b-(a+b)/2)*shrink
            arm.append((y,a,max(b,a+2),cy-depth,cy+depth))
        parts.append(Part(('Right','Left')[index]+' sleeve and hand',table(arm),(1288,2+index*247,754,240),index+1))
        leg = []
        bottom = spec.sole
        for y in range(spec.inseam-53,bottom+1):
            inner = front_center - (1 if name=='hero' else 2)
            gap = np.interp(y,[spec.inseam-53,spec.inseam,bottom],[0,5,20])
            source_row = min(y,bottom-6)
            lo,hi = sheet.extent(0,source_row,(0,round(inner-gap)) if index==0 else (round(inner+gap),spec.split[0]))
            if not np.isfinite(lo):
                continue
            front,back = sheet.extent(1,source_row)
            if not np.isfinite(front):
                continue
            if name=='knight' and y<852:
                front=max(front,638)
                back=min(back,819)
            if y<spec.inseam+4:
                gap_scale = np.interp(y,[spec.inseam-53,spec.inseam+4],[.72,1])
                mid=(lo+hi)/2
                lo,hi=mid+(lo-mid)*gap_scale,mid+(hi-mid)*gap_scale
            leg.append((y,lo,hi,front,back))
        dense = np.asarray(leg,dtype=float)
        dense[:,1:] = np.column_stack([filtered(c,2.7) for c in dense[:,1:].T])
        parts.append(Part(('Right','Left')[index]+' trouser leg and boot',table(dense),(2+index*510,800,502,218),index+3,exponent=.75))
    if name == 'herbalist':
        tail = table(((450,1190,1310,827,902),(484,1177,1340,840,967),(523,1172,1337,851,993),
                      (550,1172,1339,837,1000),(585,1187,1337,842,986),(620,1201,1328,855,975),
                      (648,1224,1311,867,968),(684,1248,1279,897,925)))
        tail[:,5]=tail[:,1];tail[:,6]=tail[:,2]
        tail[:,1:3]=sheet.spec.center[0]+(tail[:,1:3]-sheet.spec.center[2])
        parts.append(Part('Ponytail',tail,(1026,504,624,282),exponent=.82))
    return parts


def build_mesh(part, sheet):
    # A closed quad loft with an unbroken UV strip and independently capped ends.
    columns = 120 if part.name=='Head' else 72
    start, end = part.table[[0,-1],0]
    rows = max(16,int((end-start)/3.6))
    uu,vv = np.meshgrid(np.arange(columns)*2*pi/columns,np.linspace(start,end,rows))
    x,depth,_ = part.coords(uu,vv)
    scale = sheet.scale
    pos = np.stack((x-sheet.spec.center[0],depth-sheet.spec.center[1],sheet.spec.sole-vv),axis=-1)*scale
    pos[-1,:,2]=np.maximum(pos[-1,:,2],0)
    faces = [(r*columns+i,(r+1)*columns+i,(r+1)*columns+(i+1)%columns,r*columns+(i+1)%columns)
             for r in range(rows-1) for i in range(columns)]
    faces += [tuple(range(columns)),tuple(range((rows-1)*columns,rows*columns))[::-1]]
    mesh=bpy.data.meshes.new(part.name)
    mesh.from_pydata(pos.reshape(-1,3),[],faces)
    mesh.update()
    uv = mesh.uv_layers.new(name='Turnaround UV')
    bx,by,bw,bh=part.atlas
    values=[]
    for polygon in mesh.polygons:
        polygon.use_smooth = len(polygon.vertices)==4
        if len(polygon.vertices)!=4:
            last=polygon.index==len(mesh.polygons)-1
            cap_u=(bx+.5+(bw-1)*.30)/ATLAS_WIDTH
            cap_v=1-(by+.5+(bh-1)*(.985 if last else .015))/ATLAS_HEIGHT
            values.extend((cap_u,cap_v)*len(polygon.vertices))
            continue
        cols=np.array(polygon.vertices)%columns
        is_seam=cols.max()-cols.min()==columns-1
        for index in polygon.vertices:
            row,col=divmod(index,columns)
            if is_seam and col==0:
                col=columns
            x_uv=(bx+.5+(bw-1)*col/columns)/ATLAS_WIDTH
            y_uv=1-(by+.5+(bh-1)*row/(rows-1))/ATLAS_HEIGHT
            values.extend((x_uv,y_uv))
    uv.data.foreach_set('uv',np.asarray(values,dtype=np.float32))
    return mesh


def node_material(name, image):
    material=bpy.data.materials.new('Painted turnaround | '+name)
    material.use_nodes=True
    tree=material.node_tree
    tree.nodes.clear()
    image_node=tree.nodes.new('ShaderNodeTexImage')
    image_node.image=image
    image_node.location=(-350,0)
    emission=tree.nodes.new('ShaderNodeEmission')
    output=tree.nodes.new('ShaderNodeOutputMaterial')
    output.location=(210,0)
    tree.links.new(image_node.outputs['Color'],emission.inputs['Color'])
    tree.links.new(emission.outputs['Emission'],output.inputs['Surface'])
    return material


def profile_mapping(sheet):
    s=sheet.spec
    return (1/(sheet.scale*ATLAS_WIDTH),1/(sheet.scale*ATLAS_HEIGHT),
            (PROFILE_X+.5+s.center[1]-s.split[0])/ATLAS_WIDTH,
            1-(PROFILE_Y+.5+s.sole-s.top)/ATLAS_HEIGHT)


def add_profile_nodes(material, image, sheet):
    """Match the renderer's smooth left-profile correction in Blender."""
    tree=material.node_tree
    def connect(source, input_socket):
        tree.links.new(source,input_socket)
    def operation(kind,socket,factor,offset):
        node=tree.nodes.new('ShaderNodeMath')
        node.operation=kind
        connect(socket,node.inputs[0])
        node.inputs[1].default_value=factor
        node.inputs[2].default_value=offset
        return node.outputs[0]
    coordinates=tree.nodes.new('ShaderNodeTexCoord')
    xyz=tree.nodes.new('ShaderNodeSeparateXYZ')
    connect(coordinates.outputs['Object'],xyz.inputs[0])
    sx,sy,ox,oy=profile_mapping(sheet)
    uv=tree.nodes.new('ShaderNodeCombineXYZ')
    connect(operation('MULTIPLY_ADD',xyz.outputs['Y'],sx,ox),uv.inputs['X'])
    connect(operation('MULTIPLY_ADD',xyz.outputs['Z'],sy,oy),uv.inputs['Y'])
    projected=tree.nodes.new('ShaderNodeTexImage')
    projected.image=image
    connect(uv.outputs[0],projected.inputs['Vector'])
    incoming=tree.nodes.new('ShaderNodeNewGeometry')
    transform=tree.nodes.new('ShaderNodeVectorTransform')
    transform.vector_type='VECTOR'
    transform.convert_from='WORLD'
    transform.convert_to='OBJECT'
    connect(incoming.outputs['Incoming'],transform.inputs['Vector'])
    direction=tree.nodes.new('ShaderNodeSeparateXYZ')
    connect(transform.outputs['Vector'],direction.inputs[0])
    weight=tree.nodes.new('ShaderNodeMapRange')
    weight.interpolation_type='SMOOTHSTEP'
    weight.inputs['From Min'].default_value=.86
    weight.inputs['From Max'].default_value=.997
    connect(direction.outputs['X'],weight.inputs['Value'])
    mix=tree.nodes.new('ShaderNodeMixRGB')
    connect(weight.outputs[0],mix.inputs[0])
    connect(tree.nodes.get('Image Texture').outputs['Color'],mix.inputs[1])
    connect(projected.outputs['Color'],mix.inputs[2])
    connect(mix.outputs[0],tree.nodes.get('Emission').inputs['Color'])


def export_runtime(path, objects, atlas, sheet):
    vertices,indices=[],[]
    offset=0
    sx,sy,ox,oy=profile_mapping(sheet)
    for obj in objects:
        mesh=obj.data
        mesh.calc_loop_triangles()
        uv=mesh.uv_layers.active.data
        # Split vertices where UV wrapping or cap normals require it.
        cache={}
        for tri in mesh.loop_triangles:
            for li in tri.loops:
                p=mesh.vertices[mesh.loops[li].vertex_index].co
                n=mesh.corner_normals[li].vector.normalized()
                tx,ty=uv[li].uv
                v=(*p,*n,tx,ty,p.y*sx+ox,p.z*sy+oy,float(obj['joint']))
                if v not in cache:
                    cache[v]=offset+len(cache)
                    vertices.append(v)
                indices.append(cache[v])
        offset+=len(cache)
    shoulder=round((sheet.spec.sole-sheet.spec.shoulder)*sheet.scale,5)
    hip=round((sheet.spec.sole-sheet.spec.inseam+32)*sheet.scale,5)
    with path.open('wb') as handle:
        handle.write(struct.pack('<6I2f',0x3448434D,2,len(vertices),len(indices),ATLAS_WIDTH,ATLAS_HEIGHT,shoulder,hip))
        handle.write(np.asarray(vertices,dtype='<f4').tobytes())
        handle.write(np.asarray(indices,dtype='<u4').tobytes())
        handle.write(atlas[::-1].tobytes())
    return len(vertices),len(indices)//3


def build(name, scene):
    sheet=Turnaround(name,SHEETS[name])
    parts=work_parts(name,sheet)
    atlas=np.zeros((ATLAS_HEIGHT,ATLAS_WIDTH,3),dtype=np.uint8)
    for part in parts:
        x,y,w,h=part.atlas
        paint=part.paint(sheet)
        if name=='hero':paint=clean_hero_sides(part,paint)
        atlas[y-2:y+h+2,x-2:x+w+2]=np.pad(paint,((2,2),(2,2),(0,0)),mode='edge')
    s=sheet.spec
    left,right=s.split
    px,py=np.meshgrid(np.arange(left,right),np.arange(s.top,s.sole+1))
    profile=np.round(sheet.sample(1,px,py)).astype(np.uint8)
    height,width=profile.shape[:2]
    atlas[PROFILE_Y-2:PROFILE_Y+height+2,PROFILE_X-2:PROFILE_X+width+2]=np.pad(profile,((2,2),(2,2),(0,0)),mode='edge')
    image_path=OUT/'textures'/f'{name}.png'
    Image.fromarray(atlas).save(image_path)
    image=bpy.data.images.load(str(image_path))
    image.pack()
    material=node_material(name,image)
    collection=bpy.data.collections.new(name.capitalize())
    scene.collection.children.link(collection)
    root=bpy.data.objects.new(name.capitalize(),None)
    collection.objects.link(root)
    root.empty_display_size=.08
    objects=[]
    for part in parts:
        mesh=build_mesh(part,sheet)
        mesh.materials.append(material)
        obj=bpy.data.objects.new(part.name,mesh)
        obj['joint']=part.joint
        obj.parent=root
        collection.objects.link(obj)
        objects.append(obj)
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.export_scene.gltf(filepath=str(OUT/f'{name}.glb'),use_selection=True,export_format='GLB')
    add_profile_nodes(material,image,sheet)
    counts=export_runtime(OUT.parents[1]/'SimpleGame'/'Assets'/'Characters'/f'{name}.mch',objects,atlas,sheet)
    print(name,*counts,flush=True)
    return root


def clean_hero_sides(part,paint):
    """Fill occluded side paint with matching material colors, retaining the main views."""
    height,width=paint.shape[:2]
    u=np.linspace(0,2*pi,width)[None,:]
    rows=np.linspace(part.table[0,0],part.table[-1,0],height)[:,None]
    amount=smoothstep(.33,.84,abs(np.sin(u)))[...,None]
    target=np.empty((height,1,3),dtype=float)
    if part.name=='Head':
        rgb=paint.astype(float)
        neutral=(np.ptp(rgb,axis=-1)<52)&(rgb.min(axis=-1)>135)
        feature=(rows>300)&(rows<510)&(abs(np.sin(u))<.46)
        mask=neutral&~feature
        target[:]=(102,66,43)
        target[rows[:,0]>520]=(233,165,113)
        return np.round(np.where(mask[...,None],target,rgb)).astype(np.uint8)
    if part.joint>=3:
        target[:]=(83,62,47)
        target[rows[:,0]>810]=(150,111,70)
        target[rows[:,0]>870]=(133,94,57)
    elif part.joint:
        target[:]=(60,88,81)
        target[rows[:,0]>604]=(221,201,165)
        target[rows[:,0]>639]=(238,171,119)
    else:
        target[:]=(54,78,73)
        target[rows[:,0]>659]=(99,68,45)
        target[rows[:,0]>706]=(79,60,48)
    shade=(.92+.08*np.cos(u))[...,None]
    return np.round(paint*(1-amount)+target*shade*amount).clip(0,255).astype(np.uint8)


def main():
    (OUT/'textures').mkdir(exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.view_settings.view_transform='Standard'
    scene.view_settings.look='None'
    for index,name in enumerate(SHEETS):
        root=build(name,scene)
        root.location.x=(index-2)*1.53
    from mathutils import Vector
    lens=bpy.data.cameras.new('Lineup')
    lens.type='ORTHO'
    lens.ortho_scale=8.05
    camera=bpy.data.objects.new('Lineup camera',lens)
    scene.collection.objects.link(camera)
    camera.location=(0,-12,1.10)
    camera.rotation_euler=(Vector((0,0,1.10))-camera.location).to_track_quat('-Z','Y').to_euler()
    scene.camera=camera
    scene.world=bpy.data.worlds.new('Studio')
    scene.world.use_nodes=True
    scene.world.node_tree.nodes.get('Background').inputs['Color'].default_value=(.44,.40,.37,1)
    scene.render.resolution_x=1920
    scene.render.resolution_y=720
    scene.render.engine='CYCLES'
    scene.cycles.samples=12
    camera.hide_set(True)
    bpy.ops.object.select_all(action='DESELECT')
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                from mathutils import Quaternion
                space=area.spaces.active
                space.region_3d.view_rotation=Quaternion((1,0,0),pi/2)
                space.region_3d.view_distance=8
                space.region_3d.view_location=(0,0,1.12)
                space.region_3d.view_perspective='ORTHO'
                space.shading.type='SOLID'
                space.shading.color_type='TEXTURE'
                space.shading.light='FLAT'
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Moonlit-SD-Characters.blend'))


if __name__=='__main__':
    main()
