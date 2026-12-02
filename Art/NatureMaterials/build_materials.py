"""Pack the generated six-material atlas for the terrain and foliage shaders."""
from pathlib import Path
import struct
import numpy as np
from PIL import Image,ImageFilter

ROOT=Path(__file__).resolve().parent
NAMES=('grass','soil','stone','bark','leaves','water')
PROMPT='Six equal square material scans in a 3 by 2 atlas. Top row grass, compacted earth, sandstone. Bottom row oak bark, dense leaves, shallow teal water. Orthographic, diffuse lighting, muted natural colors, no text or borders, individually repeating tiles.'


def main():
    atlas=Image.open(ROOT/'material-atlas.png').convert('RGB')
    w,h=atlas.size
    assert w//3==h//2
    layers=[]
    for i,name in enumerate(NAMES):
        x,y=(i%3)*w//3,(i//3)*h//2
        tile=atlas.crop((x,y,x+w//3,y+h//2)).resize((512,512))
        # Mirrored quadrants make the image value and first derivative agree at
        # each repeat edge, avoiding bright borders at the material tile seams.
        half=np.asarray(tile.resize((256,256)),dtype=np.uint8)
        top=np.concatenate((half,half[:,::-1]),axis=1)
        rgb=np.concatenate((top,top[::-1]),axis=0)
        height=Image.fromarray(rgb).convert('L').filter(ImageFilter.GaussianBlur(.65))
        height=np.asarray(height)
        layer=np.dstack((rgb,height))
        Image.fromarray(layer).save(ROOT/(name+'.png'))
        layers.append(layer[::-1])
    output=ROOT.parents[1]/'SimpleGame/Assets/Environment/nature.nat'
    with output.open('wb') as f:
        f.write(struct.pack('<5I',0x3154414e,1,512,512,len(layers)))
        for layer in layers:f.write(layer.tobytes())
    (ROOT/'texture-prompt.txt').write_text(PROMPT,encoding='utf-8')
    print('NATURE_MATERIALS',len(layers),output.stat().st_size)


if __name__=='__main__':main()
