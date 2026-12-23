/* RoboKill 2 Genesis port - enemies */
#include "shared_tiles.h"
#include "game.h"
#include "combat_fx.h"

static void brute_prop_scan(Enemy *e, s16 dist);
static void brute_prop(Enemy *e, s16 dist);
#include "res_game.h"
#include "enemies.h"
#include "bullets.h"
#include "sfx.h"
#include "pickups.h"

/* fwd decls: the interactive spawn pass precedes the definitions */
static void pad_spawn(s16 x, s16 y, u8 disabled);
static void lift_spawn(s16 x, s16 y, bool floorLift);

static void egg_hatch(Enemy *e);
static void swarm_wander(Enemy *e);

/* class-name -> implemented enemy type */
static u8 map_class(const char *name)
{
    if (strcmp(name, "Grunt") == 0)
        return E_GRUNT;
    if (strcmp(name, "ShootingGrunt") == 0)
        return E_SHOOTINGGRUNT;
    if (strcmp(name, "RocketGrunt") == 0)
        return E_ROCKETGRUNT;
    if (strcmp(name, "Swarm") == 0 || strcmp(name, "Critter") == 0 ||
        strcmp(name, "Maggot") == 0)
        return E_SWARM;
    if (strcmp(name, "Trooper") == 0)
        return E_TROOPER;
    if (strcmp(name, "TrooperJet") == 0)
        return E_TROOPERJET;
    if (strcmp(name, "HoverTrooper") == 0)
        return E_HOVERTROOPER;
    if (strcmp(name, "TrooperCommander") == 0)
        return E_TROOPERCOMMANDER;
    if (strcmp(name, "LargeCritter") == 0)
        return E_LARGECRITTER;
    if (strcmp(name, "Spider") == 0)
        return E_SPIDER;
    if (strcmp(name, "Rancor") == 0)
        return E_RANCOR;
    if (strcmp(name, "GruntRider") == 0)
        return E_GRUNTRIDER;
    if (strcmp(name, "GruntRiderArmed") == 0)
        return E_GRUNTRIDERARMED;
    if (strcmp(name, "Wasp") == 0)
        return E_WASP;
    if (strcmp(name, "BFG") == 0)
        return E_BFG;
    if (strcmp(name, "CritterClusterGrenade") == 0)
        return E_CRITTERCLUSTERGRENADE;
    if (strcmp(name, "SpiderSpit") == 0)
        return E_SPIDERSPIT;
    if (strcmp(name, "BullBatBomb") == 0)
        return E_BULLBOMB;
    if (strcmp(name, "Brute") == 0)
        return E_BRUTE;
    if (strcmp(name, "RocketBrute") == 0)
        return E_ROCKETBRUTE;
    if (strcmp(name, "MinigunBrute") == 0)
        return E_MINIGUNBRUTE;
    if (strcmp(name, "Nest") == 0)
        return E_NEST;
    if (strcmp(name, "Spawn") == 0)
        return E_SPAWN;
    if (strcmp(name, "BigSpiderGunner") == 0)
        return E_BIGSPIDER;
    if (strcmp(name, "BatNest") == 0)
        return E_BATNEST;
    if (strcmp(name, "Bomber") == 0)
        return E_BOMBER;
    if (strcmp(name, "BomberSmall") == 0)
        return E_BOMBERSMALL;
    if (strcmp(name, "Bull") == 0)
        return E_BULL;
    if (strcmp(name, "BullBat") == 0)
        return E_BULLBAT;
    if (strcmp(name, "BullGunner") == 0)
        return E_BULLGUNNER;
    if (strcmp(name, "HoverSwarm") == 0)
        return E_HOVERSWARM;
    if (strcmp(name, "Egg") == 0)
        return E_EGG;
    if (strcmp(name, "CritterJump") == 0)
        return E_CRITTERJUMP;
    if (strcmp(name, "Vent") == 0)
        return E_VENT;
    if (strcmp(name, "NestSwarm") == 0)
        return E_NESTSWARM;
    if (strcmp(name, "MountableTurret") == 0)
        return E_MOUNTTURRET;
    if (strcmp(name, "GooTurret") == 0)
        return E_GOOTURRET;
    if (strcmp(name, "GooTurretSpawn") == 0)
        return E_GOOTURRETSPAWN;
    if (strcmp(name, "FloorGun") == 0)
        return E_FLOORGUN;
    if (strcmp(name, "ScreamerTurret") == 0)
        return E_SCREAMERTURRET;
    return E_NONE;
}

static s16 enemy_hp(u8 cls, u8 t) /* s16: Bull/BullGunner/BigSpider/Spawn
                                   * formulas exceed u8 and silently wrapped */
{
    switch (cls)
    {
    case E_GRUNT: return 5 + 22 * t;
    case E_SHOOTINGGRUNT:
    case E_ROCKETGRUNT: return 12 + 120 * t; /* RocketGrunt: ShootingGrunt
     * base multipliers only (its ctor adds none) */
    case E_SWARM: return 5 + 12 * t;
    case E_LARGECRITTER: return 40 + 96 * t; /* Swarm x8/x8 */
    case E_TROOPER: return 10 + 40 * t;
    case E_TROOPERJET: return 50 + 200 * t; /* Trooper x5/x5 */
    case E_HOVERTROOPER: return 400; /* x80 of 5+40t WOULD be 400+3200t,
     * but HoverTrooper has NO EnemyLeveling entry -> getLevelInformation
     * falls back to toughness 0: flat 400 in the original */
    case E_TROOPERCOMMANDER: return 100 + 400 * t; /* Trooper x10/x10 */
    case E_SPIDER: return 10 + 80 * t; /* SpiderBase x2/x2 */
    /* AS3 Rancor: baseHealth *= 800 -> 4000; NO EnemyLeveling entry
     * (getLevelInformation falls back to t=0) -> flat, and extraHealth
     * * 0. The port's compressed blaster damage makes this a long
     * fight by design (original weapon scale ~4x higher). */
    case E_RANCOR: return 4000;
    case E_GRUNTRIDER: return 50 + 400 * t; /* AS3: baseHealth x10 /
     * extraHealth x10 of the 5/40 defaults; pushLevels [[8,1],[11,2]]
     * ~ the port global-t convention (same entry as TrooperCommander) */
    case E_GRUNTRIDERARMED: return 500 + 400 * t; /* baseHealth x10
     * again in its ctor (extraHealth stays 400) */
    case E_GRUNTRIDERCANNON: return 100; /* setupDifficulty(0): flat */
    case E_BFG: return 800; /* AS3: baseHealth 5 x4 (TurretBase) x40 =
     * 800; extraHealth x40 = 1600 but NO pushLevels entry -> t=0 -> flat */
    case E_CRITTERCLUSTERGRENADE: return 40; /* BigSpiderBase ctor x8/x9
     * of the 5/40 defaults; NO pushLevels entry -> t=0 -> flat 40 */
    case E_SPIDERSPIT: return 40 + 360 * (G.episode >= 10 ? 2
                         : (G.episode >= 8 ? 1 : 0)); /* pushLevels
     * [[8,1,1],[9,1],[10,2,1],[11,2]]: getLevelInformation returns
     * entry[1] of the last entry with entry[0] <= episode -> 0/1/2 */
    case E_BULLBOMB: return 25 + 40 * t; /* BullBatBomb: no ctor health
     * multipliers, NO pushLevels entry (flat 5 in the original); the
     * port mirrors its E_BULLBAT family scaling */
    case E_WASP: return 10 + 24 * t; /* AS3: HoverSwarmBase (25/200) x0.4
     * -> 10/80; NO pushLevels entry; the port scales its port-side
     * HoverSwarm 25+60t by the same 0.4 */
    case E_BRUTE:
    case E_ROCKETBRUTE: return 40 + 60 * t; /* RocketBrute ctor adds no
     * health multipliers (AS3) */
    case E_MINIGUNBRUTE: return 400 + 360 * t; /* AS3: baseHealth 5 x5
     * (Brute) x10 = 250, extraHealth 40 x1 x6 = 240 -> 250+240t absolute;
     * the port's grounded Brute 40+60t scaled by the same x10/x6 */
    case E_NEST: return 40 + 40 * t;
    case E_SPAWN: return 25 + 140 * t;
    case E_BIGSPIDER: return 80 + 240 * t;
    case E_BATNEST: return 150 + 40 * t;
    case E_BOMBER: return 45 + 40 * t;
    case E_BOMBERSMALL: return 25 + 20 * t;
    case E_BULL: return 150 + 800 * t;
    case E_BULLBAT: return 25 + 40 * t;
    case E_BULLGUNNER: return 1500 + 400 * t;
    case E_HOVERSWARM: return 25 + 60 * t;
    case E_EGG: return 5 + 40 * t; /* EnemyBase defaults: 5 + 40*t */
    case E_CRITTERJUMP: return 50 + 72 * t; /* Critter x10 base, x6 extra */
    case E_VENT: return 9999; /* scenery: never damaged; dummy pool */
    case E_NESTSWARM: return 35 + 12 * t; /* SwarmBase extra x0.3, base x7 */
    case E_MOUNTTURRET: return 50 + 160 * t; /* TurretBase x4, Mountable x2.5 base / x4 extra */
    case E_GOOTURRET: return 80 + 40 * t; /* EnemyBase base x16, extra stays */
    case E_GOOTURRETSPAWN: return 80 + 40 * t; /* inherits GooTurret */
    case E_FLOORGUN: return 100 + 40 * t; /* TerranTurretBase: baseHealth x20 */
    case E_SCREAMERTURRET: return 2000 + 40 * t; /* x20 again in its ctor */
    }
    return 0;
}

static s16 enemy_xp(u8 cls, u8 t)
{
    if (cls == E_HOVERSWARM)
        return 30; /* AS3 constant, ignores toughness */
    if (cls == E_BFG)
        return 400; /* AS3 _experience() override, constant */
    if (cls == E_CRITTERCLUSTERGRENADE)
        return 200; /* AS3 _experience() override, constant */
    if (cls == E_SPIDERSPIT)
        return 100; /* AS3 SpiderSpit._experience(), constant */
    if (cls == E_BULLBOMB)
        return 250; /* AS3 BullBatBomb._experience(), constant */
    if (cls == E_WASP)
        return 25; /* AS3 constant (100 only for the isHero ally
                    * variant, which room content never spawns) */
    if (cls == E_CRITTERJUMP)
        return 60; /* AS3 constant */
    if (cls == E_VENT)
        return 0; /* scenery: not an enemy, no XP */
    if (cls == E_NESTSWARM)
        return 70; /* AS3 constant */
    if (cls == E_MOUNTTURRET)
        return 25; /* MountableTurret override (TurretBase default 40) */
    if (cls == E_GOOTURRET)
        return 80; /* AS3 constant */
    if (cls == E_GOOTURRETSPAWN)
        return 200; /* AS3 constant */
    if (cls == E_FLOORGUN || cls == E_SCREAMERTURRET)
        return 0; /* TerranTurretBase._experience(): nothing, ever */
    if (cls == E_HOVERTROOPER)
        return 300; /* constant; no EnemyLeveling entry -> the original's
     * toughness is always 0, so the award is always 300*tm[0] = 300 */
    static const s16 base[] = {0, 10, 20, 5, 50, 80, 30, 30, 40, 100,
        100, 50, 200, 150, 500, 30, 25, 60, 0, 0, 0, 0, 0,
        0, 0, 100, 200, 100, 100, 300, 200, 50, 50, 5000,
        100, 200, 0};
    /* 23/24 Terran (early-returned 0), 25 RocketBrute / 26 MinigunBrute /
     * 27 RocketGrunt, 28 TrooperJet / 29 HoverTrooper (early-returned
     * 300) / 30 TrooperCommander, 31 LargeCritter / 32 Spider
     * (SpiderBase._experience() 50), 33 Rancor _experience() 5000,
     * 34 GruntRider 100 / 35 GruntRiderArmed 200 / 36 GruntRiderCannon
     * 0 (_experience() 0 - the cannons are parts, not foes) */
    static const u8 tm[] = {1, 3, 6};
    return base[cls] * tm[t];
}

static const SpriteDefinition *enemy_sprite(u8 cls)
{
    switch (cls)
    {
    case E_GRUNT: return &spr_grunt;
    case E_SHOOTINGGRUNT: return &spr_shooter;
    case E_SWARM: return &spr_swarm;
    case E_TROOPER: return &spr_trooper;
    case E_BRUTE: return &spr_brute;
    case E_NEST: return &spr_nest;
    case E_SPAWN: return &spr_spawn;
    case E_BIGSPIDER: return &spr_spidergunner;
    case E_BATNEST: return &spr_nest;
    case E_BOMBER: return &spr_bomber;
    case E_BOMBERSMALL: return &spr_bombersmall;
    case E_BULL: return &spr_bull;
    case E_BULLBAT: return &spr_bullbat;
    case E_BULLGUNNER: return &spr_bullgunner;
    case E_HOVERSWARM: return &spr_hoverswarm;
    case E_EGG: return &spr_egg;
    case E_CRITTERJUMP: return &spr_critterjump;
    case E_VENT: return &spr_vent;
    case E_NESTSWARM: return &spr_nestswarm;
    case E_MOUNTTURRET: return &spr_mountturret;
    case E_GOOTURRET: return &spr_gooturret;
    case E_GOOTURRETSPAWN: return &spr_gooturretspawn;
    case E_FLOORGUN: return &spr_floorgun;
    case E_SCREAMERTURRET: return &spr_screamer;
    case E_ROCKETBRUTE: return &spr_rocketbrute;
    case E_MINIGUNBRUTE: return &spr_minibrute;
    case E_ROCKETGRUNT: return &spr_grunt; /* AS3 imageSet = grunt_walk
     * 001-020, i.e. the plain grunt cycle */
    case E_TROOPERJET: return &spr_trooperjet;
    case E_HOVERTROOPER: return &spr_hovertrooper;
    case E_TROOPERCOMMANDER: return &spr_troopercommander;
    case E_LARGECRITTER: return &spr_runnerhero;
    case E_SPIDER: return &spr_carrier;
    case E_RANCOR: return &spr_rancor;
    case E_GRUNTRIDER:
    case E_GRUNTRIDERARMED: return &spr_rider;
    case E_GRUNTRIDERCANNON: return &spr_ridercannon;
    case E_WASP: return &spr_wasp;
    case E_BFG: return &spr_bfg;
    case E_CRITTERCLUSTERGRENADE: return &spr_clusterwalker;
    case E_SPIDERSPIT: return &spr_spitgun;
    case E_BULLBOMB: return &spr_bombbat;
    }
    return &spr_grunt;
}

/* Facing is visual state, separate from the AI fields used for timers,
 * charges and target selection. Screen coordinates, clockwise from up. */
static u8 heading[MAX_ENEMIES];

static inline u8 bearing(s16 x,s16 y,u8 fallback)
{
    return (x|y) ? facing8(x,y) : fallback;
}

static void rider_mount(Enemy *gun,const Enemy *owner)
{
    static const s8 lateral[]={96,68,0,-68,-96,-68,0,68};
    u16 d=heading[gun->owner];
    if (!gun->vx) d=(d+4)&7;
    gun->x=owner->x+lateral[d];
    gun->y=owner->y+lateral[(d+6)&7];
}

/* The older Grunt/Swarm sheets are direction-major. The new sheets
 * interleave headings within each animation pose. */
static u16 entry_pose(Enemy *e)
{
    u16 i=e-G.enemies;
    u16 dir=bearing(G.px*16-e->x,G.py*16-e->y,4);
    heading[i]=dir;
    switch (e->cls)
    {
    case E_NEST: case E_BATNEST: case E_SPAWN: case E_VENT: return 0;
    case E_EGG: return e->state*5;
    case E_GRUNT: case E_SWARM: case E_ROCKETGRUNT: return dir*4;
    case E_GRUNTRIDERARMED:
        e->vx=G.px*16-e->x;
        e->vy=G.py*16-e->y;
        return dir;
    case E_GRUNTRIDERCANNON: return (e->vx&1)*8+heading[e->owner];
    default: return dir;
    }
}

/* Center the artwork on the same point used by collision and targeting. */
static void hpbar_spawn(Enemy *e);

/* The swarm and egg sheets have identical 16x16 geometry in every
 * frame. Only the tile number changes. Keep palette and priority. */
static inline void enemy_pose(Sprite *spr,u16 pose)
{
    if (spr->status & SPR_FLAG_AUTO_TILE_UPLOAD) sprite_frame(spr,pose);
    else
        spr->attribut=(spr->attribut & ~TILE_INDEX_MASK) | ((const u16 *)spr->data)[pose];
}

static Sprite *add_enemy_sprite(Enemy *e)
{
    hpbar_spawn(e);
    const SpriteDefinition *def = enemy_sprite(e->cls);
    s16 x=e->x/16-def->w/2,y=e->y/16-def->h/2;
    Sprite *spr;
    if (sharedReady && (e->cls==E_SWARM || e->cls==E_EGG))
    {
        spr=SPR_addSpriteEx(def,x+PLAY_SHIFT,y,TILE_ATTR(PAL0,TRUE,FALSE,FALSE),0);
        if (spr) spr->data=(u32)(e->cls==E_SWARM ? swarmTiles : eggTiles);
    }
    else spr=room_sprite(def,x,y,TILE_ATTR(PAL0,TRUE,FALSE,FALSE));
    if (spr) enemy_pose(spr,entry_pose(e));
    if (spr) SPR_setDepth(spr,20); /* in front of cargo (50) and bridges (110) */
    return spr;
}

/* Room enemies are constructed before the final safe player landing
 * is known. Set their first displayed directions after relocation. */
void face_room_entry(void)
{
    for (u16 i=0;i<MAX_ENEMIES;i++)
    {
        Enemy *e=&G.enemies[i];
        if (!e->active || !e->spr) continue;
        if (e->cls==E_GRUNTRIDERCANNON)
        {
            rider_mount(e,&G.enemies[e->owner]);
            room_position(e->spr,e->x/16-8,e->y/16-8);
        }
        enemy_pose(e->spr,entry_pose(e));
    }
}

/* Remaining blast displacement, in the same 1/16 px units as Enemy.x.
 * AI velocity/state fields must survive stun unmodified. */
typedef struct { s16 x,y; } Recoil;
static Recoil blastRecoil[MAX_ENEMIES];

void enemies_clear(void)
{
    memset(blastRecoil,0,sizeof(blastRecoil));
    for (u8 i = 0; i < MAX_ENEMIES; i++)
    {
        if (G.enemies[i].spr)
        {
            SPR_releaseSprite(G.enemies[i].spr);
            G.enemies[i].spr = NULL;
        }
        G.enemies[i].active = false;
    }
}

void pads_lifts_clear(void)
{
    for (u8 i = 0; i < MAX_PADS; i++)
    {
        if (G.pads[i].spr)
        {
            SPR_releaseSprite(G.pads[i].spr);
            G.pads[i].spr = NULL;
        }
        G.pads[i].active = false;
    }
    for (u8 i = 0; i < MAX_LIFTS; i++)
    {
        if (G.lifts[i].spr)
        {
            SPR_releaseSprite(G.lifts[i].spr);
            G.lifts[i].spr = NULL;
        }
        G.lifts[i].active = false;
    }
}

