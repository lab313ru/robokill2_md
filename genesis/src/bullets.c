/* RoboKill 2 Genesis port - bullets */
#include "shared_tiles.h"
#include "game.h"
#include "weapon_stats.h"
#include "combat_fx.h"
#include "res_game.h"
#include "bullets.h"
#include "enemy_rounds.h"
#include "enemies.h"
#include "sfx.h"

/* Charge projectile definitions use the column-major layouts in bulletart.s. */
extern const SpriteDefinition spr_rocket;
extern const SpriteDefinition spr_cgren;

static void goo_update(void);
static bool spider_explode(Bullet *b);
static void grenade_landed(Bullet *b);

/* fixed 36-deg fan unit vectors (x100) for the cluster split:
 * AS3 scatters ClusterBombs with (rand-0.5)*2*speed; the port has
 * no RNG, so the fan is deterministic (documented deviation) */
static const s8 CV[10][2] = {{100, 0},   {81, 59},  {31, 95},
                             {-31, 95},  {-81, 59}, {-100, 0},
                             {-81, -59}, {-31, -95}, {31, -95}, {81, -59}};

/* Keep the split origin even if a child reuses the retired parent slot.
 * ClusterBomb has a 30..60 PC tick fuse and no contact damage. */
static void cluster_split(Bullet *b)
{
    s16 x=b->x/16,y=b->y/16,dmg=b->dmg;
    u8 n=b->hitMask;
    fx_burst(x,y);
    for (u8 k=0;k<n;k++)
    {
        u8 i=k*10/n;
        s16 speed=9+(G.tick+13*k)%18;
        Bullet *p=bullet_spawn_ex(1,x,y,CV[i][0]*speed/100,CV[i][1]*speed/100,dmg,12,0);
        if (p) p->life=12+(G.tick+k*7)%11;
    }
}

/* One past the last occupied slot. Spawns during a step may extend it. */
static u16 bulletEnd,gooEnd;
u16 simpleShots;
static u16 missiles,longShots,contactShots;

static inline bool checks_enemies(u8 kind)
{
    return kind!=9 && kind!=11 && kind!=12 && kind!=6;
}
static VDPSprite bombPose;

static inline void retire_bullet(Bullet *b)
{
    b->active=false;
    if (b->fromPlayer && checks_enemies(b->kind)) contactShots--;
    if (b->kind==14 || b->kind==7) longShots--;
    if (b->kind==10 || b->kind==12) missiles--;
    else if (b->kind && b->kind!=13)
    {
        /* Bound the hidden cache when a large pellet volley temporarily
         * pushes new SGDK projectiles into the overflow slots. */
        if (b>=G.bullets+16) { SPR_releaseSprite(b->spr); b->spr=NULL; }
        else SPR_setVisibility(b->spr,HIDDEN);
    }
    else simpleShots--;
}

/* Two free patterns between room art and the HUD. All normal rounds
 * share these, regardless of how many barrels are firing. */
#define SHOT_TILE (TILE_USER_INDEX+501)
static u16 roundAttr[25];
static VDPSprite plasmaPose[8];
void load_shot_tiles(void)
{
    const AnimationFrame *bomb=spr_cbomb.animations[0]->frames[0];
    VDP_loadTileSet(bomb->tileset,SHOT_END-73,DMA);
    bombPose.x=120+PLAY_SHIFT+bomb->frameVDPSprites->offsetX;
    bombPose.y=120+bomb->frameVDPSprites->offsetY;
    bombPose.size=bomb->frameVDPSprites->size;
    bombPose.attribut=TILE_ATTR_FULL(PAL0,TRUE,0,0,SHOT_END-73);
    /* Nine shared missile poses, four patterns each. Delayed shots
     * occupy only simulation slots until their launch time. */
    for (u16 i=0;i<9;i++)
        VDP_loadTileSet(spr_rocket.animations[0]->frames[i]->tileset,SHOT_END-69+4*i,DMA);
    /* The eight compact poses use 2 or 4 tiles each. */
    u16 tile=SHOT_END-24;
    for (u16 i=0;i<8;i++)
    {
        const AnimationFrame *f=spr_plasma.animations[0]->frames[i];
        const FrameVDPSprite *part=f->frameVDPSprites;
        VDP_loadTileSet(f->tileset,tile,DMA);
        plasmaPose[i].x=120+PLAY_SHIFT+part->offsetX;
        plasmaPose[i].y=120+part->offsetY;
        plasmaPose[i].size=part->size;
        plasmaPose[i].attribut=TILE_ATTR_FULL(PAL0,TRUE,0,0,tile);
        tile+=part->numTile;
    }
    VDP_loadTileSet(spr_bullet.animations[0]->frames[0]->tileset,SHOT_TILE,DMA);
    u16 base=SHOT_END-33;
    VDP_loadTileData(round_tiles,base,9,DMA);
    roundAttr[0]=TILE_ATTR_FULL(PAL0,TRUE,0,0,SHOT_TILE);
    for (u16 i=0;i<24;i++)
    {
        static const u8 pose[]={0,1,2,1,0,1,2,1};
        u16 d=i&7;
        roundAttr[i+1]=TILE_ATTR_FULL(PAL0,TRUE,(d>=3 && d<=5),(d>=5),
                                      (base+(i>>3)*3+pose[d]));
    }
}

