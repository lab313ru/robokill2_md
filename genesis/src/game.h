/* RoboKill 2 Genesis port - core game state */
#ifndef GAME_H
#define GAME_H

#include <genesis.h>
#include "levels_data.h"
/* Release SGDK assumes a valid frame index, including on truncated sheets. */
static inline void sprite_frame(Sprite *sprite, u16 frame)
{
    if (sprite && sprite->frameInd!=frame && sprite->animation && sprite->animation->numFrame)
        SPR_setFrame(sprite, frame < sprite->animation->numFrame ? frame : 0);
}

/* ---- screen / room geometry -------------------------------------------
 * Gameplay uses H32, menus H40. Simulation positions stay in the original
 * coordinate space. Shift sprites before SGDK performs visibility checks.
 */
#define SCREEN_W 256
#define SCREEN_H 224
#define TILE 16
#define GRID_W 15
#define GRID_H 11
#define PLAY_SHIFT (-24) /* center the 240px deck in H32 */
#define PLAY_SPRITES 64
#define ROOM_OX 32
#define ROOM_OY 32

static inline Sprite *room_sprite(const SpriteDefinition *art,s16 x,s16 y,u16 attr)
{
    return SPR_addSprite(art,x+PLAY_SHIFT,y,attr);
}

static inline void room_position(Sprite *spr,s16 x,s16 y)
{
    /* Room sprites have manual visibility. SGDK 2.11 stores SAT
     * coordinates biased by 128. Keep its visibility path for any
     * sprite switched to automatic clipping. */
    if (spr->status & SPR_FLAG_AUTO_VISIBILITY)
        SPR_setPosition(spr,x+PLAY_SHIFT,y);
    else
    {
        spr->x=x+PLAY_SHIFT+128;
        spr->y=y+128;
    }
}

/* entity pools (68000: static pools, no malloc) */
#define MAX_ENEMIES 24
#define MAX_BULLETS 96
#define MAX_PICKUPS 16
#define MAX_GOO 16

/* ---- enemy classes --------------------- */
enum
{
    E_NONE = 0,
    E_GRUNT,          /* melee kamikaze chaser          */
    E_SHOOTINGGRUNT,  /* advances in bursts             */
    E_SWARM,          /* fast bug chaser                */
    E_TROOPER,        /* medium shooter                 */
    E_BRUTE,          /* slow heavy melee bruiser       */
    E_NEST,           /* immobile: spawns swarms        */
    E_SPAWN,          /* immobile: spawns grunts        */
    E_BIGSPIDER,      /* ep1: heavy spider gunner       */
    E_BATNEST,        /* ep1: immobile: launches wasps   */
    E_BOMBER,         /* ep1: flyer, drops bombs        */
    E_BOMBERSMALL,    /* ep1: small fast flyer          */
    E_BULL,           /* mini-boss: charge + stun       */
    E_BULLBAT,        /* ep8+ flyer: BatNest hatchling  */
    E_BULLGUNNER,     /* ep11 mini-boss gunner bull     */
    E_HOVERSWARM,     /* ep1+ wall-ignoring bug flyer   */
    E_EGG,            /* impassable trap: hatches on kill */
    E_CRITTERJUMP,    /* ep7+ tanky bug: wall-flying jump dash */
    E_VENT,           /* scenery: timed critter spawner (unshootable) */
    E_NESTSWARM,      /* tanky kamikaze bug: goo burst on any death */
    E_MOUNTTURRET,    /* stationary turret: duty-cycle LOS fire */
    E_GOOTURRET,      /* snake turret: emerge/fire/retract 500-tick cycle */
    E_GOOTURRETSPAWN, /* snake turret variant: hatches swarms instead */
    E_FLOORGUN,        /* Terran pop-up turret: ally until angered      */
    E_SCREAMERTURRET, /* Terran burst rocket turret: splash on detonate */
    E_ROCKETBRUTE,    /* Brute + launcher: stop-and-fire spider grenades */
    E_MINIGUNBRUTE,   /* Brute + minigun: slow tank, 20-shot bursts      */
    E_ROCKETGRUNT,    /* ShootingGrunt firing spider rockets             */
    E_TROOPERJET,     /* flying SMG trooper: contact damage, dmg x2      */
    E_HOVERTROOPER,   /* wandering floater: slowDown missile/bullet volleys */
    E_TROOPERCOMMANDER, /* x10 tank trooper: calls 3 reinforcements/level */
    E_LARGECRITTER,    /* Swarm x8: burst of 6 Critters on any death    */
    E_SPIDER,           /* one-shot heavy rocket, then flees + spawns swarms */
    E_RANCOR,           /* ep11 boss: 4000 HP, volleys, calls reinforcements */
    E_GRUNTRIDER,       /* wall-plowing charge: 1.8 px/f straight, runs over cover */
    E_GRUNTRIDERARMED,  /* charge + twin detached BigTurretBullet cannons */
    E_GRUNTRIDERCANNON, /* rider cannon child: 100 hp flat, kind-5 every 100 ticks */
    E_WASP,         /* orbiting flyer: 2.2 px/f weave around the player */
    E_BFG,          /* ep11 turret: 800 hp flat, kind-5 bolts on a duty cycle */
    E_CRITTERCLUSTERGRENADE, /* lobber: 16 wall-passing splash grenades  */
    E_SPIDERSPIT,   /* lobber: 16 wall-passing critter-delivery grenades */
    E_BULLBOMB,      /* bat carrying a released-on-death falling bomb */
    E_COUNT
};