u8 enemy_count(void)
{
    u8 n = 0;
    for (u8 i = 0; i < MAX_ENEMIES; i++)
    {
        if (!G.enemies[i].active || G.enemies[i].cls == E_VENT)
            continue; /* vents are scenery: rooms must still be able to clear */
        if ((G.enemies[i].cls == E_FLOORGUN ||
             G.enemies[i].cls == E_SCREAMERTURRET) &&
            !G.turretAngry)
            continue; /* calm Terran turret: countEnemies() skips it, so it
                       * never blocks room clear (turret-only rooms enter
                       * cleared) */
        n++;
    }
    return n;
}

/* Shooting AI runs at 20 Hz. EnemyBase.firstShotDelay is 70-100
 * ticks at 100 Hz. Keep timers used for other states in their own units. */
static u8 first_shot(u8 cls,u16 slot,u8 other)
{
    switch (cls)
    {
    case E_SHOOTINGGRUNT: case E_ROCKETGRUNT: case E_BIGSPIDER:
    case E_TROOPER: case E_TROOPERJET: case E_TROOPERCOMMANDER:
    case E_BULLGUNNER: case E_ROCKETBRUTE: case E_MINIGUNBRUTE:
    case E_HOVERTROOPER: case E_BFG:
    case E_MOUNTTURRET: case E_FLOORGUN: case E_SCREAMERTURRET:
        return 14+(slot*3)%7;
    case E_CRITTERJUMP: case E_BULL: return 40;
    case E_HOVERSWARM: case E_BULLBAT: case E_BULLBOMB: return 20;
    case E_BOMBER: return 50;
    default: return other;
    }
}


/* The PC advances 100 times per second on a 52-pixel grid. Each
 * enemy step spans five PC ticks on our 16-pixel grid. Cache the
 * room speed once, including MainScene.getCompletedProgress. */
static u16 pace,pcPhase;
static const u8 *wanderSteps;
static void set_room_speed(void)
{
    const EpisodeDef *ep=&episodes[G.episode];
    u16 explored=0;
    for (u16 i=0;i<ep->n;i++)
        if (G.explored[room_index(ep->rooms[i].x,ep->rooms[i].y)]) explored++;
    u16 progress=ep->n ? 1000*explored/ep->n : 0;
    u16 global=G.episode ? 800+((G.episode-1)*1000+progress)/80 : 700+progress/10;
    /* 256 * 5 * 16 * 16 / (52 * 100) = 63.015 */
    pace=(global*63+500)/1000;
    u16 speed=(pace*90+128)>>8;
    wanderSteps=speed>=15 && speed<=21 ? wander_steps+(speed-15)*57*57 : NULL;
    pcPhase=0;
}

/* Hundredths of original speed, including EnemyBase.inertia. */
static inline s16 stride(u16 speed)
{
    return (pace*speed+128)>>8;
}

/* Keep non-divisible attack periods from skipping a firing boundary. */
static inline bool crossed(u16 phase,u16 period)
{
    return phase%period<5;
}

/* Roll once per AI step. For a PC probability p per tick the chance
 * of at least one success within five ticks is 1-(1-p)^5. */
static bool attack_roll(bool twoPercent)
{
    static u16 seed=0x4c19;
    seed=seed*25173U+13849U;
    return seed<(twoPercent ? 6297 : 3212);
}

static inline bool goo_fire(u16 phase)
{
    /* Five shots at PC ticks 84, 92, 100, 108 and 116. A step can
     * finish up to four ticks beyond the last crossed deadline. */
    return phase>=84 && phase<=120 && crossed(phase-84,8);
}

static bool turret_fire(Enemy *e)
{
    if (e->shootT && --e->shootT) return false;
    u16 phase=(pcPhase+e->vx)%200;
    return phase>=(e->cls==E_BULLGUNNER ? 80 : 100) && crossed(phase,20);
}
void spawn_enemies_from_room(void)
{
    bool secured = G.explored[room_index(G.roomX,G.roomY)] == 2;
    set_room_speed();
    u8 slot = 0;
    u8 t = G.episode >= 8 ? 2 : (G.episode >= 4 ? 1 : 0);
    for (u16 ci = 0; !secured && ci < G.room->ncontent && slot < MAX_ENEMIES; ci++)
    {
        const RmContent *c = &room_content[G.room->coff + ci];
        const RmSpawn *ts = &template_spawns[c->tpl];
        for (u8 si = 0; si < ts->n; si++)
        {
            u8 cls = map_class(class_names[ts->e[si].cls]);
            if (cls == E_NONE)
                continue;
            /* Preserve original slot numbers even when a previous visit
             * removed a rider and both of its mounted cannons. */
            if (G.defeated & (1UL<<slot))
            {
                slot += cls==E_GRUNTRIDERARMED ? 3 : 1;
                continue;
            }
            Enemy *e = &G.enemies[slot++];
            e->active = true;
            e->stunT = 0; /* fresh state */
            e->wasFrozen = 0;
            e->cls = cls;
            e->toughness = t;
            e->hp = enemy_hp(cls, t);
            e->state = (cls == E_SWARM || cls == E_LARGECRITTER ||
                        cls == E_NESTSWARM)
                       ? 255 /* no wander target yet */ : 0;
            e->anim = 0;
            e->animT = 0;
            e->shootT = first_shot(cls,slot,70+(slot*7)%30);
            e->flashT = 0;
            e->owner = 0xFF;
            if (cls == E_EGG)
                e->state = (u8)((slot * 7 + G.tick) % 3); /* variant 0/1/2 */
            s16 ox = (s16)(36 + 780 * (s32)c->xf / 256);
            s16 oy = (s16)(40 + 572 * (s32)c->yf / 256);
            e->x = orig_to_px(ox) * 16;
            e->y = orig_to_py(oy) * 16;
            /* safety: never spawn inside a void tile */
            if (!tile_passable(e->x / 16, e->y / 16))
            {
                s16 bx = e->x, by = e->y;
                s32 bd = 0x7FFFFFFF;
                for (u16 ci = 0; ci < GRID_W * GRID_H; ci++)
                {
                    if (G.plan[ci] >= 254 || G.coverHp[ci] || G.propHp[ci])
                        continue;
                    s16 cx = (ROOM_OX + (ci % GRID_W) * TILE + TILE / 2) * 16;
                    s16 cy = (ROOM_OY + (ci / GRID_W) * TILE + TILE / 2) * 16;
                    s32 d = (s32)(cx - e->x) * (cx - e->x) + (s32)(cy - e->y) * (cy - e->y);
                    if (d < bd)
                    {
                        bd = d;
                        bx = cx;
                        by = cy;
                    }
                }
                e->x = bx;
                e->y = by;
            }
            e->vx = e->vy = 0;
            if (cls == E_VENT)
            {
                /* scenery spawner (AS3 Vent): 30% of vents are active;
                 * spawnStart = rand(400,600), window = +200..+300 ticks;
                 * shootT doubles as the fixed art variant 0-3 */
                e->state = (u8)(((slot * 11 + G.tick) % 10) >= 7);
                e->shootT = (u8)((slot * 7 + G.tick) % 4);
                e->vx = (s16)(400 + (s32)(slot * 37 + G.tick) % 200);
                e->vy = (s16)(e->vx + 200 + (s32)(slot * 53 + G.tick) % 100);
            }
            if (cls == E_MOUNTTURRET || cls==E_BULLGUNNER)
                e->vx = (s16)((slot * 37 + G.tick) % 200); /* duty phase */
            if (cls == E_GOOTURRET || cls == E_GOOTURRETSPAWN)
                e->vx = (s16)(300 + (slot * 37 + G.tick) % 200); /* period */
            if (cls == E_FLOORGUN)
                e->vx = 0; /* popped: buried until it gets a target */
            if (cls == E_SCREAMERTURRET)
                e->vx = (s16)((slot * 53 + G.tick) % 400); /* burst phase */
            if (cls == E_HOVERTROOPER)
                e->vx = (s16)((slot * 53 + G.tick * 3) % 300); /* nextSlowDown */
            if (cls == E_WASP)
            {
                e->vx = (s16)((slot * 31 + G.tick) % 4); /* weave phase */
                e->vy = (s16)((slot * 47 + G.tick * 7) % 121 - 60); /* amp */
            }
            if (cls == E_BFG)
                e->vx = (s16)((slot * 37 + G.tick) % 200); /* duty phase */
            if (e->spr) SPR_releaseSprite(e->spr);
            e->spr = add_enemy_sprite(e);
            SPR_setVisibility(e->spr, VISIBLE);
            /* AS3 GruntRiderArmed._init(): two GruntRiderCannon children
             * mounted six pixels either side of the rider. vx stores
             * the side independently of the animation clock. */
            if (cls == E_GRUNTRIDERARMED)
                for (u8 k = 0; k < 2 && slot < MAX_ENEMIES; k++)
                {
                    Enemy *c = &G.enemies[slot++];
                    c->active = true;
                    c->stunT = 0; /* fresh state */
                    c->wasFrozen = 0;
                    c->cls = E_GRUNTRIDERCANNON;
                    c->toughness = 0;
                    c->hp = 100;
                    c->state = 0;
                    c->anim = 0;
                    c->animT = 0;
                    c->shootT = (u8)((slot * 61 + G.tick * 13) % 20);
                    c->flashT = 0;
                    /* rider slot: after `slot++`, c sits at rslot+1+k,
                     * so rslot = slot-2-k (k=1 with slot-2 pointed at
                     * the OTHER cannon -> it detached on tick 1) */
                    c->owner = (u8)(slot - 2 - k);
                    c->vx = k;
                    c->vy = 0;
                    rider_mount(c,e);
                    if (c->spr) SPR_releaseSprite(c->spr);
                    c->spr = add_enemy_sprite(c);
                    SPR_setVisibility(c->spr, VISIBLE);
                }
        }
    }
    /* Reserve progression pickups before optional decals fill the pool.
     * defaultSet templates 16/26/27 are blue/gold/red KeyPlace. */
    for (u16 i=0;!secured && i<G.room->ncontent;i++)
    {
        const RmContent *c=&room_content[G.room->coff+i];
        if (c->tpl!=16 && c->tpl!=26 && c->tpl!=27) continue;
        s16 x=orig_to_px(36+780*(s32)c->xf/256);
        s16 y=orig_to_py(40+572*(s32)c->yf/256);
        key_spawn(x,y,c->tpl==16?0:c->tpl==26?1:2);
    }
    /* Non-enemy room interactives, dispatched by class name:
     * Chests and crates piggyback on the pickup array (kinds
     * 3/4); pads and lifts get their own arrays. None of them count
     * as enemies (AS3 countEnemies parity). */
    for (u16 ci = 0; ci < G.room->ncontent; ci++)
    {
        const RmContent *c = &room_content[G.room->coff + ci];
        const RmSpawn *ts = &template_spawns[c->tpl];
        for (u8 si = 0; si < ts->n; si++)
        {
            const char *cn = class_names[ts->e[si].cls];
            if (strcmp(cn, "TreasureChest") != 0 &&
                strcmp(cn, "CratePickup") != 0 &&
                strcmp(cn, "FallingTile") != 0 &&
                strcmp(cn, "FloorDecal") != 0 &&
                strcmp(cn, "PressurePadActive") != 0 &&
                strcmp(cn, "PressurePadDisabled") != 0 &&
                strcmp(cn, "SecretLift") != 0 &&
                strcmp(cn, "SecretLiftFloor") != 0)
                continue;
            s16 ox = (s16)(36 + 780 * (s32)c->xf / 256);
            s16 oy = (s16)(40 + 572 * (s32)c->yf / 256);
            s16 cx = orig_to_px(ox), cy = orig_to_py(oy);
            if (strcmp(cn, "FloorDecal") == 0)
            {
                /* FloorDecal is background art (Levels/decalSet.as):
                 * no passability gate - decals sit on rails and wall
                 * tiles too (the gate below is for gameplay
                 * interactives). */
                decal_spawn(cx, cy, (si * 13 + G.episode) % 8);
                continue;
            }
            if (strcmp(cn, "FallingTile") == 0)
            {
                /* FallingTile bridges pits (AS3 setPassable(true)
                 * while intact): bypass the passability gate - the
                 * intact tile makes its cell passable via the
                 * tile_passable ftile override, so it spawns over
                 * pits too. */
                ftile_spawn(cx, cy);
                continue;
            }
            if (!tile_passable(cx,cy) && strcmp(cn,"TreasureChest") && strcmp(cn,"CratePickup"))
                continue;
            u16 cell=(cy-ROOM_OY)/TILE*GRID_W+(cx-ROOM_OX)/TILE;
            if ((strcmp(cn,"TreasureChest")==0 && object_removed(OPEN_CHEST,cell)) ||
                (strcmp(cn,"CratePickup")==0 && object_removed(TAKEN_CRATE,cell))) continue;
            if (strcmp(cn, "TreasureChest") == 0)
                chest_spawn(cx, cy,
                            (u8)(G.episode == 8 && G.room &&
                                 (G.room->flags & (1 << 4))));
            else if (strcmp(cn, "CratePickup") == 0)
                crate_spawn(cx, cy);
            else if (strcmp(cn, "PressurePadActive") == 0)
                pad_spawn(cx, cy, 0);
            else if (strcmp(cn, "PressurePadDisabled") == 0)
                pad_spawn(cx, cy, 1);
            else
                lift_spawn(cx, cy, strcmp(cn, "SecretLiftFloor") == 0);
        }
    }
}

/* AS3 organic = false is set by HoverTrooper, WalkerTurret,
 * MountableTurret, BFG, TerranTurretBase and SpawnBase only. */
/* AS3 isFlying(): default false; HoverSwarmBase true; Trooper
 * (jetpack state) and Brute (attacking state) are state-
 * conditional - the port simplifies the two state cases away. */
bool enemy_flying(u8 cls)
{
    switch (cls)
    {
    case E_HOVERSWARM:
    case E_HOVERTROOPER:
    case E_TROOPERJET:
    case E_BOMBER:
    case E_BOMBERSMALL:
    case E_BULLBAT:
    case E_WASP:
        return true;
    default:
        return false;
    }
}

/* Swarm enemies can drop shields and cash but never weapons or items. */
bool enemy_swarm(u8 cls)
{
    return cls == E_SWARM || cls == E_HOVERSWARM || cls == E_NESTSWARM ||
           cls == E_LARGECRITTER || cls == E_WASP || cls == E_BULLBAT ||
           cls == E_CRITTERJUMP || cls == E_BULLBOMB;
}

bool enemy_organic(u8 cls)
{
    switch (cls)
    {
    case E_HOVERTROOPER:
    case E_MOUNTTURRET:
    case E_BFG:
    case E_FLOORGUN:
    case E_SCREAMERTURRET:
    case E_SPAWN:
    case E_NEST:
    case E_BATNEST:
        return false;
    default:
        return true;
    }
}

static inline bool targetable(const Enemy *e)
{
    if (!e->active || e->cls==E_VENT) return false;
    if (e->cls==E_GOOTURRET || e->cls==E_GOOTURRETSPAWN)
        return e->vx>=50 && e->vx<=200;
    return e->cls!=E_FLOORGUN || e->vx>=50;
}

static Enemy *closest(s16 x,s16 y)
{
    s32 best=5120L*5120;
    Enemy *match=NULL;
    x*=16;
    y*=16;
    for (Enemy *e=G.enemies;e<G.enemies+MAX_ENEMIES;e++)
    {
        if (!targetable(e)) continue;
        s16 dx=e->x-x,dy=e->y-y;
        s32 d=(s32)dx*dx+(s32)dy*dy;
        if (d<best) { best=d; match=e; }
    }
    return match;
}

bool enemy_nearest(s16 x,s16 y,s16 *ax,s16 *ay)
{
    Enemy *e=closest(x,y);
    if (!e) return false;
    *ax=e->x/16;
    *ay=e->y/16;
    return true;
}

static Enemy *focus;

bool player_target(void)
{
    /* Scan once per enemy tick. Track the selected enemy every frame
     * and immediately replace it if it dies or becomes untargetable. */
    static Enemy *lock;
    static u8 scanned;
    if (!G.aiming || scanned!=G.enemyTick || !lock || !targetable(lock))
    {
        scanned=G.enemyTick;
        lock=closest(G.px,G.py);
    }
    focus=lock;
    if (!lock) return false;
    G.aimX=lock->x/16;
    G.aimY=lock->y/16;
    return true;
}

/* Generic child spawner (nest/vent hatch idiom): first free slot. */
static Enemy *spawn_child(u8 cls, u8 t, s16 x, s16 y)
{
    for (u8 i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *h = &G.enemies[i];
        if (h->active)
            continue;
        bullet_targets_changed();
        h->active = true;
        h->stunT = 0; /* fresh state */
        h->wasFrozen = 0;
        h->cls = cls;
        h->toughness = t;
        h->hp = enemy_hp(cls, t);
        h->state = 0;
        h->anim = 0;
        h->animT = 0;
        h->shootT = first_shot(cls,i,0);
        h->flashT = 0;
        h->owner = 0xFF;
        h->vx = h->vy = 0;
        h->x = x;
        h->y = y;
        if (h->spr) SPR_releaseSprite(h->spr);
        h->spr = add_enemy_sprite(h);
        if (!h->spr) { h->active=false; return NULL; }
        SPR_setVisibility(h->spr, VISIBLE);
        return h;
    }
    return NULL;
}

/* Stationary spawners keep 100 Hz PC ticks in vx. The 20 Hz enemy
 * scheduler advances five at a time, retaining the fractional interval. */
static u8 living_class(u8 cls)
{
    u8 n=0;
    for (u8 i=0;i<MAX_ENEMIES;i++)
        if (G.enemies[i].active && G.enemies[i].cls==cls) n++;
    return n;
}

static void hatch_tick(Enemy *e,u16 slot)
{
    u16 seed=slot*73+G.tick*17+G.enemyTick*31;
    if (e->cls==E_BATNEST)
    {
        /* BatNest opens on frame zero of its eight-frame idle cycle.
         * state is 1+opening progress and vy is the idle phase. */
        if (!e->vx && !e->state && !e->vy) e->vx=100+seed%100;
        for (u8 t=0;t<5;t++)
        {
            if (!e->state)
            {
                if (++e->vy==200) e->vy=0;
                if (--e->vx>=0 || (e->vy>12 && e->vy<188)) continue;
                if (living_class(E_WASP)<9) { e->state=1; e->vy=0; }
                e->vx=200+seed%100;
                continue;
            }
            u8 progress=e->state++;
            if (progress>=228) e->state=0;
            else if (progress>=40 && progress<=120 && !(progress%20) &&
                     living_class(E_WASP)<15)
            {
                Enemy *w=spawn_child(E_WASP,0,e->x,e->y);
                if (w) { sfx_play(SFX_HATCH); w->vx=(progress/20)&3; w->vy=(s16)(seed%121)-60; }
            }
        }
        return;
    }

    bool nest=e->cls==E_NEST;
    if (e->state>=(nest ? 16 : 15)) return;
    if (!e->vx && !e->state) e->vx=nest ? 100+seed%50 : 101+seed%200;
    e->vx-=5;
    if (e->vx>0) return;
    if (nest)
    {
        Enemy *child=spawn_child(E_SWARM,e->toughness,e->x,e->y);
        if (child) { child->state=255; sfx_play(SFX_HATCH); }
        e->state++;
        e->vx+=140+5*e->state+10*enemy_count();
    }
    else
    {
        /* SpawnBase tests nextCreation before decrementing it. */
        e->vx+=171+seed%60+10*enemy_count();
        if (living_class(E_GRUNT)>=15) return;
        Enemy *child=spawn_child(E_GRUNT,e->toughness,e->x,e->y);
        if (child) { child->shootT=60; e->state++; sfx_play(SFX_PORTAL); }
    }
}

