"""Assemble articulated enemies into single PAL0 Mega Drive sprites."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from PIL import Image, ImageDraw
from actor_art import convert
from interface_art import indexed, SPR
from presentation import source


def stamp(cell, part, x, y):
    cell.paste(part, (x, y), part.point(lambda v: 255 if v else 0))


def poses(name, w, count):
    sheet = Image.open(SPR / (name + ".png"))
    return [Image.frombytes("L", (w, sheet.height),
                            sheet.crop((i*w, 0, (i+1)*w, sheet.height)).tobytes())
            for i in range(count)]


def spiders():
    # PC SpiderLegs uses runner_hero_walk. Give the feet enough contrast
    # to read beside a dark launcher at the port's 16 pixel scale.
    for name, art in (("gunner", "spider_gun"), ("spitter", "runner_gun"),
                      ("carrier", "spider_shot001")):
        frames = []
        gun = convert(source(art), 10, 13)
        for f, step in enumerate((0, 1, 0, -1)):
            im = Image.new("L", (16, 16))
            d = ImageDraw.Draw(im)
            for sign in (-1, 1):
                def x(i):
                    return i if sign < 0 else 15-i
                for j in range(3):
                    y = 4+4*j
                    foot = y + (j-1)*2 + sign*step*(1 if j!=1 else -1)
                    line = [(x(6),y),(x(2),y-1),(x(1),foot)]
                    d.line(line,7,3)
                    d.line(line,9)
                    d.point((x(2),y-1),11)
                    d.point((x(1),foot),3 if j==2 else 10)
            bob = f & 1
            stamp(im,convert(source("runner_hero_walk%03d"%(1+5*f)),12,14),2,2)
            stamp(im,gun,3,bob)
            if name == "gunner":
                for x0 in (5,9):
                    d.rectangle((x0-1,bob,x0+2,bob+8),7)
                    d.line((x0,bob+1,x0,bob+7),10)
                    d.line((x0+1,bob+1,x0+1,bob+7),8)
                    d.line((x0,bob+1,x0+1,bob+1),2)
                d.line((6,10+bob,9,10+bob),13)
            elif name == "spitter":
                d.rounded_rectangle((4,2+bob,11,9+bob),2,15,7)
                d.rectangle((5,4+bob,10,6+bob),14)
                d.line((6,4+bob,8,4+bob),11)
                d.line((6,10+bob,9,10+bob),2)
            else:
                d.polygon([(7,bob),(10,4+bob),(10,10+bob),(5,10+bob),(5,4+bob)],8,7)
                d.polygon([(7,1+bob),(9,4+bob),(6,4+bob)],13)
                d.line((7,5+bob,7,9+bob),11)
                d.line((6,9+bob,9,9+bob),3)
            frames.append(im)
        if name=="carrier":
            # Same dimensions and tile budget after the one-shot release.
            frames.extend(poses("md_color_runnerhero",16,4))
        indexed("parts_"+name,frames)


def brutes():
    # The extraction lacks brute_legs. Draw alternating heavy boots and
    # knee guards under the jump / launcher / minigun torsos.
    for name,art,seq in (("brute","Brute_jump",(2,3,4,3)),
                         ("rocket","Brute_rocket_torso",(1,6,11,16)),
                         ("mini","Brute_minigun_shoot_",(1,2,3,2))):
        frames=[]
        for f,step in enumerate((0,2,0,-2)):
            im=Image.new("L",(16,24))
            d=ImageDraw.Draw(im)
            for sign,x in ((-1,2),(1,9)):
                y=18+sign*step
                d.line((x+2,12,x+2,y),7,5)
                d.rectangle((x+1,13,x+3,y),8)
                d.rounded_rectangle((x,y-1,x+4,y+2),1,8,7)
                d.line((x+1,y,x+3,y),9)
                d.point((x+1,y),11)
                d.line((x+1,y+1,x+3,y+1),4)
            y=4+(f&1)
            torso=convert(source(art+"%03d"%seq[f]),16,15)
            stamp(im,torso,0,y)
            for x in (1,11):
                d.rounded_rectangle((x,y+4,x+3,y+9),1,8,7)
                d.line((x+1,y+5,x+2,y+5),10)
                d.line((x+1,y+6,x+2,y+6),13)
            d.rectangle((5,y+4,10,y+7),7)
            d.line((6,y+5,9,y+5),2)
            d.point((6,y+5),11)
            # Two bright pauldrons and a steel gorget keep the upper
            # body legible against both dark walls and pale decks.
            d.line((5,y+8,10,y+8),9)
            d.line((7,y+9,8,y+9),10)
            for x in (1,11):
                d.line((x,y+7,x+2,y+7),4)
                d.point((x+1,y+4),11)
            if name=="rocket":
                d.rounded_rectangle((10,1,15,15),1,8,7)
                for j in (2,6,10,13):
                    d.line((11,j,14,j),9)
                d.line((11,3,14,3),3)
                d.line((11,4,11,12),10)
                d.point((11,2),11)
            elif name=="mini":
                d.rectangle((10,2,15,13),7)
                for x in (11,13):
                    d.line((x,2,x,10),10)
                    d.point((x,2),11)
                for j in (4,8,11):
                    d.line((10,j,15,j),8)
                    d.point((11+f%3,j),2)
                d.rectangle((11,12,14,13),9)
            frames.append(im)
        indexed("parts_"+name,frames)


def boss():
    frames=[]
    # Four walking poses, then attack and roar. Rebuild the missing walk
    # torso from the resting cannon pose with shoulder roll and footfall.
    for state,seq in (("walk",(1,6,11,16)),("fire",(2,4,7)),("shout",(1,3,6))):
        for f,n in enumerate(seq):
            im=Image.new("L",(32,24))
            walk=state=="walk"
            step=(0,2,0,-2)[f] if walk else 0
            legs=convert(source("Beast_legs%03d"%(n if walk else 1)),25,21)
            stamp(im,legs,3,2)
            d=ImageDraw.Draw(im)
            for x,offset in ((7,step),(19,-step)):
                y=18+offset
                d.line((x+3,11,x+3,y),7,6)
                d.line((x+2,11,x+2,y),8,3)
                d.rounded_rectangle((x,y-2,x+6,y+3),2,8,7)
                d.line((x+1,y-1,x+5,y-1),3)
                d.line((x+1,y,x+4,y),2)
                d.point((x+1,y),11)
                d.line((x+2,y+2,x+5,y+2),9)
            art="Beast_shout" if state=="shout" else "Beast_fire"
            body=convert(source(art+"%03d"%(1 if walk else n)),30,19)
            stamp(im,body,1+step//2,(f&1) if walk else 0)
            frames.append(im)
    indexed("parts_rancor",frames)


def attachments():
    frames=[]
    for f,im in enumerate(poses("md_sharp_bullbat",16,4)):
        d=ImageDraw.Draw(im)
        y=9+(f&1)
        d.rounded_rectangle((5,y-1,10,y+5),2,8,7)
        d.line((6,y+1,9,y+1),10)
        d.rectangle((7,y+2,8,y+3),13 if f&1 else 2)
        d.point((6,y+1),11)
        frames.append(im)
    indexed("parts_bombbat",frames)

    # Keep the Bull chassis fixed. Only the twin gun mount tracks the
    # player, in the same clockwise order as facing8().
    base=convert(source("bull_gunner"),16,16)
    turret=convert(source("walkerturretfront"),8,10)
    frames=[]
    for f in range(8):
        im=base.copy()
        layer=Image.new("L",(16,16))
        stamp(layer,turret,4,0)
        d=ImageDraw.Draw(layer)
        for x in (5,9):
            d.rectangle((x-1,0,x+2,7),7)
            d.line((x,1,x,6),10)
            d.line((x+1,1,x+1,6),8)
            d.line((x,0,x+1,0),2)
        d.rounded_rectangle((4,6,11,10),2,8,7)
        d.line((6,7,9,7),13)
        stamp(im,layer.rotate(-45*f),0,0)
        frames.append(im)
    indexed("parts_bullgunner",frames)


if __name__=="__main__":
    spiders()
    brutes()
    boss()
    attachments()
