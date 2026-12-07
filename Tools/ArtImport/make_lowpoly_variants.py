# -*- coding: utf-8 -*-
"""KayKit 색 바꾼 텍스처(_B)와 선택 화면 초상화를 ArtSource/LowPoly/_Generated 에 만든다. 필요: Pillow, numpy, scipy (에디터 밖 일반 Python)."""
import colorsys, os
from PIL import Image
SRC=os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ArtSource', 'LowPoly'))
OUT=SRC+'/_Generated'
# 색 바꾸기: 채도 높은 색만 색상 회전 (피부/가죽/머리카락 같은 갈색·살색 범위는 그대로), 필요하면 회색 금속을 어둡게
VARIANTS={
 'knight_B': dict(tex='knight', hue=220, gray=0.55),   # 붉은 망토 -> 푸른, 갑옷을 검게
 'rogue_B':  dict(tex='rogue',  hue=130, gray=1.0),    # 초록 -> 보라
 'ranger_B': dict(tex='ranger', hue=-75, gray=1.0),    # 파랑 -> 초록
 'mage_B':   dict(tex='mage',   hue=0, gray=1.0, hue_range=(220,345), set_hue=350, min_s=0.12, set_s=0.55, v_mul=0.8),  # 보라 옷/모자 -> 진홍
}
def recolor_px(r,g,b,hue,gray,min_v=0.0,hue_range=None,set_hue=None,min_s=0.45,set_s=None,v_mul=1.0):
    h,s,v=colorsys.rgb_to_hsv(r/255,g/255,b/255)
    if v<min_v: return r,g,b
    deg=h*360
    if hue_range:
        if s>min_s and hue_range[0]<=deg<=hue_range[1]:
            h=set_hue/360; v*=v_mul
            if set_s is not None: s=max(s,set_s)
    elif s>0.45 and not (5<=deg<=55):
        h=((deg+hue)%360)/360
    elif s<0.15 and gray!=1.0 and v>0.25:
        v*=gray
    r2,g2,b2=colorsys.hsv_to_rgb(h,s,v); return int(r2*255+.5),int(g2*255+.5),int(b2*255+.5)
def recolor(im,hue,gray,min_v=0.0,**kw):
    im=im.convert('RGBA'); px=im.load(); cache={}
    for y in range(im.height):
        for x in range(im.width):
            r,g,b,a=px[x,y]; k=(r,g,b)
            if k not in cache: cache[k]=recolor_px(r,g,b,hue,gray,min_v,**kw)
            px[x,y]=cache[k]+(a,)
    return im
for name,v in VARIANTS.items():
    im=Image.open(f"{SRC}/KayKit_Adventurers/Textures/{v['tex']}_texture.png")
    recolor(im,v['hue'],v['gray'],**{k:v[k] for k in ('hue_range','set_hue','min_s','set_s','v_mul') if k in v}).save(f"{OUT}/Textures/{v['tex']}_texture_B.png")
# 초상화: KayKit 샘플 그림의 앞모습 (338x520 = 선택 화면 169x260 의 2배). 캐릭터와 이어지지 않은 것(떠 있는 머리, 소품, 글씨)은 배경색으로 지운다
import numpy as np
from scipy import ndimage
SAMPLES=f"{SRC}/KayKit_Adventurers/Samples"
CROPS={  # 이름: (샘플, 몸 가운데 x, 머리 위 y)
 'Knight':('knight',800,200), 'Barbarian':('barbarian',795,235), 'Mage':('mage',805,190),
 'Ranger':('ranger',800,265), 'Rogue':('rogue',800,270), 'RogueHooded':('rogue',318,250),
}
def crop(sample,cx,top):
    a=np.asarray(Image.open(f"{SAMPLES}/{sample}.png").convert('RGB')).astype(np.int32)
    bg=np.concatenate([a[:,0:20],a[:,-20:]],axis=1).mean(axis=1,keepdims=True)  # 줄마다 배경색
    fg=np.abs(a-bg).sum(axis=2)>45
    fg=ndimage.binary_closing(fg,iterations=2)
    lab,n=ndimage.label(fg)
    keep=lab[min(top+200,a.shape[0]-1),cx]
    if keep==0:
        ys,xs=np.nonzero(lab[top:top+400,cx-40:cx+40]); keep=lab[top+ys[0],cx-40+xs[0]]
    mask=ndimage.binary_dilation(lab==keep,iterations=3)
    out=np.where(mask[...,None],a,np.broadcast_to(bg,a.shape)).astype(np.uint8)
    x0=cx-169; return Image.fromarray(out[top:top+520,x0:x0+338]).convert('RGBA')
made={}
for name,(s,cx,t) in CROPS.items():
    made[name]=crop(s,cx,t); made[name].convert('RGB').save(f"{OUT}/Portraits/T_Portrait_{name}.png")
for name,src,var in [('Knight_B','Knight','knight_B'),('Ranger_B','Ranger','ranger_B'),('Mage_B','Mage','mage_B'),('RogueHooded_B','RogueHooded','rogue_B')]:
    v=VARIANTS[var]; recolor(made[src].copy(),v['hue'],v['gray'],min_v=0.3,**{k:v[k] for k in ('hue_range','set_hue','min_s','set_s','v_mul') if k in v}).convert('RGB').save(f"{OUT}/Portraits/T_Portrait_{name}.png")
print(sorted(os.listdir(OUT+'/Portraits')), sorted(os.listdir(OUT+'/Textures')))
