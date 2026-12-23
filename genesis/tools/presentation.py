"""Convert the extracted Flash layers to Mega Drive tiles and a directional mech."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT.parent / "analysis/images"
OUT = ROOT / "src"

def source(name):
    return Image.open(next(ART.glob("*Embeds_" + name + ("_jpg.jpg" if name in ("menu","floor_base") or name.startswith("pit_") else "_png.png")))).convert("RGBA")

def palette(colors):
    return [int(r // 32 * 2 + g // 32 * 32 + b // 32 * 512) for r,g,b in colors]

def emit(f, name, data, kind="u16"):
    f.write(f"static const {kind} {name}[] = {{\n")
    for i in range(0,len(data),8):
        f.write("    " + ",".join(hex(int(v)) for v in data[i:i+8]) + ",\n")
    f.write("};\n")

def tiles(a):
    h,w = a.shape
    rows = a.reshape(h//8,8,w//8,8).transpose(0,2,1,3).reshape(-1,8)
    return rows @ (16 ** np.arange(7,-1,-1,dtype=np.int64))

def nearest(a, colors):
    return ((np.asarray(a,dtype=float)[...,None,:]-colors)**2).sum(-1).argmin(-1)

def title_logo(d,colors):
    # Draw directly on the 320-wide pixel grid. Paired rails share a
    # center line between columns 159 and 160.
    c=[tuple(rgb) for rgb in colors.tolist()]
    def plate(x,y,r,b,cut,fill,edge):
        d.polygon([(x+cut,y),(r-cut,y),(r,y+cut),(r,b-cut),
                   (r-cut,b),(x+cut,b),(x,b-cut),(x,y+cut)],c[fill],c[edge])
    plate(29,2,290,45,10,1,0)
    plate(30,1,289,43,10,3,4)
    plate(32,3,287,41,9,2,5)
    plate(34,4,285,39,8,1,1)
    plate(124,28,195,64,14,1,0)
    plate(125,27,194,62,14,3,5)
    plate(128,27,191,60,14,1,4)
    d.rectangle((115,20,202,36),c[1])
    for side in (0,1):
        def rail(x,y,end,tone):
            if side: x,end=319-end,319-x
            d.line((x,y,end,y),c[tone])
        rail(43,1,124,6)
        rail(48,40,122,12)
        rail(50,41,120,13)
        rail(52,42,118,14)
        for j in range(3):
            rail(32,16+6*j,35,4)
            rail(32,17+6*j,35,6)
            rail(32,18+6*j,35,1)
            rail(116+6*j,40,118+6*j,5)
            rail(132+2*j,43+3*j,141,13)
        rail(142,61,155,4)
    # Separate stencil for raised letters. A one-pixel highlight on the
    # top and left and a deep extruded shadow define the metal.
    stencil=Image.new("1",(320,68))
    pen=ImageDraw.Draw(stencil)
    widths=dict(R=31,O=30,B=30,K=31,I=9,L=25)
    word="ROBOKILL"
    x=(320-sum(widths[a] for a in word)-3*(len(word)-1))//2
    for a in word:
        w=widths[a]
        def path(points,v=1):
            pen.polygon([(x+i,7+j) for i,j in points],v)
        if a=="O":
            path([(4,0),(25,0),(29,4),(29,21),(25,25),(4,25),(0,21),(0,4)])
            path([(10,6),(19,6),(21,8),(21,17),(19,19),(10,19),(8,17),(8,8)],0)
        elif a=="R":
            path([(0,0),(26,0),(30,4),(30,12),(26,16),(30,20),(30,25),
                  (21,25),(21,21),(17,17),(8,17),(8,25),(0,25)])
            path([(8,6),(20,6),(22,8),(22,9),(20,11),(8,11)],0)
        elif a=="B":
            path([(0,0),(25,0),(29,4),(29,9),(26,12),(29,15),
                  (29,21),(25,25),(0,25)])
            for j in (5,15):
                path([(8,j),(19,j),(21,j+2),(19,j+5),(8,j+5)],0)
        elif a=="K":
            path([(0,0),(8,0),(8,9),(13,9),(21,0),(30,0),(20,12),
                  (30,25),(20,25),(13,16),(8,16),(8,25),(0,25)])
        elif a=="L": path([(0,0),(8,0),(8,19),(23,19),(24,25),(0,25)])
        else: pen.rectangle((x,7,x+8,32),1)
        x+=w+3
    pen.polygon([(145,41),(149,37),(170,37),(174,41),(174,46),(170,50),
                 (153,50),(152,52),(174,52),(174,56),(145,56),(145,49),
                 (149,45),(166,45),(167,42),(152,42),(152,43),(145,43)],1)
    pix=stencil.load()
    for y in range(7,57):
        for x in range(40,280):
            if not pix[x,y]: continue
            h=y-7 if y<37 else (y-37)*4//3
            tone=11 if h<4 else 10 if h<10 else 9 if h<12 else 8 if h<15 else 9 if h<21 else 10
            if not pix[x,y-1]: tone=6
            elif not pix[x-1,y]: tone=11
            elif not pix[x+1,y] or not pix[x,y+1]: tone=8
            d.line((x,y+1,x,y+4),c[0])
            d.line((x,y+1,x,y+2),c[7])
            d.point((x,y),c[tone])
    for x,y in ((60,7),(212,7),(166,37)):
        d.line((x-3,y,x+3,y),c[6])
        d.line((x,y-3,x,y+3),c[6])
        d.point((x-1,y-1),c[11])
        d.point((x+1,y+1),c[11])

def convert_menu(f):
    # Four CRAM banks: title metal, dusk, the mech, and mixed edge tiles.
    import random
    rng=random.Random(72)
    def bank(code):
        return np.array([[int(c)*36 for c in token] for token in code.split()])
    banks=[
        bank("000 001 112 223 345 567 777 320 530 750 762 775 026 047 177 777"),
        bank("000 001 013 114 215 414 625 735 744 753 764 776 136 157 477 764"),
        bank("000 001 113 224 700 556 667 777 200 310 520 730 740 762 774 334"),
        bank("000 001 112 214 425 635 744 753 764 210 420 630 751 773 567 477")]
    menu=Image.new("RGB",(320,224))
    d=ImageDraw.Draw(menu)
    sky=[tuple(c) for c in banks[1].tolist()]
    for y in range(224):
        k=min(10,1+max(0,y-43)//14)
        d.line((0,y,319,y),sky[k])
        if y>=43 and (y-43)%14<3 and (y-43)%14!=1:
            for x in range(y%2,320,2): d.point((x,y),sky[k-1])
    for _ in range(94):
        x,y=rng.randrange(320),rng.randrange(92)
        d.point((x,y),sky[rng.choice([4,5,12,13,14])])
    # Banded sun, distant refinery stacks and neon landing beacons.
    for y in range(-28,29):
        w=int((28*28-y*y)**.5)
        if y in (1,7,12,16,19,22,24,25,27): continue
        d.line((170-w,117+y,170+w,117+y),sky[11 if y< -8 else 10 if y<4 else 9 if y<15 else 8])
    for base,tone in [(165,4),(185,2),(208,1)]:
        for x in range(-4,320,9):
            y=base-rng.randrange(15,50)
            d.rectangle((x,y,x+10,223),sky[tone])
            d.line((x,y,x+9,y),sky[tone+2])
            if rng.randrange(3)==0:
                d.line((x+4,y-12,x+4,y),sky[tone])
                d.point((x+4,y-12),sky[8])
            for j in range(y+4,base,4):
                if rng.randrange(3): d.line((x+2,j,x+4,j),sky[rng.choice([tone+1,12,13,9])])
    # Near-field launch towers, luminous window strips and crane gantry.
    def line(x,y,r,b,k): d.line((x,y,r,b),sky[k])
    for x,y in ((9,87),(33,99),(158,143),(301,75)):
        line(x+6,y-16,x+6,y,2)
        line(x+7,y-12,x+7,y,12)
        line(x+6,y-16,x+7,y-16,8)
        d.rectangle((x+3,y-4,x+10,y),sky[2])
        d.rectangle((x,y,x+13,201),sky[1])
        line(x,y,x+13,y,13)
        line(x+12,y+1,x+12,201,12)
        line(x+13,y+2,x+13,201,6)
        for j in range(y+3,198,11):
            line(x+2,j,x+9,j,3)
            line(x+2,j+1,x+5,j+1,13)
            line(x+2,j+4,x+2,j+8,4)
            line(x+7,j+4,x+7,j+7,12)
            line(x-1,j+9,x+12,j+9,2)
    for j in range(0,180,12):
        line(j,199,j+6,193,3)
        line(j+6,193,j+12,199,3)
    for y,k in ((192,12),(193,2),(200,3),(201,1)): line(0,y,180,y,k)
    for x,y in ((15,56),(83,62),(224,58),(302,44)):
        line(x-2,y,x+2,y,12)
        line(x,y-2,x,y+2,13)
        d.point((x,y),sky[11])
    for j in range(17):
        x=rng.randrange(10,313)
        y=rng.randrange(85,127)
        if abs(x-170)>41: line(x,y,x+rng.randrange(6,29),y,6 if y>104 else 4)
    # Import the title sprite at the native tilemap resolution.
    mech=Image.open(ROOT/"res/title_mech.png").convert("RGBA").resize((150,152),Image.Resampling.LANCZOS)
    menu.paste(mech,(170,67),mech)
    title_logo(d,banks[0])
    for x,end in ((0,74),(197,244)):
        d.line((x,74,end,74),sky[12])
        d.line((x,75,end,75),sky[14])
    for x in (6,296):
        for j in range(3):
            d.line((x+6*j+5,16,x+6*j,30),sky[13],3)
    d.rectangle((0,202,319,223),sky[1])
    d.line((0,202,319,202),sky[13])
    d.line((0,204,319,204),sky[3])
    for x in (3,301):
        for j in range(3): d.line((x+6*j+4,209,x+6*j,217),sky[12],2)
    # Mixed-case 5x7 credit lettering, baked into the background so the
    # standard uppercase gameplay font and controller icons stay intact.
    credit="Made by DrMefistO and ChatGPT (c) 2026"
    glyphs={
        "M":"111b1515111111","D":"1e11111111111e","O":"0e11111111110e",
        "C":"0f10101010100f","G":"0f10101311110f","P":"1e11111e101010",
        "T":"1f040404040404","a":"00000e010f110f","d":"01010f1111110f",
        "e":"00000e111f100e","b":"10101e1111111e","y":"000011110f010e",
        "r":"00001619101010","f":"0609081e080808","i":"04000c0404040e",
        "s":"00000f100e011e","t":"08081e08080906","n":"00001e11111111",
        "h":"10101e11111111","c":"00000e1010100e","(":"02040808080402",
        ")":"08040202020408","2":"1e01010e10101f","0":"0e11131519110e",
        "6":"0e10101e11110e"}
    for j,c in enumerate(credit):
        if c==" ": continue
        x=(320-7*len(credit)+1)//2+7*j
        for y,bits in enumerate(bytes.fromhex(glyphs[c])):
            for i in range(5):
                if bits & (16>>i):
                    d.line((x+i,210+y,x+i+1,210+y),sky[11 if y<4 else 14])
    emit(f,"menu_pal",palette(np.vstack(banks).tolist()))
    pix = np.asarray(menu,dtype=float)
    errors,indices = [],[]
    for bank in banks:
        idx = nearest(pix,bank)
        errors.append(((pix-bank[idx])**2).reshape(28,8,40,8,3).sum((1,3,4)))
        indices.append(idx)
    selected = np.argmin(errors,0)
    # Keep the sky and its cycling lights out of the copper armour.
    opaque=np.zeros((224,320),dtype=bool)
    opaque[67:202,170:320]=np.array(mech)[:135][:,:,3]>128
    selected[opaque.reshape(28,8,40,8).sum((1,3))>=46]=2
    selected[:6,4:36]=0
    selected[5:8,16:24]=0
    selected[26:,:]=1
    art = np.choose(selected.repeat(8,0).repeat(8,1),indices)
    # Bevels use PAL0. Index 14 is cycled in hardware for the selector.
    buttons=[]
    for y in (104,136,168):
        for state in range(3):
            im=Image.fromarray(nearest(menu.crop((24,y,152,y+24)),banks[0]).astype("uint8"))
            pen=ImageDraw.Draw(im)
            edge,face,glow=[(4,2,5),(9,3,14),(3,1,3)][state]
            pen.polygon([(0,21),(7,1),(127,1),(120,22),(0,22)],1)
            pen.polygon([(2,20),(8,2),(125,2),(119,20)],face,edge)
            pen.line((8,3,123,3),glow)
            pen.line((5,18,118,18),1)
            pen.line((6,19,118,19),edge)
            for j in range(3): pen.line((107+5*j,6,104+5*j,15),edge,2)
            if state==1:
                pen.polygon([(12,6),(20,11),(12,16)],14)
                pen.line((12,6,12,16),6)
            buttons.append(tiles(np.array(im)))
    # Deduplicate title and button patterns together. The map still
    # selects the original palette bank for each screen position.
    atlas, indices=np.unique(np.concatenate([tiles(art),*buttons]).reshape(-1,8),
                            axis=0, return_inverse=True)
    indices=indices.flatten()+16
    assert len(atlas)<=1424
    emit(f,"menu_map",(selected.flatten()<<13)+indices[:1120])
    emit(f,"button_map",indices[1120:])
    from packed import pack_tiles
    pack_tiles(f,"menu_tiles",atlas.flatten())

def trim(mask):
    im=Image.new("L",(16,16))
    d=ImageDraw.Draw(im)
    for bottom in (False,True):
        if mask & (4 if bottom else 1):
            y=15 if bottom else 0
            step=-1 if bottom else 1
            for j,color in enumerate((2,5,8) if bottom else (10,7,3)):
                d.line((0,y+step*j,15,y+step*j),color)
            if not bottom:
                for x in (0,8):
                    d.line((x,2,x+3,2),2)
                    d.line((x+1,1,x+4,1),11)
                    d.line((x+2,0,x+5,0),12)
            else:
                d.line((5,14,10,14),3)
                d.line((6,14,9,14),9)
    for right in (False,True):
        if mask & (2 if right else 8):
            x=15 if right else 0
            step=-1 if right else 1
            for j,color in enumerate((2,5,8) if right else (9,6,3)):
                d.line((x+step*j,0,x+step*j,15),color)
            d.line((x+step,4,x+step,10),3)
            d.line((x+step,5,x+step,8),9)
    return im

def floor_bay(theme,accent):
    # A whole 64 x 48 structural bay. The twelve cells always keep
    # their position, even underneath breakable objects and catwalks.
    im=Image.new("L",(64,48),6)
    d=ImageDraw.Draw(im)
    d.line((0,47,63,47),4)
    d.line((63,0,63,47),4)
    d.line((0,0,62,0),7)
    d.line((0,0,0,46),7)
    for x in (3,58):
        for y in (3,42):
            d.line((x,y,x+1,y),4)
            d.line((x,y+1,x+1,y+1),7)
    # Chamfered weld lines, with shallow fastening tabs at the midpoint.
    for y,delta in ((0,1),(46,-1)):
        for x,sign in ((0,1),(62,-1)):
            d.line((x,y+8*delta,x+8*sign,y),5)
            d.line((x+sign,y+8*delta,x+8*sign,y+delta),7)
        d.line([(21,y),(24,y+3*delta),(38,y+3*delta),(41,y)],5)
        d.line((26,y+delta,36,y+delta),7)
    # The service conduit runs along one edge of each bay.
    for x,c in [(50,5),(51,7),(54,5),(55,7)]:
        d.line((x,0,x,47),c)
    for y in (6,38):
        d.line((51,y,53,y),4)
        d.line((51,y+1,53,y+1),8)
    d.rectangle((49,18,56,29),5,4)
    for y in (19,22,25):
        d.line((50,y,55,y),7)
        d.line((50,y+1,55,y+1),3)
    d.line((51,27,54,27),accent)
    # An indented inspection stamp sits on the broad face of each bay.
    for n in range(theme+1):
        x=11+4*n
        d.line((x,13,x+3,9),5,2)
        d.line((x+1,14,x+4,10),7)
    return [tiles(np.array(im)[y:y+16,x:x+16]) for y in range(0,48,16) for x in range(0,64,16)]

def deck(f):
    # Palette index 0 is transparent. Keep the deck darker than the amber armour.
    steel = [(0,0,0),(0,0,36),(36,36,36),(36,36,72),(36,72,72),(72,72,72),
             (72,72,108),(72,108,108),(108,108,108),(108,144,180),(180,216,252),
             (252,144,0),(252,216,72),(36,216,252),(252,72,36),(252,252,252)]
    emit(f,"deck_pal",palette(steel))
    # Shared enemy, crate, pickup and effects indices. Reserve true black
    # for outlines and expand metallic highlights into the top two steps.
    emit(f,"actor_pal",[0,0x2EE,0x2CE,0x08E,0x06C,0x048,0x024,0x000,
                        0x644,0xCA8,0xEEC,0xEEE,0xEC2,0x22E,0x4E8,0x282])
    # Logical 1..15: transparent, connected deck trim for plane A.
    # 16..31 are reserved for the extra side-wall tiles uploaded by room_art.
    cells=[trim(mask) for mask in range(16)]
    cells.extend(Image.new("L",(16,16)) for _ in range(16))
    cells.extend(Image.new("L",(16,16),6) for _ in range(7))
    def cell(fill):
        im = Image.new("L",(16,16),fill)
        cells.append(im)
        return ImageDraw.Draw(im)
    # Recessed pit, cover crate, bulkhead, illuminated passage, lock.
    d = cell(0)
    d.line((0,0,15,0),1)
    d = cell(1)
    d.rounded_rectangle((1,1,14,14),2,5,8)
    for y in (3,10):
        d.rectangle((3,y,12,y+2),2)
        for x in (3,8):
            d.polygon([(x,y+2),(x+2,y),(x+4,y),(x+2,y+2)],11)
    d.line((3,7,12,7),3)
    d = cell(1)
    d.rectangle((0,0,14,14),3,5)
    d.rectangle((2,1,12,13),2,6)
    for y in range(3,13,3):
        d.line((4,y,10,y),4)
        d.line((4,y+1,10,y+1),1)
    # The moving doors share one frame across all four sides.
    cells.extend(Image.new("L",(16,16)) for _ in range(8))
    # Logical tile 44 is reserved for a bright cover impact.
    cells[44]=np.array([0,2,4,6,8,9,10,10,10,15,15,12,15,15,12,15])[np.array(cells[40])]
    # Reuse spare logical slots. Pits and walls use separate room art.
    # Order matches bridge_frames in game.c.
    for slot,w,h,blink in [(35,16,16,0),(39,16,16,1),(0,12,12,0),
                           (46,8,8,0),(47,4,3,0)]:
        panel=Image.new("L",(16,16),1)
        d=ImageDraw.Draw(panel)
        d.rectangle((1,1,14,14),6,9)
        for x in (2,12):
            d.rectangle((x,1,x+1,14),2)
            for y in (2,7,12):
                d.line((x,y,x+1,y+1),14 if blink else 12)
        for y in (2,6,10):
            d.rectangle((5,y,10,y+3),3)
            d.line((5,y,10,y),10 if blink else 9)
            d.line((5,y+1,10,y+1),7)
        cells[slot]=Image.new("L",(16,16))
        cells[slot].paste(panel.resize((w,h),Image.Resampling.NEAREST),((16-w)//2,(16-h)//2))
    cells[41]=cells[35].transpose(Image.Transpose.TRANSPOSE)
    cells[45]=cells[39].transpose(Image.Transpose.TRANSPOSE)
    # Mirrored quadrants hug whichever sides meet the deck. Slots 152-155
    # sit between the last north/south lock and the bridge blink pose.
    rail=Image.new("L",(16,16))
    for mask in range(4):
        im=Image.new("L",(8,8))
        # Black foot, chrome lip and a wide yellow safety stripe.
        for axis in (1,2):
            if not mask&axis: continue
            beam=Image.new("L",(8,8))
            pen=ImageDraw.Draw(beam)
            for x,c in enumerate((1,10,4,12,12,11,11,1)):
                pen.line((x,0,x,7),c)
            pen.polygon([(3,0),(4,0),(6,2),(6,4),(3,1)],1)
            pen.rectangle((0,6,7,7),1)
            pen.line((1,6,6,6),8)
            pen.line((2,7,5,7),6)
            pen.point((3,7),15)
            if axis==1: im=beam
            else:
                horizontal=beam.transpose(Image.Transpose.TRANSPOSE)
                if mask==3:
                    for y in range(8):
                        for x in range(y,8):
                            im.putpixel((x,y),horizontal.getpixel((x,y)))
                else: im=horizontal
        rail.paste(im,((mask&1)*8,(mask>>1)*8))
    cells[38]=rail
    chunks = [tiles(np.array(a)) for a in cells]
    # room_art always supplies area-specific patterns for slots 64..97.
    deck=np.concatenate(chunks).reshape(200,8)
    emit(f,"deck_tiles",np.vstack([deck[:64],deck[98:]]).flatten(),"u32")

    # The two leaves slide under fixed cheeks. Indices 1..9 are the same
    # steel ramp as the hull, recolored with the room by room_art().
    def hatch(pose, key=None, side=False):
        lamp=key or (14 if pose==0 else 12 if pose<7 else 13)
        im=Image.new("L",(32,16),1)
        d=ImageDraw.Draw(im)
        d.rectangle((6,0,25,15),2)
        for y in (1,4,7,10,13):
            d.line((7,y,24,y),1)
        # A recessed passage, with the sill flush against the deck.
        d.rectangle((9,0,22,11),1)
        d.line((7,13,24,13),4)
        d.line((7,14,24,14),2)
        shift=min(pose,7)
        for flip in (False,True):
            leaf=Image.new("L",(11,14),2)
            p=ImageDraw.Draw(leaf)
            p.rectangle((0,1,9,11),4)
            p.line((0,1,9,1),7)
            p.polygon([(0,2),(7,2),(9,4),(9,8),(7,10),(0,10)],5)
            p.line([(0,3),(6,3),(8,5)],7)
            p.line([(0,10),(7,10),(9,8)],3)
            p.line((9,2,9,10),8)
            p.line((0,12,9,12),6)
            p.rectangle((2,4,10,9),1)
            p.rectangle((3,5,9,8),lamp)
            p.line((4,5,8,5),11)
            p.line((6,8,8,6),1)
            if flip: leaf=leaf.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            im.paste(leaf,(16+shift if flip else 5-shift,0))
        if pose>=7 and not key:
            # Recessed direction lights, with a dark strip between them.
            for y in ((9,) if pose==7 else (3,8) if pose==8 else (2,7)):
                d.line([(10,y+3),(15,y),(16,y),(21,y+3)],13,2)
                d.line((14,y+1,17,y+1),15)
        # Continue the hull's seam and bevel across the door jambs.
        cheek=Image.new("L",(9,16),1)
        p=ImageDraw.Draw(cheek)
        p.polygon([(0,0),(8,0),(8,4),(6,6),(6,11),(8,13),(8,15),(0,15)],3)
        p.polygon([(0,0),(7,0),(7,3),(5,5),(1,5),(0,4)],5)
        p.line([(0,1),(6,1),(6,3),(5,4)],7)
        p.line([(0,5),(3,5),(5,7),(5,11)],1)
        p.line([(0,6),(2,6),(4,8),(4,11)],6)
        # Paired signal strips are visible even where the hull is lit.
        # Preserve the wall bevel outside each deeply recessed lamp.
        p.line((0,0,0,15),1)
        p.line([(1,12),(4,12),(7,15)],8)
        p.line([(1,13),(4,13),(6,15)],3)
        p.rectangle((1,2,6,12),1)
        p.rectangle((2,3,5,11),lamp)
        p.line((3,4,3,9),15)
        p.line((2,9,5,9),1)
        p.line((2,1,5,1),9)
        p.line((2,13,5,13),7)
        p.line((6,13,8,15),lamp,width=2)
        p.line((0,15,5,15),1)
        for right in (False,True):
            block=cheek.transpose(Image.Transpose.FLIP_LEFT_RIGHT) if right else cheek
            im.paste(block,(23 if right else 0,0))
        if side: im=im.transpose(Image.Transpose.ROTATE_90)
        if key:
            d=ImageDraw.Draw(im)
            x,y=(8,16) if side else (16,8)
            d.rounded_rectangle((x-7,y-8,x+6,y+6),2,1,5)
            d.rounded_rectangle((x-4,y-6,x+3,y+2),3,outline=key,width=2)
            d.rectangle((x-5,y-1,x+4,y+4),key)
            d.line((x-4,y-1,x+3,y-1),10)
            d.rectangle((x-1,y,x,y+1),1)
            d.line((x-1,y+2,x,y+2),1)
        return tiles(np.array(im))
    frames=[hatch(n,side=side) for n in range(10) for side in (False,True)]
    frames.extend(hatch(0,c,side) for c in (13,12,14) for side in (False,True))
    emit(f,"door_frames",np.concatenate(frames),"u32")

    lock = Image.new("P",(48,24))
    lock.putpalette(sum((list(c) for c in steel),[]))
    pen = ImageDraw.Draw(lock)
    for x,u in [(0,1),(23,-1)]:
        for y,v in [(0,1),(23,-1)]:
            pen.line([(x+5*u,y),(x,y),(x,y+5*v)],13)
            pen.point((x+u,y+v),15)
    for x,u in [(30,1),(41,-1)]:
        for y,v in [(6,1),(17,-1)]:
            pen.line([(x+3*u,y),(x,y),(x,y+3*v)],13)
            pen.point((x+u,y+v),15)
    lock.save(ROOT/"res/sprite/lock.png",bits=4)

def enemy_rounds():
    # Upward and NE silhouettes in PAL0. Transpose for east, then the
    # hardware flip bits cover the other five directions at no tile cost.
    poses=[]
    for up,diag in [
        (["...dd...","..d11d..","..1bb1..","..d11d..","...22...","...dd...","........","........"],
         ["........","....dd..","...d1b1.","...1bbd.","..d11d..",".d2d....","........","........"]),
        (["...11...","..1bb1..","..dbbd..","...11...","...22...","...dd...","...55...","...55..."],
         [".....11.","....1bb1","...d1bb1","...11d..","..12d...",".2d.....","d.......","........"]),
        (["...11...","..1bb1..",".1b11b1.",".1b22b1.","..1bb1..","..2..2..","..d..d..","........"],
         ["....111.","...1bb11","..1b21b1","..1b22b1",".2.1bb1.","d...12..","....d...","........"])
    ]:
        a,b=[np.array([[int(c,16) if c!="." else 0 for c in row] for row in p]) for p in (up,diag)]
        poses.extend([a,b,np.rot90(a,-1)])
    with (OUT/"enemy_rounds.h").open("w") as f:
        emit(f,"round_tiles",tiles(np.vstack(poses)),"u32")

def effects():
    # Sprite indices reference the existing shared PAL0.
    pal = Image.open(ROOT/"res/sprite/player_body.png").getpalette()[:48]
    strip = Image.new("P",(16*14,16))
    strip.putpalette(pal)
    for i in range(8):
        a = source("decal_%02d"%(1+12*i)).resize((16,16),Image.Resampling.LANCZOS)
        rgb = np.array(a)
        ink = nearest(a.convert("RGB"),np.array(pal).reshape(16,3)[1:])+1
        ink[rgb[:,:,3]<56] = 0
        strip.paste(Image.fromarray(ink.astype("uint8")).convert("P"),(16*i,0))
    for i in range(6):
        a = source("explosionscar_%d"%(i+1)).resize((16,16),Image.Resampling.LANCZOS)
        alpha = np.array(a)[:,:,3]
        ink = np.where(alpha>90,7,np.where(alpha>42,8,0))
        strip.paste(Image.fromarray(ink.astype("uint8")).convert("P"),(16*(8+i),0))
    strip.save(ROOT/"res/sprite/deck_marks.png",bits=4)
    for name,edge,core in (("bolt",12,11),("hostile",13,1)):
        im = Image.new("P",(8,8))
        im.putpalette(pal)
        d = ImageDraw.Draw(im)
        d.ellipse((1,1,6,6),edge)
        d.ellipse((2,2,5,5),core)
        d.rectangle((3,3,4,4),11)
        im.save(ROOT/("res/sprite/"+name+".png"),bits=4)

def mech():
    colors = [(0,0,0),(36,36,36),(72,36,0),(108,36,0),(144,72,0),(180,108,0),
              (216,108,0),(252,144,0),(252,180,36),(252,216,72),(252,252,180),
              (72,72,72),(108,108,108),(180,180,180),(36,216,252),(252,252,252)]
    sheet = Image.new("P",(24*42,24))
    display = [(0,0,0),(0,0,0),(72,36,0),(144,36,0),(180,72,0),(216,108,0),
               (252,144,0),(252,180,0),(252,216,36),(252,252,108),(252,252,216),
               (72,72,108),(144,180,180),(216,252,252),(36,252,252),(252,252,252)]
    sheet.putpalette(sum((list(c) for c in display),[]))
    for direction in range(8):
        for step in range(4):
            im = source("player_legs%03d"%(1+step*5))
            d = ImageDraw.Draw(im)
            for x in (9,35):
                d.rectangle((x-3,2,x+3,22),"#151820")
                d.rectangle((x-2,3,x+1,17),"#707073")
                d.line((x-2,4,x+1,4),"#bbffff",2)
            im.alpha_composite(source("player_head001"))
            im = im.rotate(-45*direction,Image.Resampling.BICUBIC).resize((24,24),Image.Resampling.LANCZOS)
            idx = nearest(im.convert("RGB"),np.array(colors[1:]))+1
            mask = np.array(im)[:,:,3]>=92
            idx[~mask]=0
            # One-pixel keyline separates the armour from any floor plate.
            outline = np.zeros_like(mask)
            outline[1:] |= mask[:-1]
            outline[:-1] |= mask[1:]
            outline[:,1:] |= mask[:,:-1]
            outline[:,:-1] |= mask[:,1:]
            idx[outline & ~mask] = 1
            sheet.paste(Image.fromarray(idx.astype("uint8")).convert("P"),((direction*4+step)*24,0))
    for i in range(10):
        n = 23-2*i
        x = ((i//2)%8)*96
        frame = sheet.crop((x,0,x+24,24)).resize((n,n),Image.Resampling.NEAREST)
        if i>=5:
            frame = frame.point([max(1,k-(i-4)*2) if k else 0 for k in range(256)])
        sheet.paste(frame,((32+i)*24+(24-n)//2,(24-n)//2+i))
    sheet.save(ROOT/"res/sprite/player_mech.png",bits=4)

def shaft(theme):
    # One mirrored quadrant. Indices 1..6 are also used by hit flashes.
    ramps=[
        [0x200,0x402,0x622,0x842,0xa64,0xc86,0xc62,0xe82,0xec6],
        [0x200,0x402,0x424,0x646,0x86a,0xa8c,0x82a,0xa4e,0xe8e],
        [0x200,0x202,0x224,0x426,0x448,0x66a,0x006,0x02a,0x48e]
    ]
    pal=[0,0xeee,0xaee,0x6ae,0x28e,0x04a,0x026]+ramps[theme]
    im=Image.new("L",(120,88),7)
    d=ImageDraw.Draw(im)
    def pipe(x,y,end,wide=8):
        d.rectangle((x-1,y,x+wide,end),7)
        for i,t in enumerate((9,10,11,10,9,9,8,8)):
            d.line((x+i,y,x+i,end),t)
        for yy in range(y+4,end-3,25):
            d.rectangle((x-1,yy,x+wide,yy+4),7)
            d.rectangle((x-1,yy+1,x+wide,yy+2),10)
            d.line((x+1,yy+1,x+3,yy+1),12)
    def bezel(points,t=10):
        d.line(points,7,width=6)
        d.line(points,t,width=3)
        d.line(points,8)
    if theme==0:
        # Orbital dock. Dithered atmosphere above the curved limb.
        for y in range(88):
            for x in range(120):
                depth=110-((119-x)**2+(87-y)**2)**0.5
                noise=((x&1)*2+(y&1)*3)%4
                if depth>0:
                    t=9 if depth>28 else 10 if depth>14 else 13 if depth>5 else 14
                    if depth<2: t=15
                    elif depth>7 and (3*x+5*y+(x//5)*7)%83<6: t=min(14,t+1)
                else:
                    t=8 if depth+noise>-6 else 7
                    if (x*97+y*31+x*y)%383==5: t=12
                im.putpixel((x,y),t)
        for x,y in ((45,12),(90,8),(19,51)):
            d.line((x-2,y,x+2,y),10)
            d.line((x,y-2,x,y+2),10)
            d.point((x,y),15)
        for x,y in ((26,69),(62,37),(98,16)):
            d.polygon([(x,y),(x+6,y-2),(x+24,y-2),(x+31,y),(x+10,y+1)],11)
        bezel([(1,48),(28,75),(28,88)])
        bezel([(67,0),(78,11),(119,11)])
    elif theme==1:
        # Armoured induction wheel with radial vanes and a neon ring.
        import math
        for r,c in ((87,8),(83,10),(81,7),(77,13),(74,8),(68,7),(50,10),(47,7),(44,14),(42,13),(39,7),(35,9)):
            d.ellipse((88-r,67-r,88+r,67+r),c)
        for i in range(24):
            ang=math.pi*i/12
            def radial(r,offset):
                return (round(88+r*math.cos(ang+offset)),round(67+r*math.sin(ang+offset)))
            p=[radial(52,0),radial(69,.07),radial(69,.23),radial(52,.16)]
            d.polygon(p,9)
            d.line(p[:2],11)
            if not i%3: d.line((radial(72,0),radial(72,.15)),15,2)
        for r,c in ((30,7),(25,9),(21,8),(18,13),(15,15),(13,7)):
            d.ellipse((88-r,67-r,88+r,67+r),c)
        pipe(3,0,87)
        pipe(16,0,44)
    else:
        # Furnace below a stepped retaining wall, with molten channels.
        import math
        for y in range(88):
            for x in range(120):
                wave=math.sin(x*.16+y*.08)*3+math.sin(x*.35-y*.32)*2
                depth=y-abs(x-70)*.53+wave
                n=(int(depth+math.sin(y*.2)*4)+x//12)%21
                if depth>10:
                    t=6 if n>12 else 13 if n>5 else 14 if n>0 else 15
                    if n>16 and (x+y)%2: t=9
                    im.putpixel((x,y),t)
        for x,y in ((24,60),(63,26),(91,53),(104,10)):
            d.line((x,y+2,x+6,y+2),6)
            d.line((x+2,y,x+5,y),15)
        # A pair of heat exchangers sits above the bright channel.
        for x in (52,62,72,82,92):
            d.rectangle((x,42,x+6,87),7)
            d.line((x+1,44,x+1,87),10)
            d.line((x+2,44,x+2,87),9)
            d.line((x+5,47,x+5,87),8)
            for y in (48,72):
                d.line((x+1,y,x+4,y),11)
        bezel([(38,33),(53,48),(94,48),(107,35)])
        for x in (3,15,27):
            pipe(x,0,87-x)
        bezel([(18,87),(18,65),(46,37),(46,0)])
        bezel([(119,59),(99,39),(99,0)])
    # Common foreground of the shaft: ribbed conduits and warning beacons.
    d.polygon([(0,0),(60,0),(48,12),(29,12),(11,30),(11,43),(0,54)],7)
    bezel([(0,51),(8,43),(8,26),(25,9),(47,9),(56,0)])
    d.line((12,27,27,12),11)
    for i in range(3):
        d.line((6+i*5,15,13+i*5,8),9,3)
    d.line((32,6,44,6),15)
    d.line((2,29,2,38),15)
    for y in (58,70,82):
        d.rectangle((0,y,7,y+7),7)
        d.rectangle((0,y+1,5,y+5),9)
        d.line((0,y+1,4,y+1),11)
    return pal,tiles(np.array(im))

def hull(theme,accent):
    # Follow the PC bulkhead silhouette. The outer shell slopes into a
    # recessed upright wall, with a deep contact shadow against the deck.
    art=source("wall_%d"%(theme+1)).convert("RGB")
    def metal(box,size):
        luma=np.asarray(art.crop(box).resize(size,Image.Resampling.LANCZOS).convert("L"))
        a=np.digitize(luma,[4,12,21,31,45,64,90,126])+1
        return Image.fromarray(a.astype("uint8"))
    # Build one continuous corner from the original quadrant. The final
    # 8px column is the outer casing repeated beyond the right corner.
    top=metal((0,0,400,42),(152,16))
    slab=Image.new("L",(48,88),2)
    slab.paste(metal((0,42,36,300),(32,88)),(16,0))
    d=ImageDraw.Draw(slab)
    for x,c in enumerate((2,3,4,3,2,1,2,3,4,3,2,1,2,3,4,3)):
        d.line((x,0,x,87),c)
    def upright(d,y):
        for x,c in enumerate((1,3,5,4,3,2,1,1),40):
            d.point((x,y),c)
    for y in range(88):
        upright(d,y)
    # Joined armour plates. A solid side continues this same pattern.
    for y in (5,29,53):
        d.line([(0,y),(21,y),(30,y+5),(39,y+5),(43,y+7),(47,y+7)],1)
        d.line([(0,y+1),(21,y+1),(30,y+6),(39,y+6)],5)
        d.point((33,y+3),7)
        d.point((37,y+3),7)
    # Inset the lateral shutter into the wall face, with a dark cavity
    # and two steel struts that terminate at the moving door's outer edge.
    d.polygon([(14,69),(23,69),(28,64),(47,64),(47,87),(14,87)],1)
    d.polygon([(16,71),(24,71),(29,66),(47,66),(47,70),(30,70),(26,74),(16,74)],4)
    d.line([(16,70),(24,70),(29,65),(47,65)],7)
    d.line((32,71,47,71),6)
    for y,c in [(75,4),(76,7),(77,5),(78,2),(83,6),(84,4),(85,2)]:
        d.line((16,y,31,y),c)
    for x in (16,27):
        d.rectangle((x,73,x+4,87),2)
        d.line((x+1,74,x+1,87),6)
        d.line((x+2,76,x+3,76),accent)
        d.point((x+2,83),8)
    # Only the inner eight pixels are visible along each H32 side.
    # Carry the panel seams and fixture lights into that strip.
    for y in (7,31,55):
        d.line([(40,y),(44,y),(47,y+3)],1)
        d.line([(40,y+1),(43,y+1),(46,y+4)],6)
        d.point((43,y-2),8)
    d.rectangle((40,37,45,48),1)
    d.rectangle((41,38,44,47),4)
    d.line((42,39,42,46),accent)
    d.line((43,40,43,45),10)
    d.rectangle((40,64,47,71),2)
    d.line([(41,64),(41,66),(45,70),(47,70)],6)
    d.line([(42,64),(42,66),(45,69),(47,69)],4)
    d.line([(40,67),(44,71)],1)
    d.line((40,71,43,71),5)
    d=ImageDraw.Draw(top)
    for y,c in enumerate((5,3,2,1),12):
        d.line((31,y,151,y),c)
    # Rounded inner return connects the horizontal and vertical lips.
    d.polygon([(24,15),(24,12),(28,9),(36,9),(36,15)],2)
    d.line([(25,15),(25,13),(28,10),(36,10)],6)
    d.line([(27,15),(27,14),(29,12),(36,12)],5)
    d.line([(30,15),(31,14),(35,14)],1)
    # End the sill exactly at the door jamb on both sides.
    d.line([(120,9),(128,9),(132,12),(151,12)],6)
    d.line([(120,10),(128,10),(132,13),(151,13)],2)
    wide=Image.new("L",(160,16))
    wide.paste(top,(0,0))
    wide.paste(slab.crop((0,0,8,16)),(152,0))
    top=wide
    d=ImageDraw.Draw(top)
    # Light pools are set into the inner lip, away from the passages.
    for x in (55,107):
        for n,c in enumerate((3,4,5,6)):
            d.line((x-9+2*n,12-n,x+9-2*n,12-n),c)
        d.line((x-3,10,x+3,10),accent)
        d.line((x-2,10,x+2,10),10)
    return np.array(top),np.array(slab)

def rooms(f):
    patterns=[]
    # Mirror the shaft and the outer hull independently in hardware.
    for theme in range(3):
        colors,background=shaft(theme)
        banks=[background]
        accent=(13,12,14)[theme]
        banks.extend(floor_bay(theme,accent))
        # Depth on the vertical face below the deck, inside the pit.
        for side in range(4):
            a=np.zeros((16,16),int)
            if side==0:
                a[:7,:]=1
                a[1:5,:]=3
                a[1,:]=5
                a[1:6,::8]=2
                a[2:5,1::8]=4
                a[2,5:11]=1
                a[2,6:10]=accent
                a[3,6:10]=4
                a[6,3:13]=2
            elif side==1:
                a[-2:,:]=1
                a[-1,:]=3
            elif side==2:
                a[:,:3]=[4,2,1]
            else:
                a[:,-3:]=[1,2,3]
            banks.append(tiles(a))
        assert sum(len(a) for a in banks)==229*8
        for part in hull(theme,accent):
            banks.append(tiles(np.array(part)))
        emit(f,"area%d_pal"%theme,colors)
        patterns.append(np.concatenate(banks).reshape(335,8))
    unique,indices=np.unique(np.vstack(patterns),axis=0,return_inverse=True)
    emit(f,"area_tiles",unique.flatten(),"u32")
    emit(f,"area_index",indices.flatten())

def launcher_art():
    # The shootable launcher uses cluster_walker.png. Its airborne
    # rounds use a smaller blinking core and a separate ground shadow.
    pal=Image.open(ROOT/"res/sprite/player_body.png").getpalette()[:48]
    rounds=Image.new("P",(64,16))
    for frame in range(4):
        d=ImageDraw.Draw(rounds)
        x=16*frame
        d.ellipse((x+4,13,x+11,14),7)
        y=(3,1,1,3)[frame]
        d.ellipse((x+3,y,x+12,y+9),8,7)
        d.arc((x+4,y+1,x+11,y+8),135,315,10)
        d.ellipse((x+5,y+2,x+10,y+7),13 if frame%2 else 3,7)
        d.line((x+7,y+3,x+8,y+4),11 if frame%2 else 1)
        d.point((x+5,y+2),11)
    rounds.putpalette(pal)
    rounds.save(ROOT/"res/sprite/runner_round.png",bits=4)

def combat():
    # Flash effects use black-backed additive textures. Convert luminance
    # to transparency and map their hot cores onto the shared sprite palette.
    pal = Image.open(ROOT/"res/sprite/player_body.png").getpalette()[:48]
    def save(name,frames):
        im = Image.fromarray(np.hstack(frames).astype("uint8"))
        im.putpalette(pal)
        im.save(ROOT/("res/sprite/"+name+".png"),bits=4)
    def heat(a):
        a = np.array(a.convert("RGB"),dtype=float)
        r,g,b = a.transpose(2,0,1)
        return np.select([b>140,g>193,g>116,g>64,r>138,r>72,r>34],
                         [11,1,2,3,13,5,6],0)
    bursts = []
    for family in ("c","d"):
        for n in range(1,16):
            pic = source("smoke_%s%03d"%(family,n)).resize((32,32),Image.Resampling.LANCZOS)
            frame = heat(pic)
            # Ballistic fragments travel past the expanding core and cool.
            for j in range(10):
                t = j*2.4+(0 if family=="c" else .5)
                rate = 1.1 + (j%4)*.37
                for trail in range(3):
                    age = n-trail*.55
                    x = round(15+np.cos(t)*rate*age)
                    y = round(15+np.sin(t)*rate*age+.034*age*age)
                    if 0<=x<32 and 0<=y<32 and n<14-j%4:
                        frame[y,x] = (11,1,2,3,13,5)[min(5,n//3+trail)]
            if 7 <= n <= 12:
                # The additive frames fade to black. Let their last wisps
                # cool into neutral smoke as they rise above the impact.
                density = np.array(pic.convert("L"))
                smoke = (density>max(9,30-(n-7)*4)) & (density<100)
                frame[smoke] = 8 if n>9 else 9
                frame = np.roll(frame,7-n,axis=0)
                if n>7: frame[32+7-n:,:]=0
            bursts.append(frame)
    save("detonation",bursts)
    flashes=[]
    for angle in range(0,360,45):
        for width in (10,7):
            a=Image.new("RGB",(16,16))
            a.paste(source("gun_flash_2").convert("RGB").resize((width,width+5)),(8-width//2,0))
            flashes.append(heat(a.rotate(-angle,Image.Resampling.BICUBIC)))
    save("muzzle",flashes)
    sparks=[]
    for mode in range(2):
        for n in range(5):
            a=np.zeros((16,16),int)
            for j in range(8):
                angle=j*2.4
                for lag in range(2):
                    r=(n+1)*1.45-lag
                    x,y=round(7.5+r*np.cos(angle)),round(7.5+r*np.sin(angle))
                    a[y,x]=([11,1,2,3,13,5],[11,10,12,12,9,8])[mode][n+lag]
            sparks.append(a)
    save("sparks",sparks)

if __name__ == "__main__":
    with (OUT/"presentation.h").open("w") as f:
        f.write("/* Generated by tools/presentation.py */\n")
        convert_menu(f)
        deck(f)
        rooms(f)
    enemy_rounds()
    launcher_art()
    combat()
    mech()
    effects()


