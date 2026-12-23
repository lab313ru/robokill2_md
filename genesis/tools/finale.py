"""Darkstar flyby. Separate CRAM banks allow independent light cues."""
import random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageOps
from presentation import ART, OUT, source, nearest, palette, emit, tiles
from packed import pack_tiles

def ending(font, start, ui):
    def rgb(s):
        return np.array([tuple(bytes.fromhex(c)) for c in s.split()])
    sky=rgb("000012 100e28 281838 482040 602040 802040 982e38 b44438 d45838 ec7038 ff8848 ffac60 ffce80 fff0ac ffffff ffa060")
    steel=rgb("000000 100c20 202240 204060 406088 6488ac 94bad8 d4eaff 804020 d88020 ffc840 0060bc 0098ff 20daff 98ffff ffffff")
    gold=rgb("000012 100e28 281838 482040 602040 802040 982e38 aa4820 cc6020 f18020 ffa020 ffc240 ffe060 ffff98 ffffff 80eeff")
    rng=random.Random(725)
    im=Image.open(next(ART.glob("*Embeds_end_1_jpg.jpg"))).convert("L")
    im=ImageOps.fit(im,(320,224))
    y,x=np.indices((224,320))
    light=np.interp(np.asarray(im),[0,22,48,85,135,205,255],[1,2,4,7,10,13,14])
    light*=np.clip((167-y)/44,0,1)*np.clip((y+8)/85,0.27,1)
    a=np.maximum(1,np.floor(light+0.3+((x+y)%2)*0.32)).astype("uint8")
    a[:56]=np.minimum(5,a[:56])
    a[144:]=np.minimum(4,a[144:])
    bg=Image.fromarray(a)
    d=ImageDraw.Draw(bg)
    for _ in range(155):
        px,py=rng.randrange(320),rng.randrange(5,110)
        if a[py,px]<=4 and not (172<px<245):
            d.point((px,py),rng.choice([5,6,12,14,15]))
    for px,py in [(28,26),(287,39),(109,64),(266,77),(19,91)]:
        d.line((px-3,py,px+3,py),12)
        d.line((px,py-3,px,py+3),12)
        d.point((px,py),14)
    opening=np.array(bg)[:56].copy()
    def text(s,cy,ink,scale=1):
        m=Image.fromarray(np.hstack([font[ord(c)-32] for c in s]))
        m=m.resize((int(m.width*scale),int(m.height*scale)),Image.Resampling.NEAREST).point(lambda v:255 if v else 0)
        left=160-m.width//2
        bg.paste(1,(left+1,cy+2,left+1+m.width,cy+2+m.height),m)
        bg.paste(ink,(left,cy,left+m.width,cy+m.height),m)
    # Slanted, bevelled chrome lettering.
    mask=np.hstack([font[ord(c)-32,:7] for c in "VICTORY"])
    mask=np.repeat(np.repeat(mask,4,axis=0),4,axis=1)
    m=np.zeros((56,320),dtype="uint8")
    for i,row in enumerate(mask):
        j=53-i//3
        m[10+i,j:j+len(row)]=row*17
    outline=Image.fromarray(m).filter(ImageFilter.MaxFilter(5))
    for i in range(6,-1,-1):
        bg.paste(1,(0,i,320,56+i),outline)
    for i in range(4,0,-1):
        bg.paste(7,(0,i,320,56+i),Image.fromarray(m))
    b=np.array(bg)
    for i,c in enumerate([14,13,13,12,12,12,11,11,11,10,10,9,8,7,13,12,11,11,10,10,10,11,11,12,12,13,14,9]):
        b[i+10,m[i+10]>0]=c
    bg=Image.fromarray(b)
    d=ImageDraw.Draw(bg)
    text("LEVIATHAN FIVE SECURED",47,15)
    for i in range(3):
        for side in (0,1):
            x0=25+i*7
            if side:x0=320-x0-5
            d.line((x0,48,x0+4,48),10+i)
            d.line((x0,49,x0+4,49),8+i)
    for _ in range(70):
        px,py=rng.randrange(320),rng.randrange(145,222)
        if abs(px-160)>112 or py>193 and abs(px-160)>60:
            d.point((px,py),rng.choice([3,4,5,6]))
    text("THANK YOU FOR PLAYING!",149,14,1.25)
    text("ORIGINAL GAME BY",167,9)
    text("ROCK SOLID ARCADE",179,15)
    for px in (41,234):
        d.line((px,170,px+44,170),5)
        d.line((px,171,px+44,171),3)
    bg.paste(start,(116,198))
    # Centre the return prompt as a group.
    for i,c in enumerate("TITLE"):
        z=Image.fromarray(font[ord(c)-32]).point(lambda v:255 if v else 0)
        bg.paste(7,(158+i*8,203,166+i*8,211),z)
    ship=source("intro_ship_large").resize((144,74),Image.Resampling.LANCZOS)
    rgba=np.array(ship)
    idx=1+nearest(np.clip(rgba[:,:,:3]*1.45,0,255),steel[1:])
    idx[rgba[:,:,3]<110]=0
    hull=np.zeros((80,160),dtype="uint8")
    hull[3:77,12:156]=idx
    # Exhaust flares share the animated ion-blue ramp.
    for cx,cy in [(30,23),(81,36)]:
        for k in range(-14,15):
            for offset in range(-2,3):
                if abs(k)+5*abs(offset)<15:
                    hull[cy+k//5+offset,cx+k]=15 if abs(k)<6 else (13 if abs(k)<11 else 12)
        for k in range(-10,11):
            hull[cy+k,cx-k//4]=15 if abs(k)<6 else 13
    # Use the same tile index for identical cells across both planes.
    data,inv=np.unique(np.concatenate([tiles(np.array(bg)),tiles(hull),tiles(opening)]).reshape(-1,8),axis=0,return_inverse=True)
    assert len(data)<1408
    ids=inv.flatten()+16
    maps=ids[:1120].reshape(28,40)
    maps[:7]+=2*8192
    maps[18:]+=3*8192
    with (OUT/"finale_art.h").open("w") as f:
        pack_tiles(f,"end_tiles",data.flatten())
        emit(f,"end_map",maps.flatten())
        emit(f,"ship_map",ids[1120:1320]+8192)
        emit(f,"opening_map",ids[1320:])
        emit(f,"end_colors",palette(np.vstack([sky,steel,gold,ui])))