/* AS3 LargeCritter.preKill(): 6 Critters scatter from the corpse on ANY
 * death (bullet, kamikaze contact - preKill runs on both paths).
 * Deterministic +-4px scatter (AS3 uses rand*10 offsets). */
/* AS3 RunnerGrenade.landed() effect==0: drop a Critter at the landing
 * point when the scene still has enemies and the square is passable
 * (setupDifficulty(1); the tformed(0,-10) offset and the teleport
 * particles are skipped). Called from bullets.c when a kind-6 grenade
 * with hitPlayer=0 expires. */
void critter_deliver(s16 x, s16 y)
{
    if (enemy_count() == 0)
        return;
    if (tile_passable(x / 16, y / 16))
        spawn_child(E_SWARM, 1, x, y);
}

static void lc_burst(Enemy *e)
{
    for (u8 k = 0; k < 6; k++)
        spawn_child(E_SWARM, e->toughness,
                    (s16)(e->x + (s16)(((k * 37 + G.tick * 13) % 9) - 4)),
                    (s16)(e->y + (s16)(((k * 53 + G.tick * 17) % 9) - 4)));
}

/* Pressure pads unlock secret lifts when the room is clear. The destination is
 * the secret room on the same row. Store the source cell for the return trip and
 * require the player to step off the lift before riding again. */