/* Preserve the SGDK actor list. Give hostile rounds priority, then rotate
 * which player shots get the remaining H32 entries when saturated.
 * The simulation continues independently of these 64 hardware slots. */
void draw_shots(void)
{
    VDPSprite *sat=vdpSpriteCache;
    sat[PLAY_SPRITES-1].link=0;
    if (!simpleShots && !missiles) return;
    u16 count=1;
    while (count<PLAY_SPRITES && sat[count-1].link) count++;
    if (count==PLAY_SPRITES) return;
    u16 n=count;
    Bullet *playerShots[MAX_BULLETS];
    u16 queued=0;
    for (u16 i=0;i<bulletEnd && n<PLAY_SPRITES;i++)
    {
        Bullet *b=&G.bullets[i];
        if (!b->active) continue;
        if (b->fromPlayer)
        {
            if (!b->kind || b->kind==13 || b->kind==12 ||
                (b->kind==10 && !b->shotFrame)) playerShots[queued++]=b;
            continue;
        }
        if (b->kind) continue;
        VDPSprite *v=&sat[n++];
        v->x=(b->x>>4)+124+PLAY_SHIFT;
        v->y=(b->y>>4)+124;
        v->size_link=n;
        v->attribut=roundAttr[b->shotFrame];
    }
    /* One graphic per tight cluster of bomblets or overlapping missiles.
     * Each still has its own timer, velocity, damage and hit tests. */
    u32 occupied[32];
    if (missiles) memset(occupied,0,sizeof occupied);
    u16 at=(queued+n>PLAY_SPRITES) ? (G.tick*7)%queued : 0;
    for (u16 left=queued;left && n<PLAY_SPRITES;left--)
    {
        Bullet *b=playerShots[at];
        if (++at==queued) at=0;
        s16 x=b->x>>4,y=b->y>>4;
        VDPSprite *v=&sat[n];
        if (b->kind==12 || b->kind==10)
        {
            u16 row=(y>>3)&31;
            u32 bit=1UL<<((x>>3)&31);
            if (occupied[row]&bit) continue;
            occupied[row]|=bit;
        }
        if (b->kind==13 || b->kind==12)
        {
            const VDPSprite *pose=b->kind==13 ? &plasmaPose[b->shotFrame] : &bombPose;
            v->x=x+pose->x;
            v->y=y+pose->y;
            v->size=pose->size;
            v->attribut=pose->attribut;
        }
        else if (b->kind==10)
        {
            v->x=x+120+PLAY_SHIFT;
            v->y=y+120;
            v->size=5;
            v->attribut=b->missileAttr;
        }
        else
        {
            v->x=x+124+PLAY_SHIFT;
            v->y=y+124;
            v->size=0;
            v->attribut=roundAttr[b->shotFrame];
        }
        v->link=++n;
    }
    if (n==count) return;
    sat[count-1].link=count;
    sat[n-1].link=0;
    DMA_queueDmaFast(DMA_VRAM,sat+count,VDP_SPRITE_TABLE+count*8,(n-count)*4,2);
}

static bool checkBins;
void bullet_targets_changed(void) { checkBins=false; }

void bullets_clear(void)
{
    bulletEnd=gooEnd=simpleShots=missiles=longShots=contactShots=0;
    for (u8 i = 0; i < MAX_BULLETS; i++)
    {
        if (G.bullets[i].spr)
        {
            SPR_releaseSprite(G.bullets[i].spr);
            G.bullets[i].spr = NULL;
        }
        G.bullets[i].active = false;
    }
    for (u8 i = 0; i < MAX_GOO; i++)
    {
        if (G.goo[i].spr)
        {
            SPR_releaseSprite(G.goo[i].spr);
            G.goo[i].spr = NULL;
        }
        G.goo[i].active = false;
    }
}

void bullet_spawn(u8 fromPlayer, s16 x, s16 y, s16 vx, s16 vy, s16 dmg)
{
    bullet_spawn_ex(fromPlayer, x, y, vx, vy, dmg, 0, 0);
}

/* Store hostile fire permissions at launch. Terran projectiles can hit aliens,
 * while alien rockets pass through allies. */