typedef struct
{
    bool active;
    u8 cls;       /* enemy class enum */
    u8 toughness; /* 0..2 */
    u8 pcarry;    /* brute prop state: 1 = engaged */
    u16 ptgt;     /* prop cell engaged */
    s16 x, y;     /* 1/16 px */
    s16 vx, vy;
    s16 hp;
    s16 anim;
    u8 animT;
    u8 shootT;
    u8 state;
    u16 flashT; /* hit flash frames */
    u8 owner;   /* GruntRiderCannon: the armed rider's slot (0xFF = none) */
    u16 stunT;  /* EMP/sonic stun: AI frozen (AS3 stunned=300) */
    u8 wasFrozen; /* Freeze plugin: once per enemy (AS3 hasBeenFrozen) */
    Sprite *spr;
} Enemy;

typedef struct
{
    bool active;
    u8 fromPlayer; /* 1 = player bullet */
    u8 kind;       /* 0 normal, 1 Terran hulk bolt, 2 Terran spider
                     * rocket, 3 grunt rocket, 4 brute rocket grenade,
                     * 5 BigTurretBullet (Rancor / rider cannons),
                     * 6 RunnerGrenade lob / released BullBatBomb
                     * falling bomb (hitPlayer=2 variant) */
    u8 hitPlayer;  /* turret bolts: fired while the level is angry */
    s16 x, y;
    s16 vx, vy;
    s16 dmg;
    u8 life;
    u8 shotFrame; /* shared pose index or remaining missile launch delay */
    union {
        u16 missileAttr;
        struct { s8 boltX,boltY; }; /* Laser or Shredder direction before speed mods */
    };
    u32 hitMask; /* piercing plugin mask or cluster count */
    u8 plug;     /* weapon plugin mask at spawn (AS3 instance plugins) */
    u8 weaponBase; /* PC direct damage before level and resistance */
    Sprite *spr;
} Bullet;

typedef struct
{
    bool active;
    u8 kind; /* 0 cash, 1 shield, 3 chest, 4 key,
                 * 5 crate (CratePickup), 6 decal, 7 weapon,
                 * 8 mine, 9 TimeRecharge, 10 ShieldLarge */
    s16 x, y;
    s16 vx, vy;
    s16 amount;
    u8 anim;
    Sprite *spr;
} Pickup;

#define MAX_PADS 4
#define MAX_LIFTS 4

/* Pressure pad + secret lift (AS3 PressurePadActive / SecretLift /
 * SecretLiftFloor): static room interactives - not enemies, not
 * pickups. A pad opens the room's lifts when the player stands on it
 * in a cleared, key-free room; a ready lift rides the player to the
 * episode's SecretTarget room and the destination's floor lift rides
 * back. */
typedef struct
{
    bool active;
    u8 disabled;  /* PressurePadDisabled: inert scenery */
    s16 x, y;     /* 1/16 px */
    Sprite *spr;
} Pad;

typedef struct
{
    bool active;
    u8 state;     /* bit0 open, bit2 hasBeenOver (AS3) */
    u8 animT;     /* open-anim progress; >=15 = ready */
    u8 floorLift; /* SecretLiftFloor: ready at birth, rides home */
    s16 x, y;
    Sprite *spr;
} Lift;

/* Goo splat (AS3 GooBullet): the cosmetic death burst of NestSwarm -
 * flies, lands, pools, expires. Deliberately NOT in the bullet array:
 * AS3 makes it a scene object, and sharing MAX_BULLETS would let goo
 * starve real bullets. */