static void pad_spawn(s16 x, s16 y, u8 disabled)
{
    for (u8 i = 0; i < MAX_PADS; i++)
    {
        Pad *p = &G.pads[i];
        if (p->active)
            continue;
        p->active = true;
        p->disabled = disabled;
        p->x = x * 16;
        p->y = y * 16;
        if (p->spr) SPR_releaseSprite(p->spr);
        p->spr = room_sprite(&spr_pad, x - 16, y - 16,
                               TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        sprite_frame(p->spr, disabled ? 1 : 0);
        SPR_setVisibility(p->spr, VISIBLE);
        return;
    }
}

static void lift_spawn(s16 x, s16 y, bool floorLift)
{
    for (u8 i = 0; i < MAX_LIFTS; i++)
    {
        Lift *l = &G.lifts[i];
        if (l->active)
            continue;
        l->active = true;
        l->floorLift = floorLift;
        l->state = floorLift ? 1 : 0; /* Floor: open at birth */
        l->animT = floorLift ? 15 : 0;
        l->x = x * 16;
        l->y = y * 16;
        if (l->spr) SPR_releaseSprite(l->spr);
        l->spr = room_sprite(&spr_lift, x - 12, y - 16,
                               TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        sprite_frame(l->spr, floorLift ? 3 : 0);
        SPR_setVisibility(l->spr, VISIBLE);
        return;
    }
}

void lift_pad_update(void)
{
    for (u8 i = 0; i < MAX_PADS; i++)
    {
        Pad *p = &G.pads[i];
        if (!p->active || p->disabled)
            continue;
        s16 pdx = G.px * 16 - p->x, pdy = G.py * 16 - p->y;
        if ((s32)pdx * pdx + (s32)pdy * pdy >=
                (s32)(16 * 16) * (16 * 16))
            continue;
        if (keys_in_room() != 0 || enemy_count() != 0)
            continue;
        for (u8 l = 0; l < MAX_LIFTS; l++)
        {
            Lift *lf = &G.lifts[l];
            if (lf->active && !(lf->state & 1))
            {
                lf->state |= 1 | 4; /* open + hasBeenOver (AS3) */
                lf->animT = 0;
            }
        }
    }
    for (u8 i = 0; i < MAX_LIFTS; i++)
    {
        Lift *l = &G.lifts[i];
        if (!l->active)
            continue;
        s16 ldx = G.px * 16 - l->x, ldy = G.py * 16 - l->y;
        bool on = (s32)ldx * ldx + (s32)ldy * ldy <
                  (s32)(16 * 16) * (16 * 16);
        /* AS3: standing OFF a usable lift sets hasBeenOver - the
         * SecretLiftFloor return gate */
        if (enemy_count() == 0 && !on && !(l->state & 4))
            l->state |= 4;
        if ((l->state & 1) && l->animT < 15)
        {
            l->animT++;
            if ((l->animT % 5) == 0)
                sprite_frame(l->spr, (u8)(l->animT / 5));
        }
        if (!(l->state & 1) || l->animT < 15 || !(l->state & 4) ||
            !on || enemy_count() != 0)
            continue;
        if (l->floorLift)
        {
            if (!G.liftBackSet)
                continue; /* AS3 statics reset on reload too */
            s8 rx = G.liftBackRoomX, ry = G.liftBackRoomY;
            s16 bx = G.liftBackX, by = G.liftBackY;
            G.roomX = rx;
            G.roomY = ry;
            game_new_room(rx, ry, -1);
            G.px = bx; /* AS3: arrive on the recorded cell */
            G.py = by;
            player_entry_aim(-1);
            return;
        }
        G.liftBackX = G.px; /* record origin cell (secretElevatorX/Y) */
        G.liftBackY = G.py;
        G.liftBackRoomX = G.roomX;
        G.liftBackRoomY = G.roomY;
        G.liftBackSet = 1;
        const EpisodeDef *ep = &episodes[G.episode];
        for (u8 r = 0; r < ep->n; r++)
        {
            const RoomDef *rd = &ep->rooms[r];
            if (rd->y == G.roomY && (rd->flags & (1 << 13)))
            {
                s8 dx2 = rd->x, dy2 = rd->y;
                G.roomX = dx2;
                G.roomY = dy2;
                game_new_room(dx2, dy2, -1);
                return;
            }
        }
        /* no SecretTarget room on this row: stay (data gap) */
        G.liftBackSet = 0;
    }
}

/* Track health independently of sprite allocation. Waiting bars retry
 * when a slot frees up. Hives stay marked even before the first shot. */
static Sprite *g_hpbar[MAX_ENEMIES];
static s16 g_hpmax[MAX_ENEMIES];
static u8 shotRemainder[MAX_ENEMIES];
static u8 g_hpbars;
static u8 barFrame[MAX_ENEMIES];
enum { BAR_NONE=255, BAR_LIMIT=12 };

static void hpbar_release(u8 i)
{
    if (g_hpbar[i])
    {
        SPR_releaseSprite(g_hpbar[i]);
        g_hpbar[i]=NULL;
        g_hpbars--;
    }
    barFrame[i]=BAR_NONE;
}

static bool hive(u8 cls)
{
    return cls==E_NEST || cls==E_BATNEST || cls==E_SPAWN;
}

static void hpbar_spawn(Enemy *e)
{
    u8 i=e-G.enemies;
    hpbar_release(i);
    g_hpmax[i]=e->hp;
    shotRemainder[i]=0;
    if (hive(e->cls)) barFrame[i]=11;
}

void hpbar_reset_all(void)
{
    focus=NULL;
    for (u8 i=0;i<MAX_ENEMIES;i++) hpbar_release(i);
}

/* Follow exactly the same batch as enemy movement. Untouched slots
 * and stationary hives don't need three identical sprite writes per tick. */
void hpbar_tick(u16 batch)
{
    for (u16 i=batch;i<MAX_ENEMIES;i+=3)
    {
        Enemy *e=&G.enemies[i];
        if (barFrame[i]==BAR_NONE)
        {
            if (!G.aiming || focus!=e || !e->active) continue;
            barFrame[i]=11;
        }
        bool priority=hive(e->cls) || (G.aiming && focus==e);
        if (!e->active || !e->spr || e->hp<=0 || (!priority && e->hp==g_hpmax[i]))
        {
            hpbar_release(i);
            continue;
        }
        if (!targetable(e))
        {
            if (g_hpbar[i]) SPR_setVisibility(g_hpbar[i],HIDDEN);
            continue;
        }
        if (g_hpbar[i] && hive(e->cls))
        {
            sprite_frame(g_hpbar[i],barFrame[i]);
            continue;
        }
        if (!g_hpbar[i])
        {
            if (g_hpbars>=BAR_LIMIT && !priority) continue;
            if (SPR_getUsedVDPSprite()+simpleShots>=PLAY_SPRITES-2) continue;
            Sprite *bar=room_sprite(&spr_hpbar,0,0,TILE_ATTR(PAL0,TRUE,FALSE,FALSE));
            if (!bar) continue;
            g_hpbar[i]=bar;
            g_hpbars++;
            SPR_setDepth(bar,priority ? -5 : -1);
        }
        if (!g_hpbar[i]->visibility) SPR_setVisibility(g_hpbar[i],VISIBLE);
        s16 x=e->x/16-8, y=e->y/16;
        s16 half=e->spr->definition->h/2;
        if (half>17) half=17;
        if (half<8) half=8;
        s16 top=y-half-7;
        if (top<17) top=y+half;
        room_position(g_hpbar[i],x,top);
        sprite_frame(g_hpbar[i],barFrame[i]);
    }
}

/* Only initial slots are read at room creation. Temporary children can
 * reuse a vacated slot, but cannot bring its original occupant back. */
static void retire_enemy(Enemy *e)
{
    bullet_targets_changed();
    blastRecoil[e-G.enemies]=(Recoil){0,0};
    hpbar_release(e-G.enemies);
    sfx_enemy_death(e->cls);
    G.defeated |= 1UL << (e-G.enemies);
    e->active = false;
}

static void enemy_die(Enemy *e, bool byPlayer)
{
    if (e->cls == E_NESTSWARM)
        goo_burst(e->x, e->y, (s16)(8 + 6 * e->toughness)); /* AS3
            NestSwarm.kill(): 4 hurt-on-flight GooBullets on ANY death */
    if (e->cls == E_BULLBOMB)
    {
        /* AS3 BullBat.kill(): bomb.released = 1 - the carried
         * BullBatBombObject detaches and falls. Port: a kind-6 bullet
         * with hitPlayer=2 (the falling-bomb variant): (9,9) fall
         * velocity, 70-tick fuse, 16-frame fall sheet, no mid-flight
         * contact, 100-dmg splash on expiry. The carried bomb is part of the bat frame. */
        bullet_spawn_ex(0, e->x / 16, e->y / 16, 9, 9, 100, 6, 2);
    }
    if (e->cls == E_LARGECRITTER || e->cls == E_CRITTERCLUSTERGRENADE ||
        e->cls == E_SPIDERSPIT)
        lc_burst(e); /* AS3 preKill(): 6 Critters on ANY death (CCG and
                      * SpiderSpitBase carry the same burst; the latter's
                      * crittersSpawned guard is moot - enemy_die runs once) */
    if (e->cls == E_SPIDER && e->state == 0)
    {
        /* SpiderBase.kill(): dying with the gun still holstered releases
         * it as the heavy rocket anyway (kind 4: splash, no ally-fire
         * scan, always hits the player) */
        s16 sdx = G.px * 16 - e->x, sdy = G.py * 16 - e->y;
        s16 slen = sqrt_i((s32)sdx * sdx + (s32)sdy * sdy);
        if (slen)
            bullet_spawn_ex(0, e->x / 16, e->y / 16,
                            (s16)((s32)sdx * 49 / slen), (s16)((s32)sdy * 49 / slen),
                            (s16)(4 * (8 + 6 * e->toughness)), 4, 1);
    }
    fx_explosion(e->x/16,e->y/16);
    retire_enemy(e);
    SPR_setVisibility(e->spr, HIDDEN);
    if (!byPlayer)
        return;
    G.kills++;
    /* XP; eggs hatch their contents first (AS3 Egg.kill) and pay 25/80 */
    if (e->cls == E_EGG)
    {
        s16 eggXp = e->state == 2 ? 80 : 25; /* before hatch: slot may be
                                              * recycled by the hatchling */
        egg_hatch(e);
        player_give_xp(eggXp);
    }
    else
        player_give_xp(enemy_xp(e->cls, e->toughness));
    /* Use the same drop bands as breakable objects. Check the large shield
     * cooldown before choosing the pickup. */
    s16 sc, bc, bw, br, bl;
    drop_bands(&sc, &bc, &bw, &br);
    bl = (s16)((sc / 2) / 8); /* AS3 large-shield band = the small
                               * shield roll (_loc9_*_loc8_) / 8 */
    s16 r = (G.tick * 37 + e->hp * 11 + G.kills * 91) % 100;
    if (r < sc / 2)
        pickup_spawn(1, e->x / 16, e->y / 16, 25);
    else if (r < sc / 2 + bc)
    {
        s16 amt = 20 + 10 * G.episode + ((G.tick * 13) % (40 + 30 * G.episode));
        pickup_spawn(0, e->x / 16, e->y / 16, amt);
    }
    else if (r < sc / 2 + bc + bw)
    {
        /* Swarm kills leave the weapon band empty. Keep the next pickup band
         * independent of this condition. */
        if (!enemy_swarm(e->cls))
            drop_weapon(e->x / 16, e->y / 16, 0);
    }
    else if (r < sc / 2 + bc + bw + bl)
    {
        /* AS3 ShieldLargePickup: +0.5 shield FRACTION (= shieldsMax/2
         * port points); band = small-shield band / 8 with a global
         * 1000-tick cooldown (lastShieldLargeDrop; G.tick is u8, so
         * items_tick counts lgShieldCD down). Cooldown-active: the
         * band's roll drops nothing (same deviation class as the
         * swarm gate). Sprite: reuses spr_shieldpk (AS3 has a
         * separate embed). BRACES REQUIRED (-Wdangling-else). */
        if (!G.lgShieldCD)
        {
            pickup_spawn(10, e->x / 16, e->y / 16, 0);
            G.lgShieldCD = 1000;
        }
    }
    else if (r < sc / 2 + bc + bw + bl + br)
        /* AS3 TimeRechargePickup: the 20% band last in the
         * maybeCreatePickup chain; collection advances every owned
         * active's cooldown by 500 ticks (kind 9) */
        pickup_spawn(9, e->x / 16, e->y / 16, 0);
    if (enemy_count() == 0)
        game_room_cleared();
}

/* AS3 chanceMult() (PlayerBase): 1 + (sum of ItemMagicFind
 * attributes * per-copy diminishing [1,0.9,0.8,0.7])/100, fed into
 * EVERY maybeCreatePickup band (_loc8_ = chanceMult * 1.5). The
 * port scales the drop band widths by (100 + magicFind)/100; mf = 0
 * reproduces the calibrated bands exactly: shield ~40%..20% (the
 * sc/2 half-band), cash 20, weapon 5, large shield (sc/2)/8
 * (computed at the ladder), recharge 20. */
void drop_bands(s16 *sc, s16 *bc, s16 *bw, s16 *br)
{
    s16 mf = (s16)(100 + G.magicFind);
    *sc = (s16)((102 - G.shields * 256 / G.shieldsMax / 3) * mf / 100);
    *bc = (s16)(20 * mf / 100);
    *bw = (s16)(5 * mf / 100);
    *br = (s16)(20 * mf / 100);
}

/* Companion rounds retain the port damage curve and fractional hits. */
void weapon_hit(Enemy *e,s16 dmg)
{
    u16 i=e-G.enemies;
    s16 hp=g_hpmax[i];
    if (hp>0 && hp<150)
    {
        u16 quarters=dmg*(hp<=20 ? 2 : 3)+shotRemainder[i];
        shotRemainder[i]=quarters&3;
        dmg=quarters>>2;
    }
    enemy_damage(e,dmg);
}

void enemy_damage(Enemy *e, s16 dmg)
{
    /* TerranTurretBase.hitBy(): every player hit stacks playerHits
     * (state); the 9th hit within the decay window (-1 per 100 ticks)
     * turns the WHOLE level's Terran turrets angry for 500 ticks. The
     * terranPissed SFX has no port equivalent (sfx.h) - documented
     * deviation. */
    if ((e->cls == E_FLOORGUN || e->cls == E_SCREAMERTURRET) &&
        e->state < 200)
        e->state++;
    u8 hidx = (u8)(e - G.enemies);

    if (enemy_swarm(e->cls)) G.enraged=1;
    bool firstImpact=e->flashT!=4;
    e->hp -= dmg;
    e->flashT = 4;
    if (firstImpact && e->hp>0)
    {
        bool flesh=enemy_swarm(e->cls) || e->cls==E_BRUTE || e->cls==E_ROCKETBRUTE ||
            e->cls==E_MINIGUNBRUTE || e->cls==E_BIGSPIDER || e->cls==E_SPIDER ||
            e->cls==E_SPIDERSPIT || e->cls==E_BULL || e->cls==E_BULLGUNNER ||
            e->cls==E_RANCOR || e->cls==E_GRUNTRIDER || e->cls==E_GRUNTRIDERARMED ||
            e->cls==E_GRUNT || e->cls==E_SHOOTINGGRUNT || e->cls==E_ROCKETGRUNT;
        if (flesh && g_hpmax[hidx]>=20) fx_blood(e->x/16,e->y/16);
        else fx_spark(e->x/16,e->y/16,false);
    }
    if (dmg && e->hp>0 && g_hpmax[hidx]>0)
    {
        u16 fr=divu((u32)(e->hp-1)*12,g_hpmax[hidx]);
        barFrame[hidx]=fr>11 ? 11 : fr;
        if (g_hpbar[hidx]) sprite_frame(g_hpbar[hidx],barFrame[hidx]);
    }
    if (e->hp <= 0)
        enemy_die(e, true);
    else if ((e->cls == E_FLOORGUN || e->cls == E_SCREAMERTURRET) &&
             e->state > 8 && !G.turretAngry)
    {
        G.turretAngry = 1;
        G.turretAngryT = 0;
    }
}

/* Egg death releases its contents (AS3 Egg.kill): variant 0 sprays 3-4 bomb
 * shards, variant 1 spits 2-4 goo globs (fewer when the air is full), variant
 * 2 hatches 1-2 BomberSmall flyers at the egg's position. Directions come
 * from a deterministic 8-way hash (AS3 uses uniform random; the killing
 * bullet's direction inheritance is not tracked in the port). */
static void egg_hatch(Enemy *e)
{
    static const s16 DX8[8] = {16, 11, 0, -11, -16, -11, 0, 11};
    static const s16 DY8[8] = {0, 11, 16, 11, 0, -11, -16, -11};
    s16 dmg = 8 + 6 * e->toughness; /* enemy-bullet damage convention */
    s32 seed = G.tick * 37 + (s32)(e - G.enemies) * 91;
    if (e->state == 0)
    {
        u8 n = (u8)(3 + ((seed >> 3) & 1));
        for (u8 k = 0; k < n; k++)
        {
            s16 d = (s16)(((seed >> 3) + k * 137) & 7);
            bullet_spawn(0, e->x / 16, e->y / 16,
                         DX8[d] * 18 / 16, DY8[d] * 18 / 16, dmg);
        }
    }
    else if (e->state == 1)
    {
        u8 nb = 0;
        for (u8 k = 0; k < MAX_BULLETS; k++)
            if (G.bullets[k].active && !G.bullets[k].fromPlayer)
                nb++;
        u8 n = nb < 4 ? 4 : (nb < 10 ? 3 : 2);
        for (u8 k = 0; k < n; k++)
        {
            s16 d = (s16)(((seed >> 5) + k * 173) & 7);
            bullet_spawn(0, e->x / 16, e->y / 16,
                         DX8[d] * 14 / 16, DY8[d] * 14 / 16, dmg);
        }
    }
    else
    {
        u8 n = (u8)(1 + ((seed >> 7) & 1));
        for (u8 k = 0; k < n; k++)
        {
            for (u8 i = 0; i < MAX_ENEMIES; i++)
            {
                Enemy *h = &G.enemies[i];
                if (h->active)
                    continue;
                h->active = true;
                h->stunT = 0; /* fresh state */
                h->wasFrozen = 0;
                h->cls = E_BOMBERSMALL;
                h->toughness = e->toughness;
                h->hp = enemy_hp(E_BOMBERSMALL, e->toughness);
                h->state = 0;
                h->anim = 0;
                h->animT = 0;
                h->shootT = first_shot(h->cls,i,60);
                h->flashT = 0;
                h->vx = h->vy = 0;
                h->x = e->x;
                h->y = e->y;
                if (h->spr) SPR_releaseSprite(h->spr);
                h->spr = add_enemy_sprite(h);
                SPR_setVisibility(h->spr, VISIBLE);
                break;
            }
        }
    }
}

/* ---- flow-field pathfinding (port of PathfindToPoint flood fill) --------
 * BFS distances from the player's cell over passable floor; enemies step
 * toward the neighbour with the lowest distance, so they slide around wall
 * patches instead of beelining into them. */
static u8 flowDist[GRID_W * GRID_H];
static u8 flowQ[GRID_W * GRID_H];
static u8 nextCell[GRID_W * GRID_H];
static void enemy_move(Enemy *e, s16 vx, s16 vy);

static void build_flow(void)
{
    static s16 lastCell=-1;
    s16 ci = (G.px - ROOM_OX) / TILE;
    s16 cj = (G.py - ROOM_OY) / TILE;
    if (ci < 0) ci = 0;
    if (ci >= GRID_W) ci = GRID_W - 1;
    if (cj < 0) cj = 0;
    if (cj >= GRID_H) cj = GRID_H - 1;
    if (!G.flowDirty && lastCell==cj*GRID_W+ci) return;
    lastCell=cj*GRID_W+ci;
    G.flowDirty=false;
    for (u16 k=0;k<GRID_W*GRID_H;k++)
        flowDist[k]=(G.plan[k]>=254 || G.coverHp[k] ||
                     (G.propHp[k] && !G.propHold[k] && !G.propThrow[k])) ? 255 : 254;
    for (u16 k=0;k<MAX_FTILES;k++)
        if (G.ftiles[k].active && !G.ftiles[k].holed)
            flowDist[G.ftiles[k].pj*GRID_W+G.ftiles[k].pi]=254;
    memset(nextCell,255,sizeof(nextCell));
    u16 head=0,tail=0;
    flowDist[lastCell]=0;
    flowQ[tail++]=lastCell;
    while (head<tail)
    {
        u16 c=flowQ[head++];
        u16 x=c%GRID_W;
        u8 d=flowDist[c]+1;
        #define VISIT(n) if (flowDist[n]==254) { flowDist[n]=d; flowQ[tail++]=(n); }
        if (x) VISIT(c-1)
        if (x<GRID_W-1) VISIT(c+1)
        if (c>=GRID_W) VISIT(c-GRID_W)
        if (c<GRID_W*(GRID_H-1)) VISIT(c+GRID_W)
        #undef VISIT
    }
}

/* Reuse the player flood from pathfinding. 254 is an unreachable
 * island and 255 is an obstacle. */
const u8 *loot_routes(void)
{
    build_flow();
    return flowDist;
}

/* Cache the preferred neighbour for all actors sharing a cell. Preserve
 * row-major tie breaking, including the original diagonal shortcuts. */
/* Cell centers in pixels, shared by path followers and wanderers.
 * Avoid dividing a node number by the grid width on every step. */
#define CELL(x,y) {ROOM_OX+(x)*TILE+8, ROOM_OY+(y)*TILE+8}
#define CELL_ROW(y) \
    CELL(0,y),CELL(1,y),CELL(2,y),CELL(3,y),CELL(4,y), \
    CELL(5,y),CELL(6,y),CELL(7,y),CELL(8,y),CELL(9,y), \
    CELL(10,y),CELL(11,y),CELL(12,y),CELL(13,y),CELL(14,y)
static const struct { u16 x,y; } center[GRID_H*GRID_W]={
    CELL_ROW(0),CELL_ROW(1),CELL_ROW(2),CELL_ROW(3),CELL_ROW(4),
    CELL_ROW(5),CELL_ROW(6),CELL_ROW(7),CELL_ROW(8),CELL_ROW(9),CELL_ROW(10)
};
#undef CELL_ROW
#undef CELL

static void flow_move(Enemy *e,s16 spd)
{
    s16 x=(e->x>>8)-ROOM_OX/TILE, y=(e->y>>8)-ROOM_OY/TILE;
    if (x<0) x=0;
    if (x>=GRID_W) x=GRID_W-1;
    if (y<0) y=0;
    if (y>=GRID_H) y=GRID_H-1;
    u16 cell=y*GRID_W+x, next=nextCell[cell];
    if (next==255)
    {
        next=cell;
        u8 best=flowDist[cell];
        for (s16 j=(y ? y-1 : 0);j<=y+1 && j<GRID_H;j++)
            for (s16 i=(x ? x-1 : 0);i<=x+1 && i<GRID_W;i++)
            {
                u16 n=j*GRID_W+i;
                if (flowDist[n]<best &&
                    (i==x || j==y || (flowDist[y*GRID_W+i]!=255 && flowDist[j*GRID_W+x]!=255)))
                {
                    best=flowDist[n];
                    next=n;
                }
            }
        nextCell[cell]=next;
    }
    if (cell==next) return;
    s16 dx=center[next].x*16-e->x;
    s16 dy=center[next].y*16-e->y;
    s16 len=sqrt_i((s32)dx*dx+(s32)dy*dy);
    if (len) enemy_move(e,divs((s32)dx*spd,len),divs((s32)dy*spd,len));
}

static inline bool open_cell(u16 x,u16 y)
{
    return x<GRID_W && y<GRID_H && flowDist[y*GRID_W+x]!=255;
}

/* simple per-axis wall slide move in 1/16 px */
static void enemy_move(Enemy *e, s16 vx, s16 vy)
{
    s16 nx = e->x + vx;
    s16 ny = e->y + vy;
    u16 x=(nx>>4)-ROOM_OX,y=(ny>>4)-ROOM_OY;
    u16 row=(e->y>>8)-ROOM_OY/TILE;
    if (open_cell((x-4)>>4,row) && open_cell((x+4)>>4,row))
        e->x = nx;
    u16 col=(e->x>>8)-ROOM_OX/TILE;
    if (open_cell(col,(y-4)>>4) && open_cell(col,(y+4)>>4))
        e->y = ny;
    /* keep inside interior */
    if (e->x < ROOM_OX * 16 + 8) e->x = ROOM_OX * 16 + 8;
    if (e->x > (ROOM_OX + GRID_W * TILE) * 16 - 8) e->x = (ROOM_OX + GRID_W * TILE) * 16 - 8;
    if (e->y < ROOM_OY * 16 + 8) e->y = ROOM_OY * 16 + 8;
    if (e->y > (ROOM_OY + GRID_H * TILE) * 16 - 8) e->y = (ROOM_OY + GRID_H * TILE) * 16 - 8;
}

/* Walk tile boundaries in fixed point. Check each crossed cell once
 * instead of looking up the same cell for every pixel of a sight line. */
static bool los_clear(s16 x,s16 y,s16 tx,s16 ty)
{
    s16 dx=abs(tx-x),dy=abs(ty-y);
    s16 sx=tx>x ? 1 : -1, sy=ty>y ? 1 : -1;
    s16 i=x>>8,j=y>>8, endX=tx>>8,endY=ty>>8;
    s32 err=(s32)(sx>0 ? 256-(x&255) : x&255)*dy
           -(s32)(sy>0 ? 256-(y&255) : y&255)*dx;
    while (i!=endX || j!=endY)
    {
        if (!open_cell(i-ROOM_OX/TILE,j-ROOM_OY/TILE)) return false;
        if (j==endY || (i!=endX && err<0))
        {
            i+=sx;
            err+=(s32)dy*256;
        }
        else
        {
            j+=sy;
            err-=(s32)dx*256;
        }
    }
    return true;
}

static void enemy_shoot(Enemy *e, s16 spd)
{
    s16 dx = G.px * 16 - e->x, dy = G.py * 16 - e->y;
    s16 len = sqrt_i((s32)dx * dx + (s32)dy * dy);
    if (!len)
        return;
    s16 dmg = 8 + 6 * e->toughness;
    Bullet *b=bullet_spawn_ex(0,e->x/16,e->y/16,divs((s32)dx*spd,len),divs((s32)dy*spd,len),dmg,0,0);
    if (!b) return;
    /* EnemyBase.shootBullet, BigSpiderGunner and Brute select different
     * art for the same straight flight. Default is a Hulk tracer. */
    if (e->cls==E_SHOOTINGGRUNT || e->cls==E_BIGSPIDER || e->cls==E_MINIGUNBRUTE)
        b->shotFrame-=8;
    else if (e->cls==E_HOVERTROOPER) b->shotFrame+=8;
}

/* AS3 fliers (TrooperJet's jetpack, HoverTrooper) ignore walls and pits
 * (collidesWithWalls/doCollisions = false, canFall = false): step
 * directly along (dx,dy) at spd/16 px per tick, clamped to the room
 * rectangle. WDX/WDY: the 8-way wander table for the hover drift. */
static const s16 WDX[8] = {16, 11, 0, -11, -16, -11, 0, 11};
static const s16 WDY[8] = {0, 11, 16, 11, 0, -11, -16, -11};

static void fly_step(Enemy *e, s16 dx, s16 dy, s16 spd)
{
    s16 len = sqrt_i((s32)dx * dx + (s32)dy * dy);
    if (!len)
        return;
    e->x = (s16)(e->x + divs((s32)dx*spd,len));
    e->y = (s16)(e->y + divs((s32)dy*spd,len));
    s16 lox = (s16)(ROOM_OX * 16 + 8);
    s16 hix = (s16)((ROOM_OX + GRID_W * TILE) * 16 - 8);
    s16 loy = (s16)(ROOM_OY * 16 + 8);
    s16 hiy = (s16)((ROOM_OY + GRID_H * TILE) * 16 - 8);
    if (e->x < lox)
        e->x = lox;
    if (e->x > hix)
        e->x = hix;
    if (e->y < loy)
        e->y = loy;
    if (e->y > hiy)
        e->y = hiy;
}

/* AS3 SwarmBase.doMovement: !enragedBugs -> moveRandomly(1,200):
 * wander toward a random pathfind square +-3 cells, re-pick on
 * arrival or after 200 ticks. Port: deterministic stand-in for the
 * AS3 RNG (tick/cell-hash offsets), 1 px/tick direct step with a
 * passable check; target cell in e->state (spawn_wave seeds 255 =
 * "no target"), timer in e->shootT (200 = the AS3 duration). */
static void swarm_wander(Enemy *e)
{
    if (e->state >= GRID_W * GRID_H || e->shootT <= 0)
    {
        s16 ci = (s16)((e->x / 16 - ROOM_OX) / TILE);
        s16 cj = (s16)((e->y / 16 - ROOM_OY) / TILE);
        ci += (s16)((u16)(G.tick * 31 + (e->x * 7 >> 4)) % 7) - 3;
        cj += (s16)((u16)(G.tick * 17 + ((u16)e->y * 13 >> 4)) % 7) - 3;
        if (ci < 0)
            ci = 0;
        if (ci >= GRID_W)
            ci = GRID_W - 1;
        if (cj < 0)
            cj = 0;
        if (cj >= GRID_H)
            cj = GRID_H - 1;
        e->state = (u8)(cj * GRID_W + ci);
        e->shootT = 40; /* 200 PC ticks */
    }
    e->shootT--;
    s16 tx = center[e->state].x;
    s16 ty = center[e->state].y;
    s16 ddx = tx - (s16)(e->x / 16), ddy = ty - (s16)(e->y / 16);
    if (!ddx && !ddy)
    {
        e->shootT = 0; /* arrived: re-pick next tick */
        return;
    }
    u16 ax=abs(ddx),ay=abs(ddy);
    s16 nx,ny;
    if (ax<=56 && ay<=56 && wanderSteps)
    {
        /* Exact truncated divisions, including the original integer
         * length. Recoil can move a target outside the normal range. */
        s16 vx=wanderSteps[ay*57+ax],vy=wanderSteps[ax*57+ay];
        nx=e->x+(ddx<0 ? -vx : vx);
        ny=e->y+(ddy<0 ? -vy : vy);
    }
    else
    {
        s16 l=sqrt_i((s32)ddx*ddx+(s32)ddy*ddy);
        s16 speed=stride(90);
        nx=e->x+divs((s32)ddx*speed,l);
        ny=e->y+divs((s32)ddy*speed,l);
    }
    if (open_cell((nx>>8)-ROOM_OX/TILE,(e->y>>8)-ROOM_OY/TILE))
        e->x = nx;
    else
        e->shootT = 0;
    if (open_cell((e->x>>8)-ROOM_OX/TILE,(ny>>8)-ROOM_OY/TILE))
        e->y = ny;
    else
        e->shootT = 0;
}

/* GruntBase follows the player even before a swarm wakes. Follow the
 * next open square, then steer directly toward the player at close range.
 * Velocities are 1/256 px per video frame, positions are 1/16 px. */
static void grunt_chase(Enemy *e,s16 dist,u16 frames)
{
    s16 x = (e->x/16-ROOM_OX)/TILE, y = (e->y/16-ROOM_OY)/TILE;
    if (x<0 || x>=GRID_W || y<0 || y>=GRID_H) return;
    s16 k = y*GRID_W+x;
    s16 dx = G.px*16-e->x, dy = G.py*16-e->y;
    if (flowDist[k]>1)
    {
        s16 best = flowDist[k], next = k;
        const s16 step[] = {-GRID_W,GRID_W,-1,1};
        for (u16 i=0;i<4;i++)
        {
            if ((i==2 && !x) || (i==3 && x==GRID_W-1)) continue;
            s16 n=k+step[i];
            if (n>=0 && n<GRID_W*GRID_H && flowDist[n]<best)
            {
                best = flowDist[n];
                next = n;
            }
        }
        dx = center[next].x*16-e->x;
        dy = center[next].y*16-e->y;
        /* Center on a corner first, so the body clears the far wall. */
        if (abs(next-k)==1 && abs(dy)>64) dx=0;
        if (abs(next-k)==GRID_W && abs(dx)>64) dy=0;
    }
    s16 len = sqrt_i((s32)dx*dx+(s32)dy*dy);
    if (!len) return;
    bool pal = IS_PAL_SYSTEM;
    s16 lastSpeed=0,tx=0,ty=0;
    while (frames--)
    {
        if (dist<92*16)
        {
            if (e->state<200) e->state++;
        }
        else e->state=0;
        /* 0.2 second burst ramp inside 300 original pixels. */
        u16 ramp = e->state > (pal ? 150 : 180) ? 0 : e->state;
        if (ramp>(pal ? 10 : 12)) ramp=pal ? 10 : 12;
        s16 speed = (pace*(135+30*ramp/(pal ? 10 : 12))+24)/48;
        if (pal) speed = speed*6/5;
        if (speed!=lastSpeed)
        {
            lastSpeed=speed;
            tx=divs((s32)dx*speed,len);
            ty=divs((s32)dy*speed,len);
        }
        e->vx += (tx-e->vx)/6;
        e->vy += (ty-e->vy)/6;
        enemy_move(e,(e->vx+(e->vx<0 ? -8 : 8))/16,(e->vy+(e->vy<0 ? -8 : 8))/16);
    }
}

/* Five PC ticks per AI step. Integrate the 0.96 velocity damping
 * during stun, instead of teleporting the actor to its final position. */
static void blast_step(Enemy *e,Recoil *r)
{
    if (!r->x && !r->y) return;
    s16 dx=((s32)r->x*47+(r->x<0 ? -128 : 128))/256;
    s16 dy=((s32)r->y*47+(r->y<0 ? -128 : 128))/256;
    if (!dx && !dy) { dx=r->x; dy=r->y; }
    r->x-=dx;
    r->y-=dy;
    if (enemy_flying(e->cls) || e->cls==E_BULLBOMB)
        fly_step(e,dx,dy,sqrt_i((s32)dx*dx+(s32)dy*dy));
    else
    {
        /* Multiple overlapping impulses must not skip solid tiles. */
        while (abs(dx)>96 || abs(dy)>96)
        {
            s16 sx=dx>96 ? 96 : dx<-96 ? -96 : dx;
            s16 sy=dy>96 ? 96 : dy<-96 ? -96 : dy;
            enemy_move(e,sx,sy);
            dx-=sx; dy-=sy;
        }
        enemy_move(e,dx,dy);
    }
    if (e->stunT && e->spr)
        room_position(e->spr,e->x/16-e->spr->definition->w/2,e->y/16-e->spr->definition->h/2);
}

/* Animate independently of hit windows, shot speed and spawn timers.
 * Anticipation at the burrow, then a 16-tick rise and a fast recoil.
 * The two sheets have different frame counts and attack sequences. */
static u16 worm_pose(u16 phase,bool hatch)
{
    if (phase<10 || phase>200) return 0;
    if (phase<50 || phase>=150)
    {
        u16 t=phase<50 ? 50-phase : phase-150;
        if (t>=16) return t<40 ? (t>>2)&1 : 0;
        return hatch ? 16-t : 8-t/2;
    }
    if (hatch)
    {
        /* Open through all four jaw poses, peaking as each young emerges. */
        u16 t=phase%20;
        if (t>10) t=20-t;
        return t<3 ? 19-t : 16;
    }
    if (phase<80)
    {
        if (phase<64) return 9+((phase<57 ? phase-50 : 64-phase)>>1);
        return 10+(phase-64);
    }
    if (phase<120)
    {
        static const u8 recoil[8]={25,23,21,22,23,24,25,25};
        return recoil[phase&7];
    }
    if (phase<=136) return 25-(phase-120);
    return 9+((phase<143 ? phase-136 : 150-phase)>>1);
}

void enemies_update(u16 batch)
{
    if (!batch) { G.enemyTick++; pcPhase+=5; if (pcPhase>=6000) pcPhase=0; }
    if (!batch || G.flowDirty) build_flow();
    /* GameLevel.update(): the Terran-anger clock runs while it lasts -
     * 500 ticks and the turrets calm down. If calming drops the room
     * back to zero COUNTED enemies (enemy_count skips calm turrets,
     * like countEnemies), re-run the clear check: nothing else would
     * fire after the last angry turret calms. */
    if (!batch && G.turretAngry && (G.turretAngryT+=5) > 500)
    {
        G.turretAngry = 0;
        G.turretAngryT = 0;
        if (enemy_count() == 0)
            game_room_cleared();
    }
    u16 frames=IS_PAL_SYSTEM ? 3-(G.enemyTick&1) : 3;
    for (u16 i=batch;i<MAX_ENEMIES;i+=3)
    {
        Enemy *e = &G.enemies[i];
        if (!e->active)
            continue;
        if (blastRecoil[i].x || blastRecoil[i].y) blast_step(e,&blastRecoil[i]);
        if (e->stunT)
        {
            e->stunT=e->stunT>5 ? e->stunT-5 : 0;
            continue; /* AS3 stun(): AI frozen while stunned */
        }

        s16 px = G.px * 16, py = G.py * 16;
        s16 dx = px - e->x, dy = py - e->y;
        /* Eggs have no pathfinding, weapon timer or heading. Their
         * frame changes once every four AI steps. */
        if (e->cls==E_EGG && ((u16)(dx+159)>318 || (u16)(dy+159)>318) &&
            !e->flashT && e->animT<3)
        {
            e->animT++;
            continue;
        }
        s32 d2;
        if (e->cls==E_SWARM &&
            ((u16)(dx+159)>318 || (u16)(dy+159)>318))
            d2=160L*160; /* only the contact radius matters */
        else d2=(s32)dx*dx+(s32)dy*dy;
        /* Only normalize when a handler needs the actual range. */
        s16 dist=0;
        switch (e->cls)
        {
        case E_GRUNT: case E_SHOOTINGGRUNT: case E_ROCKETGRUNT:
        case E_TROOPER: case E_TROOPERJET: case E_TROOPERCOMMANDER:
        case E_BRUTE: case E_BOMBER: case E_BOMBERSMALL:
        case E_BULL:
            dist=sqrt_i(d2);
            break;
        }

        switch (e->cls)
        {
        case E_GRUNT:
        case E_SWARM:
        case E_LARGECRITTER:
        {
            /* LargeCritter = SwarmBase x8 HP / x1.25 speed (30 = 1.875 px
             * per frame); its dist x3 has no port equivalent (the swarm
             * chases from anywhere). Shares the kamikaze idiom. */
            s16 spd=stride(e->cls==E_LARGECRITTER ? 191 : 153);
            if (e->cls==E_GRUNT) grunt_chase(e,dist,frames);
            else if (G.enraged)
            {
                if (d2>=9*9)
                {
                    flow_move(e, spd);
                    e->vx = dx;
                    e->vy = dy;
                }
            }
            else
                swarm_wander(e); /* AS3 moveRandomly(1,200) */
            if (d2<160*160)
            {
                /* kamikaze contact */
                s16 dmg = G.shieldsMax / 10 + e->hp;
                if (e->cls == E_LARGECRITTER)
                    lc_burst(e); /* preKill runs on the contact death too */
                retire_enemy(e);
                SPR_setVisibility(e->spr, HIDDEN);
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
                if (enemy_count() == 0)
                    game_room_cleared();
            }
            break;
        }
        case E_BIGSPIDER:
        {
            /* BigSpiderGunner: five rounds at >25 tick intervals.
             * Carry the remainder so gaps alternate between 5 and 6 steps. */
            flow_move(e,stride(90));
            if (e->shootT && --e->shootT) break;
            if (!e->state)
            {
                if (!attack_roll(false) || enemy_count()>=16) break;
                e->state=5;
                e->vx=0;
            }
            if (los_clear(e->x,e->y,px,py)) enemy_shoot(e,98);
            if (--e->state) { e->vx+=26; e->shootT=(e->vx+4)/5; e->vx-=5*e->shootT; }
            else e->shootT=11;
            break;
        }
        case E_SHOOTINGGRUNT:
        case E_ROCKETGRUNT:
        {
            /* GruntBase walks toward the player during its volley.
             * Four shots 100 ms apart or two rockets 200 ms apart. */
            bool rocket=e->cls==E_ROCKETGRUNT;
            /* ShootingGrunt has 0.95 inertia, RocketGrunt 0.9. */
            if (dist>8) flow_move(e,stride(rocket ? 81 : 86));
            if (e->shootT && --e->shootT) break;
            if (!dist || !los_clear(e->x,e->y,px,py))
            {
                e->shootT=3;
                e->state=0;
                break;
            }
            if (rocket)
                bullet_spawn_ex(0,e->x/16,e->y/16,(s32)dx*98/dist,(s32)dy*98/dist,
                                6*(8+6*e->toughness),3,1);
            else enemy_shoot(e,98);
            if (++e->state >= (rocket ? 2 : 4))
            {
                e->state=0;
                e->shootT=rocket ? 26 : 24;
            }
            else e->shootT=rocket ? 4 : 2;
            break;
        }
        case E_TROOPER:
        {
            /* A distant trooper on cooldown always walks, regardless
             * of line of sight. Still sample before moving when firing. */
            bool los = (dist<=52*16 || e->shootT<=1) && los_clear(e->x,e->y,px,py);
            if (dist > 52 * 16 || !los)
                flow_move(e,stride(135));
            if (e->shootT && --e->shootT) break;
            if (los && dist < 180 * 16)
            {
                enemy_shoot(e,98);
                e->shootT=6-e->toughness; /* SMG 30/25/20 ticks */
            }
            break;
        }
        case E_TROOPERJET:
        {
            /* Jet troopers fly over obstacles and fire short SMG bursts. Their
             * contact damage has a separate cooldown in vx. */
            bool los = los_clear(e->x, e->y, G.px * 16, G.py * 16);
            if (dist > 8)
                fly_step(e,dx,dy,stride(135));
            if (e->vx)
                e->vx--;
            else if (dist < 16)
            {
                s16 dmg = G.shieldsMax / 10 + e->hp;
                e->vx=40;
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
            }
            if (e->shootT && --e->shootT) break;
            u16 phase=(pcPhase+15*i)%150;
            if (los && dist && phase>11 && phase<69 &&
                crossed(pcPhase+15*i,30-5*e->toughness))
            {
                bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                (s16)((s32)dx * 98 / dist), (s16)((s32)dy * 98 / dist),
                                (s16)(2 * (8 + 6 * e->toughness)), 0, 0);

            }
            break;
        }
        case E_HOVERTROOPER:
        {
            /* Hover troopers steer independently of their aim. Keep separate
             * timers for movement and volleys. */
            if (e->shootT)
                e->shootT--;
            if (e->state)
            {
                e->vx+=5;
                s16 spd=stride(e->vx<50 ? 209-19*e->vx/5 : e->vx<=150 ? 19 : 19+19*(e->vx-150)/5);
                fly_step(e, WDX[e->vy], WDY[e->vy], spd);
                if (e->vx > 50 && e->vx < 150 && !e->shootT &&
                    (pcPhase % 10) == 0)
                {
                    if (e->state == 2)
                    {
                        if ((pcPhase % 30) == 0)
                        {
                            s16 mdx = G.px * 16 - e->x,
                                mdy = G.py * 16 - e->y;
                            s16 mlen = sqrt_i((s32)mdx * mdx +
                                              (s32)mdy * mdy);
                            if (mdx || mdy)
                                bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                                (s16)((s32)mdx * 98 / mlen),
                                                (s16)((s32)mdy * 98 / mlen),
                                                (s16)(10 *
                                                     (8 + 6 * e->toughness)),
                                                3, 1);
                        }
                    }
                    else
                        enemy_shoot(e,98);
                }
                if (e->vx > 200)
                {
                    e->state = 0;
                    e->vx = (s16)(200 +
                        ((s32)(e - G.enemies) * 61 + G.enemyTick * 7) % 300);
                }
            }
            else
            {
                e->vy = (s16)(((pcPhase / 50) * 5 +
                               (s32)(e - G.enemies) * 3) % 8);
                if (e->vx == 0)
                {
                    e->state = (u8)(1 + ((s32)((e - G.enemies) * 41 +
                                              G.enemyTick * 17) % 2));
                    e->vx = 0;
                }
                else
                {
                    e->vx=e->vx>5 ? e->vx-5 : 0;
                    fly_step(e,WDX[e->vy],WDY[e->vy],stride(190));
                }
            }
            break;
        }
        case E_TROOPERCOMMANDER:
        {
            /* Commanders combine SMG fire with reinforcement calls. */
            bool los = los_clear(e->x, e->y, G.px * 16, G.py * 16);
            if (dist > 52 * 16 || !los)
                flow_move(e,stride(135));
            if (!G.lvlReinforced && attack_roll(false))
            {
                G.lvlReinforced = 1;
                G.reinMsgT = 90;
                sfx_play(SFX_BOOM);
                spawn_wave(3, E_TROOPER);
            }
            if (e->shootT && --e->shootT) break;
            if (los && dist > 0 && dist < 180 * 16)
            {
                bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                (s16)((s32)dx * 98 / dist),
                                (s16)((s32)dy * 98 / dist),
                                (s16)(3 * (8 + 6 * e->toughness)),
                                0, 0);
                e->shootT=6-e->toughness; /* SMG 30/25/20 ticks */
            }
            break;
        }
        case E_SPIDER:
        {
            /* A spider carries one heavy rocket. After firing it retreats and
             * can release critters. */
            if (e->state == 0)
            {
                /* AS3 shootingDistance 200/400/800 ORIG px; port tiles are
                 * 16 px against the original's 52 px cells, so ~64/128/256
                 * port px (4/8/16 tiles). */
                s16 sd = (e->toughness == 0 ? 64
                         : (e->toughness == 1 ? 128 : 256)) * 16;
                e->vx=e->vx>=45 ? 50 : e->vx+5;
                if (d2 < (s32)sd*sd)
                {
                    e->vx -= 5*(s16)(e->toughness == 0 ? 2
                             : (e->toughness == 1 ? 5 : 10));
                    if (e->vx < 0)
                    {
                        s16 sdx = G.px * 16 - e->x,
                            sdy = G.py * 16 - e->y;
                        s16 slen = sqrt_i((s32)sdx * sdx +
                                          (s32)sdy * sdy);
                        if (slen)
                            bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                            (s16)((s32)sdx * 49 / slen),
                                            (s16)((s32)sdy * 49 / slen),
                                            (s16)(4 * (8 + 6 * e->toughness)),
                                            4, 1);
                        e->state = 1; /* gun released: flee */
                        e->vx = 0;
                    }
                }
                else if (d2 >= 9*9)
                    flow_move(e,stride(90));
            }
            else
            {
                if (d2 >= 9*9)
                    flow_move(e,-stride(135));
                if (e->toughness > 0 && (pcPhase % 80) == 0)
                    spawn_child(E_SWARM, e->toughness - 1, e->x, e->y);
            }
            break;
        }
        case E_RANCOR:
        {
            /* Rancor alternates pursuit and attack phases. The boss fires
             * volleys and calls reinforcements without dealing contact damage. */
            if (e->state == 0)
            {
                e->vx+=5;
                e->vy+=5;
                if (d2 >= 9*9)
                    flow_move(e,stride(135));
                if (e->vx >= 600)
                {
                    e->state = 1;
                    e->shootT = 0; /* stateTicks: animT is owned by the
                                    * generic anim tail (wraps at 4) */
                    e->vx = 0;
                }
                else if (e->vy > 400 && enemy_count() <= 3 &&
                         ((G.enemyTick * 37) % 40) == 0)
                {
                    e->state = 2;
                    e->shootT = 0;
                    e->vy = 0;
                    static const u8 rcls[7] = {
                        E_HOVERTROOPER, E_BULLBAT, E_NESTSWARM,
                        E_MINIGUNBRUTE, E_TROOPERCOMMANDER, E_TROOPER,
                        E_ROCKETBRUTE
                    };
                    u8 rt = G.episode >= 8 ? 2 : (G.episode >= 4 ? 1 : 0);
                    for (u8 k = 0; k < 3; k++)
                    {
                        s16 rx = 0, ry = 0;
                        for (u8 a = 0; a < 8; a++)
                        {
                            s16 ci = (s16)((k * 5 + a * 3 + G.enemyTick) %
                                           GRID_W);
                            s16 cj = (s16)((k * 7 + a * 5 + G.enemyTick / 2) %
                                            GRID_H);
                            s16 tx = (s16)((ROOM_OX + ci * TILE +
                                            TILE / 2) * 16);
                            s16 ty = (s16)((ROOM_OY + cj * TILE +
                                            TILE / 2) * 16);
                            if (loot_routes()[cj*GRID_W+ci]>=254)
                                continue;
                            s16 pdx = G.px * 16 - tx,
                                pdy = G.py * 16 - ty;
                            if ((s32)pdx * pdx + (s32)pdy * pdy <
                                    (s32)(100 * 16) * (100 * 16))
                                continue;
                            rx = tx;
                            ry = ty;
                            break;
                        }
                        if (rx || ry)
                            spawn_child(rcls[(G.enemyTick + k) % 7], rt, rx, ry);
                    }
                }
            }
            else if (e->state == 1)
            {
                /* Rancor.attackFrame holds frame 7 for ten ticks
                 * once per 30-tick attack cycle, twelve times. */
                e->shootT++;
                if (e->shootT>=7 && e->shootT<77 && (e->shootT-7)%6==0)
                {
                    s16 sdx = G.px * 16 - e->x, sdy = G.py * 16 - e->y;
                    s16 slen = sqrt_i((s32)sdx * sdx + (s32)sdy * sdy);
                    if (slen)
                        bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                        (s16)((s32)sdx * 148 / slen),
                                        (s16)((s32)sdy * 148 / slen),
                                        (s16)((pcPhase % 20) ? 20 : 27),
                                        5, 1);
                }
                if (e->shootT >= 82)
                {
                    e->state = 0;
                    e->shootT = 0;
                }
            }
            else
            {
                e->shootT++;
                if (e->shootT >= 20)
                {
                    e->state = 0;
                    e->shootT = 0;
                }
            }
            break;
        }
        case E_GRUNTRIDER:
        case E_GRUNTRIDERARMED:
        {
            /* Riders charge through walls and damage props along the path. Armed
             * riders own two independently timed cannons. */
            s16 rdx = G.px * 16 - e->x, rdy = G.py * 16 - e->y;
            if (rdx || rdy)
            {
                /* Both guns inherit the same continuous bearing, even
                 * though their art uses the nearest octant. */
                e->vx=rdx;
                e->vy=rdy;
                fly_step(e,rdx,rdy,stride(162));
            }
            s16 ti = (s16)((e->x / 16 - ROOM_OX) / TILE);
            s16 tj = (s16)((e->y / 16 - ROOM_OY) / TILE);
            for (s8 di = -1; di <= 1; di++)
                for (s8 dj = -1; dj <= 1; dj++)
                {
                    s16 ci = (s16)(ti + di), cj = (s16)(tj + dj);
                    if (ci < 0 || ci >= GRID_W || cj < 0 ||
                        cj >= GRID_H)
                        continue;
                    if (!G.coverHp[cj * GRID_W + ci])
                        continue;
                    s16 cx = (s16)((ROOM_OX + ci * TILE + TILE / 2) * 16);
                    s16 cy = (s16)((ROOM_OY + cj * TILE + TILE / 2) * 16);
                    s32 ddx = e->x - cx, ddy = e->y - cy;
                    if ((s32)ddx * ddx + (s32)ddy * ddy <
                            (s32)(12 * 16) * (12 * 16))
                        cover_damage(cx / 16, cy / 16, 37);
                }
            break;
        }
        case E_GRUNTRIDERCANNON:
        {
            /* Each cannon inherits the rider bearing and fires once per second.
             * Retire detached cannons before checking room completion. */
            Enemy *o = (e->owner < MAX_ENEMIES) ? &G.enemies[e->owner]
                                                : NULL;
            if (!o || !o->active || o->cls != E_GRUNTRIDERARMED)
            {
                SPR_setVisibility(e->spr, HIDDEN);
                retire_enemy(e);
                if (enemy_count() == 0)
                    game_room_cleared();
            }
            else
            {
                rider_mount(e,o);
                if (++e->shootT >= 20)
                {
                    e->shootT = 0;
                    s16 sdx=o->vx, sdy=o->vy;
                    s16 len = sqrt_i((s32)sdx * sdx + (s32)sdy * sdy);
                    if (len)
                        bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                        (s16)((s32)sdx * 148 / len),
                                        (s16)((s32)sdy * 148 / len),
                                        20, 5, 1);
                }
            }
            break;
        }
        case E_WASP:
        {
            /* Wasps orbit the player with a periodic change in the approach
             * angle. */
            static const s8 WSIN[13] = {-87, -77, -64, -50, -34, -17, 0,
                                        17, 34, 50, 64, 77, 87};
            static const s8 WCOS[13] = {50, 64, 77, 87, 94, 98, 100, 98,
                                        94, 87, 77, 64, 50};
            s16 tri;
            switch ((pcPhase / 250 + e->vx) & 3)
            {
            case 1: tri = 100; break;
            case 3: tri = -100; break;
            default: tri = 0; break;
            }
            s16 weave = (s16)((e->vy * tri) / 100); /* -60..60 deg */
            s16 wi = (s16)((weave + 60) / 10);
            if (wi < 0)
                wi = 0;
            if (wi > 12)
                wi = 12;
            if (d2)
            {
                s16 len = sqrt_i((s32)dx * dx + (s32)dy * dy);
                if (len)
                {
                    s16 dxu = (s16)((s32)dx * 16 / len);
                    s16 dyu = (s16)((s32)dy * 16 / len);
                    /* dir = -sin*u + cos*perp, perp = (-dyu, dxu) */
                    s16 ax = (s16)((s32)(-WSIN[wi]) * dxu +
                                   (s32)WCOS[wi] * (-dyu));
                    s16 ay = (s16)((s32)(-WSIN[wi]) * dyu +
                                   (s32)WCOS[wi] * dxu);
                    fly_step(e,ax,ay,stride(211));
                }
            }
            if (d2 < 176L*176)
            {
                /* kamikaze: explode, hurt, die if the player survives */
                s16 dmg = G.shieldsMax / 10 + e->hp;
                retire_enemy(e);
                SPR_setVisibility(e->spr, HIDDEN);
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
                if (enemy_count() == 0)
                    game_room_cleared();
            }
            break;
        }
        case E_BFG:
        {
            /* The BFG tracks the player and fires heavy rounds during the active
             * part of its cycle. */
            if (turret_fire(e))
            {
                s16 sdx = G.px * 16 - e->x, sdy = G.py * 16 - e->y;
                s16 len = sqrt_i((s32)sdx * sdx + (s32)sdy * sdy);
                if (len)
                    bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                    (s16)((s32)sdx * 148 / len),
                                    (s16)((s32)sdy * 148 / len),
                                    20, 5, 1);
            }
            break;
        }
        case E_CRITTERCLUSTERGRENADE:
        case E_SPIDERSPIT:
        {
            /* Both launchers lob grenades over cover. One deals splash damage
             * and the other delivers a live critter. */
            static const s16 WDX[8] = {16, 11, 0, -11, -16, -11, 0, 11};
            static const s16 WDY[8] = {0, 11, 16, 11, 0, -11, -16, -11};
            if (e->vx<30000) e->vx+=5;
            if (e->state < 16)
            {
                s16 d = ((pcPhase / 50) + i * 3) % 8;
                s16 nx=e->x+WDX[d]*stride(90)/16;
                s16 ny=e->y+WDY[d]*stride(90)/16;
                if (tile_passable(nx / 16, ny / 16))
                {
                    e->x = nx;
                    e->y = ny;
                }
                bool fire = false;
                if (e->cls == E_CRITTERCLUSTERGRENADE)
                    fire = (e->vx % 100) == 0;
                else
                {
                    if (e->vy>0 && e->vx>=26)
                    {
                        e->vy--;
                        e->vx-=26;
                        fire = true;
                    }
                    if (!e->vy && e->vx>50 && attack_roll(false) && enemy_count()<16)
                    {
                        e->vy=3;
                        e->vx=26; /* First grenade on the next AI update. */
                    }
                    if (fire && !e->vy) e->vx=0;
                }
                if (fire)
                {
                    s16 sdx = G.px * 16 - e->x, sdy = G.py * 16 - e->y;
                    s16 slen = sqrt_i((s32)sdx * sdx + (s32)sdy * sdy);
                    if (slen)
                    {
                        /* Scale grenade speed with distance to the target. */
                        s16 spd=slen/30;
                        if (spd>148)
                            spd=148;
                        bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                        (s16)(sdx * spd / slen),
                                        (s16)(sdy * spd / slen),
                                        e->cls == E_CRITTERCLUSTERGRENADE
                                            ? 100 : 0,
                                        6,
                                        e->cls == E_CRITTERCLUSTERGRENADE
                                            ? 1 : 0);
                    }
                    e->state++;
                }
            }
            else
                flow_move(e,stride(180));
            break;
        }
        case E_BRUTE:
        {
            if (e->pcarry)
                brute_prop(e, dist);
            else
            {
            brute_prop_scan(e, dist);
            if (dist > 8)
                flow_move(e,stride(180));
            if (dist < 12 * 16)
            {
                /* heavy kamikaze charge; hurts more while healthy */
                s16 dmg = 15 + e->hp / 2;
                retire_enemy(e);
                SPR_setVisibility(e->spr, HIDDEN);
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
                if (enemy_count() == 0)
                    game_room_cleared();
            }
            }
            break;
        }
        case E_ROCKETBRUTE:
        case E_MINIGUNBRUTE:
        {
            /* Brute.stateStopAndFire lasts 200 PC ticks. A launcher
             * slows running by half and a minigun by two thirds. */
            bool launcher = (e->cls == E_ROCKETBRUTE);
            if (d2 >= 9*9 && !e->vx)
                flow_move(e,stride(launcher ? 90 : 60));
            if (launcher && d2 < 150L*150)
            {
                /* The rocket brute drops its launcher at close range. */
                s16 dmg = 15 + e->hp / 2;
                retire_enemy(e);
                SPR_setVisibility(e->spr, HIDDEN);
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
                if (enemy_count() == 0)
                    game_room_cleared();
                break;
            }
            if (e->shootT)
                e->shootT--; /* already converted by first_shot */
            else if (e->vx)
            {
                e->vx+=5;
                if (launcher)
                {
                    if (e->vx == 50 || e->vx == 100 || e->vx == 150)
                    {
                        /* Fire at ticks 50, 100 and 150 of the attack. */
                        s16 dx = G.px * 16 - e->x, dy = G.py * 16 - e->y;
                        s16 len = sqrt_i((s32)dx * dx + (s32)dy * dy);
                        if (len)
                            bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                            (s32)dx * 69 / len, (s32)dy * 69 / len,
                                            (s16)((8 + 6 * e->toughness) * 2),
                                            4, 1);
                    }
                }
                else if (e->vx % 10 == 0)
                {
                    /* GruntBullet every 10 ticks (stateTicks % 10 == 0):
                     * 4 px/f, damage 8+6t (damageMult 1, no doubling) =
                     * enemy_shoot's defaults at spd 64. ~20 shots per
                     * 200-tick burst (AS3 also fires at stateTicks 0 on
                     * entry - off-by-one, immaterial). The looping
                     * bruteMinigunFire SFX has no PSG equivalent. */
                    enemy_shoot(e,98);
                }
                if (e->vx >= 200)
                    e->vx = 0; /* stateTicks > 200 -> stateRunning */
            }
            else if (d2>=151L*151 && attack_roll(launcher))
                e->vx=5;
            break;
        }
        case E_NEST:
        case E_SPAWN:
        case E_BATNEST:
        {
            hatch_tick(e,i);
            break;
        }
        case E_BOMBER:
        case E_BOMBERSMALL:
        {
            if (dist>12*16) fly_step(e,dx,dy,stride(135));
            if (e->cls==E_BOMBER && (!e->shootT || !--e->shootT) && dist)
            {
                /* Bomber fires four bombs at progress 50. Later attacks
                 * require >200 ticks plus the random aim check. */
                for (s16 k=-3;k<=3;k+=2)
                {
                    s16 speed=60+((G.tick+7*k+21)%60);
                    s16 vx=divs((s32)dx*speed,dist),vy=divs((s32)dy*speed,dist);
                    bullet_spawn(0,e->x/16,e->y/16,vx-vy*k/17,vy+vx*k/17,8+6*e->toughness);
                }
                e->shootT=41+(G.tick%4);
            }
            if (dist<12*16)
            {
                retire_enemy(e);
                SPR_setVisibility(e->spr,HIDDEN);
                if (player_hit(8+6*e->toughness,e->x/16,e->y/16)) return;
                if (!enemy_count()) game_room_cleared();
            }
            break;
        }
        case E_BULL:
        {
            /* mini-boss: stand -> locked charge dash -> stun, repeat */
            if (e->state == 0)
            {
                if (dist > 8)
                    flow_move(e, 6);
                if (e->shootT)
                    e->shootT--;
                else if (dist)
                {
                    e->state = 1;
                    e->vx = (s16)((s32)dx * 40 / dist);
                    e->vy = (s16)((s32)dy * 40 / dist);
                    e->shootT = 24;
                }
            }
            else if (e->state == 1)
            {
                e->x += e->vx;
                e->y += e->vy;
                if (e->x < ROOM_OX * 16 + 8)
                    e->x = ROOM_OX * 16 + 8;
                if (e->x > (ROOM_OX + GRID_W * TILE) * 16 - 8)
                    e->x = (ROOM_OX + GRID_W * TILE) * 16 - 8;
                if (e->y < ROOM_OY * 16 + 8)
                    e->y = ROOM_OY * 16 + 8;
                if (e->y > (ROOM_OY + GRID_H * TILE) * 16 - 8)
                    e->y = (ROOM_OY + GRID_H * TILE) * 16 - 8;
                if (e->shootT)
                    e->shootT--;
                else
                {
                    e->state = 2;
                    e->shootT = 40;
                }
            }
            else if (e->shootT)
                e->shootT--;
            else
            {
                e->state = 0;
                e->shootT = 40;
            }
            if (dist < 14 * 16)
            {
                s16 dmg = 20 + e->hp / 4;
                e->state = 2;
                e->shootT = 30;
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
            }
            break;
        }
        case E_BULLGUNNER:
        {
            /* BullGunner carries a WalkerTurret with an 80-tick idle phase. */
            if (d2 >= 1025L*1025) flow_move(e,14);
            if (turret_fire(e) && los_clear(e->x,e->y,px,py)) enemy_shoot(e,98);
            if (d2 < 256L*256)
            {
                s16 dmg = 20 + e->hp / 8;
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
            }
            break;
        }
        case E_BULLBAT:
        case E_BULLBOMB:
        case E_HOVERSWARM:
        {
            /* HoverSwarmBase turns for at least one second, then
             * commits to a bearing for 50 ticks (BullBat uses 200). */
            if (e->state==2)
            {
                fly_step(e,e->vx,e->vy,stride(392));
                if (!--e->shootT || e->x<=ROOM_OX*16+8 || e->y<=ROOM_OY*16+8 ||
                    e->x>=(ROOM_OX+GRID_W*TILE)*16-8 ||
                    e->y>=(ROOM_OY+GRID_H*TILE)*16-8)
                {
                    e->state=0;
                    e->shootT=20;
                }
            }
            else
            {
                fly_step(e,dx,dy,stride(137));
                if (e->shootT) e->shootT--;
                else if (d2 && attack_roll(false))
                {
                    e->state=2;
                    e->shootT=e->cls==E_HOVERSWARM ? 10 : 40;
                    e->vx=dx;
                    e->vy=dy;
                }
            }
            if (d2 < 128L*128)
            {
                /* kamikaze: explode, hurt, die if the player survives */
                s16 dmg = G.shieldsMax / 10 + e->hp;
                retire_enemy(e);
                SPR_setVisibility(e->spr, HIDDEN);
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
                if (enemy_count() == 0)
                    game_room_cleared();
            }
            break;
        }
        case E_EGG:
        {
            /* stationary trap: touching hatches it and removes it with no
             * player damage (AS3 Egg.handlePlayerCollision: kill+remove) */
            if (d2 < 160L*160)
            {
                enemy_die(e, true);
                break;
            }
            break;
        }
        case E_CRITTERJUMP:
        {
            G.enraged = 1; /* AS3 CritterJump.doMovement: every tick alive */
            /* ep7+ tanky jumper (AS3 CritterJump): ground-tracks the player;
             * once armed and in range it launches a 100-tick locked jump
             * dash (~1.6 px/f) that flies over walls, then re-arms; kamikaze
             * contact like the rest of the SwarmBase family */
            if (e->state == 1) /* jumping: locked vx,vy for shootT ticks */
            {
                e->x += e->vx;
                e->y += e->vy;
                if (e->x < ROOM_OX * 16 + 8)
                    e->x = ROOM_OX * 16 + 8;
                if (e->x > (ROOM_OX + GRID_W * TILE) * 16 - 8)
                    e->x = (ROOM_OX + GRID_W * TILE) * 16 - 8;
                if (e->y < ROOM_OY * 16 + 8)
                    e->y = ROOM_OY * 16 + 8;
                if (e->y > (ROOM_OY + GRID_H * TILE) * 16 - 8)
                    e->y = (ROOM_OY + GRID_H * TILE) * 16 - 8;
                if (e->shootT < 20)
                    e->shootT++;
                else
                {
                    e->state = 0;
                    e->shootT=0;
                }
            }
            else
            {
                if (d2)
                    flow_move(e,stride(153));
                if (e->shootT)
                    e->shootT--;
                else if (d2 && d2 < 992L*992)
                {
                    /* takeoff: lock the direction toward the player */
                    s16 len = sqrt_i((s32)dx * dx + (s32)dy * dy);
                    if (len)
                    {
                        e->state = 1;
                        e->shootT = 1;
                        e->vx = (s16)((s32)dx * stride(360) / len);
                        e->vy = (s16)((s32)dy * stride(360) / len);
                    }
                }
            }
            if (d2 < 160L*160)
            {
                /* kamikaze: explode, hurt, die if the player survives */
                s16 dmg = G.shieldsMax / 10 + e->hp;
                retire_enemy(e);
                SPR_setVisibility(e->spr, HIDDEN);
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
                if (enemy_count() == 0)
                    game_room_cleared();
            }
            break;
        }
        case E_VENT:
        {
            /* Vent releases are spaced 30 ticks apart. Each release wakes the
             * swarm. */
            if (e->state)
            {
                s32 prog=((s32)e->anim*4+e->animT)*5;
                if (prog > e->vx && prog < e->vy && (prog % 30) == 0)
                {
                    G.enraged = 1; /* AS3 Vent: every release enrages */
                    for (u8 i = 0; i < MAX_ENEMIES; i++)
                    {
                        Enemy *h = &G.enemies[i];
                        if (h->active)
                            continue;
                        h->active = true;
                        h->stunT = 0; /* fresh state */
                        h->wasFrozen = 0;
                        h->cls = E_SWARM;
                        h->toughness = e->toughness;
                        h->hp = enemy_hp(E_SWARM, e->toughness);
                        h->state = 0;
                        h->anim = 0;
                        h->animT = 0;
                        h->shootT = 0;
                        h->flashT = 0;
                        h->vx = h->vy = 0;
                        h->x = e->x;
                        h->y = e->y;
                        if (h->spr) SPR_releaseSprite(h->spr);
                        h->spr = add_enemy_sprite(h);
                        SPR_setVisibility(h->spr, VISIBLE);
                        break;
                    }
                }
            }
            break;
        }
        case E_NESTSWARM:
        {
            /* tanky kamikaze bug (AS3 NestSwarm, SwarmBase lineage:
             * baseHealth x7, extra stays x0.3): tracks at 1.5 px/f like
             * E_SWARM; contact explodes AND bursts 4 goo (kill()
             * override); bullet kills burst goo via enemy_die. Crawl =
             * 15-frame Spawn_b cycle (Spawn_b020 missing from the
             * extraction - documented). */
            if (G.enraged)
            {
                if (d2 >= 9*9)
                {
                    flow_move(e,stride(135));
                    e->vx = dx;
                    e->vy = dy;
                }
            }
            else
                swarm_wander(e); /* SwarmBase lineage reads the flag */
            if (d2 < 160L*160)
            {
                /* kamikaze contact + goo burst */
                goo_burst(e->x, e->y, (s16)(8 + 6 * e->toughness));
                s16 dmg = G.shieldsMax / 10 + e->hp;
                retire_enemy(e);
                SPR_setVisibility(e->spr, HIDDEN);
                if (player_hit(dmg, e->x / 16, e->y / 16))
                    return;
                if (enemy_count() == 0)
                    game_room_cleared();
            }
            break;
        }
        case E_MOUNTTURRET:
        {
            /* Check line of sight before firing the mounted turret. */
            if (turret_fire(e) && los_clear(e->x,e->y,px,py))
                enemy_shoot(e,98);
            break;
        }
        case E_GOOTURRET:
        case E_GOOTURRETSPAWN:
        {
            /* Worms emerge, attack and retract on a 500-tick cycle. Spawn
             * variants hatch critters in place of firing goo. */
            e->vx+=5;
            if (e->vx>=500) e->vx-=500;
            s16 p=e->vx;
            SPR_setVisibility(e->spr, (p >= 10 && p <= 200) ? VISIBLE : HIDDEN);
            if (e->cls == E_GOOTURRET)
            {
                if (goo_fire(p))
                {
                    s32 seed = G.enemyTick * 37 + (s32)(e - G.enemies) * 91;
                    s16 spd=37+((seed>>4)&7)*7;
                    s16 dxp = G.px * 16 - e->x, dyp = G.py * 16 - e->y;
                    s16 len = sqrt_i((s32)dxp * dxp + (s32)dyp * dyp);
                    if (len)
                        goo_shot(e->x, e->y,
                                 (s16)(dxp * spd / len), (s16)(dyp * spd / len),
                                 (s16)(8 + 6 * e->toughness),
                                 (u8)(60 + (seed >> 8) % 91),
                                 (u8)((seed >> 5) & 3));
                }
            }
            else if (p>=50 && p<145 && crossed(p,20))
            {
                /* GooTurretSpawn: vomit a Swarm (AS3 updateFiring override) */
                for (u8 i = 0; i < MAX_ENEMIES; i++)
                {
                    Enemy *h = &G.enemies[i];
                    if (h->active)
                        continue;
                    h->active = true;
                    h->stunT = 0; /* fresh state */
                    h->wasFrozen = 0;
                    h->cls = E_SWARM;
                    h->toughness = e->toughness;
                    h->hp = enemy_hp(E_SWARM, e->toughness);
                    h->state = 0;
                    h->anim = 0;
                    h->animT = 0;
                    h->shootT = 0;
                    h->flashT = 0;
                    h->vx = h->vy = 0;
                    h->x = e->x;
                    h->y = e->y;
                    if (h->spr) SPR_releaseSprite(h->spr);
                    h->spr = add_enemy_sprite(h);
                    SPR_setVisibility(h->spr, VISIBLE);
                    break;
                }
            }
            break;
        }
        case E_FLOORGUN:
        case E_SCREAMERTURRET:
        {
            /* Terran turrets normally target enemies. Repeated player hits add
             * the player to their target pool. Floor guns must rise before
             * firing. Screamer turrets fire rockets in bursts. */
            if (e->shootT)
                e->shootT--; /* already converted by first_shot */
            if ((pcPhase % 100) == 0 && e->state)
                e->state--; /* playerHits decay */
            if (e->vy == -1 && !G.turretAngry)
            {
                /* calm expiry on a player lock-on: the original drops
                 * the target with 2%/tick */
                if (attack_roll(true))
                    e->vy = 0;
            }
            else if (e->vy > 0)
            {
                Enemy *t = &G.enemies[e->vy - 1];
                if (!t->active || t == e || t->cls == E_VENT ||
                    ((t->cls == E_GOOTURRET ||
                      t->cls == E_GOOTURRETSPAWN) &&
                     (t->vx < 50 || t->vx > 200)))
                    e->vy = 0; /* target gone or retracted */
            }
            if (!e->vy)
            {
                /* re-acquire: random pool member (AS3 randInt over
                 * [enemies..., player]; the player is appended last
                 * when angry) */
                s32 seed = (s32)G.enemyTick * 31 + (s32)(e - G.enemies) * 97 + 11;
                u8 n = G.turretAngry ? 1 : 0;
                for (u8 i = 0; i < MAX_ENEMIES; i++)
                {
                    Enemy *c = &G.enemies[i];
                    if (!c->active || c == e || c->cls == E_VENT ||
                        c->cls == E_FLOORGUN || c->cls == E_SCREAMERTURRET)
                        continue;
                    if ((c->cls == E_GOOTURRET ||
                         c->cls == E_GOOTURRETSPAWN) &&
                        (c->vx < 50 || c->vx > 200))
                        continue; /* retracted: collision width 0 */
                    n++;
                }
                if (n)
                {
                    u8 pick = (u8)(((u32)seed) % n);
                    if (G.turretAngry && pick + 1 == n)
                        e->vy = -1;
                    else
                    {
                        u8 k = 0;
                        for (u8 i = 0; i < MAX_ENEMIES; i++)
                        {
                            Enemy *c = &G.enemies[i];
                            if (!c->active || c == e || c->cls == E_VENT ||
                                c->cls == E_FLOORGUN ||
                                c->cls == E_SCREAMERTURRET)
                                continue;
                            if ((c->cls == E_GOOTURRET ||
                                 c->cls == E_GOOTURRETSPAWN) &&
                                (c->vx < 50 || c->vx > 200))
                                continue;
                            if (k++ == pick)
                            {
                                e->vy = (s16)(i + 1);
                                break;
                            }
                        }
                    }
                }
            }
            if (e->cls == E_FLOORGUN)
            {
                /* pop-up lifecycle: rise while targeted, retract without
                 * one (the original gates the retract on the rotation
                 * settling near 0 - no rotation in the port) */
                if (e->vy)
                {
                    if (e->vx < 100)
                        e->vx+=5;
                }
                else if (e->vx > 0)
                    e->vx-=5;
                SPR_setVisibility(e->spr, e->vx >= 50 ? VISIBLE : HIDDEN);
            }
            else
            {
                e->vx+=5;
                if (e->vx >= 400)
                    e->vx-=400;
            }
            if (e->vy && !e->shootT)
            {
                Enemy *t = e->vy > 0 ? &G.enemies[e->vy - 1] : NULL;
                if (e->vy == -1 || (t && t->active))
                {
                    s16 tx = (e->vy == -1) ? G.px * 16 : t->x;
                    s16 ty = (e->vy == -1) ? G.py * 16 : t->y;
                    s16 dx = tx - e->x, dy = ty - e->y;
                    s32 seed = (s32)G.enemyTick * 37 + (s32)(e - G.enemies) * 91;
                    s16 j = (s16)(((seed >> 4) & 63) - 32); /* +-7.2deg */
                    s16 rx = (s16)((dx * 256 - dy * j) / 256);
                    s16 ry = (s16)((dy * 256 + dx * j) / 256);
                    s16 len = sqrt_i((s32)rx * rx + (s32)ry * ry);
                    if (len)
                    {
                        if (e->cls == E_FLOORGUN)
                        {
                            s32 ph = (s32)pcPhase + (s32)(e - G.enemies) * 37;
                            if (e->vx >= 100 && (ph % 200) < 100 &&
                                crossed(ph,10))
                                bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                                (s16)((s32)dx * 98 / len),
                                                (s16)((s32)dy * 98 / len),
                                                (s16)(8 + 6 * e->toughness),
                                                1, G.turretAngry ? 1 : 0);
                        }
                        else if (e->vx < 40 && crossed(e->vx,10))
                            bullet_spawn_ex(0, e->x / 16, e->y / 16,
                                            (s16)((s32)dx * 86 / len),
                                            (s16)((s32)dy * 86 / len),
                                            (s16)((8 + 6 * e->toughness) * 2),
                                            2, G.turretAngry ? 1 : 0);
                    }
                }
            }
            break;
        }
        }

        /* animation + flash */
        if (++e->animT >= 4)
        {
            e->animT = 0;
            e->anim++;
        }
        if (!e->active || !e->spr) continue;
        const SpriteDefinition *def=e->spr->definition;
        room_position(e->spr,(e->x>>4)-(def->w>>1),(e->y>>4)-(def->h>>1));
        /* Use displacement for walkers and orbiters. The previous
         * player-relative vector is available from the start of this tick.
         * Keep the last heading while stopped or against a wall. */
        s16 mx=dx-(px-e->x),my=dy-(py-e->y);
        u16 phase=(e->anim+((e->animT+(i&3))>>2))&3;
        u16 pose=e->anim&3;
        u16 dir=heading[i];
        switch (e->cls)
        {
        case E_GRUNT: case E_SWARM:
            dir=bearing(mx,my,dir);
            pose=dir*4+(e->cls==E_SWARM ? phase : pose);
            break;
        case E_SHOOTINGGRUNT: case E_ROCKETGRUNT:
            /* During a volley the muzzle follows the player even if
             * pathfinding has taken the feet around a corner. */
            dir=e->state || e->shootT>19 || !(mx|my)
                ? bearing(dx,dy,dir) : facing8(mx,my);
            pose=e->cls==E_ROCKETGRUNT ? dir*4+phase : pose*8+dir;
            break;
        case E_BULLGUNNER:
            dir=bearing(dx,dy,dir);
            pose=dir;
            break;
        case E_NEST: case E_BATNEST: pose=e->anim%3; break;
        case E_SPAWN: break;
        case E_EGG:
            pose=e->anim&7;
            if (pose>4) pose=8-pose;
            pose+=e->state*5;
            break;
        case E_VENT: pose=e->shootT; break;
        default:
            switch (e->cls)
            {
            case E_TROOPER: case E_TROOPERJET: case E_TROOPERCOMMANDER:
            case E_BRUTE: case E_ROCKETBRUTE: case E_MINIGUNBRUTE:
            {
                u16 walk=bearing(mx,my,dir);
                dir=bearing(px-e->x,py-e->y,dir);
                if (e->cls==E_BRUTE && e->pcarry && e->ptgt<GRID_W*GRID_H &&
                    !G.propHold[e->ptgt])
                    dir=bearing(center[e->ptgt].x*16-e->x,center[e->ptgt].y*16-e->y,dir);
                u16 axis=(walk-dir)&3;
                pose=axis*4+phase;
                break;
            }
            case E_BIGSPIDER: case E_SPIDERSPIT: case E_CRITTERCLUSTERGRENADE:
                dir=bearing(px-e->x,py-e->y,dir);
                pose=phase;
                break;
            case E_SPIDER:
                dir=e->state ? bearing(mx,my,dir) : bearing(dx,dy,dir);
                if (e->state) pose+=4;
                break;
            case E_BULL:
                if (e->state==1) dir=bearing(e->vx,e->vy,dir);
                else if (!e->state) dir=bearing(mx,my,dir);
                break;
            case E_CRITTERJUMP:
                if (e->state==1)
                {
                    u8 s=e->shootT*5;
                    pose=10+(s<50 ? s/10 : s>50 ? (100-s)/10 : 4);
                    dir=bearing(e->vx,e->vy,dir);
                }
                else { pose=e->anim%10; dir=bearing(mx,my,dir); }
                break;
            case E_NESTSWARM: pose=e->anim%15; dir=bearing(mx,my,dir); break;
            case E_WASP: pose=e->anim&7; dir=bearing(mx,my,dir); break;
            case E_LARGECRITTER: case E_BOMBER: case E_BOMBERSMALL:
                dir=bearing(mx,my,dir);
                break;
            case E_HOVERSWARM: case E_BULLBAT: case E_BULLBOMB:
                dir=e->state==2 ? bearing(e->vx,e->vy,dir) : bearing(mx,my,dir);
                pose=e->cls==E_HOVERSWARM ? e->anim&15 : phase;
                break;
            case E_MOUNTTURRET: case E_BFG:
                dir=bearing(dx,dy,dir); pose=0; break;
            case E_SCREAMERTURRET: case E_FLOORGUN:
                if (e->vy==-1) dir=bearing(dx,dy,dir);
                else if (e->vy>0 && e->vy<=MAX_ENEMIES)
                {
                    Enemy *target=&G.enemies[e->vy-1];
                    dir=bearing(target->x-e->x,target->y-e->y,dir);
                }
                pose=e->cls==E_FLOORGUN && e->vx>=100;
                break;
            case E_GOOTURRET: case E_GOOTURRETSPAWN:
                pose=worm_pose(e->vx,e->cls==E_GOOTURRETSPAWN);
                dir=bearing(dx,dy,dir);
                if (e->vx<80) dir=(dir+7)&7;
                else if (e->vx>120) dir=(dir+1)&7;
                break;
            case E_HOVERTROOPER:
                dir=bearing(px-e->x,py-e->y,dir);
                pose=e->anim%10;
                if (pose>5) pose=10-pose;
                break;
            case E_RANCOR:
                dir=bearing(dx,dy,dir);
                if (e->state) pose=(e->state==2 ? 7 : 4)+e->anim%3;
                break;
            case E_GRUNTRIDER: case E_GRUNTRIDERARMED:
                dir=bearing(mx,my,dir);
                pose=e->anim%7;
                break;
            case E_GRUNTRIDERCANNON:
                dir=heading[e->owner]; pose=e->vx&1; break;
            }
            pose=pose*8+dir;
        }
        heading[i]=dir;
        enemy_pose(e->spr,pose);
        if (e->flashT)
        {
            e->flashT--;
            SPR_setPalette(e->spr, e->flashT >= 2 ? PAL3 : PAL0);
        }
    }
}
/* Prefer the PC EnemyCrack positions, skipping blocked tiles and
 * the mech. Alternate cells are used if a prop still covers a crack. */