Bullet *bullet_spawn_ex(u8 fromPlayer, s16 x, s16 y, s16 vx, s16 vy, s16 dmg,
                        u8 kind, u8 hitPlayer)
{
    for (u8 i = 0; i < MAX_BULLETS; i++)
    {
        Bullet *b = &G.bullets[i];
        if (b->active)
            continue;
        if (i>=bulletEnd) bulletEnd=i+1;
        b->active = true;
        b->fromPlayer = fromPlayer;
        b->x = x * 16;
        b->y = y * 16;
        b->vx = vx;
        b->vy = vy;
        b->dmg = dmg;
        b->kind = kind;
        b->hitPlayer = hitPlayer;
        b->hitMask = 0;
        b->plug = 0;
        b->weaponBase=0;
        b->shotFrame=0;
        if (fromPlayer && kind!=12)
        {
            /* Cluster bombs use raw damage and their own scatter speed. */
            b->plug = G.wplug[G.weapon];
            if (b->plug & 16)
            {
                /* AS3 speedMult(): 1 + pct/100 */
                s16 sm = 100 + G.wspd[G.weapon];
                b->vx = (s16)((s32)b->vx * sm / 100);
                b->vy = (s16)((s32)b->vy * sm / 100);
            }
        }
        /* turret/rocket bolts fly until they hit something in the
         * original (no range limit) - life is a safety net: 150 ticks
         * gives the hulk bolt 300px, the spider rocket 525px and the
         * grunt rocket 600px of flight */
        /* kind 6 = RunnerGrenade (CCG / SpiderSpit lob): flies OVER
         * walls and cover (collidesWithWalls=false), 150-tick fuse (the
         * life safety net above is exactly GrenadeBase's fuse), then
         * lands: hitPlayer=1 (CCG effect=1) splashes for its damage via
         * spider_explode, hitPlayer=0 (SS effect=0) delivers a Critter
         * (critter_deliver). Frames spin over the fuse like
         * GrenadeBase.setFrame(ticks*len/150). */
        b->life = kind==6 ? 30 : kind ? 150 : 90;
        /* kind 6 with hitPlayer=2 = the released BullBatBomb falling
         * bomb: 70-tick fuse (AS3 fallTime), 16-frame fall sheet,
         * no mid-flight player contact (collisionWidth 0 in the
         * original); landing splashes via spider_explode like CCG's
         * kind-6 hitPlayer=1 grenade. */
        if (kind == 6 && hitPlayer == 2)
            b->life = 14;
        if (fromPlayer && checks_enemies(kind)) contactShots++;
        if (kind==12) { missiles++; return b; }
        if (kind==10)
        {
            u8 dir=facing8(b->vx,b->vy);
            u16 pose=(dir&1) ? 1 : (dir&2) ? 0 : 2;
            u16 tile=SHOT_END-69+12*G.weaponLvl[6+10*G.firingCopy]+4*pose;
            b->missileAttr=TILE_ATTR_FULL(PAL0,TRUE,b->vy<0,b->vx<0,tile);
            missiles++;
            return b;
        }
        if (!kind || kind==13)
        {
            if (kind) b->shotFrame=facing8(b->vx,b->vy);
            else b->shotFrame=fromPlayer ? 0 : 9+facing8(vx,vy);
            simpleShots++;
            if (!fromPlayer) fx_muzzle(x,y,vx,vy,false,0);
            return b;
        }
        /* kind 5 = Rancor's BigTurretBullet (hulk-based, damage x4 in
         * the original; the port fires 20/27 straight at the player):
         * tall narrow bolt sprite, no splash, no enemy scan (kind 5
         * falls through both gates), hits the player via hitPlayer. */
        const SpriteDefinition *sd =
            fromPlayer ? ((kind == 7) ? &spr_laserbolt
                                      : (kind == 8) ? &spr_pulse
                                      : (kind == 11 || kind == 15) ? &spr_cgren
                                      : (kind == 14) ? &spr_laserbolt
                                      : &spr_bullet)
                       : (kind == 1) ? &spr_hulkbolt
                       : (kind == 5) ? &spr_bigbolt
                       : (kind == 6 && hitPlayer == 2) ? &spr_batbomb
                       : (kind == 6) ? &spr_grenade
                       : (kind >= 2) ? &spr_spidershot
                                     : &spr_ebullet;
        /* A retired slot already owns VRAM and a depth-sorted sprite. */
        if (b->spr && b->spr->definition==sd)
            room_position(b->spr,x-sd->w/2,y-sd->h/2);
        else
        {
            if (b->spr) SPR_releaseSprite(b->spr);
            b->spr=room_sprite(sd,x-sd->w/2,y-sd->h/2,TILE_ATTR(PAL0,TRUE,FALSE,FALSE));
            if (!b->spr)
            {
                b->active=false;
                if (fromPlayer && checks_enemies(kind)) contactShots--;
                return NULL;
            }
            SPR_setDepth(b->spr,5);
        }
        SPR_setVisibility(b->spr, VISIBLE);
        if (fromPlayer && (kind==7 || kind==14))
        {
            longShots++;
            b->boltX=vx; b->boltY=vy;
            sprite_frame(b->spr,laser_pose(b->vx,b->vy));
        }
        else if (fromPlayer && kind==8)
            sprite_frame(b->spr,facing8(b->vx,b->vy));
        if (!fromPlayer && kind != 6) fx_muzzle(x,y,vx,vy,false,0);
        if (fromPlayer && (kind==11 || kind==15))
        {
            u8 slot=kind==11 ? 7 : 1;
            u8 dir=facing8(b->vx,b->vy);
            u8 pose=(dir&1) ? 1 : (dir&2) ? 0 : 2;
            SPR_setHFlip(b->spr,b->vx<0);
            SPR_setVFlip(b->spr,b->vy<0);
            sprite_frame(b->spr,3*G.weaponLvl[slot+10*G.firingCopy]+pose);
        }
        return b;
    }
    return NULL;
}