typedef struct
{
    bool active;
    s16 x, y;      /* 1/16 px */
    s16 vx, vy;    /* 1/16 px per tick */
    s16 dmg;       /* player damage while flying (0 = harmless) */
    u16 ticks;     /* flight ticks elapsed */
    u16 landedT;   /* ticks since landing */
    u8 landTicks;  /* flight duration, 10..30 */
    u8 startFrame; /* 0..3 */
    u8 state;      /* 0 flying, 1 landed */
    Sprite *spr;
} Goo;

#define MAX_FTILES 8

/* FallingTile (AS3 FallingTileBase): a hazard tile that crumbles under
 * the player or a rolling barrel. Once triggered, the tile wobbles ~20
 * ticks (still walkable), then its logical square becomes a HOLE
 * (plan cell 255 -> pit tile + impassable) while the crumble frames
 * play out. Not an enemy, not a pickup - dedicated array (the Goo
 * reasoning: sharing MAX_PICKUPS/MAX_ENEMIES would starve them). */
typedef struct
{
    bool active;
    u8 state;      /* contact and crumble states in pickups.c */
    u16 crumbleT;  /* ticks since the crumble started */
    s16 x, y;      /* 1/16 px (player-proximity test) */
    u8 pose;
    bool horizontal;
    u8 pi, pj;     /* plan cell indices (the hole) */
    bool holed;    /* hole already carved */
} Ftile;
void draw_bridge_panel(const Ftile *f);

