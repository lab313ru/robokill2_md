"""Native pixel art. Indices are the shared actor palette, zero is transparent."""
import numpy as np
from PIL import Image,ImageDraw

def finish(im):
    a=np.array(im)
    solid=a!=0
    rim=np.zeros_like(solid)
    rim[1:] |= solid[:-1]
    rim[:-1] |= solid[1:]
    rim[:,1:] |= solid[:,:-1]
    rim[:,:-1] |= solid[:,1:]
    a[rim & ~solid]=7
    return Image.fromarray(a)

def bug(direction,phase,tiny=False,gun=False):
    # A paired gait, hooked pincers and a bright split carapace. Draw
    # the inner black separations before adding the outer contour.
    n=16 if tiny else 24
    im=Image.new("L",(n,n))
    d=ImageDraw.Draw(im)
    stride=(0,1,0,-1)[phase]
    for s in (-1,1):
        step=s*stride
        if tiny:
            x=7 if s<0 else 8
            d.line([(x,7),(x+s*4,6),(x+s*5,3+step)],10,2)
            d.point((x+s*5,3+step),11)
            d.line([(x,8),(x+s*5,9-step),(x+s*5,11-step)],9)
            d.line([(x,10),(x+s*3,11),(x+s*3,13+step)],10)
        else:
            x=11 if s<0 else 12
            for y,off in ((11,step),(15,-step)):
                path=[(x,y),(x+s*7,y+off),(x+s*8,y+off+3)]
                d.line(path,7,4)
                d.line(path,9,2)
                d.point(path[1],11)
            p=[(x+s*3,11),(x+s*9,8+step),(x+s*8,4+step),(x+s*6,2+step)]
            d.line(p,7,5)
            d.line(p,4,3)
            d.line(p,2,2)
            d.line(p[2:],11)
            d.point(p[1],1)
    if tiny:
        d.rounded_rectangle((5,7,10,12),2,5,7)
        d.line((6,10,9,10),13)
        d.line((7,12,8,12),3)
        d.rounded_rectangle((4,3,11,9),2,13,7)
        d.line((6,4,9,4),2)
        d.line((5,6,10,6),7,2)
        d.line((6,6,9,6),1)
        d.point((6,6),11)
    else:
        d.polygon([(8,13),(15,13),(14,18),(11+stride,21),(9,18)],15,7)
        d.line((10,17,13,17),14)
        d.rounded_rectangle((6,5,17,16),4,15,7)
        d.rounded_rectangle((7,6,16,13),3,14)
        d.line((9,6,13,6),10)
        d.rectangle((7,8,16,10),7)
        for x in (8,13):
            d.line((x,9,x+2,9),13)
            d.point((x,9),1)
        d.line((11,11,11,15),7,2)
        d.line((9,12,8,14),10)
        d.point((14,12),11)
        if gun:
            d.rectangle((13,1,17,10),7)
            d.rectangle((14,2,16,8),8)
            d.line((14,3,14,7),10)
            d.line((14,2,16,2),13)
    im=finish(im.rotate(-45*direction,Image.Resampling.NEAREST))
    if tiny: return im
    cell=Image.new("L",(24,32))
    cell.paste(im,(0,4))
    return cell

def flyer(phase,small=False,bat=False,heavy=False):
    n=16 if small else 24
    im=Image.new("L",(n,n))
    d=ImageDraw.Draw(im)
    mid=n//2
    wing=(1,3,6,9,12,9,6,3)[phase%8]
    for s in (-1,1):
        x=mid if s>0 else mid-1
        if bat:
            tip=x+s*10
            d.polygon([(x,10),(x+s*6,wing+1),(tip,wing+2),(tip,wing+8),
                       (x+s*7,wing+6),(x+s*5,wing+9),(x,15)],5,7)
            d.line([(x+s*2,11),(x+s*6,wing+2),(tip,wing+2)],2 if heavy else 13,2)
            d.line((x+s*6,wing+2,x+s*8,wing+6),3)
            d.point((x+s*6,wing+1),1)
        else:
            r=5 if small else 8
            y=mid-3+(0,1,2,1)[phase%4]
            d.line((x,mid+1,x+s*r,y+1),8,3)
            tx=x+s*r
            d.rounded_rectangle((tx-1,y-2,tx+1,y+3),1,9)
            d.line((tx-1,y-1,tx+1,y-1),11)
            d.point((tx,y+4),12)
    if bat:
        d.polygon([(8,9),(11,5),(15,8),(15,13),(12,19),(9,14)],8,7)
        d.line((10,8,13,8),10)
        d.line((10,10,13,10),1 if heavy else 14)
        d.line((11,13,12,13),13)
    else:
        r=4 if small else 6
        d.rounded_rectangle((mid-r,mid-r-1,mid+r-1,mid+r+1),r-1,8,7)
        d.rounded_rectangle((mid-r+1,mid-r,mid+r-2,mid+1),2,13)
        d.line((mid-r+2,mid-r,mid,mid-r),2)
        d.line((mid-r+1,mid-1,mid+r-2,mid-1),7,2)
        d.line((mid-2,mid-1,mid+1,mid-1),1)
        d.point((mid-2,mid-1),11)
        d.line((mid-1,mid+2,mid,mid+2),12)
        if not small:
            for x in (9,14):d.line((x,16,x,18),9)
    return finish(im)