/* AS3 WeaponPlugin hitEnemy hooks (bullet contact only - splash
 * does not trigger them): Freeze stuns once per enemy (frozen =
 * 100); Knockback pushes pushable enemies 10 orig px (~3 port px)
 * perpendicular to the bullet (AS3 cos/sin(rot+90) * -10 = the
 * (vy, -vx) perpendicular). AS3 canBeFrozen false: BigTurret +
 * GunFighterBase (not mapped in the port); vents are scenery,
 * never frozen. Fixed structures use the same pushability rules as blasts. */
static void w_plug_hit(const Bullet *b, Enemy *en)
{
    if (!en->active || en->cls==E_VENT) return;
    if (b->plug & 8)
    {
        if (!en->wasFrozen)
        {
            if (en->stunT<100) en->stunT=100;
            en->wasFrozen = 1;
        }
    }
    if ((b->plug & 4) && blast_pushable(en->cls))
    {
        s16 l = sqrt_i((s32)b->vx * b->vx + (s32)b->vy * b->vy);
        if (l)
        {
            checkBins=false;
            en->x = (s16)(en->x + (s32)b->vy * 48 / l);
            en->y = (s16)(en->y - (s32)b->vx * 48 / l);
        }
    }
}

/* Short shots need 14 px of clearance. Laser tips need 20 px.
 * Pick a cell wider than the diameter so at most four bins are touched.
 * Wrapped edges can add candidates, which the exact test rejects.
 * Insert ascending slots to preserve priority for overlapping targets. */
static u8 firstTarget[64];
static bool wideBins;
static u8 targets[64][MAX_ENEMIES];

static inline u16 target_bin(s16 x,s16 y)
{
    if (wideBins) return (((u16)y>>7)&56) | (((u16)x>>10)&7);
    return (((u16)y>>6)&56) | (((u16)x>>9)&7);
}

static inline void link_target(u16 bin,u16 slot)
{
    targets[bin][firstTarget[bin]++]=slot;
}

static void index_targets(void)
{
    memset(firstTarget,0,sizeof firstTarget);
    /* Latch the grid size. The final long bolt can expire mid-step. */
    wideBins=longShots!=0;
    s16 margin=wideBins ? 320 : 224;
    const Enemy *e=G.enemies;
    for (u16 i=0;i<MAX_ENEMIES;i++,e++)
    {
        if (!e->active) continue;
        u16 a=target_bin(e->x-margin,e->y-margin);
        u16 b=target_bin(e->x+margin,e->y+margin);
        link_target(a,i);
        if (a==b) continue;
        link_target(b,i);
        if (((a^b)&7) && ((a^b)&56))
        {
            link_target((a&56)|(b&7),i);
            link_target((b&56)|(a&7),i);
        }
    }
}

/* PC WeaponBase.boxDamage is independent of player level and crits.
 * 0 is a standard pellet for both factions. */
static inline u8 box_damage(u8 kind)
{
    static const u8 box[]={1,1,2,3,2,4,1,5,4,5,5,5,5,4,5,10};
    return box[kind];
}

/* Extend contact along the sprite only. The 22 px lasers add 9 px
 * at each end, the 14 px poses add 4. Round shots keep center contact. */
