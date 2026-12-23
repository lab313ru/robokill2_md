"""Convert PC actors into PAL0 sprites, preserving the bright accent colors."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import numpy as np
from PIL import Image, ImageDraw
from enemy_art import bug,flyer,pod,soldier,nest
from interface_art import indexed, outline, label, SPR
from presentation import source, nearest

# Reference colors for the ROM's warm, steel, cyan, red and green ramps.
# The chip has only one vivid blue. Save it for the bluest source pixels.
ramp=np.array([(252,219,85),(241,171,42),(206,116,14),(152,84,17),
               (94,48,4),(59,34,7),(12,12,19),(50,52,66),(109,119,135),
               (171,185,194),(232,238,243),(47,173,224),(202,48,54),
               (92,190,73),(40,86,34)])

def convert(im,w,h,fit=True):
    if fit: im=im.crop(im.getbbox())
    scale=min((w-2)/im.width,(h-2)/im.height)
    im=im.resize((round(im.width*scale),round(im.height*scale)),Image.Resampling.LANCZOS)
    frame=Image.new("RGBA",(w,h))
    frame.alpha_composite(im,((w-im.width)//2,(h-im.height)//2))
    a=np.array(frame)
    rgb=a[:,:,:3].astype(float)
    rgb=(rgb-rgb.mean(2,keepdims=True))*.35+rgb*1.23
    ink=(nearest(rgb,ramp)+1).astype("uint8")
    ink[a[:,:,3]<80]=0
    return outline(ink)

def figures():
    indexed("color_shooter",[bug(4,p,gun=True) for p in range(4)])
    indexed("color_bomber",[flyer(p) for p in range(4)])
    indexed("color_spawnpod",[pod(p,1,24) for p in range(4)])
    indexed("shell_egg",[pod(p,k) for k in range(3) for p in range(5)])
    indexed("color_nest",[nest(p) for p in range(3)])
    for name,accent,count in (("trooper",13,4),("trooperjet",12,4),
                              ("troopercommander",2,4),("hovertrooper",14,6)):
        indexed("color_"+name,[soldier(p,accent,name in ("trooperjet","hovertrooper"))
                               for p in range(count)])
    for name,art,w,h,poses in [
        ("brute","Brute_jump",24,32,(2,3,4,3)),
        ("rocketbrute","Brute_rocket_torso",24,32,(1,4,7,10,13,16)),
        ("runnerhero","runner_hero_walk",24,32,(1,4,7,10)),
        ("bull","bull_walk",32,32,(1,6,11,16)),
        ("grenade","runner_grenade",32,40,(13,14,15,16))]:
        frames=[]
        for i in poses:
            im=source(art+"%03d"%i)
            if name=="grenade":
                img=Image.new("L",(w,h))
                img.paste(convert(im,14,18),(9,11))
            else:
                img=convert(im,w,h)
                # Red-violet armour shadows, brass studs and a hot visor.
                a=np.array(img)
                a[(a==1)|(a==2)]=13
                img=Image.fromarray(a)
                d=ImageDraw.Draw(img)
                x,y=w//2,h//2-3
                d.line((x-3,y,x+2,y),7,3)
                d.line((x-2,y,x+1,y),1)
                d.point((x-2,y),11)
            frames.append(img)
        indexed("color_"+name,frames)
    for name,asset,accent in [("bot","bot_shooter",2),("kamibot","bot_kamikaze",13),("rebdroid","bot_rebound",12)]:
        im=convert(source(asset),16,16)
        d=ImageDraw.Draw(im)
        d.rounded_rectangle((4,5,11,10),1,7,9)
        d.rectangle((5,6,10,9),accent)
        d.line((5,6,7,6),11)
        indexed("color_"+name,[im])

def supplies():
    for name in ("cash","shieldpk","wpn","mine","trech"):
        im=Image.new("L",(16,16))
        d=ImageDraw.Draw(im)
        if name=="cash":
            d.ellipse((1,1,14,14),4)
            d.ellipse((1,1,14,13),2,1)
            d.arc((1,1,14,13),220,290,11)
            d.ellipse((3,2,12,12),1,3)
            d.arc((3,2,12,12),30,135,11)
            label(im,6,5,"$",5)
            d.line((7,4,7,5),5)
            d.line((7,9,7,10),5)
            d.line((2,4,6,4),11)
            d.line((4,2,4,6),11)
        if name=="shieldpk":
            d.polygon([(1,3),(7,1),(14,3),(13,10),(8,14),(3,11)],8,12)
            d.polygon([(3,4),(7,3),(12,4),(11,9),(8,12),(4,9)],7,9)
            d.line((7,5,7,10),11,2)
            d.line((5,7,10,7),11,2)
            d.line((1,3,7,1),11)
            d.point((8,13),10)
        if name=="wpn":
            d.polygon([(1,10),(5,6),(9,6),(11,3),(14,3),(14,9),(8,10),(5,14),(2,14),(4,10)],8,7)
            d.line((2,9,5,6),13,2)
            d.rectangle((5,5,11,8),9)
            d.line((6,5,11,5),11)
            d.line((6,7,10,7),12)
            d.rectangle((12,4,13,8),13)
            d.line((4,12,7,9),2)
            d.line((2,1,2,5),1)
            d.line((0,3,4,3),1)
            d.point((2,3),11)
        if name=="mine":
            d.ellipse((1,1,14,14),3,7)
            d.ellipse((2,2,13,12),2)
            d.arc((2,2,13,13),195,300,1)
            d.ellipse((5,5,10,10),13,7)
            d.line((6,6,8,6),11)
            for x in (3,11):
                for y in (3,11):d.rectangle((x,y,x+1,y+1),7)
        if name=="trech":
            d.rectangle((6,1,9,2),10)
            d.rounded_rectangle((2,3,13,14),2,15,14)
            d.line((4,3,9,3),11)
            d.line((4,5,4,11),14)
            d.line((6,13,11,13),8)
            d.polygon([(8,4),(5,9),(8,9),(6,13),(11,7),(8,7),(10,4)],1)
        indexed("color_"+name,[outline(np.array(im))])

def fixtures():
    # The PC glow uses additive blending over opaque black. On the VDP
    # the matte must be transparent, or the glow becomes a black box.
    frames=[]
    for i in range(1,17):
        a=np.asarray(source("bat_bomb%03d"%i))[:,:,2]
        ink=np.select([a<38,a<80,a<135,a<200,a<245],[0,8,9,12,10],default=11)
        frames.append(Image.fromarray(ink.astype("uint8")))
    indexed("color_batbomb",frames)
    # Replace black-on-black floor hatches with steel rails and status lamps.
    frames=[]
    for i in range(2):
        im=Image.new("L",(48,48))
        d=ImageDraw.Draw(im)
        d.rounded_rectangle((8,8,39,39),5,7,9)
        d.rounded_rectangle((11,11,36,36),3,8,4)
        for y in range(14,35,4):
            d.line((14,y,33,y),7,2)
        for x in (12,31):
            d.line((x,10,x+4,10),13 if i else 1)
        if i:
            turret=convert(source("floor_gun_turret"),38,38)
            im.paste(turret,(5,5),turret.point([0]+[255]*255).convert("L"))
        frames.append(im)
    indexed("color_floorgun",frames)

def projectiles():
    casings=[]
    for dx,dy in [(2,0),(2,2),(0,2),(-2,2)]:
        im=Image.new("L",(8,8))
        d=ImageDraw.Draw(im)
        d.line((3,3,3+dx,3+dy),7,3)
        d.line((3,3,3+dx,3+dy),2)
        d.point((3,3),11)
        casings.append(im)
    indexed("brass",casings)
    # Local coordinates along and across the velocity, centered on the hit.
    # Axial strokes have constant width and no nose or exhaust. Match
    # laser_pose() in combat_fx.c, including slopes between diagonals.
    for name,size,rim in [("laserbolt",24,13),("beam",16,12)]:
        y,x=np.mgrid[:size,:size]-(size-1)/2
        frames=[]
        for u,v in [(x,y),(y,x)]:
            for slope in range(-8,9):
                dist=np.abs(v-u*slope/8)/np.hypot(1,slope/8)
                a=np.zeros_like(x)
                a[dist<=(2.65 if size==16 else 1.65)]=rim
                a[dist<=(1.55 if size==16 else .72)]=11
                if size==24: a[np.hypot(u,v)>11.5]=0
                frames.append(a)
        indexed("aim_"+name,frames)
    y,x=np.mgrid[-8:8,-8:8]
    for name,edge,core in [("pulse",12,10),("plasma",3,2)]:
        frames=[]
        for dx,dy in [(0,-1),(1,-1),(1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1)]:
            norm=np.hypot(dx,dy)
            along=(x*dx+y*dy)/norm
            across=np.abs(x*dy-y*dx)/norm
            a=np.zeros_like(x)
            radius=np.clip(2.3+along*.19,.6,3)
            if name=="pulse": radius+=.8
            if name=="plasma": radius+=.4
            a[(along>=-7)&(along<=5)&(across<=radius)]=edge
            a[(along>=-5)&(along<=5)&(across<=radius-1)]=core
            a[(along>=-3)&(along<=6)&(across<=.72)]=11
            a[(along-3)**2+across**2<=2.5]=11
            if name=="pulse": a[(along>=-6)&(along<=-5)&(across<=2)]=12
            frames.append(a)
        indexed("aim_"+name,frames)

def scale_actors():
    # Use one bounding box across a whole animation. This keeps an
    # emerging worm anchored and preserves the original walk cycle.
    for name,w,h,limit in [
        ("grunt_turn",24,32,16),
        ("color_shooter",24,32,16),
        ("color_trooper",24,32,16),
        ("color_trooperjet",24,32,16),
        ("color_troopercommander",24,32,16),
        ("color_hovertrooper",24,32,16),
        ("color_runnerhero",24,32,16),
        ("sharp_bullbat",24,24,16),
        ("color_bomber",24,24,16),
        ("sharp_hoverswarm",24,24,16),
        ("shell_egg",32,32,16),
        ("sharp_critterjump",24,24,16),
        ("wasp_small",24,16,16),
        ("ridercannon",16,40,16),
        ("color_brute",24,32,18),
        ("color_rocketbrute",24,32,18),
        ("color_bull",32,32,18),
        ("bullgunner",40,40,18),
        ("nestswarm",32,48,18),
        ("spitgun",32,40,18),
        ("mountturret",24,40,18),
        ("color_floorgun",48,48,18),
        ("screamer",48,40,18),
        ("color_nest",32,32,20),
        ("color_spawnpod",24,24,20),
        ("gooturret",40,56,22),
        ("gooturretspawn",40,56,22),
        ("vent",40,48,22),
        ("rider",56,80,32),
        ("rancor",48,40,32),
        ("bfg",56,56,32),
    ]:
        sheet=Image.open(SPR/(name+".png"))
        assert sheet.height==h and sheet.width%w==0
        poses=[sheet.crop((x,0,x+w,h)) for x in range(0,sheet.width,w)]
        union=Image.fromarray(np.maximum.reduce([np.array(f) for f in poses]))
        box=union.getbbox()
        bw,bh=box[2]-box[0],box[3]-box[1]
        scale=min(limit/max(bw,bh),1)
        dw,dh=round(bw*scale),round(bh*scale)
        size=(limit+7)//8*8
        frames=[]
        for pose in poses:
            a=pose.crop(box).resize((dw,dh),Image.Resampling.NEAREST)
            cell=Image.new("L",(size,size))
            cell.paste(Image.fromarray(np.array(a)),((size-dw)//2,(size-dh)//2))
            frames.append(cell)
        indexed("md_"+name,frames)

if __name__=="__main__":
    projectiles()
    figures()
    supplies()
    fixtures()
    scale_actors()