typedef struct
{
    u8 episode;
    s8 roomX, roomY;
    const RoomDef *room;
    u8 plan[GRID_W * GRID_H]; /* tile ids for current room */
    u8 coverHp[GRID_W * GRID_H]; /* destructible cover hp, 0 = none */
    u8 propHp[GRID_W * GRID_H];  /* FloorProp hp (AS3 6), 0 = none */
    u8 propFrm[GRID_W * GRID_H]; /* prop art (sheet<<4)|frame, 0 = none */
    u8 propFly[GRID_W * GRID_H];  /* rolling barrel: remaining HP, 0 if stationary */
    u8 propT[GRID_W * GRID_H];    /* flying ticks (blowUp at 200) */
    s16 propPx[GRID_W * GRID_H];  /* flying pos, 1/16 px */
    s16 propPy[GRID_W * GRID_H];
    s16 propVx[GRID_W * GRID_H];  /* flying velocity, 1/16 px/tick */
    s16 propVy[GRID_W * GRID_H];
    u8 propHold[GRID_W * GRID_H]; /* carried by a brute */
    u8 propThrow[GRID_W * GRID_H];/* thrown prop in flight */
    u8 propTT[GRID_W * GRID_H];   /* throw ticks (lands at 30) */
    s16 shopX, shopY;         /* ShopTile position, -1 = none   */
    u8 shopOpen, shopSel;     /* shop menu state                */
    Sprite *shopspr;          /* shopkeeper sprite              */
    bool cleared;
    bool fadeOut;
    s8 fade;
    s8 nextX, nextY;

    /* player */
    s16 px, py;      /* 1/16 px */
    s16 pvx, pvy, subX, subY; /* 8.8 player movement */
    s16 entryX, entryY;
    u8 falling;
    s16 shields, shieldsMax;
    s16 level;
    s32 xp, xpNext;
    s16 cash;
    s16 goldBonus; /* ItemMoreGold: +cash% (per-session, 0/25/50) */
    u8 revenge;      /* ItemRevenge owned (per-session) */
    u8 revengeDone;  /* detonated already this room visit */
    s16 aimX, aimY;  /* 1/16 px aim point */
    bool aiming;
    u8 fireT;        /* remaining cooldown in 1/300 s units */
    u8 chargePhase, shotPhase;
    u8 weaponLvl[40]; /* tier 0..2 at weapon + 10 * copy */
    u8 gunCopy[4], firingCopy;
    u8 wplug[10];  /* plugin mask (AS3 WeaponPlugin): 1 flythru,
                      2 rof, 4 knockback, 8 freeze, 16 speed */
    u8 wrof[10];   /* ROF pct 10-20 (AS3 randInt(10,20)) */
    u8 wspd[10];   /* Speed pct 20-75 (AS3 randInt(20,75)) */
    u16 chargeT;     /* charge gun hold ticks (0..300) */
    u8 enraged;     /* level-scoped SwarmBase rage flag */
    u8 beamOn;      /* charge beam in flight */
    u16 beamT;      /* beam elapsed ticks */
    u16 beamTT;     /* beam total ticks (chargeT/3 + 15) */
    s16 beamDmg;    /* beam damage per 10-tick scan */
    u8 mapOpen;      /* map overlay (AS3 Map/HUDDisplay) */
    u8 owned[10];    /* weapons owned (AS3 inventory) */
    u8 shopStock[3]; /* shop weapon stock rows (0xFF = sold out) */
    u8 shieldPct;    /* ItemShield % (0/20/40/60) */
    u8 magicFind;    /* ItemMagicFind %: drop-band bonus (AS3
                        chanceMult "RARE WEAPON SENSOR") */
    u8 recharge;     /* ItemRecharge: out-of-combat heal */
    u8 medkit;       /* ItemMedkit: death-save heal (consumed) */
    u8 botOn;        /* ShootingBot companion summoned */
    s16 botX, botY;  /* companion position */
    u8 botFireT;     /* companion fire cooldown */
    s16 botShots;    /* companion shots fired (telemetry) */
    u8 magOn;        /* ItemMagnet owned */
    u16 magT;        /* magnet cooldown (AS3 attribute*100) */
    u8 magnetT;      /* extended pickup range ticks */
    u8 shockOn;      /* ItemShockwave owned */
    u16 shockT;      /* shockwave cooldown */
    u8 invOn;        /* ItemActiveShield owned */
    u16 invT;        /* invuln cooldown */
    u16 invShield;   /* invulnerable ticks remaining */
    u16 constrictT;  /* goo slow: AS3 GooBullet constricted = 100 */
    u8 empOn;        /* ItemEMP owned */
    u16 empT;        /* EMP cooldown */
    u8 sonicOn;      /* ItemSonicPulse owned */
    u16 sonicT;      /* sonic pulse cooldown */
    u8 kamOn;        /* ItemKamikaziBot owned */
    u16 kamT;        /* kamikaze bot cooldown */
    u8 kamLive;      /* kamikaze bot in flight */
    s16 kx, ky;      /* kamikaze bot position (px) */
    s16 kvx, kvy;    /* kamikaze bot velocity (1/16 px/tick) */
    Sprite *kbotspr;
    u8 mineOn;       /* ItemMinelayer owned */
    u16 mineT;       /* mine cooldown */
    u8 rebOn;        /* ItemReboundBot owned */
    u16 rebT;        /* pulse droid cooldown */
    u8 rebLive;      /* pulse droid in flight */
    s16 rebx, reby;  /* pulse droid position (px) */
    s16 rvx, rvy;    /* pulse droid velocity (1/16 px/tick) */
    u8 rebTi;        /* current target enemy slot */
    u8 rebChg;       /* pulse charge 0..100 (AS3 charge += 0.01) */
    Sprite *rebspr;
    Sprite *botspr;
    s8 mapCX, mapCY; /* map cursor room */
    bool manualAim;
    bool flowDirty;
    u8 enemyTick;
    u32 defeated; /* original encounter slots in current room */
    u8 explored[32 * 32]; /* 0 unknown, 1 visited, 2 secured */
    u8 weapon;      /* active weapon: 0 blaster, 1 grenade */
    s8 faceDir;      /* 0..7 */
    Sprite *pspr;

    Enemy enemies[MAX_ENEMIES];
    Bullet bullets[MAX_BULLETS];
    Pickup pickups[MAX_PICKUPS];
    Pad pads[MAX_PADS];
    Lift lifts[MAX_LIFTS];
    Goo goo[MAX_GOO];
    Ftile ftiles[MAX_FTILES];

    u8 tick;
    u16 lgShieldCD; /* large-shield drop cooldown: AS3
                       lastShieldLargeDrop (1000 ticks) - G.tick is
                       u8, so a dedicated countdown in items_tick */
    u8 kills;
    bool died;
    u8 missionT; /* mission-complete countdown, 0 = normal */
    u8 ambushT;   /* ambush-room countdown, 0 = idle/none  */
    u8 ambushMsgT;/* "AMBUSH!" banner timer                */
    u8 reinT;     /* reinforcement countdown (flag 8)     */
    u8 reinMsgT;  /* "REINFORCEMENTS!" banner timer       */
    u8 reinArmed; /* room is a reinforcement room         */
    bool reinDone;/* wave already spawned this visit     */
    u8 lvlReinforced; /* commander call used, once per level */
    u8 turretAngry;  /* Terran turrets target the player (9 hits) */
    u16 turretAngryT;/* angry ticks elapsed; 500 -> calm          */
    u8 keys;         /* held keys (HUD count)                   */
    u8 liftBackSet;  /* secret-lift return cell recorded        */
    s16 liftBackX, liftBackY; /* 1/16 px origin cell of the ride */
    s8 liftBackRoomX, liftBackRoomY;
    bool strafe; /* Hold B to keep the firing direction */
    s16 lockX,lockY; /* offset from the mech, independent of room coordinates */
    u8 mounts[3], cooldown[3], keyCount[3];
    bool recapture;
    u8 gearRow;
    u8 overdue[4]; /* elapsed time owed to queued mounts, plus one */
} GameState;