static bool bolt_contact(Bullet *b,s16 dx,s16 dy)
{
    if ((u16)(dx+320)>640 || (u16)(dy+320)>640) return false;
    if ((s32)dx*dx+(s32)dy*dy<160*160) return true;
    s16 sx,sy;
    if (b->kind==14 || b->kind==7)
    {
        sx=b->boltX; sy=b->boltY;
        sx+=sx/2; sy+=sy/2;
    }
    else
    {
        if ((u16)(dx+224)>448 || (u16)(dy+224)>448) return false;
        s16 ax=abs(b->vx),ay=abs(b->vy);
        sx=ax>2*ay ? 64 : ay>2*ax ? 0 : 45;
        sy=ay>2*ax ? 64 : ax>2*ay ? 0 : 45;
        if (b->vx<0) sx=-sx;
        if (b->vy<0) sy=-sy;
    }
    if ((s32)dx*sx+(s32)dy*sy<0)
    {
        if (b->life==149) return false; /* trail behind the muzzle */
        sx=-sx; sy=-sy;
    }
    dx-=sx; dy-=sy;
    if ((s32)dx*dx+(s32)dy*dy>=160*160) return false;
    for (u16 i=1;i<=2;i++)
    {
        u16 col=(u16)(((b->x+sx*(s16)i/2)>>4)-ROOM_OX)>>4;
        u16 row=(u16)(((b->y+sy*(s16)i/2)>>4)-ROOM_OY)>>4;
        if (col>=GRID_W || row>=GRID_H) return false;
        u16 c=row*GRID_W+col;
        if (G.coverHp[c] || (G.propFrm[c] && G.propHp[c])) return false;
    }
    /* Manual Laser detonates at contact. Its splash must include the
     * enemy struck by the tip, even when the center is 18 px away. */
    if (b->kind==7) { b->x+=sx; b->y+=sy; }
    return true;
}

static inline void projectile_hit(Enemy *target,const Bullet *b)
{
    if (b->weaponBase)
        enemy_damage(target,pc_damage(b->weaponBase,G.level,G.episode));
    else weapon_hit(target,b->dmg); /* companion */
}

/* LaserBulletBase strikes once at the endpoint. ClusterBomb.kill
 * uses raw weapon damage in a 60 PC pixel radius, even late in a run. */
static void area_hit(Bullet *b)
{
    s16 x=b->x/16,y=b->y/16;
    bool laser=b->kind==7;
    if (!laser && (tile_at(x,y)<0 || tile_at(x,y)==255)) return;
    s16 radius=laser ? 15 : 18;
    if (laser) fx_spark(x,y,true);
    else fx_burst(x,y);
    checkBins=false;
    for (u8 i=0;i<MAX_ENEMIES;i++)
    {
        Enemy *e=&G.enemies[i];
        if (!e->active || e->cls==E_VENT) continue;
        if ((e->cls==E_GOOTURRET || e->cls==E_GOOTURRETSPAWN) &&
            (e->vx<50 || e->vx>200)) continue;
        s16 dx=e->x/16-x,dy=e->y/16-y;
        if ((s32)dx*dx+(s32)dy*dy>=radius*radius) continue;
        if (laser) { projectile_hit(e,b); w_plug_hit(b,e); }
        else enemy_damage(e,b->dmg);
    }
    s16 col=(x-ROOM_OX)/16,row=(y-ROOM_OY)/16;
    for (s16 j=row-1;j<=row+1;j++)
        for (s16 i=col-1;i<=col+1;i++)
        {
            if ((u16)i>=GRID_W || (u16)j>=GRID_H || !G.propFrm[j*GRID_W+i]) continue;
            s16 px=ROOM_OX+16*i+8,py=ROOM_OY+16*j+8,dx=px-x,dy=py-y;
            if (dx*dx+dy*dy<radius*radius) prop_damage(px,py,5,b->vx,b->vy);
        }
}

