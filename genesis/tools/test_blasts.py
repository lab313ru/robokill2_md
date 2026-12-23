"""Compile the ROM blast routines with host-side room and sprite fixtures."""
from pathlib import Path
import os, subprocess, tempfile

src=Path(__file__).resolve().parents[1]/"src"
enemy=(src/"enemies.c").read_text()
game=(src/"game.c").read_text()
defs=(src/"game.h").read_text()

def part(a,b,s=enemy):
    start=s.index(a)
    return s[start:s.index(b,start)]

test="""
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdio.h>
#include <math.h>
#include <assert.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef int16_t s16;
typedef uint16_t u16;
typedef int32_t s32;
typedef uint32_t u32;
#define divs(a,b) ((a)/(b))
#define divu(a,b) ((a)/(b))
#define mulu(a,b) ((u32)(a)*(b))
#define IS_PAL_SYSTEM 0
#define MAX_ENEMIES 24
#define ROOM_OX 32
#define ROOM_OY 32
#define GRID_W 15
#define GRID_H 11
#define TILE 16
#define SPR_setDepth(...) ((void)0)
#define room_position(...) ((void)0)
#define flash_prop(...) ((void)0)
typedef struct {int active,cls,hp,pcarry,ptgt,x,y,stunT,vx,spr;} Enemy;
static struct {
    Enemy enemies[MAX_ENEMIES];
    u8 episode,flowDirty,propFrm[165],propHold[165],propThrow[165],propFly[165],
       propHp[165],propT[165],coverHp[165];
    s16 propPx[165],propPy[165],propVx[165],propVy[165];
} G;
static u8 linkedCover[165],propCount,propCells[165],fuse[165],propTicks,propSpr[165],rollingProps,flowDist[165];
static void enemy_damage(Enemy *e,int dmg){e->hp-=dmg;}
static void prop_crate_end(int c,int x,int y){G.propFrm[c]=0;}
static void cover_damage(int x,int y,int d){assert(d>=37);G.coverHp[(y-40)/16*15+(x-40)/16]=0;}
""" + part("enum\n{\n    E_NONE","typedef struct",defs) + part("s16 sqrt_i(","/* BG_B",game) + part("const u8 prop_art_kind[","/* Cover uses",game)
test+=part("typedef struct { s16 x,y; } Recoil;", "void enemies_clear(")
test+=part("bool enemy_flying(","bool enemy_swarm(")
test+=part("static inline bool open_cell", "/* Walk tile boundaries")
test+=part("static void fly_step(","/* AS3 SwarmBase")
test+=part("static void blast_step(","/* Animate independently")
test+=part("#define BLAST_RADIUS","static void prop_blow(")
test+=part("static s16 barrel_push(","/* AS3 updateFlying()")
test+="""
int main(void){
    for(int ep=0;ep<12;ep++)
    for(int d2=0;d2<=640*640;d2++){
        double f=2.0-sqrt((double)d2)/320.0;
        int expected=(int)(15*(ep+1)*(f<1?f:1)+1e-10);
        assert(blast_damage(d2,ep)==expected);
    }
    Enemy *e=G.enemies;
    int cls[]={E_GRUNT,E_GRUNT,E_WASP,E_NEST,E_GRUNT,E_VENT,E_GOOTURRET};
    int distance[]={20,30,20,20,40,15,10};
    for(int i=0;i<7;i++)
        e[i]=(Enemy){.active=1,.cls=cls[i],.hp=200,.x=(100+distance[i])*16,.y=100*16};
    blast_enemies(100,100);
    assert(e[0].hp==185 && e[0].stunT==100 && e[1].hp==193);
    assert(e[2].hp==185 && !e[2].stunT && blastRecoil[2].x>0);
    assert(e[3].hp==185 && !blastRecoil[3].x);
    for(int i=4;i<7;i++) assert(e[i].hp==200 && !e[i].stunT);
    for(int i=0;i<20;i++) blast_step(e,&blastRecoil[0]);
    assert(e->x>=142*16 && e->x<144*16 && e->y==1600);
    flowDist[4*15+7]=255;
    e->x=136*16; blastRecoil[0].x=1107;
    for(int i=0;i<20;i++) blast_step(e,&blastRecoil[0]);
    assert(e->x<144*16);
    for(int i=0;i<6;i++){
        int c=propCells[propCount++]=80+i;
        G.propFrm[c]=0x14; G.propHp[c]=7; propSpr[c]=1;
    }
    G.propFrm[80]=0x32; G.propFrm[81]=0x30; G.propFrm[82]=0;
    G.propFrm[83]=0x10; G.coverHp[67]=G.coverHp[52]=G.coverHp[37]=G.coverHp[22]=37;
    linkedCover[37]=linkedCover[22]=1;
    G.coverHp[112]=G.coverHp[127]=37;
    blast_chain(152,120);
    assert(G.propFly[80] && G.propVx[80]<0 && !fuse[80]);
    assert(!G.propFly[81] && fuse[81] && !G.propFrm[83]);
    assert(fuse[84] && !fuse[85] && !G.coverHp[67] && !G.coverHp[52]);
    assert(!G.coverHp[37] && G.coverHp[22] && !G.coverHp[112] && G.coverHp[127]);
    puts("Blast distances, stun, recoil, wall collision, barrels, tanks, crates and cover passed");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/"blast.c"
    path.write_text(test)
    exe=path.with_suffix(".exe")
    subprocess.run([os.getenv("CC","gcc"),*os.getenv("CFLAGS","").split(),"-I",src,path,"-lm","-o",exe],check=True)
    subprocess.run([exe],check=True)