def pod(phase,kind=0,n=32):
    # Center a compact hatching sac on one floor square. Its ribs open
    # and close with the existing hatch timer.
    im=Image.new("L",(n,n))
    d=ImageDraw.Draw(im)
    x=n//2
    y=x+1
    shade,mid,light=[(15,14,1),(6,13,3),(8,12,10)][kind]
    d.ellipse((x-8,y-6,x+7,y+7),8,7)
    d.ellipse((x-6,y-9,x+5,y+4),shade,7)
    d.ellipse((x-5,y-8,x+4,y+2),mid)
    d.arc((x-5,y-8,x+4,y+3),190,275,light,2)
    d.line((x-3,y-7,x-2,y-7),11)
    d.line([(x,y-6),(x-1,y-3),(x+1,y-2),(x-1,y+1)],7,1+phase//3)
    for side in (-1,1):
        xx=x if side>0 else x-1
        for j in range(2):
            a=y-1+4*j
            b=xx+side*(7+phase//3)
            d.line([(xx+side,a+3),(b,a),(b+side,a-3)],7,3)
            d.line([(xx+side,a+2),(b,a-1),(b+side,a-3)],9)
            d.point((b,a-1),11)
            d.point((xx+side*3,a+1),mid)
    return finish(im)

def soldier(phase,trim,jet):
    im=Image.new("L",(24,32))
    d=ImageDraw.Draw(im)
    step=(0,2,0,-2)[phase%4]
    for s in (-1,1):
        x=11 if s<0 else 12
        boot=x+4*s
        y=22+step*s
        d.rounded_rectangle((boot-2,16,boot+2,y+2),1,8,7)
        d.line((boot-1,19,boot+1,19),10)
        d.line((boot-1,y,boot+1,y),9)
        if jet:
            d.line((boot,y+2,boot,y+5),12,2)
            d.point((boot,y+3),11)
        x+=7*s
        d.rounded_rectangle((x-3,9,x+3,17),2,8,7)
        d.rectangle((x-2,10,x+2,13),trim)
        d.line((x-1,10,x+1,10),11)
        d.line((x-1,15,x+1,15),9)
    d.rounded_rectangle((6,9,17,20),2,8,7)
    d.polygon([(7,12),(16,12),(15,17),(12,19),(8,17)],9)
    d.line((8,15,15,15),10)
    d.rounded_rectangle((7,5,16,14),3,8,7)
    d.rounded_rectangle((8,6,15,10),2,10)
    d.line((10,6,12,6),11)
    d.rectangle((8,9,15,12),7)
    d.line((9,10,14,10),trim)
    d.point((9,10),11)
    d.line((10,13,13,13),9)
    d.rounded_rectangle((13,14,18,23),1,7)
    d.rectangle((14,15,17,19),9)
    d.line((14,15,14,18),11)
    d.line((15,21,16,21),trim)
    return finish(im)

def nest(phase):
    im=Image.new("L",(32,32))
    d=ImageDraw.Draw(im)
    for s in (-1,1):
        x=15 if s<0 else 16
        for j in range(3):
            p=[(x,18),(x+s*(10-j),15+4*j),(x+s*14,18+5*j)]
            d.line(p,6,4)
            d.line(p,3,2)
            d.point(p[1],1)
    d.ellipse((4,9,27,27),6,7)
    for x,y,r in ((17,11,7),(10,15,5),(21,17,5),(14,20,5)):
        y+=phase%3 if x==17 else 0
        d.ellipse((x-r,y-r,x+r,y+r),5,7)
        d.ellipse((x-r+1,y-r+1,x+r-2,y+r-2),13,4)
        d.arc((x-r+1,y-r+1,x+r-1,y+r-2),185,330,3,2)
        d.line((x-2,y-r+1,x,y-r+1),1)
        d.polygon([(x-2,y-1),(x+2,y-2),(x,y+3)],7)
        d.point((x,y-1),2)
    return finish(im)