static void advance_bullets(u16 player,u16 enemies)
{
    for (Bullet *b=G.bullets;b<G.bullets+bulletEnd;b++)
    {
        if (!b->active || !(b->fromPlayer ? player : enemies))
            continue;

        /* Round shots and plasma have no animation, delayed launch, wall
         * bypass or detonation. Keep their contact order unchanged. */
        if (!b->kind || b->kind==13)
        {
            b->x+=b->vx;
            b->y+=b->vy;
            if (!--b->life) { retire_bullet(b); continue; }
            goto check_world;
        }
        if (b->kind==10 && b->shotFrame)
        {
            b->shotFrame--;
            continue;
        }
        b->x += b->vx;
        b->y += b->vy;
        if (b->kind == 6 && b->hitPlayer == 2)
            sprite_frame(b->spr, (u8)((14 - b->life) * 16 / 14));
        else if (b->kind == 6)
            sprite_frame(b->spr, (u8)((30 - b->life) * 4 / 30));
        if (--b->life == 0)
        {
            retire_bullet(b);
            if (b->kind == 6)
                grenade_landed(b); /* hitPlayer 1/2 -> spider_explode */
            else if (b->kind == 11)
                cluster_split(b);
            else if (b->kind==12 || (b->kind==7 && b->hitPlayer))
                area_hit(b);
            else if ((b->kind == 2 || b->kind == 4) && spider_explode(b))
                return;
            continue;
        }
        /* Set only the final displayed position on catch-up steps. */
        if (b->kind && b->kind!=10 && b->kind!=12 && b->kind!=13 && (b->fromPlayer ? player : enemies) == 1)
        {
            const SpriteDefinition *sd=b->spr->definition;
            room_position(b->spr,(b->x>>4)-(sd->w>>1),(b->y>>4)-(sd->h>>1));
        }
        if (b->kind == 6 || b->kind == 9 || b->kind == 11 || b->kind==12 || (b->kind==7 && b->hitPlayer))
            continue; /* flies over walls and cover (GrenadeBase /
                        * BullBatBombObject collisionWidth 0; kind 9
                        * = AS3 ChargeLaserBullet
                        * collidesWithWalls=false) */

check_world: ;
        /* Share one cell lookup across the three collision layers.
         * Keep tile_at's truncation at the upper and left edges. */
        s16 x=b->x>>4,y=b->y>>4;
        u16 col=(b->x>>8)-ROOM_OX/TILE,row=(b->y>>8)-ROOM_OY/TILE;
        bool inside=col<GRID_W && row<GRID_H;
        u16 cell=row*GRID_W+col;
        if ((!inside || G.coverHp[cell]) && cover_damage(x,y,box_damage(b->kind)))
        {
            fx_spark(b->x/16,b->y/16,false);
            retire_bullet(b);
            if (b->kind==10 || b->kind==15) fx_burst(x,y);
            if ((b->kind == 2 || b->kind == 4) && spider_explode(b))
                return;
            continue;
        }

        /* FloorProp cells stop bullets; damage / barrel push */
        if ((rollingProps || (inside && G.propFrm[cell])) && prop_damage(x,y,box_damage(b->kind),b->vx,b->vy))
        {
            if (rollingProps || (inside && !G.propFrm[cell])) checkBins=false;
            fx_spark(b->x/16,b->y/16,false);
            retire_bullet(b);
            if (b->kind==10 || b->kind==15) fx_burst(x,y);
            continue;
        }

        /* Fire crosses gaps in the deck. Cover and props were tested above. */
        if (!inside && tile_at(x,y)<0)
        {
            fx_spark(b->x/16,b->y/16,false);
            sfx_play(SFX_WALL);
            if (b->kind == 13 && !(b->hitMask & 1))
            {
                /* AS3 PulseShotgunBullet bounceCount = 1: reflect
                 * once off the wall (x axis first, then y); the
                 * bounce count rides in hitMask (unused for player
                 * bullets). Cover still stops pellets. Reflect test:
                 * an axis is blocked when the tile would be solid
                 * with ONLY that axis's motion (testing x+vx would
                 * always be inside the wall - probe lesson). */
                s16 ox = b->vx, oy = b->vy;
                b->hitMask |= 1;
                if (tile_at(b->x / 16, (b->y - oy) / 16) < 0)
                    b->vx = -ox;
                if (tile_at((b->x - ox) / 16, b->y / 16) < 0)
                    b->vy = -oy;
                b->shotFrame=facing8(b->vx,b->vy);
                continue;
            }
            retire_bullet(b);
            if (b->kind==10 || b->kind==15) fx_burst(x,y);
            if ((b->kind == 2 || b->kind == 4) && spider_explode(b))
                return;
            continue;
        }

        if (b->fromPlayer)
        {
            u16 reach=!b->kind ? 159 : (b->kind==14 || b->kind==7) ? 320 : 224;
            u16 bin=target_bin(b->x,b->y);
            u16 node=0;
            for (u16 e=0;e<MAX_ENEMIES;e++)
            {
                if (checkBins)
                {
                    if (node>=firstTarget[bin]) break;
                    e=targets[bin][node++];
                }
                Enemy *en=&G.enemies[e];
                if ((u16)(en->x-b->x+reach)>2*reach || (u16)(en->y-b->y+reach)>2*reach || !en->active || en->cls == E_VENT)
                    continue; /* vents are unshootable scenery (no health) */
                if ((en->cls == E_GOOTURRET || en->cls == E_GOOTURRETSPAWN) &&
                    (en->vx < 50 || en->vx > 200))
                    continue; /* buried snake turret: collision width 0 */
                s16 dx = en->x - b->x, dy = en->y - b->y;
                if (b->kind ? bolt_contact(b,dx,dy) : (s32)dx*dx+(s32)dy*dy < 160*160)
                {
                    bool pierce=b->kind!=7 && (b->plug & 1)!=0;
                    if (pierce)
                    {
                        u32 bit = (b->kind == 13) ? ((u32)1 << (e + 1))
                                                  : ((u32)1 << e);
                        if (b->hitMask & bit)
                            continue;
                        b->hitMask |= bit;
                        sfx_play(SFX_EHIT);
                        projectile_hit(en,b);
                        w_plug_hit(b, en);
                        continue;
                    }
                    sfx_play(SFX_EHIT);
                    if (b->kind==7) { area_hit(b); retire_bullet(b); break; }
                    projectile_hit(en,b);
                    w_plug_hit(b, en);
                    if (b->kind==10 || b->kind==15) fx_burst(x,y);
                    retire_bullet(b);
                    break;
                }
            }
        }
        else
        {
            if (b->kind == 1 || b->kind == 2)
            {
                /* Terran bolt (kinds 1/2 only - the alien rockets 3/4
                 * pass through other aliens by faction): hits enemies
                 * like a player bullet would, except other Terran
                 * turrets (AS3 BulletBase: a TerranTurretBase source
                 * skips TerranTurretBase objects - faction pass-through)
                 * and buried classes */
                bool hit = false;
                for (u8 e = 0; e < MAX_ENEMIES; e++)
                {
                    Enemy *en = &G.enemies[e];
                    if ((u16)(en->x-b->x+159)>318 || !en->active || en->cls == E_VENT ||
                        en->cls == E_FLOORGUN || en->cls == E_SCREAMERTURRET)
                        continue;
                    if ((en->cls == E_GOOTURRET ||
                         en->cls == E_GOOTURRETSPAWN) &&
                        (en->vx < 50 || en->vx > 200))
                        continue; /* buried snake turret */
                    s16 dx = en->x - b->x, dy = en->y - b->y;
                    if ((s32)dx * dx + (s32)dy * dy < 10 * 16 * 10 * 16)
                    {
                        sfx_play(SFX_EHIT);
                        enemy_damage(en, b->dmg);
                        hit = true;
                        break;
                    }
                }
                if (hit)
                {
                    retire_bullet(b);
                    if ((b->kind == 2 || b->kind == 4) && spider_explode(b))
                        return;
                    continue;
                }
            }
            if ((b->kind == 0 || b->hitPlayer) &&
                !(b->kind == 6 && b->hitPlayer == 2))
            { /* the falling-bomb variant: collisionWidth 0 - no
                 * mid-flight contact */
                s16 dx = G.px * 16 - b->x, dy = G.py * 16 - b->y;
                if ((u16)(dx+127)<255 && (u16)(dy+127)<255 && (s32)dx*dx+(s32)dy*dy < 128*128)
                {
                    retire_bullet(b);
                    if (player_hit(b->dmg, b->x / 16, b->y / 16))
                        return;
                    if ((b->kind == 2 || b->kind == 4) && spider_explode(b))
                        return;
                }
            }
        }

    }

}