void controls_load(void);
void draw_controls(void);
void controls_step(u16 pressed);
u16 gameplay_keys(u16 raw);
void configure_gear(u16 pressed);
void custom_panel(bool opening,bool confirm);
bool custom_step(u16 pressed);
void reclaim_rooms(void);
void save_keys(void);
bool needs_key(void);

extern GameState G;

/* Door sides are north, east, south, west. Face into the new room.
 * Lifts and pad arrivals (-1) have no travel direction. */
static inline void player_entry_aim(s8 entry)
{
    G.aiming=false;
    G.aimX=G.px+(G.strafe ? G.lockX : entry==1 ? -16 : entry==3 ? 16 : 0);
    G.aimY=G.py+(G.strafe ? G.lockY : entry==0 ? 16 : entry==1 || entry==3 ? 0 : -16);
}

bool game_has_save(void);
void game_init(bool resume);
void game_new_room(s8 x, s8 y, s8 entry);
void map_tick(u16 keys,u16 previous);   /* map overlay input */
void bot_tick(void);   /* ShootingBot companion */
void items_tick(void); /* active items: auto-use on cooldown */
void draw_inventory(bool opening, bool paused, bool mapFromPause);
static inline u16 room_index(s8 x, s8 y)
{
    return ((y+16)&31)*32 + ((x+16)&31);
}
enum { BROKEN_PROP, BROKEN_COVER, OPEN_CHEST, TAKEN_CRATE, TAKEN_KEY, OBJECT_KINDS };
void remove_object(u16 kind,u16 cell);
bool object_removed(u16 kind,u16 cell);
void transition_begin(void);
void load_art(const u8 *src,u16 count);
void display_letters(void);
void save_game(void);

void shop_tick(u16 pressed);
void game_update(void);
void game_draw_hud(void);
void hud_unmap(void);
bool near_shop(void);
#define DOOR_BASE (TILE_USER_INDEX+100)
void door_pose(u16 pose,bool queued);
void door_tick(u16 elapsed);
void locked_pose(u16 slot,u8 type,bool side);
void entrance_pose(u16 pose,bool side,bool queued);
void draw_room_tilemap(void);
void room_art(u8 area);

/* helpers */
/* AS3 playerMinLevel per weapon class (game.c); shop stock and
 * weapon drops gate on these */
extern const u8 wgate[10];

const RoomDef *episode_room(s8 x, s8 y);
const RoomDef *episode_start_room(u8 ep);
void mission_advance(void);
void ambush_tick(void);
void reinforcement_tick(void);
s16 tile_at(s16 wx, s16 wy);            /* plan tile id at world px (-1 outside) */
bool tile_passable(s16 wx, s16 wy);
void game_crumble_tile(u8 i, u8 j); /* FallingTile hole: plan=255+redraw */
void cover_tick(u16 frames);
extern u8 linkedCover[GRID_W*GRID_H];
bool cover_damage(s16 wx,s16 wy,u8 damage);
void spawn_enemies_from_room(void);
s16 orig_to_px(s16 ox);
s16 orig_to_py(s16 oy);
s16 sqrt_i(s32 v);
void w_roll(u8 slot, u8 rare); /* per-instance weapon stats */
u8 class_id_of(const char *name);
extern const u8 prop_art_kind[52]; /* game.c: art id -> prop family */
bool player_hit(s16 dmg, s16 ax, s16 ay); /* ax/ay: attacker px */
void game_room_cleared(void);
void player_give_xp(s16 xp);
void player_update(u16 keys,u16 frames,u16 elapsed);
void fall_tick(u16 frames);
void beam_update(u16 ticks);

#endif /* GAME_H */
