"""Compile eight clockwise headings for the MD renderer, one VDP sprite per pose."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from PIL import Image, ImageDraw
import numpy as np
from interface_art import SPR, indexed

# Base sheet, frame width and height. The source pixels are PAL0 indices.
# Heading 0 points north. Direction is the low three bits of the frame.
sheets = {
    "shooter": ("md_color_shooter",16,16),
    "trooper": ("md_color_trooper",16,16),
    "brute": ("parts_brute",16,24),
    "rocketbrute": ("parts_rocket",16,24),
    "trooperjet": ("md_color_trooperjet",16,16),
    "troopercommander": ("md_color_troopercommander",16,16),
    "hovertrooper": ("md_color_hovertrooper",16,16),
    "spidergunner": ("parts_gunner",16,16),
    "carrier": ("parts_carrier",16,16),
    "minibrute": ("parts_mini",16,24),
    "bombbat": ("parts_bombbat",16,16),
    "runnerhero": ("md_color_runnerhero",16,16),
    "rancor": ("parts_rancor",32,24),
    "rider": ("md_rider",32,32),
    "ridercannon": ("md_ridercannon",16,16),
    "wasp": ("md_wasp_small",16,16),
    "bfg": ("md_bfg",32,32),
    "clusterwalker": ("cluster_walker",24,24),
    "spitgun": ("parts_spitter",16,16),
    "bomber": ("md_color_bomber",16,16),
    "bombersmall": ("sharp_bombersmall",16,16),
    "bull": ("md_color_bull",24,24),
    "bullbat": ("md_sharp_bullbat",16,16),
    "hoverswarm": ("md_sharp_hoverswarm",16,16),
    "critterjump": ("md_sharp_critterjump",16,16),
    "nestswarm": ("md_nestswarm",24,24),
    "mountturret": ("md_mountturret",24,24),
    "gooturret": ("md_gooturret",24,24),
    "gooturretspawn": ("md_gooturretspawn",24,24),
    "floorgun": ("md_color_floorgun",24,24),
    "screamer": ("md_screamer",24,24),
}
# Troopers and the heavy walkers can aim independently of their stride.
# Encode four stride axes for four walk frames, reusing reversed phases.
legs = {"trooper":10,"trooperjet":10,"troopercommander":10,
        "brute":15,"minibrute":15,"rocketbrute":15}

def north(name,im,phase):
    d=ImageDraw.Draw(im)
    # Top-down barrels give the original front-view infantry an unambiguous muzzle.
    if name in ("trooper","trooperjet","troopercommander","hovertrooper"):
        d.rectangle((11,0,14,7),7)
        d.line((12,1,12,6),10)
        d.line((13,1,13,5),8)
        d.line((12,0,13,0),2)
        d.line((11,5,14,5),9)
    elif name=="screamer" or (name=="floorgun" and phase):
        for x in (8,14):
            d.rectangle((x,3,x+3,10),7)
            d.line((x+1,4,x+1,9),10)
            d.line((x+2,4,x+2,9),8)
            d.line((x+1,3,x+2,3),3)
    elif name=="mountturret":
        d.line((11,2,12,2),2)
    elif name=="clusterwalker":
        d.line((10,4,13,4),7,3)
        d.line((11,3,12,3),2)
    elif name=="bfg":
        for x in (2,25):
            d.line((x,2,x+4,2),3)
            d.line((x,3,x+4,3),7)
    return im

def turn(im,n):
    # Nearest palette lookup with exact quarter-turns. Resample the diagonals
    # about the same half-pixel center, keeping even thin feet in the cell.
    if not n%2:
        return im.rotate(-45*n)
    return im.rotate(-45*n,Image.Resampling.NEAREST)

def build():
    for name,(file,w,h) in sheets.items():
        img=Image.open(SPR/(file+".png"))
        assert img.height==h and img.width%w==0
        size=max(w,h)
        count=img.width//w
        out=[]
        for axis in range(4 if name in legs else 1):
            for pose in range(count):
                cell=Image.new("L",(size,size))
                src=Image.fromarray(np.array(img.crop((w*pose,0,w*(pose+1),h)),dtype=np.uint8))
                cell.paste(src,((size-w)//2,(size-h)//2))
                north(name,cell,pose)
                if axis:
                    # Turn the feet under the upper body. Keep the pelvis
                    # covered even when travelling across the firing line.
                    cut=legs[name]
                    feet=cell.copy()
                    feet.paste(0,(0,0,size,cut))
                    feet=turn(feet,-1 if axis==3 else axis)
                    cell.paste(0,(0,cut,size,size))
                    ImageDraw.Draw(feet).ellipse((size//2-3,size//2-2,size//2+2,cut+1),8,7)
                    feet.paste(cell,(0,0),cell.point(lambda x:255 if x else 0))
                    cell=feet
                for direction in range(8):
                    frame=turn(cell,direction if name!="floorgun" or pose else 0)
                    assert frame.getbbox()
                    out.append(frame)
        assert len(out)<256,(name,len(out))
        indexed("dir_"+name,out)
        print(name,size,len(out))


if __name__=="__main__":
    build()