static bool breach_free(s16 x,s16 y)
{
    if (tile_at(x,y)==255 || !tile_passable(x,y)) return false;
    if (abs(x-G.px)<24 && abs(y-G.py)<24) return false;
    for (u8 i=0;i<MAX_ENEMIES;i++)
    {
        Enemy *e=&G.enemies[i];
        if (e->active && abs(e->x/16-x)<14 && abs(e->y/16-y)<14) return false;
    }
    return true;
}

static void wave_at(u8 n,u8 cls,bool ambush)
{
    /* Wave placement used to accept isolated islands behind rails. */
    const u8 *route=enemy_flying(cls) ? NULL : loot_routes();
    u16 cursor=0;
    u8 crack=ambush ? class_id_of("EnemyCrack") : 0;
    u8 t = G.episode >= 8 ? 2 : (G.episode >= 4 ? 1 : 0);
    for (u8 k = 0; k < n; k++)
    {
        for (u8 i = 0; i < MAX_ENEMIES; i++)
        {
            Enemy *e = &G.enemies[i];
            if (e->active)
                continue;
            u16 cell=(G.tick*37+k*91+i*13)%(GRID_W*GRID_H);
            bool placed=false;
            while (ambush && cursor<G.room->ncontent)
            {
                const RmContent *c=&room_content[G.room->coff+cursor++];
                const RmSpawn *tpl=&template_spawns[c->tpl];
                if (!tpl->n || tpl->e[0].cls!=crack) continue;
                s16 x=orig_to_px(36+780*(s32)c->xf/256);
                s16 y=orig_to_py(40+572*(s32)c->yf/256);
                if (!breach_free(x,y)) continue;
                cell=(y-ROOM_OY)/TILE*GRID_W+(x-ROOM_OX)/TILE;
                if (route && route[cell]>=254) continue;
                placed=true;
                break;
            }
            for (u16 test=0;!placed && test<GRID_W*GRID_H;test++)
            {
                s16 x=ROOM_OX+cell%GRID_W*TILE+TILE/2;
                s16 y=ROOM_OY+cell/GRID_W*TILE+TILE/2;
                if ((!route || route[cell]<254) &&
                    (ambush ? breach_free(x,y) : G.plan[cell]<254)) placed=true;
                else cell=(cell+37)%(GRID_W*GRID_H);
            }
            if (!placed) return;
            e->active = true;
            e->stunT = 0; /* fresh state */
            e->wasFrozen = 0;
            e->cls = cls;
            e->toughness = t;
            e->hp = enemy_hp(cls, t);
            e->state = (cls == E_SWARM || cls == E_LARGECRITTER ||
                        cls == E_NESTSWARM)
                       ? 255 /* no wander target yet */ : 0;
            e->anim = 0;
            e->animT = 0;
            e->shootT = first_shot(cls,e-G.enemies,60);
            e->flashT = 0;
            e->vx = e->vy = 0;
            e->x = (s16)(ROOM_OX + (cell % GRID_W) * TILE + TILE / 2) * 16;
            e->y = (s16)(ROOM_OY + (cell / GRID_W) * TILE + TILE / 2) * 16;
            if (e->spr) SPR_releaseSprite(e->spr);
            e->spr = add_enemy_sprite(e);
            if (ambush) fx_spark(e->x/16,e->y/16,false);
            SPR_setVisibility(e->spr, VISIBLE);
            break;
        }
    }
}


