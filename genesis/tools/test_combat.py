"""Host checks for the port's projectile renderer, hit bins and balance."""
from pathlib import Path
import os
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / "src"


def section(name, start, stop):
    text = (src / name).read_text()
    a = text.index(start)
    return text[a:text.index(stop, a)]


test = """
#include <assert.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef int16_t s16;
#define MAX_ENEMIES 24
#define MAX_BULLETS 96
#define SAT_MAX_SIZE 80
#define PLAY_SPRITES 64
#define PLAY_SHIFT (-24)
#define PAL2 2
#define TILE_ATTR_PALETTE_MASK (3<<13)
#define TILE_ATTR_FULL(a,b,c,d,e) (e)
static u16 roundAttr[25];
#define DMA_queueDmaFast(a,b,c,d,e) ((void)0)
typedef struct { int x,y; u16 attribut; union { u16 size_link; struct { u8 link,size; }; }; } VDPSprite;
typedef struct { int boltX,boltY,active,kind,x,y,missileAttr,shotFrame,fromPlayer,weaponBase,dmg,life,hitMask,vx,vy,hitPlayer; } Bullet;
typedef struct { int active,x,y,hp; } Enemy;
#define ROOM_OX 0
#define ROOM_OY 0
#define GRID_W 15
#define GRID_H 11
static struct { u8 coverHp[165],propFrm[165],propHp[165]; Enemy enemies[24]; Bullet bullets[MAX_BULLETS]; u8 owned[10],weaponLvl[40],firingCopy,wplug[10],wrof[10],wspd[10]; int episode,weapon,aimX,aimY,px,py,tick,chargeT,beamOn,beamT,beamTT,beamDmg,aiming; } G;
static VDPSprite vdpSpriteCache[80],plasmaPose[8],bombPose;
static int simpleShots,bulletEnd,missiles,longShots;
static s16 g_hpmax[24];
static u8 shotRemainder[24];
static void enemy_damage(Enemy *e,s16 dmg) { e->hp-=dmg; }
"""
test += (src/"weapon_stats.h").read_text()
test += """
typedef int32_t s32;
#define divs(n,d) ((s16)((n)/(d)))
typedef uint32_t u32;
#define fx_muzzle(...) ((void)0)
#define SPR_setVisibility(...) ((void)0)
static int shots;
static int sqrt_i(int squared) { assert(squared==96*96 || squared==48*48); return squared==96*96 ? 96 : 48; }
static Bullet *bullet_spawn_ex(int player,int x,int y,int vx,int vy,int dmg,int kind,int hit)
{
    assert(shots<10);
    Bullet *b=&G.bullets[shots++];
    *b=(Bullet){.kind=kind,.dmg=dmg,.vx=vx,.vy=vy};
    return b;
}
"""
test += section("game.c","static u8 rof(", "/* ItemRevenge")
test += section("game.c","static void release_charge(", "/* The projectile factory")
test += section("bullets.c","void draw_shots(", "static bool checkBins;")
test += section("bullets.c","static u8 firstTarget", "static inline void projectile_hit")
test += section("enemies.c","void weapon_hit(", "void enemy_damage(")
test += """
static int rolls;
static u32 rollSeed=17;
static u16 nextRoll(void) { rollSeed=1664525*rollSeed+1013904223; return rollSeed>>16; }
#define random nextRoll
""" + section("game.c","static u8 plugin_count(u8 mask)\n{","/* AS3 WeaponBase.rateOfFire") + """
#undef random
static void track_roll(u8 slot,u8 rare) { rolls++; w_roll(slot,rare); }
#define w_roll track_roll
static void save_game(void) {}
static void collect(int amount)
{
    struct { int kind,amount; } item={7,amount}, *p=&item;
""" + section("pickups.c","if (p->kind == 7)\n            {","else if (p->kind == 9)") + """
}
#undef w_roll
int main(void)
{
    for (int w=0;w<10;w++)
    {
        unsigned int count[5]={0};
        int allowed=w==1 ? 18 : w==3 ? 14 : 31;
        for (int ep=0;ep<3;ep++)
        {
            G.episode=ep;
            for (int i=0;i<12000;i++)
            {
                int rare=i>=10000;
                w_roll(w,rare);
                int m=G.wplug[w],n=plugin_count(m);
                assert(!(m&~allowed));
                assert(G.weaponLvl[w]<3);
                if (rare) assert(G.weaponLvl[w]==2 && n>=2);
                else if (ep<2) assert(n<=ep);
                else for (int k=0;k<5;k++) count[k]+=(m>>k)&1;
                assert((m&2) ? G.wrof[w]>=10 && G.wrof[w]<=20 : G.wrof[w]==0);
                assert((m&16) ? G.wspd[w]>=20 && G.wspd[w]<=75 : G.wspd[w]==0);
            }
        }
        for (int k=0;k<5;k++)
            assert((allowed&(1<<k)) ? count[k]>850 && count[k]<1150 : !count[k]);
    }
    puts("360000 weapon rolls passed, including 60000 rare drops");
    G.owned[0]=2;
    collect(0);
    collect(128);
    assert(G.owned[0]==2 && rolls==0);
    collect(2);
    collect(130);
    assert(G.owned[2]==1 && rolls==1);
    for(int initial=1;initial<=80;initial++)
        for(int count=1;count<=MAX_BULLETS;count++)
        {
            for(int i=0;i<initial;i++)
            {
                vdpSpriteCache[i].link=(i+1==initial)?0:i+1;
                vdpSpriteCache[i].attribut=(i==3)?2<<13:0;
            }
            for(int i=0;i<count;i++)
            {
                G.bullets[i].active=1;
                G.bullets[i].kind=(i&1)?0:13;
                G.bullets[i].fromPlayer=1;
            }
            simpleShots=bulletEnd=count;
            draw_shots();
            int seen[80]={0},n=0,k=0;
            do {
                assert(k<PLAY_SPRITES && !seen[k]);
                seen[k]=1;
                n++;
                k=vdpSpriteCache[k].link;
            } while(k);
            assert(n==(initial+count>PLAY_SPRITES ? PLAY_SPRITES : initial+count));
        }
    /* Four identical missile fans must preserve every existing sprite.
     * Check both empty and occupied normal shot chains and delayed launches. */
    for(int initial=1;initial<=80;initial++)
    for(int rounds=0;rounds<=8;rounds++)
    {
        for(int i=0;i<initial;i++)
        {
            vdpSpriteCache[i].link=(i+1==initial)?0:i+1;
            vdpSpriteCache[i].attribut=(i==3)?2<<13:0;
        }
        for(int i=0;i<40;i++)
            G.bullets[i]=(Bullet){.active=1,.kind=10,.fromPlayer=1,.x=(i%10)*128,.shotFrame=i%10<8?0:2};
        for(int i=40;i<40+rounds;i++) G.bullets[i]=(Bullet){.active=1};
        missiles=40; simpleShots=rounds; bulletEnd=40+rounds;
        draw_shots();
        int seen[80]={0},n=0,k=0;
        do {
            assert(k<64 && !seen[k]);
            seen[k]=1;
            n++;
            k=vdpSpriteCache[k].link;
        } while(k);
        assert(n==(initial+rounds+8>64?64:initial+rounds+8));
        for(int i=0;i<initial && i<64-rounds;i++) assert(seen[i]);
    }
    puts("720 four-launcher sprite chains passed");
    Bullet bolt={.kind=14,.x=60*16,.y=60*16,.boltX=96,.life=148};
    assert(bolt_contact(&bolt,18*16,0) && bolt_contact(&bolt,-18*16,0));
    assert(!bolt_contact(&bolt,20*16,0) && !bolt_contact(&bolt,0,11*16));
    G.coverHp[49]=1;
    assert(!bolt_contact(&bolt,18*16,0));
    G.coverHp[49]=0;
    bolt.boltX=68; bolt.boltY=-68;
    assert(bolt_contact(&bolt,12*16,-12*16));
    assert(!bolt_contact(&bolt,12*16,12*16));
    bolt.kind=7; bolt.boltX=96; bolt.boltY=0;
    assert(bolt_contact(&bolt,18*16,0) && bolt.x==69*16);
    int kindsToCheck[]={8,10,13,15};
    for(int i=0;i<4;i++)
    {
        bolt=(Bullet){.kind=kindsToCheck[i],.x=60*16,.y=60*16,.vx=96,.life=148};
        assert(bolt_contact(&bolt,13*16,0) && !bolt_contact(&bolt,15*16,0));
        assert(!bolt_contact(&bolt,0,11*16));
        bolt.vx=-68; bolt.vy=68;
        assert(bolt_contact(&bolt,-9*16,9*16) && !bolt_contact(&bolt,9*16,9*16));
        bolt.vx=68; bolt.vy=-68;
        assert(bolt_contact(&bolt,9*16,-9*16));
    }
    puts("Projectile edges, direction, laser impact and cover passed");
    for(int pass=0;pass<500;pass++)
    {
        for(int i=0;i<24;i++)
        {
            Enemy *e=&G.enemies[i];
            e->active=rand()%4!=0;
            e->x=rand()%5120;
            e->y=rand()%3584;
        }
        longShots=pass%2;
        index_targets();
        for(int j=0;j<200;j++)
        {
            int x=rand()%5120,y=rand()%3584;
            int bin=target_bin(x,y);
            int last=-1, candidates[24]={0};
            for (int node=0;node<firstTarget[bin];node++)
            {
                int i=targets[bin][node];
                assert(i>last && i<24);
                candidates[i]=1;
                last=i;
            }
            for(int i=0;i<24;i++)
            {
                Enemy *e=&G.enemies[i];
                int dx=e->x-x,dy=e->y-y;
                if(e->active && abs(dx)<=(longShots?320:224) && abs(dy)<=(longShots?320:224)) assert(candidates[i]);
            }
        }
    }
    const int intervals[10][3]={{20,17,14},{60,70,80},{50,60,70},{80,80,80},
        {20,20,20},{30,30,30},{30,30,30},{30,30,30},{50,50,50},{30,30,30}};
    const int damage[10][3]={{1,2,3},{10,20,30},{2,3,5},{35,45,55},{10,15,20},
        {40,55,70},{40,55,70},{20,35,60},{13,18,24},{40,55,70}};
    for(int w=0;w<10;w++)
        for(int copy=0;copy<4;copy++)
        for(int tier=0;tier<3;tier++)
        {
            G.firingCopy=copy;
            G.weaponLvl[w+10*copy]=tier;
            int power=stats[w].damage[tier];
            assert(power==damage[w][tier]);
            G.wplug[w]=0;
            assert(rof(w,G.firingCopy)==3*intervals[w][tier]);
            G.aimX=96;
            G.aiming=1;
            G.weapon=w;
            if(w<5 || w>7)
            {
                const int kinds[]={0,15,0,7,8,0,0,0,13,14};
                shots=0;
                assert(player_fire(0,0)==3*intervals[w][tier]);
                assert(shots==((w==2 || w==8)?4:1));
                for(int i=0;i<shots;i++)
                    assert(G.bullets[i].weaponBase==power && G.bullets[i].kind==kinds[w]);
            }
            else for(int t=21;t<=300;t++)
            {
                shots=0;
                G.chargeT=t;
                release_charge();
                if(w==5) assert(!shots && G.beamOn && G.beamTT==t/3+15 && G.beamDmg==power);
                if(w==6)
                {
                    assert(shots==t/30);
                    for(int i=0;i<shots;i++)
                        assert(G.bullets[i].weaponBase==power && G.bullets[i].kind==10);
                }
                if(w==7) assert(shots==1 && G.bullets[0].kind==11 &&
                    G.bullets[0].dmg==power && G.bullets[0].hitMask==(t+29)/30);
            }
            G.wplug[w]=2;
            for(int pct=10;pct<=20;pct++)
            {
                G.wrof[w]=pct;
                assert(rof(w,G.firingCopy)==3*(intervals[w][tier]*(100-pct)/100));
            }
            if(w==7) continue; /* ClusterBomb deals raw damage */
            for(int ep=0;ep<12;ep++)
                for(int lvl=0;lvl<100;lvl++)
                {
                    double r=(1+3*ep*0.05)*(ep==9?1.5:ep==10?2:ep==11?2.5:1);
                    assert(pc_damage(power,lvl,ep)==(int)(power*((1+0.05*lvl)/r)));
                }
        }
    int hp[]={5,12,60,150,4000};
    for(int i=0;i<5;i++)
    {
        g_hpmax[i]=G.enemies[i].hp=hp[i];
        for(int k=0;k<8;k++) weapon_hit(&G.enemies[i],1);
        assert(G.enemies[i].hp==hp[i]-(i<2?4:i==2?6:8));
    }
    assert(box_damage(0)==1 && box_damage(7)==5 && box_damage(13)==4 && box_damage(15)==10);
    puts("7680 sprite chains, 100000 projectile queries, 129600 PC damage comparisons, 1440 interval checks and 10080 charge releases passed");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "combat.c"
    path.write_text(test)
    exe = path.with_suffix(".exe")
    subprocess.run([os.getenv("CC","gcc"), *os.getenv("CFLAGS","").split(),
                    path, "-o", exe], check=True)
    subprocess.run([exe], check=True)
