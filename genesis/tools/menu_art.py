"""Build a tile atlas from the supplied Flash inventory, items and map."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from presentation import source, tiles, nearest, emit, palette, OUT
from PIL import Image, ImageDraw
import numpy as np

colors=np.array([(0,0,0),(5,11,23),(15,27,48),(27,45,73),(46,70,100),
                 (81,105,139),(140,165,186),(199,219,231),(0,112,142),
                 (32,231,255),(65,226,126),(241,65,44),(146,72,28),
                 (249,154,36),(255,226,97),(255,255,255)])
def convert(im):
    return Image.fromarray((1+nearest(im.convert("RGB"),colors[1:])).astype("uint8"))

atlas=[]
def add(im):
    offset=len(atlas)
    atlas.extend(tiles(np.array(im)).reshape(-1,8))
    return offset

# Repeat middle sections of the original metal bezel and honeycomb.
src=convert(source("inventory").resize((320,224),Image.Resampling.LANCZOS))
shell=Image.new("L",(320,224))
for j in range(28):
    for i in range(40):
        x=i if i<3 or i>=37 or 17<=i<23 else 6+i%2
        y=j if j<2 or j>=26 else 6+j%2
        if 1<=i<39 and 1<=j<27: x,y=6+i%2,6+j%2
        shell.paste(src.crop((x*8,y*8,x*8+8,y*8+8)),(i*8,j*8))
d=ImageDraw.Draw(shell)
for y in (14,190):
    d.rounded_rectangle((13,y,306,y+19),4,1,5)
    d.line((20,y,94,y),9)
    if y==14:
        for x in range(282,301,5):
            d.line((x,y+5,x-4,y+13),4,width=2)
# Keep the honeycomb and footer under the shorter pause sidebar.
pause_bottom=shell.crop((208,144,312,192))
# Status sidebar
d.rounded_rectangle((208,39,306,184),5,1,5)
d.line((215,40,298,40),8)
d.line((216,95,298,95),4)
d.line((216,151,298,151),4)
frame,lookup=np.unique(tiles(np.array(shell)).reshape(-1,8),axis=0,return_inverse=True)
atlas.extend(frame)
# Stop at the sidebar edge, before the footer starts at y=190.
pause_bottom.paste(shell.crop((208,176,312,185)),(0,0))
pause_patch=[]
for tile in tiles(np.array(pause_bottom)).reshape(-1,8):
    found=next((i for i,t in enumerate(atlas) if np.array_equal(t,tile)),None)
    if found is None:
        found=len(atlas)
        atlas.append(tile)
    pause_patch.append(found)
print("frame",len(atlas))
offsets={}
offsets["ICON"]=len(atlas)
def item_icon(i):
    """24px equipment pictograms. Leave the outer pixel for the cursor."""
    im=Image.new("L",(24,24),1)
    d=ImageDraw.Draw(im)
    box,line,poly,oval=d.rectangle,d.line,d.polygon,d.ellipse
    d.rounded_rectangle((0,0,23,23),3,2,5)
    line((3,1,20,1),4)
    def plus(x,y,c):
        box((x-4,y-1,x+4,y+1),c)
        box((x-1,y-4,x+1,y+4),c)
    def coin(x,y):
        oval((x-6,y-6,x+6,y+6),12,14)
        oval((x-4,y-4,x+4,y+4),13,14)
        line((x-2,y-5,x+2,y-5),15)
        poly([(x,y-3),(x+2,y),(x,y+3),(x-2,y)],14)
    def bolt(x,c):
        poly([(x,4),(x+5,4),(x+1,10),(x+5,10),(x-4,20),(x-1,13),(x-5,13)],c)
    if i in (0,1,2,6,7,12):
        c={0:9,1:9,2:10,6:14,7:10,12:9}[i]
        poly([(3,6),(11,3),(20,6),(18,15),(11,21),(5,15)],8,c)
        poly([(11,5),(18,7),(16,14),(11,18)],3)
        line([(4,6),(11,3),(18,6)],15)
        if i==0: plus(11,11,15)
        if i==1:
            for y in (7,12):line([(7,y+3),(11,y),(15,y+3)],14,width=2)
        if i==2:line([(6,11),(10,15),(16,8)],10,width=3)
        if i==6:
            line((8,15,15,8),14,width=2)
            box((8,8,9,9),15);box((14,14,15,15),15)
        if i==7:bolt(11,14)
        if i==12:
            d.arc((8,6,14,14),180,360,15,2)
            box((7,10,15,15),14);line((11,12,11,14),1)
    elif i==4:
        coin(14,9);coin(9,14)
    elif i==5:
        poly([(3,4),(10,8),(14,3),(15,9),(21,7),(17,13),(20,19),(13,16),(8,21),(8,15),(3,16),(7,11)],11)
        oval((7,8,15,16),13);plus(11,12,14)
    elif i==8:
        box((8,4,15,9),3,7)
        d.rounded_rectangle((3,7,20,19),2,11,15)
        line((5,8,18,8),13);plus(11,13,15)
    elif i in (9,15,17):
        c={9:9,15:11,17:10}[i]
        for x in (3,17):
            box((x,8,x+3,16),4,7)
            box((x+1,9,x+2,12),c)
        box((6,6,17,16),5,7)
        box((7,8,16,13),1);box((9,9,14,11),c)
        line((8,6,14,6),15)
        if i==9:
            for x in (4,18):line((x,3,x,7),15,width=2)
        elif i==15:line([(8,16),(11,19),(15,16)],11,width=2)
        else: d.arc((6,11,17,20),15,165,10,2)
    elif i==10:
        d.arc((4,5,19,20),0,180,11,5)
        for x in (4,15):
            box((x,5,x+4,13),11);box((x,4,x+4,7),15)
    elif i in (11,13,14):
        c={11:13,13:9,14:10}[i]
        for r in (6,9):
            for a in (-55,125):d.arc((11-r,11-r,11+r,11+r),a,a+110,c,2)
        if i==13:bolt(11,15)
        elif i==11:oval((8,8,14,14),14,15)
        else:line([(3,12),(8,12),(10,6),(13,17),(15,11),(20,11)],15,width=2)
    elif i==16:
        for x,y in [(4,5),(16,5),(4,16),(16,16)]:box((x,y,x+3,y+3),13)
        oval((5,5,18,18),5,14);oval((8,8,15,15),13,1)
        box((10,10,13,13),14)
    elif i==18:
        for x,y in [(8,8),(15,8),(8,15),(15,15)]:
            oval((x-4,y-4,x+4,y+4),10,8);line((x-1,y-3,x+1,y-3),15)
        box((10,10,13,13),14)
    elif i==29: line((6,17,17,6),5,width=3)
    else:
        w=0 if i==3 else i-19
        c=[9,10,13,11,9,11,13,10,12,14][w]
        # Side-on silhouettes expose the barrel count and power cell.
        poly([(6,12),(11,12),(8,20),(4,20)],4,6)
        for y in ([8,13] if w in (2,8) else [10]):
            box((11,y-1,20,y+1),5);line((12,y-1,20,y-1),7)
            box((19,y-1,20,y+1),c)
        box((3,8,14,14),4,6);line((4,8,13,8),15)
        box((5,10,11,12),c);line((5,10,10,10),15)
        if w==1:
            box((13,7,20,13),5,7)
            box((18,8,20,12),1,10)
            oval((5,10,13,18),8,10)
            box((8,12,10,15),10)
        if w in (2,6,7):box((4,6,15,7),c)
        if w in (3,5,9):line((9,5,14,5),c,width=2)
        if w in (4,5,8):oval((6,7,13,14),8,c);box((8,9,11,12),15)
        if w in (6,7):poly([(13,7),(18,7),(21,10),(18,13),(13,13)],c,7)
        if w==9: oval((13,7,20,14),6,14);oval((15,9,18,12),1)
        if i==3:plus(17,16,14)
    return im

for i in range(30):
    add(item_icon(i))

# A four-tile-wide cursor, transparent over both the item and the deck.
def cursor(size):
    im=Image.new("L",(size,size))
    d=ImageDraw.Draw(im)
    if size==24:
        d.rounded_rectangle((0,0,23,23),3,outline=13)
    for x,u in ((0,1),(size-1,-1)):
        for y,v in ((0,1),(size-1,-1)):
            d.line([(x+5*u,y),(x,y),(x,y+5*v)],14,width=2)
            d.point((x,y),15)
    return add(im)
offsets["SELECT"]=cursor(24)
offsets["FOCUS"]=cursor(16)
offsets["NODE"]=len(atlas)
for k,color in enumerate([5,9,10,14]):
    for links in range(4):
        im=Image.new("L",(16,16),2)
        d=ImageDraw.Draw(im)
        if links&1: d.rectangle((7,0,8,2),6)
        if links&2: d.rectangle((7,13,8,15),6)
        im.paste(convert(source(["map_room2","map_room1","map_room1","map_room3"][k]).resize((14,12))),(1,2))
        d.rectangle((1,2,14,13),outline=color)
        if k==2: d.line([(4,7),(7,10),(11,5)],10,width=2)
        add(im)
im=Image.new("L",(8,8),2)
ImageDraw.Draw(im).rectangle((0,7,7,7),6)
offsets["LINK"]=add(im)
goal=Image.new("L",(8,8),1)
d=ImageDraw.Draw(goal)
d.polygon([(3,0),(4,2),(7,3),(5,5),(6,7),(3,6),(1,7),(2,5),(0,3),(2,2)],14)
d.point((3,3),15)
offsets["GOAL"]=add(goal)
legend_icons=[goal]
offsets["LOCK"]=len(atlas)
for col in (9,14,11):
    im=Image.new("L",(8,8),1)
    d=ImageDraw.Draw(im)
    d.rectangle((2,0,5,5),outline=col)
    d.rectangle((1,3,6,7),col)
    d.line((3,4,3,6),1)
    legend_icons.append(im)
    add(im)
from interface_art import label
def keycap(d,color):
    # Raised keycaps, large two-pixel stems and a lower bevel.
    d.rounded_rectangle((0,0,15,15),5,2,5)
    d.rounded_rectangle((1,0,14,13),4,3,color)
    d.line((4,1,11,1),7)
    d.line((4,14,11,14),8 if color==9 else 12 if color==13 else 4)

for n,key,color in [("BUY","A",10),("BACK","B",13),("MAP_BUTTON","C",9)]:
    im=Image.new("L",(16,16),1)
    d=ImageDraw.Draw(im)
    keycap(d,color)
    glyph={"A":"0e11111f111111","B":"1e11111e11111e",
           "C":"0f18181818180f"}[key]
    for y,bits in enumerate(bytes.fromhex(glyph)):
        for x in range(5):
            if bits & (16>>x):
                d.line((5+x,4+y,6+x,4+y),1)
                d.line((5+x,3+y,6+x,3+y),15 if y<5 else color)
    offsets[n]=add(im)
im=Image.new("L",(16,16),1)
d=ImageDraw.Draw(im)
d.rectangle((1,5,14,10),5,7)
d.rectangle((5,1,10,14),5,7)
d.rectangle((5,5,10,10),4)
offsets["PAD"]=add(im)
im=Image.new("L",(32,16),1)
d=ImageDraw.Draw(im)
d.rounded_rectangle((0,1,31,14),4,2,5)
d.rounded_rectangle((0,1,31,12),4,3,9)
d.line((4,2,27,2),7)
# Seven-pixel arcade capitals. Keep vertical strokes upright.
start_rows=[
    "01111 1111 01110 11110 1111",
    "11000 0110 11011 11001 0110",
    "11000 0110 11011 11001 0110",
    "01110 0110 11111 11110 0110",
    "00011 0110 11011 11011 0110",
    "00011 0110 11011 11011 0110",
    "11110 0110 11011 11001 0110",
]
for shadow in (1,0):
    for y,row in enumerate(start_rows):
        ink=1 if shadow else (15,15,14,14,14,13,13)[y]
        for x,bit in enumerate(row):
            if bit=="1": d.point((2+x,4+y+shadow),ink)
start_button=im.copy()
offsets["START"]=add(start_button)
# Reserve four empty pixels between the currency mark and the first digit.
im=Image.new("L",(16,16),1)
pen=ImageDraw.Draw(im)
pen.ellipse((0,1,12,14),12,1)
pen.ellipse((0,1,12,13),13,14)
pen.ellipse((2,3,10,11),12,14)
pen.polygon([(6,4),(9,7),(6,10),(3,7)],14)
pen.line((3,2,7,2),15)
pen.point((2,3),15)
offsets["COIN"]=add(im)
offsets["MONEY"]=len(atlas)
for key in "0123456789":
    im=Image.new("L",(5,8),1)
    label(im,0,1,key,15)
    add(im.resize((8,16),Image.Resampling.NEAREST))
for n,title in [("SHOP","EQUIPMENT SHOP"),("MAP","SECTOR MAP"),("PAUSE","GAME PAUSED")]:
    im=Image.new("L",(72,8),1)
    label(im,1,1,title,9)
    im=im.resize((144,16),Image.Resampling.NEAREST)
    pix=np.array(im)
    pix[:6,:][pix[:6,:]==9]=7
    pix[2:4,:][pix[2:4,:]==7]=15
    offsets[n]=add(Image.fromarray(pix[:,:128] if n=="PAUSE" else pix))
# Small cyan transfer ring, shared by the map nodes and legend.
im=Image.new("L",(8,8),1)
d=ImageDraw.Draw(im)
d.ellipse((0,3,7,7),8,9)
d.line((1,1,1,4),9)
d.line((6,1,6,4),9)
d.line((3,0,3,5),15)
d.line((4,0,4,5),15)
offsets["TELEPORT"]=add(im)
legend_icons.append(im)
# The map legend uses larger symbols than the eight-pixel grid markers.
legend_tiles=[]
for icon in legend_icons:
    cell=Image.new("L",(16,16),1)
    cell.paste(icon.resize((12,12),Image.Resampling.NEAREST),(2,2))
    legend_tiles.extend(tiles(np.array(cell)))
# The ten-character beacon counter needs a narrow, vertically centred star.
cell=Image.new("L",(8,16),1)
cell.paste(goal,(0,4))
legend_tiles.extend(tiles(np.array(cell)))
# Compact squared 5x7 capitals with a one-pixel heavy stroke. The title
# uses ASCII cells. Menu glyphs straddle two tile rows to center on icons.
alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 /-+$%,?!."
patterns="""
0e11111f111111 1e11111e11111e 0f10101010100f 1e11111111111e
1f10101e10101f 1f10101e101010 0f10101311110f 1111111f111111
0e04040404040e 0702020202120c 11121418141211 1010101010101f
111b1515111111 11191915131311 0e11111111110e 1e11111e101010
0e11111115120d 1e11111e141211 0f10100e01011e 1f040404040404
1111111111110e 111111110a0a04 1111111515150a 11110a040a1111
11110a04040404 1f01020408101f
0e11131519110e 040c040404040e 1e01010e10101f 1e01010e01011e
02060a121f0202 1f10101e01011e 0e10101e11110e 1f010204080808
0e11110e11110e 0e11110f01010e
00000000000000 01010204081010 0000001f000000 0004041f040400
040f140e051e04 19190204081313 00000000040408 0e110102040004
04040404040004 00000000000404
""".split()
assert len(patterns)==len(alphabet)<=48
font=np.zeros((96,8,8),dtype=np.uint8)
menu_font=np.zeros((48,16,8),dtype=np.uint8)
for i,(c,pattern) in enumerate(zip(alphabet,patterns)):
    for y,bits in enumerate(bytes.fromhex(pattern)):
        for x in range(5):
            if bits & (16>>x):
                font[ord(c)-32,y,x+1:x+3]=15
                menu_font[i,y+4,x+1:x+3]=15 if y<5 else 10
# Four unused display-font cells, also loaded by the compact loadout font.
arrow=np.array([[15 if int(row,2)&(64>>x) else 0 for x in range(7)]
                for row in ("0001000","0011100","0111110","1111111",
                            "0011100","0011100","0011100")])
for c,turn in (("^",0),("_",2),("<",1),(">",3)):
    font[ord(c)-32,:7,:7]=np.rot90(arrow,turn)
with (OUT/"lettering.h").open("w") as f:
    emit(f,"display_font",tiles(font.reshape(-1,8)),"u32")
    emit(f,"panel_font",tiles(menu_font.reshape(-1,8)),"u32")
    emit(f,"glyph_index",[alphabet.index(chr(c)) if chr(c) in alphabet else alphabet.index(" ") for c in range(32,128)],"u8")
print("tiles",len(atlas))
assert len(atlas)<=584
with (OUT/"menu_art.h").open("w") as f:
    f.write("/* Generated by tools/menu_art.py */\n")
    for name,index in offsets.items(): f.write("#define UI_%s %d\n"%(name,index))
    emit(f,"legend_tiles",legend_tiles,"u32")
    emit(f,"ui_pal",palette(colors))
    emit(f,"ui_frame",lookup.flatten()+16+3*8192)
    emit(f,"pause_bottom",np.array(pause_patch)+16+3*8192)
    emit(f,"ui_tiles",np.array(atlas).flatten(),"u32")

# Pause-only tiles occupy the unused shop and map title cells.
rack=[]
for w in range(11):
    im=Image.new("L",(16,16),1)
    d=ImageDraw.Draw(im)
    d.rounded_rectangle((0,0,15,15),2,2,4 if w<10 else 3)
    if w<10:
        # At 14 pixels wide, keep each silhouette and tier markers crisp.
        c=[9,10,13,11,9,11,13,10,13,14][w]
        box,line=d.rectangle,d.line
        d.polygon([(4,7),(7,7),(5,11),(2,11)],5,6)
        for y in ([4,8] if w in (2,8) else [6]):
            box((8,y-1,13,y+1),5)
            line((9,y-1,13,y-1),7)
            box((13,y-1,14,y+1),c)
        box((2,4,9,8),4,6)
        line((2,4,9,4),15)
        box((3,5,8,7),c)
        line((3,5,7,5),15)
        if w==1:
            box((10,3,14,8),5,10)
            d.ellipse((4,5,10,11),8,10)
            box((6,7,8,9),10)
        if w in (3,5,9): line((5,2,10,2),c)
        if w in (4,5,8):
            d.ellipse((4,3,10,9),8,c)
            box((6,5,8,7),15)
        if w in (6,7):
            d.polygon([(6,3),(11,3),(14,6),(11,9),(6,9)],c,7)
            line((7,4,11,4),15)
        if w==9: d.ellipse((9,3,14,9),1,14)
    else:
        d.line((6,7,9,7),4)
    rack.append(im)
for level in range(1,4):
    im=Image.new("L",(16,8))
    d=ImageDraw.Draw(im)
    for k in range(3):
        x=2+k*4
        d.rectangle((x,5,x+2,6),14 if k<level else 4)
    rack.append(im)
# Gold tier labels share the compact font and the spare rack palette.
for digit in "123":
    level=np.hstack([font[ord(c)-32] for c in "L"+digit]).copy()
    level[:5][level[:5]!=0]=14
    level[5:][level[5:]!=0]=13
    rack.append(Image.fromarray(level))
rack_tiles=np.concatenate([tiles(np.array(im)) for im in rack])
assert len(rack_tiles)//8<=offsets["PAUSE"]-offsets["SHOP"]
with (OUT/"menu_art.h").open("a") as f:
    emit(f,"rack_tiles",rack_tiles,"u32")
    buttons=[]
    for c in "^_<>":
        im=Image.new("L",(16,16),1)
        d=ImageDraw.Draw(im)
        keycap(d,9)
        for dy,ink in [(5,1),(4,15)]:
            for y,x in zip(*np.nonzero(font[ord(c)-32])):
                d.point((4+int(x),dy+int(y)),ink)
        buttons.append(tiles(np.array(im)))
    emit(f,"direction_tiles",np.concatenate(buttons),"u32")

# The results screen replaces the menu atlas in the same VRAM window.
report=Image.new('L',(320,224),1)
d=ImageDraw.Draw(report)
for y in range(0,224,8):
    for x in range(0,320,8):
        d.line((x,y,x+5,y),2)
        d.line((x,y,x,y+5),2)
for y in (4,215):
    d.rectangle((0,y,319,y+4),4)
    d.line((0,y+1,319,y+1),6)
    for x in range(0,320,8):
        d.line((x,y+4,x+4,y),2,3)
for flip in (False,True):
    def side(points):
        return [(319-x if flip else x,y) for x,y in points]
    for i in range(3):
        x=38+i*17
        y=34+i*9
        d.polygon(side([(x,y),(156,y),(156,y+7),(x+14,y+7)]),[7,6,5][i],4)
        d.line(side([(x+2,y),(130,y)]),9)
    d.line(side([(0,29),(24,29),(37,42),(70,42)]),8,2)
    d.line(side([(0,61),(65,61),(76,50)]),8)
    for x in range(13,34,7):
        d.line(side([(x,86),(x+6,74)]),9,3)
# Gold shield and check mark
d.polygon([(160,14),(190,25),(186,50),(160,69),(133,50),(129,25)],12,1,2)
d.polygon([(160,16),(188,26),(184,49),(160,66),(135,49),(131,26)],14,15)
d.polygon([(160,21),(183,30),(180,46),(160,61),(139,46),(136,30)],3,12,2)
d.line([(146,38),(156,49),(174,30)],1,7)
d.line([(146,36),(156,47),(174,28)],10,5)
d.line([(145,34),(156,45),(173,27)],15,1)
# Metallic arcade lettering with a dark extrusion.
word=Image.new('L',(79,5))
label(word,0,0,'MISSION COMPLETE',1)
word=word.resize((237,20),Image.Resampling.NEAREST)
mask=np.asarray(word)
for y in range(20):
    for x in np.flatnonzero(mask[y]):
        d.line((42+x,76+y,42+x,80+y),12)
for y,c in enumerate([15,15,14,14,14,14,14,13,13,12,13,13,14,14,14,14,14,13,13,12]):
    for x in np.flatnonzero(mask[y]):d.point((42+x,74+y),c)
d.rounded_rectangle((23,107,296,178),6,1,5)
d.line((33,108,286,108),9)
for x in (117,201):
    d.line((x,117,x,169),4)
for mid,key in [(71,'ROOMS'),(159,'LEVEL'),(249,'CASH')]:
    im=Image.new('L',(5*len(key)-1,5),1)
    label(im,0,0,key,9)
    report.paste(im.resize((im.width*2,10),Image.Resampling.NEAREST),(mid-im.width,122))
    d.line((mid-31,140,mid+31,140),4)
for x in (26,280):
    for y in (111,170):d.rectangle((x,y,x+4,y+3),4,6)
report.paste(start_button,(96,192))
data,indices=np.unique(tiles(np.array(report)).reshape(-1,8),axis=0,return_inverse=True)
print("results tiles",len(data))
assert len(data)<=584
with (OUT/"menu_art.h").open("a") as f:
    from packed import pack_tiles
    pack_tiles(f,"result_tiles",data.flatten())
    emit(f,"result_map",indices.flatten()+16+3*8192)

from finale import ending
ending(font, start_button, colors)