void spawn_wave(u8 n,u8 cls)
{
    wave_at(n,cls,false);
}

void spawn_ambush(void)
{
    wave_at(4,E_SWARM,true);
}

/* ------------------------------------------------------------------ */
/* FloorProp destructible props (AS3 Objects.FloorProp).      */
/* Grid-cell blocks following the DestructableCover pattern: room      */
/* load fills G.propHp/propFrm, prop_room_init adds one sprite per    */
/* cell, bullets damage them (bullets.c), passable() blocks them.     */
/* blowUp (AS3): 90% pickup drop / 10% trap attempt (player >37 port  */
/* px away, once per run). Flying/rolling/throwing physics, prop      */
/* groups, shockwave pickup, scar decals and EnemyCrack chaining are  */
/* deferred.                                                          */
/* ------------------------------------------------------------------ */
extern const SpriteDefinition spr_prop16;
extern const SpriteDefinition spr_prop24;
extern const SpriteDefinition spr_prop32;
extern const SpriteDefinition spr_barrelroll;

static Sprite *propSpr[GRID_W * GRID_H];
static u8 fuse[GRID_W*GRID_H];
static u8 hitTime[GRID_W*GRID_H],propTicks;
void prop_throw_start(u16 c)
{
    G.propThrow[c]=1;
    G.propTT[c]=0;
    propTicks=32;
}
static u8 propCells[GRID_W*GRID_H],propCount;
u8 rollingProps;
static bool prop_trap_done;