void bullets_update(u16 steps,u16 hostile)
{
    checkBins=steps && contactShots>=4;
    if (checkBins) index_targets();
    for (u16 i=0;(i<steps || i<hostile) && !G.died;i++)
    {
        advance_bullets(i<steps ? steps-i : 0,i<hostile ? hostile-i : 0);
        if (i<hostile && gooEnd) goo_update();
        while (bulletEnd && !G.bullets[bulletEnd-1].active) bulletEnd--;
        while (gooEnd && !G.goo[gooEnd-1].active) gooEnd--;
    }
}

/* SpiderShot.kill(): doSplashDamage(100, 1, false, true, canHitPlayer) -
 * radius 100 ORIG px (~32 port px); param3=false: NO enemy damage or stun;
 * FloorProps within radius take a chip (skipped - cover already stops
 * the bolt); the player, if the shot was fired while the level was
 * angry, takes damage() * (1 + episode/6) with NO distance falloff
 * (splashFalloff only scales knockback, which the port lacks). Returns
 * true if the player died. */
static void grenade_landed(Bullet *b)
{
    if (b->hitPlayer)
        spider_explode(b); /* CCG effect=1: doSplashDamage(100,...) */
    else
        critter_deliver(b->x, b->y); /* SS effect=0 (1/16 px units) */
}

static bool spider_explode(Bullet *b)
{
    fx_burst(b->x/16,b->y/16);
    if (!b->hitPlayer)
        return false;
    s16 dx = G.px * 16 - b->x, dy = G.py * 16 - b->y;
    /* AS3 radius is 100 ORIG px; a port tile is 16 px against the
     * original's 52 px cells (orig_to_px), so 100 orig px ~ 31 port px.
     * Squared distance compares in 1/16 px units -> (32*16)^2. */
    if ((s32)dx * dx + (s32)dy * dy >= (s32)(32 * 16) * (32 * 16))
        return false;
    s16 sd = (s16)(b->dmg + (s32)b->dmg * G.episode / 6);
    return player_hit(sd, b->x / 16, b->y / 16);
}

/* Low-level single-goo spawner. dmg > 0 hurts the player on mid-flight
 * contact and the goo consumes itself (AS3 GooBullet is an EnemyBulletBase
 * with canHitPlayer = true by default); landed pools stay harmless
 * (deviation - the original's collision dispatch on stationary objects is
 * ambiguous, harmless pools are the safer reading). */
