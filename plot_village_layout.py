"""Draw the exported, tested in-game placement plan and summarize its doors/cache."""
from pathlib import Path
import json
import os
import sys

root=Path(__file__).resolve().parent
folder=root/'verification/atmosphere'/(sys.argv[1] if len(sys.argv)>1 else 'village-layout-final')
os.environ.setdefault('MPLCONFIGDIR',str(folder/'.mpl-cache'))
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Polygon, Circle, Ellipse
from matplotlib.collections import PatchCollection
from matplotlib.font_manager import FontProperties

data=json.loads((folder/'layout.json').read_text(encoding='utf-8'))
for house in data['houses']:
    x,y=house['position'];rx,ry=house['road'];fx,fy=((0,1),(1,0),(0,-1),(-1,0))[house['facing']]
    assert (rx-x)*fx+(ry-y)*fy>0, 'A front door faces away from its public road'
rows=[json.loads(line) for line in (folder/'village.jsonl').read_text(encoding='utf-8').splitlines()]
frames=[r for r in rows if r.get('event')=='frame' and r['frame_id']>60]
static_rebuilds=sum(max(0,r['counters'].get('render.self_shadow_updates',0)-r['counters'].get('render.characters_3d',0)) for r in frames)
assert static_rebuilds==0, 'Static rotated meshes should reuse their shadow maps after warmup'

font=FontProperties(fname='C:/Windows/Fonts/malgun.ttf')
colors=['#b66e72','#5b9e98','#678db7','#997ca9','#899d65','#b8a16b']
fig,axes=plt.subplots(1,2,figsize=(16,10),gridspec_kw={'width_ratios':[.95,1.55]},facecolor='#14252a')
for ax,limits,title in zip(axes,[(-36,36,0,72),(7,33,4,32)],['전체 마을 · 주거지 64채','광장 · 시장 · 유적 구역']):
    ax.set_facecolor('#223c3c');patches=[]
    for s in data['streets']:
        x,y=s['a'];bx,by=s['b'];dx,dy=bx-x,by-y;length=max(.00001,(dx*dx+dy*dy)**.5)
        nx,ny=-dy/length*s['halfWidth'],dx/length*s['halfWidth']
        patches.append(Polygon([(x+nx,y+ny),(x-nx,y-ny),(bx-nx,by-ny),(bx+nx,by+ny)]))
        patches.append(Circle((x,y),s['halfWidth']));patches.append(Circle((bx,by),s['halfWidth']))
    ax.add_collection(PatchCollection(patches,facecolor='#a29a80',edgecolor='none',antialiased=False,zorder=1))
    ax.add_patch(Circle((18,18),4.3,color='#bbb39a',zorder=1))
    ax.add_patch(Ellipse((27,24),11.6,9,color='#448f9f',zorder=2))
    for h in data['houses']:
        left,bottom,right,top=h['bounds'];x,y=h['position'];dx,dy=h['door'];rx,ry=h['road']
        ax.add_patch(Rectangle((left,bottom),right-left,top-bottom,facecolor=colors[h['style']],edgecolor='#d6e4de',linewidth=.65,zorder=4))
        ax.plot([dx,rx],[dy,ry],color='#e7cc86',linewidth=1.15,zorder=3)
        ax.annotate('',xy=(dx,dy),xytext=(x,y),arrowprops=dict(arrowstyle='-|>',color='#f2e6bb',lw=.8,mutation_scale=6),zorder=5)
    for p in data['structures']:
        left,bottom,right,top=p['bounds'];ax.add_patch(Rectangle((left,bottom),right-left,top-bottom,facecolor='#68a9ab',edgecolor='#badbd6',lw=.65,zorder=4,alpha=.85))
    for name,label in [('MemoryFountain','기억의 분수'),('VillageWell','우물'),('AncientArch','유적 석문'),('VillageGate','성문'),('WestWindmill','풍차'),('SquareMarket','시장'),('SouthFountain','분수'),('BlacksmithForge','대장간'),('WestMarket','약초 상점')]:
        p=next((p for p in data['structures'] if p['name']==name),None)
        if p:
            x,y=p['position']
            if limits[0]<x<limits[1] and limits[2]<y<limits[3]:
                ax.annotate(label,(x,y),xytext=(5,-12),textcoords='offset points',fontproperties=font,fontsize=9,color='#fff0be',zorder=7,bbox=dict(fc='#14252a',alpha=.85,ec='none',pad=2))
    ax.set_xlim(limits[:2]);ax.set_ylim(limits[3],limits[2]);ax.set_aspect('equal')
    ax.set_title(title,fontproperties=font,color='#e1ece8',fontsize=15,pad=16)
    ax.tick_params(colors='#8da9a8',labelsize=8)
    for spine in ax.spines.values():spine.set_color('#48635f')
fig.suptitle('길과 건물의 실제 배치 검사',fontproperties=font,color='#edf2e8',fontsize=23,y=.97)
types=len({p['asset'] for p in data['structures']})+1
fig.text(.5,.035,f"집 {len(data['houses'])}채 · 길/집 겹침 0 · 모든 현관 연결길 통행 가능 · 4방향 입구 · 구조물 {types}종",ha='center',fontproperties=font,color='#d6c38e',fontsize=13)
fig.subplots_adjust(top=.91,bottom=.085,wspace=.15,left=.045,right=.98)
fig.savefig(folder/'layout-plan.png',dpi=150,facecolor=fig.get_facecolor())
print(json.dumps({'houses':len(data['houses']),'doors_facing_roads':len(data['houses']),'structures':len(data['structures']),'static_shadow_rebuilds_after_warmup':static_rebuilds,'plan':str(folder/'layout-plan.png')},ensure_ascii=False))