static void prop_create_trap(void);
static void prop_remove(u16 c);
static void prop_blow(u16 c, s16 cx, s16 cy);
static void blast_chain(s16 x,s16 y);

void prop_clear(void)
{
    propCount=rollingProps=propTicks=0;
    memset(fuse,0,sizeof(fuse));
    memset(hitTime,0,sizeof(hitTime));
    for (u16 i = 0; i < GRID_W * GRID_H; i++)
        if (propSpr[i])
        {
            SPR_releaseSprite(propSpr[i]);
            propSpr[i] = NULL;
        }
    for (u16 k = 0; k < GRID_W * GRID_H; k++)
    {
        G.propFly[k] = 0;
        G.propHold[k] = 0;
        G.propThrow[k] = 0;
        G.propTT[k] = 0;
    }
    prop_trap_done = false;
}

void prop_room_init(void)
{
    for (u16 i = 0; i < GRID_W * GRID_H; i++)
    {
        if (!G.propFrm[i] || propSpr[i])
            continue;
        propCells[propCount++]=i;
        u16 ci = i % GRID_W, cj = i / GRID_W;
        u8 sheet = G.propFrm[i] >> 4;
        u8 idx = G.propFrm[i] & 15;
        const SpriteDefinition *sd;
        u8 sz;
        if (G.propFrm[i]==0x13)
        {
            sd=&spr_vendor;
            idx=0;
            sz=24;
        }
        else if (prop_art_kind[G.propFrm[i]] == 2)
        {
            /* kind-2 barrel renders the real barrel_roll art
             * (the prop_39 gear was a stand-in for the missing prop_30);
             * static pose = frame 0, roll anim cycles in prop_update */
            sd = &spr_barrelroll;
            idx = G.propFrm[i]==0x32 ? 10 : 0;
            sz = 24;
        }
        else
        {
            sd = sheet == 1 ? &spr_prop16
               : sheet == 2 ? &spr_prop24 : &spr_prop32;
            sz = sheet == 1 ? 16 : sheet == 2 ? 24 : 32;
        }
        s16 cx = ROOM_OX + ci * 16 + 8, cy = ROOM_OY + cj * 16 + 8;
        propSpr[i] = room_sprite(sd, cx - sz / 2, cy - sz / 2 - (sd==&spr_vendor ? 5 : 0),
                                   TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        if (!propSpr[i]) continue;
        SPR_setDepth(propSpr[i], 50);
        sprite_frame(propSpr[i], idx);
        SPR_setVisibility(propSpr[i], VISIBLE);
    }
}

static void prop_retire(u16 c)
{
    if (G.propFly[c] && rollingProps) rollingProps--;
    remove_object(BROKEN_PROP,c);
    G.propHp[c] = G.propFrm[c] = 0;
    G.propFly[c] = 0;
}

static void prop_remove(u16 c)
{
    if (propSpr[c]) SPR_releaseSprite(propSpr[c]);
    propSpr[c]=NULL;
    prop_retire(c);
}

/* An intact bridge overrides the pit beneath it until support is lost.
 * Retire the physical object immediately. Keep just its sprite for 24 ticks. */
static bool barrel_drop(u16 c,s16 x,s16 y)
{
    if (tile_at(x,y)!=255 || tile_passable(x,y)) return false;
    sfx_play(SFX_BARREL_FALL);
    G.propT[c]=G.propFrm[c]==0x32 ? 48 : 40;
    G.propThrow[c]=0;
    prop_retire(c);
    if (propSpr[c])
    {
        room_position(propSpr[c],x-12,y-12);
        SPR_setDepth(propSpr[c],110);
        sprite_frame(propSpr[c],G.propT[c]);
        hitTime[c]=24;
        if (propTicks<24) propTicks=24;
    }
    return true;
}

static s16 isqrt(s32 v)
{
    s32 res = 0;
    s32 b = 1 << 14;
    while (b > 0)
    {
        if (v >= res + b)
        {
            v -= res + b;
            res = (res >> 1) + b;
        }
        else
            res >>= 1;
        b >>= 2;
    }
    return (s16)res;
}

/* crate family end-of-life (AS3 blowUp frames <= 3): remove + 90% drop
 * / 10% trap roll at (cx, cy) - shared by bullet kill, carried
 * shot-down and thrown landing */
/* AS3 blowUp markFloor(explosionScar[rand]): floor scar at the death
 * spot. The port's decal pool is finite (kind-6 pickups share the
 * MAX_PICKUPS slots with drops), so cap at 8 active scars. */
static void prop_scar(u16 c, s16 cx, s16 cy)
{
    /* Temporary bridges cannot retain decals after they collapse. */
    if (tile_at(cx,cy)>=254 || tile_at(cx,cy)<0) return;
    u8 n = 0;
    for (u8 i = 0; i < MAX_PICKUPS; i++)
        if (G.pickups[i].active && G.pickups[i].kind == 6)
            n++;
    if (n >= 8)
        return;
    decal_spawn(cx, cy, (u8)(8 + (G.tick * 17 + c * 11) % 6));
}

static void prop_crate_end(u16 c, s16 cx, s16 cy)
{
    prop_remove(c);
    prop_scar(c, cx, cy);
    fx_burst(cx,cy);
    s16 r = (s16)((G.tick * 37 + G.kills * 91 + c * 13) % 100);
    if (r < 90)
    {
        s16 q = (s16)((G.tick * 13 + c * 7) % 100);
        if (q < 55)
            pickup_spawn(0, cx, cy, 20 + 10 * G.episode);
        else if (q < 80)
            pickup_spawn(1, cx, cy, 25);
        else
            drop_weapon(cx,cy,0);
    }
    else if (!prop_trap_done)
    {
        s16 dx = cx - G.px, dy = cy - G.py;
        if (dx * dx + dy * dy > 37 * 37)
        {
            prop_trap_done = true;
            prop_create_trap();
        }
    }
}

/* FloorProp.blowUp: 130 PC px at 52 px per floor cell. */
#define BLAST_RADIUS (130*TILE/52)

bool blast_pushable(u8 cls)
{
    switch (cls)
    {
        case E_NEST: case E_BATNEST: case E_SPAWN: case E_EGG:
        case E_BULL: case E_BULLGUNNER: case E_GRUNTRIDERCANNON:
        case E_MOUNTTURRET: case E_GOOTURRET: case E_GOOTURRETSPAWN:
        case E_FLOORGUN: case E_SCREAMERTURRET: return false;
        default: return true;
    }
}

/* EnemyBase.hitBy(null, int): full damage through 20 px, then linear.
 * In sixteenths, damage lost is ceil(3*(episode+1)*distance/64)
 * minus the base. Scale before sqrt to preserve fractional distances. */
static s16 blast_damage(s32 d2,u16 episode)
{
    s16 base=15*(episode+1);
    if (d2<=320L*320) return base;
    if (d2>=640L*640) return 0;
    u16 k=3*(episode+1);
    s32 scaled=d2*(k*k);
    u16 d=sqrt_i(scaled);
    if ((s32)d*d<scaled) d++;
    return 2*base-((d+63)>>6);
}

static void blast_enemies(s16 x,s16 y)
{
    /* Resolve the original targets before death callbacks can spawn bugs. */
    u8 damage[MAX_ENEMIES]={0};
    for (u16 i=0;i<MAX_ENEMIES;i++)
    {
        Enemy *e=&G.enemies[i];
        if (!e->active || e->cls==E_VENT) continue;
        s16 dx=e->x-x*16,dy=e->y-y*16;
        s32 d2=(s32)dx*dx+(s32)dy*dy;
        if (d2>=(s32)BLAST_RADIUS*BLAST_RADIUS*256) continue;
        bool worm=e->cls==E_GOOTURRET || e->cls==E_GOOTURRETSPAWN;
        if (worm && (e->vx<50 || e->vx>200)) continue;
        /* updateStunned uses AS3 isFlying, narrower than the set of
         * enemies which ignore floor collision in the port. */
        if (e->cls!=E_HOVERSWARM && e->cls!=E_WASP && e->cls!=E_BULLBAT &&
            e->cls!=E_TROOPERJET && e->cls!=E_BULLBOMB &&
            !(worm && e->vx>50 && e->vx<150) && e->stunT<100)
            e->stunT=100;
        damage[i]=blast_damage(d2,G.episode);
        if (d2 && blast_pushable(e->cls))
        {
            /* Sum of 3 PC pixels/tick damped by 0.96, converted to MD. */
            s16 d=sqrt_i(d2);
            s16 travel=d<=320 ? 369 : (s32)369*(640-d)/320;
            blastRecoil[i].x+=divs((s32)dx*travel,d);
            blastRecoil[i].y+=divs((s32)dy*travel,d);
        }
    }
    for (u16 i=0;i<MAX_ENEMIES;i++)
        if (damage[i] && G.enemies[i].active) enemy_damage(&G.enemies[i],damage[i]);
}

static void prop_blow(u16 c, s16 cx, s16 cy)
{
    if (prop_art_kind[G.propFrm[c]]==2 && barrel_drop(c,cx,cy)) return;
    prop_remove(c);
    prop_scar(c, cx, cy); /* AS3 gas/barrel blowUp floor scar */
    fx_explosion(cx,cy);
    sfx_play(SFX_BARREL_BLAST);
    blast_enemies(cx,cy);
    blast_chain(cx,cy);
    s16 dx = cx - G.px, dy = cy - G.py;
    if (dx * dx + dy * dy < 32 * 32)
        player_hit(65, cx, cy);
}

static void prop_create_trap(void)
{
    G.enraged = 1; /* AS3 blowUp trap branch: the bugs wake up angry */
    /* AS3 FloorProp.createTrap(episode): Critter maps to E_SWARM per
     * map_class; spawn_wave carries no difficulty param (port merge). */
    s16 r = (s16)((G.tick * 29 + G.kills * 7) % 100);
    switch (G.episode)
    {
    case 0:
        spawn_wave(1, E_SWARM);
        break;
    case 1:
        spawn_wave(4, E_SWARM);
        break;
    case 2:
        spawn_wave(r < 50 ? 1 : 4, E_SWARM);
        break;
    case 3:
        spawn_wave(1, E_SWARM);
        spawn_wave(4, E_SWARM);
        break;
    case 4:
        spawn_wave(1, E_HOVERSWARM);
        break;
    case 5:
        if (r < 34)
            spawn_wave(2, E_HOVERSWARM);
        else
            spawn_wave(4, E_SWARM);
        break;
    case 6:
        spawn_wave(8, E_WASP);
        break;
    case 7:
        if (r < 25)
            spawn_wave(2, E_HOVERSWARM);
        else if (r < 50)
            spawn_wave(4, E_SWARM);
        else if (r < 75)
            spawn_wave(4, E_SWARM);
        else
            spawn_wave(8, E_WASP);
        break;
    case 8:
        spawn_wave(4, E_CRITTERJUMP);
        break;
    case 9:
        if (r < 20)
            spawn_wave(4, E_HOVERSWARM);
        else if (r < 40)
            spawn_wave(3, E_SWARM);
        else if (r < 60)
            spawn_wave(3, E_SWARM);
        else if (r < 80)
            spawn_wave(8, E_WASP);
        else
            spawn_wave(4, E_CRITTERJUMP);
        break;
    case 10:
        spawn_wave(1, E_NESTSWARM);
        break;
    default:
        if (r < 17)
            spawn_wave(4, E_HOVERSWARM);
        else if (r < 34)
            spawn_wave(4, E_SWARM);
        else if (r < 51)
            spawn_wave(4, E_SWARM);
        else if (r < 68)
            spawn_wave(8, E_WASP);
        else if (r < 85)
            spawn_wave(4, E_CRITTERJUMP);
        else
            spawn_wave(1, E_NESTSWARM);
        break;
    }
}

/* Resolve thrown props on landing. Crates can drop loot, fuel explodes and
 * decorations stay in place. */
static void prop_throw_end(u16 c, s16 px, s16 py)
{
    u8 kind = prop_art_kind[G.propFrm[c]];
    if (kind == 1)
        prop_crate_end(c, px, py);
    else if (kind == 2 || kind == 3)
        prop_blow(c, px, py);
    else
    {
        G.propThrow[c] = 0;
        G.propTT[c] = 0;
    }
}

/* Flash poses are the second half of the cargo and barrel sheets.
 * Each object changes independently of the shared actor palette. */
static void flash_prop(u16 c)
{
    Sprite *spr=propSpr[c];
    if (!spr) return;
    hitTime[c]=7;
    if (propTicks<7) propTicks=7;
    u16 half=prop_art_kind[G.propFrm[c]]==2 ? 20 : spr->animation->numFrame/2;
    if (spr->frameInd<half) sprite_frame(spr,spr->frameInd+half);
}

static s16 barrel_push(u8 art,s16 vx,s16 vy)
{
    s16 along=art==0x32 ? vx : vy;
    s16 across=art==0x32 ? vy : vx;
    if (abs(along)<=abs(across)) return 0;
    return along>0 ? 1 : -1;
}

static void start_roll(u16 c,s16 cx,s16 cy,s16 speed)
{
    SPR_setDepth(propSpr[c],30);
    G.flowDirty=true;
    rollingProps++;
    G.propFly[c]=G.propHp[c];
    G.propT[c]=0;
    G.propPx[c]=cx*16;
    G.propPy[c]=cy*16;
    G.propVx[c]=G.propFrm[c]==0x32 ? speed : 0;
    G.propVy[c]=G.propFrm[c]==0x32 ? 0 : speed;
    G.propHp[c]=0;
}

/* FloorProp hits break crates and cover regardless of remaining HP.
 * A blast along the rolling axis launches a drum at 2 PC pixels/tick.
 * End hits and tanks arm once, without recursively detonating the room. */
static void blast_chain(s16 x,s16 y)
{
    for (u16 i=0;i<propCount;i++)
    {
        u16 c=propCells[i];
        u8 kind=prop_art_kind[G.propFrm[c]];
        if (!kind || fuse[c]) continue;
        bool moving=G.propFly[c] || G.propThrow[c] || G.propHold[c];
        s16 cx=moving ? G.propPx[c]/16 : ROOM_OX+c%GRID_W*TILE+8;
        s16 cy=moving ? G.propPy[c]/16 : ROOM_OY+c/GRID_W*TILE+8;
        s16 dx=cx-x,dy=cy-y;
        if ((s32)dx*dx+(s32)dy*dy>=BLAST_RADIUS*BLAST_RADIUS) continue;
        if (kind==1)
        {
            if (G.propHold[c])
                for (u16 k=0;k<MAX_ENEMIES;k++)
                    if (G.enemies[k].pcarry && G.enemies[k].ptgt==c)
                        G.enemies[k].pcarry=0;
            G.propHold[c]=G.propThrow[c]=0;
            prop_crate_end(c,cx,cy);
            continue;
        }
        flash_prop(c);
        if (kind==2 && propSpr[c] && !G.propThrow[c])
        {
            s16 push=barrel_push(G.propFrm[c],dx,dy);
            if (push)
            {
                if (!G.propFly[c]) start_roll(c,cx,cy,push*(IS_PAL_SYSTEM ? 20 : 16));
                else
                {
                    s16 *v=G.propFrm[c]==0x32 ? &G.propVx[c] : &G.propVy[c];
                    *v=(*v+push*6)*15/16;
                }
                continue;
            }
        }
        fuse[c]=G.propThrow[c] ? 1 : 7;
        if (propTicks<7) propTicks=7;
    }
    /* Collect direct hits first. DestructableCover forwards the hit
     * to adjacent frames 1/2 once, even if outside the blast circle. */
    u8 direct[25],count=0;
    s16 col=(x-ROOM_OX)/TILE,row=(y-ROOM_OY)/TILE;
    for (s16 j=row-2;j<=row+2;j++)
        for (s16 i=col-2;i<=col+2;i++)
        {
            if ((u16)i>=GRID_W || (u16)j>=GRID_H || !G.coverHp[j*GRID_W+i]) continue;
            s16 cx=ROOM_OX+i*TILE+8,cy=ROOM_OY+j*TILE+8;
            s16 dx=cx-x,dy=cy-y;
            if (dx*dx+dy*dy<BLAST_RADIUS*BLAST_RADIUS) direct[count++]=j*GRID_W+i;
        }
    while (count)
    {
        u16 c=direct[--count];
        s16 i=c%GRID_W,j=c/GRID_W;
        for (u16 t=0;t<5;t++)
        {
            static const s8 di[]={0,-1,1,0,0},dj[]={0,0,0,-1,1};
            u16 a=i+di[t],b=j+dj[t];
            if (a>=GRID_W || b>=GRID_H) continue;
            u16 k=b*GRID_W+a;
            if (G.coverHp[k] && (!t || linkedCover[k]))
                cover_damage(ROOM_OX+a*TILE+8,ROOM_OY+b*TILE+8,255);
        }
    }
}

/* AS3 updateFlying(): rolling barrel moves, blows up on wall bounds /
 * enemy / player / another prop / 200 ticks */
void prop_update(void)
{
    /* Stationary room props need no per-frame sprite work. */
    if (!rollingProps && !propTicks) return;
    if (propTicks) propTicks--;
    for (u16 p=0;p<propCount;p++)
    {
        u16 c=propCells[p];
        if (!G.propFrm[c])
        {
            if (propSpr[c] && hitTime[c])
            {
                if (!--hitTime[c])
                {
                    SPR_releaseSprite(propSpr[c]);
                    propSpr[c]=NULL;
                }
                else sprite_frame(propSpr[c],G.propT[c]+(24-hitTime[c])/3);
            }
            continue;
        }
        if (fuse[c] && !--fuse[c])
        {
            s16 x=(G.propFly[c] || G.propThrow[c]) ? G.propPx[c]/16 : ROOM_OX+c%GRID_W*TILE+8;
            s16 y=(G.propFly[c] || G.propThrow[c]) ? G.propPy[c]/16 : ROOM_OY+c/GRID_W*TILE+8;
            prop_blow(c,x,y);
            continue;
        }
        if (hitTime[c] && !--hitTime[c] && propSpr[c] && !G.propFly[c])
            sprite_frame(propSpr[c],G.propFrm[c]==0x32 ? 10 : G.propFrm[c]&15);
        if (G.propThrow[c] && propSpr[c])
        {
            if (++G.propTT[c] > 30)
            {
                prop_throw_end(c, G.propPx[c] / 16, G.propPy[c] / 16);
                continue;
            }
            G.propPx[c] = (s16)(G.propPx[c] + G.propVx[c]);
            G.propPy[c] = (s16)(G.propPy[c] + G.propVy[c]);
            s16 px = G.propPx[c] / 16, py = G.propPy[c] / 16;
            s16 dx = G.px - px, dy = G.py - py;
            if (dx * dx + dy * dy < 12 * 12)
            {
                player_hit(20, px, py); /* AS3 FloorProp contact = 20 */
                prop_throw_end(c, px, py);
                continue;
            }
            if (px < ROOM_OX || px + 16 > ROOM_OX + GRID_W * 16 ||
                py < ROOM_OY || py + 16 > ROOM_OY + GRID_H * 16)
            {
                prop_throw_end(c, px, py);
                continue;
            }
            u8 sz=propSpr[c]->definition->w;
            room_position(propSpr[c], px - sz / 2, py - sz / 2);
            continue;
        }
        if (G.propHold[c])
            continue; /* carried: the brute drives its position */
        if (!G.propFly[c] || !propSpr[c])
            continue;
        G.propPx[c] = (s16)(G.propPx[c] + G.propVx[c]);
        G.propPy[c] = (s16)(G.propPy[c] + G.propVy[c]);
        s16 px = G.propPx[c] / 16, py = G.propPy[c] / 16;
        u8 sz=propSpr[c]->definition->w;
        if (barrel_drop(c,px,py)) continue;
        if (++G.propT[c] > 200)
        {
            prop_blow(c, px, py);
            continue;
        }
        if (tile_at(px,py)==254 || px < ROOM_OX+8 || px >= ROOM_OX+GRID_W*TILE-8 ||
            py < ROOM_OY+8 || py >= ROOM_OY+GRID_H*TILE-8)
        {
            prop_blow(c, px, py);
            continue;
        }
        bool hit = false;
        for (u8 e = 0; e < MAX_ENEMIES && !hit; e++)
        {
            Enemy *en = &G.enemies[e];
            s16 dx = en->x / 16 - px, dy = en->y / 16 - py;
            if (en->active && en->cls != E_VENT &&
                dx * dx + dy * dy < 12 * 12)
                hit = true;
        }
        if (!hit)
        {
            s16 dx = G.px - px, dy = G.py - py;
            if (dx * dx + dy * dy < 12 * 12)
                hit = true;
        }
        if (!hit)
        {
            s16 i = (px - ROOM_OX) / TILE;
            s16 j = (py - ROOM_OY) / TILE;
            if (i >= 0 && i < GRID_W && j >= 0 && j < GRID_H &&
                j * GRID_W + i != c && G.propFrm[j * GRID_W + i] &&
                !G.propFly[j * GRID_W + i])
                hit = true;
        }
        if (hit)
        {
            prop_blow(c, px, py);
            continue;
        }
        if (prop_art_kind[G.propFrm[c]] == 2)
        {
            ftile_roll(px,py);
            /* roll anim: AS3 updateFlying advances rollingFrame
             * by |v|/5 per tick (frame per 5 px); constant roll speed
             * makes propT ticks equivalent, /10 ~= one pose per 5 px at
             * 0.5 px/tick; reversed when travelling +x/+y (AS3 flips the
             * sign of rollingFrame for dy>0||dx>0) */
            s16 f = (s16)(G.propT[c] / 10) % 10;
            if (G.propVx[c] > 0 || G.propVy[c] > 0)
                f = (10 - f) % 10;
            sprite_frame(propSpr[c], f+(G.propFrm[c]==0x32 ? 10 : 0)+(hitTime[c] ? 20 : 0));
        }
        room_position(propSpr[c], px - sz / 2, py - sz / 2);
    }
}

/* PC templates 35 and 36 differ by a quarter turn. Only a hit on
 * the curved side drives a drum. End caps take damage without thrust. */
bool prop_damage(s16 wx, s16 wy, s16 dmg, s16 vx, s16 vy)
{
    if (rollingProps)
        for (u16 p=0;p<propCount;p++)
        {
            u16 c=propCells[p];
            if (!G.propFly[c] || abs(G.propPx[c]/16-wx)>8 ||
                abs(G.propPy[c]/16-wy)>8) continue;
            flash_prop(c);
            s16 push=barrel_push(G.propFrm[c],vx,vy);
            if (!push)
            {
                if (dmg>=G.propFly[c]) prop_blow(c,G.propPx[c]/16,G.propPy[c]/16);
                else if (dmg>0) G.propFly[c]-=dmg;
            }
            else
            {
                s16 *v=G.propFrm[c]==0x32 ? &G.propVx[c] : &G.propVy[c];
                *v=*v*15/16+push*6;
                if (*v>64) *v=64;
                if (*v< -64) *v=-64;
            }
            return true;
        }
    if (wx<ROOM_OX || wy<ROOM_OY) return false;
    s16 i = (wx - ROOM_OX) / TILE, j = (wy - ROOM_OY) / TILE;
    if (i >= GRID_W || j >= GRID_H) return false;
    u16 c = j * GRID_W + i;
    if (!G.propFrm[c] || G.propFly[c]) return false;
    s16 cx = ROOM_OX + i * 16 + 8, cy = ROOM_OY + j * 16 + 8;
    if (!G.propHp[c])
        return false;
    u8 kind = prop_art_kind[G.propFrm[c]];
    if (kind == 0)
        return true; /* indestructible deco: bullet stops, no damage */
    flash_prop(c);
    if (kind == 2)
    {
        s16 push=barrel_push(G.propFrm[c],vx,vy);
        if (!push || !propSpr[c])
        {
            if (dmg>=G.propHp[c]) prop_blow(c,cx,cy);
            else if (dmg>0) G.propHp[c]-=dmg;
            return true;
        }
        start_roll(c,cx,cy,push*8);
        return true;
    }
    /* crate / gas tank: take damage */
    if ((s32)G.propHp[c] - dmg < 0)
        G.propHp[c] = 0;
    else
        G.propHp[c] -= dmg;
    if (G.propHp[c])
        return true;
    if (kind == 3)
    {
        /* gas tank (AS3 frame 31): splash at the cell, no drop */
        prop_blow(c, cx, cy);
        return true;
    }
    if (G.propHold[c])
    {
        /* carried crate shot down: drops at the brute's position */
        s16 px = G.propPx[c] / 16, py = G.propPy[c] / 16;
        for (u8 k = 0; k < MAX_ENEMIES; k++)
            if (G.enemies[k].pcarry && G.enemies[k].ptgt == c)
                G.enemies[k].pcarry = 0;
        prop_crate_end(c, px, py);
        return true;
    }
    prop_crate_end(c, cx, cy);
    return true;
}

/* AS3 Brute prop scan: nearest pickup-able crate (canPickUp frames
 * <= 3) within 150 orig px (~46 port px); none -> stay free */
static void brute_prop_scan(Enemy *e, s16 dist)
{
    /* AS3 gate: goTowardsBox() only runs while distanceToPlayer()
     * < 250 orig px (~77 port px at the 52:16 scale); the inner
     * lastAttacked>200 vs goTowardsBox branch has no port equivalent
     * (the kamikaze charge replaces stateAttacking). The
     * hasLauncher/hasMinigun gate keeps this E_BRUTE-only: AS3
     * RocketBrute/MinigunBrute inherit _update but never scan. */
    if (dist > 77 * 16)
        return;
    u16 best = 0xFFFF;
    s32 bd = 46 * 46; /* dx/dy are px: 150 orig px ~ 46 port px */
    for (u16 c = 0; c < GRID_W * GRID_H; c++)
    {
        if (!G.propFrm[c] || G.propHold[c] || G.propThrow[c] ||
            G.propFly[c] || prop_art_kind[G.propFrm[c]] != 1)
            continue;
        s16 dx = (s16)(e->x / 16) - (ROOM_OX + (c % GRID_W) * 16 + 8);
        s16 dy = (s16)(e->y / 16) - (ROOM_OY + (c / GRID_W) * 16 + 8);
        s32 d = dx * dx + dy * dy;
        if (d < bd)
        {
            bd = d;
            best = c;
        }
    }
    if (best != 0xFFFF)
    {
        e->pcarry = 1;
        e->ptgt = best;
    }
}

/* AS3 Brute stateLifting/carry/throw: approach, lift (health 40),
 * carry 60 ticks, throw at the player at ~1.2 px/tick */
static void brute_prop(Enemy *e, s16 dist)
{
    u16 c = e->ptgt;
    if (c >= GRID_W * GRID_H || !G.propFrm[c] || G.propThrow[c])
    {
        e->pcarry = 0;
        return;
    }
    if (G.propHold[c])
    {
        G.propPx[c] = e->x;
        G.propPy[c] = e->y;
        if (propSpr[c])
            room_position(propSpr[c], (s16)(e->x / 16) - 8,
                            (s16)(e->y / 16) - 16);
        if (++e->shootT>=12)
        {
            s16 dx = G.px - (s16)(e->x / 16);
            s16 dy = G.py - (s16)(e->y / 16);
            s16 l = isqrt((s32)(dx * dx + dy * dy));
            if (l < 1)
                l = 1;
            G.propHold[c] = 0;
            prop_throw_start(c);
            G.propPx[c] = e->x;
            G.propPy[c] = e->y;
            G.propVx[c] = (s16)((s32)dx * 20 / l); /* ~1.25 px/tick */
            G.propVy[c] = (s16)((s32)dy * 20 / l);
            e->pcarry = 0;
            e->shootT = 0;
        }
        return;
    }
    s16 cx = ROOM_OX + (c % GRID_W) * 16 + 8;
    s16 cy = ROOM_OY + (c / GRID_W) * 16 + 8;
    s16 ddx = (s16)(cx - e->x / 16), ddy = (s16)(cy - e->y / 16);
    s32 l2 = ddx * ddx + ddy * ddy;
    if (l2 < 12 * 12)
    {
        G.flowDirty=true;
        G.propHold[c] = 1; /* AS3 stateLifting: health = 40 */
        G.propHp[c] = 40;
        e->shootT = 0; /* spawn_wave seeds 60; carry needs a fresh 60 */
        return;
    }
    s16 l = isqrt(l2);
    if (l)
    {
        e->x = (s16)(e->x + (s32)ddx * stride(180) / l);
        e->y = (s16)(e->y + (s32)ddy * stride(180) / l);
    }
}