void goo_shot(s16 x, s16 y, s16 vx, s16 vy, s16 dmg, u8 landTicks,
              u8 startFrame)
{
    for (u8 i = 0; i < MAX_GOO; i++)
    {
        Goo *g = &G.goo[i];
        if (g->active)
            continue;
        if (i>=gooEnd) gooEnd=i+1;
        g->active = true;
        g->x = x;
        g->y = y;
        g->vx = vx;
        g->vy = vy;
        g->dmg = dmg;
        g->ticks = 0;
        g->landedT = 0;
        g->landTicks = landTicks;
        g->startFrame = startFrame;
        g->state = 0;
        if (g->spr) SPR_releaseSprite(g->spr);
        g->spr = room_sprite(&spr_goo, x / 16 - 12, y / 16 - 20,
                               TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        SPR_setVisibility(g->spr, VISIBLE);
        return;
    }
}

/* AS3 NestSwarm.kill(): release 4 GooBullets at the death position -
 * 8-step heading fan, speed 1.5-3.25 px/f (original 1.5-3.5), lands after
 * landingTicks = 10+rand*20, HURTING the player mid-flight (dmg passed by
 * the caller, 8+6*toughness per the enemy-bullet convention). The
 * original's landing splatter SFX has no port equivalent (sfx.h has no
 * splat id) - documented deviation. */
void goo_burst(s16 x, s16 y, s16 dmg)
{
    static const s16 DX8[8] = {16, 11, 0, -11, -16, -11, 0, 11};
    static const s16 DY8[8] = {0, 11, 16, 11, 0, -11, -16, -11};
    for (u8 k = 0; k < 4; k++)
    {
        s32 seed = G.tick * 37 + (s32)k * 91 + (s32)(x & 15) * 7 +
                  (s32)(y & 15) * 11;
        u8 d = (u8)((seed >> 3) & 7);
        s16 spd = (s16)(24 + ((seed >> 4) & 7) * 4);
        goo_shot(x, y, (s16)(DX8[d] * spd / 16), (s16)(DY8[d] * spd / 16),
                 dmg, (u8)(10 + (seed >> 8) % 21), (u8)((seed >> 5) & 3));
    }
}

/* Goo lifecycle (AS3 GooBullet._update): fly startFrame->10 over
 * landingTicks, splat frames 10..19, pool ping-pong 20..29 (the
 * original's frame 30 is out of its own 30-image set - clamped),
 * expire at landed > 330. The original also shrinks the pool past
 * landed 300 (baseScale -= 1/30 per tick); SGDK sprites cannot scale,
 * so the goo simply expires. Walls stop flight (same rule as bullets). */
static void goo_update(void)
{
    for (u16 i=0;i<gooEnd;i++)
    {
        Goo *g = &G.goo[i];
        if (!g->active)
            continue;
        u8 frame;
        if (!g->state)
        {
            g->ticks+=5;
            if (g->ticks > g->landTicks)
            {
                g->state = 1;
                g->landedT = 0;
            }
            else
            {
                s16 nx = (s16)(g->x + g->vx);
                s16 ny = (s16)(g->y + g->vy);
                if (tile_passable(nx / 16, ny / 16))
                {
                    g->x = nx;
                    g->y = ny;
                }
                else
                {
                    g->state = 1; /* splat against the wall */
                    g->landedT = 0;
                }
            }
            if (g->dmg)
            {
                /* hurting goo consumes itself on player contact (AS3
                 * EnemyBulletBase.handlePlayerCollision: kill() unless
                 * shielded; the port lets player_hit own that logic) */
                s16 dxp = G.px * 16 - g->x, dyp = G.py * 16 - g->y;
                if ((s32)dxp * dxp + (s32)dyp * dyp < 8 * 16 * 8 * 16)
                {
                    g->active = false;
                    SPR_setVisibility(g->spr, HIDDEN);
                    /* AS3 GooBullet hit: constricted = 100 (the goo
                     * sticks; movement damping 0.85 -> 0.7). AS3
                     * sets it in handleHit before any reduction -
                     * the medkit death-save still constricts; the
                     * invuln shield blocks it (player_hit returns
                     * true only on death, so the shield check up
                     * front distinguishes a blocked hit) */
                    if (!G.invShield)
                        G.constrictT = 100;
                    if (player_hit(g->dmg, g->x / 16, g->y / 16))
                        return;
                    continue;
                }
            }
            frame = (u8)(g->startFrame +
                         (s16)((10 - g->startFrame) * (s32)g->ticks /
                               (s32)g->landTicks));
            if (frame > 10)
                frame = 10;
        }
        else
        {
            g->landedT+=5;
            if (g->landedT > 330)
            {
                g->active = false;
                SPR_setVisibility(g->spr, HIDDEN);
                continue;
            }
            if (g->landedT < 60)
                frame = (u8)(10 + g->landedT / 6);
            else
            {
                u8 p = (u8)(((g->landedT - 60) / 5) % 20);
                if (p > 9)
                    p = (u8)(19 - p);
                frame = (u8)(20 + p);
            }
        }
        sprite_frame(g->spr, frame);
        room_position(g->spr, g->x / 16 - 12, g->y / 16 - 20);
    }
}