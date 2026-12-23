/* RoboKill 2 Genesis port - floor pickups */
#include "game.h"
#include "combat_fx.h"
#include "enemies.h"
#include "sfx.h"
#include "res_game.h"
#include "pickups.h"

static u8 pickupEnd,panelEnd;

void pickups_clear(void)
{
    pickupEnd=panelEnd=0;
    for (u8 i = 0; i < MAX_FTILES; i++)
    {
        G.ftiles[i].active = false;
    }
    for (u8 i = 0; i < MAX_PICKUPS; i++)
    {
        if (G.pickups[i].spr)
        {
            SPR_releaseSprite(G.pickups[i].spr);
            G.pickups[i].spr = NULL;
        }
        G.pickups[i].active = false;
    }
}

static void show_pickup(Pickup *p)
{
    if (!p->spr) return;
    SPR_setDepth(p->spr,p->kind==6 ? 100 : 35);
    SPR_setVisibility(p->spr,VISIBLE);
}

/* A walkable bridge is still unsafe for a permanent drop. Check the
 * underlying plan and exclude every panel, even before its first wobble. */
static bool loot_floor(u16 k)
{
    if (G.plan[k]>=39 || G.coverHp[k] || G.propHp[k]) return false;
    for (u16 n=0;n<panelEnd;n++)
        if (G.ftiles[n].active && G.ftiles[n].pj*GRID_W+G.ftiles[n].pi==k)
            return false;
    return true;
}

static void place_loot(s16 *x,s16 *y)
{
    const u8 *route=loot_routes();
    /* Center the 16px artwork so the entire drop fits on the deck. */
    u16 i=(u16)(*x-ROOM_OX)/TILE,j=(u16)(*y-ROOM_OY)/TILE;
    if (i<GRID_W && j<GRID_H && route[j*GRID_W+i]<254 && loot_floor(j*GRID_W+i))
    {
        *x=ROOM_OX+i*TILE+8;
        *y=ROOM_OY+j*TILE+8;
        return;
    }
    s32 best=0x7fffffff;
    s16 lx=G.px,ly=G.py;
    for (u16 k=0;k<GRID_W*GRID_H;k++)
    {
        if (route[k]>=254 || G.plan[k]>=39) continue;
        s16 tx=ROOM_OX+(k%GRID_W)*TILE+8,ty=ROOM_OY+(k/GRID_W)*TILE+8;
        s16 dx=tx-*x,dy=ty-*y;
        s32 distance=(s32)dx*dx+(s32)dy*dy;
        if (distance<best && loot_floor(k))
        {
            best=distance;
            lx=tx;
            ly=ty;
        }
    }
    /* A room made entirely of bridges awards the drop at the player. */
    *x=lx;
    *y=ly;
}

void pickup_spawn(u8 kind, s16 x, s16 y, s16 amount)
{
    place_loot(&x,&y);
    for (u8 i = 0; i < MAX_PICKUPS; i++)
    {
        Pickup *p = &G.pickups[i];
        if (p->active)
            continue;
        if (i>=pickupEnd) pickupEnd=i+1;
        p->active = true;
        p->kind = kind;
        p->x = x * 16;
        p->y = y * 16;
        p->vx=p->vy=0;
        p->amount = amount;
        p->anim = 0;
        if (p->spr) SPR_releaseSprite(p->spr);
        p->spr = room_sprite(kind == 0 ? &spr_cash
                               : (kind == 7 ? &spr_wpn
                               : (kind == 8 ? &spr_mine
                               : (kind == 9 ? &spr_trech
                               : &spr_shieldpk))),
                               x - 8, y - 8,
                               TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        show_pickup(p);
        return;
    }
}

/* Chests stay put until collected. Resolve their contents when the player
 * reaches them. */
/* AS3 PickupWeapon: grant on contact. Eligible = unowned with
 * gate <= player level (rare: also not Blaster/Shotgun, AS3
 * forceRare skips them); deterministic hash (no RNG in the port).
 * None eligible -> no drop (AS3 generateWeapon would still return
 * something; documented deviation). */
void drop_weapon(s16 x, s16 y, u8 rare)
{
    u8 elig[10], n = 0;
    for (u8 i = 0; i < 10; i++)
        if (!G.owned[i] && (s32)wgate[i] <= G.level &&
            (!rare || (i != 0 && i != 2)))
            elig[n++] = i;
    if (!n)
        return;
    u32 h = (u32)(x + 16) * 2654435761u ^ (u32)(y + 16) * 40503u ^
            ((u32)G.tick * 3266489917u) ^ (u32)(G.kills * 668265263u);
    /* AS3 forceRare drops (chests) carry level 2 + >=2 plugins;
     * the rare flag rides in amount bit 7 for the pickup path */
    pickup_spawn(7, x, y, (s16)(elig[h % n] | (rare ? 0x80 : 0)));
}

/* AS3 TimeRechargePickup.pickup(): rechargeProgress +=
 * rechargeSpeed() * 500 per carried item - the port subtracts 500
 * ticks from a cooldown (ready = 0 stays 0: progress past
 * rechargeTime is inert in AS3). */
static void rech500(u16 *t)
{
    if (*t)
        *t = *t > 500 ? (u16)(*t - 500) : 0;
}

/* AS3 ProximityMine (ItemMinelayer useOn): static; a non-flying
 * enemy within 40 orig px (~12 port px) detonates it: splash 140
 * to enemies within 24 px, then remove. */
void mine_spawn(s16 x, s16 y)
{
    for (u8 i = 0; i < MAX_PICKUPS; i++)
    {
        Pickup *p = &G.pickups[i];
        if (p->active)
            continue;
        if (i>=pickupEnd) pickupEnd=i+1;
        p->active = true;
        p->kind = 8;
        p->x = x * 16;
        p->y = y * 16;
        p->vx = p->vy = 0;
        p->amount = 0;
        p->anim = 0;
        if (p->spr) SPR_releaseSprite(p->spr);
        p->spr = room_sprite(&spr_mine, x - 8, y - 8,
                               TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        show_pickup(p);
        return;
    }
}

void chest_spawn(s16 x, s16 y, u8 giveW)
{
    for (u8 i = 0; i < MAX_PICKUPS; i++)
    {
        Pickup *p = &G.pickups[i];
        if (p->active)
            continue;
        if (i>=pickupEnd) pickupEnd=i+1;
        p->active = true;
        p->kind = 3;
        p->x = x * 16;
        p->y = y * 16;
        p->vx = p->vy = 0;
        p->vx = giveW; /* stash AS3 giveWeapon (chest is static) */
        p->amount = 0; /* 0 = closed, 1 = opened */
        p->anim = 0;
        if (p->spr) SPR_releaseSprite(p->spr);
        p->spr = room_sprite(&spr_chest, x - 16, y - 12,
                               TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        show_pickup(p);
        return;
    }
}

/* CratePickup (AS3 CratePickup, extends PickupBase): a static kind-5
 * pickup. Player contact collects it (handlePlayerCollision ->
 * pickup(), base true with NO stat effect -> remove + "SHIP PARTS"
 * PickupText + sound). The port skips the blinking "PICK ME UP!"
 * createPickMeUp() child and the top_decal_06 child (no text /
 * child-object system) and the label (no text system): contact ->
 * remove + SFX_PICK. */
void crate_spawn(s16 x, s16 y)
{
    for (u8 i = 0; i < MAX_PICKUPS; i++)
    {
        Pickup *p = &G.pickups[i];
        if (p->active)
            continue;
        if (i>=pickupEnd) pickupEnd=i+1;
        p->active = true;
        p->kind = 5;
        p->x = x * 16;
        p->y = y * 16;
        p->vx = p->vy = 0;
        p->amount = 0;
        p->anim = 0;
        if (p->spr) SPR_releaseSprite(p->spr);
        p->spr = room_sprite(&spr_crate, x - 20, y - 20,
                               TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        show_pickup(p);
        return;
    }
}

/* FloorDecal (AS3 FloorDecal, via Levels/decalSet.as): a static
 * decorative kind-6 pickup. Background floor decoration from the
 * per-level decal table; no interaction, never collected, never
 * counted. The decalSet frame index is not stored in the port's
 * content data, so the caller hashes one of the 8 sheet frames; the
 * AS3 ctor hide() + layer show-on-load are skipped (port decals are
 * visible from room load). */
void decal_spawn(s16 x, s16 y, u8 frame)
{
    for (u8 i = 0; i < MAX_PICKUPS; i++)
    {
        Pickup *p = &G.pickups[i];
        if (p->active)
            continue;
        if (i>=pickupEnd) pickupEnd=i+1;
        p->active = true;
        p->kind = 6;
        p->x = x * 16;
        p->y = y * 16;
        p->vx = p->vy = 0;
        p->amount = 0;
        p->anim = 0;
        if (p->spr) SPR_releaseSprite(p->spr);
        p->spr = room_sprite(&spr_decal, x - 8, y - 8,
                               TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        if (!p->spr) { p->active = false; return; }
        sprite_frame(p->spr, frame);
        show_pickup(p);
        return;
    }
}

/* KeyPlace (AS3 PickupKey): a static kind-4 pickup. Collecting on
 * contact adds a held key (player.addKey / hudKeys). The WORLD copy is
 * what countKeys() sees: it blocks room clear, doors and pressure pads
 * until picked up. Variant = key1/2/3 look. */
void key_spawn(s16 x, s16 y, u8 variant)
{
    u16 cell=(y-ROOM_OY)/TILE*GRID_W+(x-ROOM_OX)/TILE;
    if (cell>=GRID_W*GRID_H || object_removed(TAKEN_KEY,cell)) return;
    for (u8 i = 0; i < MAX_PICKUPS; i++)
    {
        Pickup *p = &G.pickups[i];
        if (p->active)
            continue;
        if (i>=pickupEnd) pickupEnd=i+1;
        p->active = true;
        p->kind = 4;
        p->x = x * 16;
        p->y = y * 16;
        p->vx = p->vy = 0;
        p->amount = variant;
        p->anim = cell; /* keep the authored cell if relocated */
        if (p->spr) SPR_releaseSprite(p->spr);
        p->spr = room_sprite(&spr_key, x - 12, y - 12,
                               TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        sprite_frame(p->spr, variant);
        show_pickup(p);
        return;
    }
}

bool part_in_room(void)
{
    for (u8 i=0;i<pickupEnd;i++)
        if (G.pickups[i].active && G.pickups[i].kind==5) return true;
    return false;
}

u8 keys_in_room(void)
{
    u8 n = 0;
    for (u8 i = 0; i < pickupEnd; i++)
        if (G.pickups[i].active && G.pickups[i].kind == 4)
            n++;
    return n;
}

/* FallingTile (AS3 FallingTileBase via createLevel30): a hazard tile
 * that crumbles under the player. State machine mirrors the AS3
 * crumbling counter. x/y are port px centers. */
void ftile_spawn(s16 x, s16 y)
{
    for (u8 i = 0; i < MAX_FTILES; i++)
    {
        Ftile *f = &G.ftiles[i];
        if (f->active)
            continue;
        if (i>=panelEnd) panelEnd=i+1;
        f->active = true;
        f->state = 0;
        f->crumbleT = 0;
        f->holed = false;
        f->x = x * 16;
        f->y = y * 16;
        f->pose = 0;
        f->horizontal = false;
        f->pi = (u8)((x - ROOM_OX) / TILE);
        f->pj = (u8)((y - ROOM_OY) / TILE);
        /* Keep the orientation after neighbouring panels disappear. */
        for (u8 n=0;n<i;n++)
        {
            Ftile *other=&G.ftiles[n];
            if (other->active && other->pj==f->pj && abs(other->pi-f->pi)==1)
                other->horizontal=f->horizontal=true;
        }
        return;
    }
}

/* Release starts the short crumble warning. Sustained weight also trips it. */
enum { PANEL_IDLE, PANEL_ARMED, PANEL_ROLLER, PANEL_CRUMBLING };

/* Test the barrel center once per movement step. Only the panel under
 * its weight should fall, even though the artwork overlaps its neighbours. */
void ftile_roll(s16 px,s16 py)
{
    if (!panelEnd) return;
    u16 col=(px-ROOM_OX)/TILE,row=(py-ROOM_OY)/TILE;
    for (u16 i=0;i<panelEnd;i++)
    {
        Ftile *f=&G.ftiles[i];
        if (f->active && f->state!=PANEL_CRUMBLING && f->pi==col && f->pj==row)
            f->state=PANEL_ROLLER;
    }
}

static void crumble(Ftile *f)
{
    f->state=PANEL_CRUMBLING;
    f->crumbleT=0;
    sfx_play(SFX_PANEL);
}

/* GameLevel marks bridge sections connected to land through intact
 * neighbours. Only recompute support when a panel actually opens. */
static void bridge_support(void)
{
    static const s8 dx[]={1,-1,0,0},dy[]={0,0,1,-1};
    u8 links[MAX_FTILES]={0}, supported=0, exposed=0;
    for (u8 i=0;i<panelEnd;i++)
    {
        Ftile *f=&G.ftiles[i];
        if (!f->active || f->state==PANEL_CRUMBLING) continue;
        for (u8 d=0;d<4;d++)
        {
            u16 x=f->pi+dx[d],y=f->pj+dy[d];
            if (x>=GRID_W || y>=GRID_H) continue;
            u8 j=0;
            for (;j<panelEnd;j++)
            {
                Ftile *other=&G.ftiles[j];
                if (!other->active || other->pi!=x || other->pj!=y) continue;
                if (other->holed) exposed|=1<<i;
                else if (other->state!=PANEL_CRUMBLING) links[i]|=1<<j;
                break;
            }
            if (j==panelEnd && G.plan[y*GRID_W+x]!=255) supported|=1<<i;
        }
    }
    u8 before;
    do
    {
        before=supported;
        for (u8 i=0;i<panelEnd;i++)
            if (links[i]&supported) supported|=1<<i;
    } while (before!=supported);
    for (u8 i=0;i<panelEnd;i++)
        if ((exposed & ~supported) & (1<<i)) crumble(&G.ftiles[i]);
}

void ftile_update(void)
{
    bool opened=false;
    for (u8 i = 0; i < panelEnd; i++)
    {
        Ftile *f = &G.ftiles[i];
        if (!f->active)
            continue;
        if (f->state!=PANEL_CRUMBLING)
        {
            bool weight=!G.falling && G.px>=ROOM_OX && G.py>=ROOM_OY &&
                (G.px-ROOM_OX)/TILE==f->pi && (G.py-ROOM_OY)/TILE==f->pj;
            if (weight || f->state==PANEL_ROLLER)
            {
                f->state=PANEL_ARMED;
                /* One second to cross, including the final warning. */
                if (++f->crumbleT <= (IS_PAL_SYSTEM ? 33 : 40)) continue;
            }
            if (f->state!=PANEL_ARMED) continue;
            crumble(f);
        }
        f->crumbleT++;
        u16 c = f->crumbleT;
        u16 warning=IS_PAL_SYSTEM ? 17 : 20;
        if (c==warning)
        {
            opened=true;
            f->holed=true;
            game_crumble_tile(f->pi,f->pj);
        }
        u8 pose=c<warning ? ((c/3)&1) : c<34 ? 2 : c<48 ? 3 : 4;
        if (c>=62) f->active=false;
        if (!f->active || pose!=f->pose)
        {
            f->pose=pose;
            draw_bridge_panel(f);
        }
    }
    if (opened) bridge_support();
}

/* Keys, chests and ship parts are created before placement of the mech.
 * Resolve their final positions once the spawn and all panels are known.
 * Keep the authored cell as their permanent save identifier. */
void place_room_pickups(void)
{
    for (u8 i=0;i<pickupEnd;i++)
    {
        Pickup *p=&G.pickups[i];
        if (!p->active || p->kind<3 || p->kind>5) continue;
        s16 x=p->x/16,y=p->y/16;
        p->anim=(y-ROOM_OY)/TILE*GRID_W+(x-ROOM_OX)/TILE;
        place_loot(&x,&y);
        p->x=x*16;
        p->y=y*16;
        if (p->spr) room_position(p->spr,x-(p->kind==3?16:p->kind==4?12:20),
                                     y-(p->kind==5?20:12));
    }
}

void pickups_update(void)
{
    for (u8 i = 0; i < pickupEnd; i++)
    {
        Pickup *p = &G.pickups[i];
        if (!p->active)
            continue;

        if (p->kind == 6)
        {
            /* FloorDecal: static decoration - no hop, no magnet,
             * never collected (see decal_spawn). */
            continue;
        }

        if (p->kind == 4)
        {
            /* key: static, collected on contact (PickupKey
             * handlePlayerCollision -> player.addKey); NO enemy gate.
             * Collecting can complete the clear condition (AS3 doors
             * and finish marking require countKeys()==0). */
            s16 kdx = G.px * 16 - p->x, kdy = G.py * 16 - p->y;
            if ((s32)kdx * kdx + (s32)kdy * kdy <
                    (s32)(16 * 16) * (16 * 16))
            {
                p->active = false;
                SPR_setVisibility(p->spr, HIDDEN);
                remove_object(TAKEN_KEY,p->anim);
                G.keys++;
                G.keyCount[p->amount]++;
                save_keys();
                sfx_play(SFX_PICK);
                if (!G.cleared && enemy_count() == 0)
                    game_room_cleared();
            }
            continue;
        }

        if (p->kind == 5)
        {
            /* CratePickup: static, collected on contact (10 px, the
             * collect gate); no stat effect, label skipped. */
            s16 kdx = G.px * 16 - p->x, kdy = G.py * 16 - p->y;
            if ((s32)kdx * kdx + (s32)kdy * kdy <
                    (s32)(10 * 16) * (10 * 16))
            {
                p->active = false;
                SPR_setVisibility(p->spr, HIDDEN);
                remove_object(TAKEN_CRATE,p->anim);
                sfx_play(SFX_PICK);
                if (!G.cleared && !enemy_count()) game_room_cleared();
            }
            continue;
        }

        if (p->kind == 8)
        {
            s16 ex, ey;
            bool boom = false;
            for (u8 i = 0; i < MAX_ENEMIES; i++)
            {
                if (!G.enemies[i].active ||
                    enemy_flying(G.enemies[i].cls))
                    continue;
                ex = G.enemies[i].x - p->x;
                ey = G.enemies[i].y - p->y;
                if ((s32)ex * ex + (s32)ey * ey <
                        (s32)(12 * 16) * (12 * 16))
                    boom = true;
            }
            if (boom)
            {
                for (u8 i = 0; i < MAX_ENEMIES; i++)
                {
                    if (!G.enemies[i].active)
                        continue;
                    ex = G.enemies[i].x - p->x;
                    ey = G.enemies[i].y - p->y;
                    if ((s32)ex * ex + (s32)ey * ey <
                            (s32)(24 * 16) * (24 * 16))
                        enemy_damage(&G.enemies[i], 140);
                }
                fx_burst(p->x/16,p->y/16);
                p->active = false;
                SPR_setVisibility(p->spr, HIDDEN);
            }
            continue;
        }
        if (p->kind == 3)
        {
            /* chest: static - no hop, no magnet, never collected */
            if (!p->amount)
            {
                /* AS3: distanceToPlayer() < 52 ORIG px = one original tile
                 * = one port tile (16 px); squared in 1/16 px units ->
                 * (16*16)^2 */
                s16 cdx = G.px * 16 - p->x, cdy = G.py * 16 - p->y;
                if ((s32)cdx * cdx + (s32)cdy * cdy <
                        (s32)(16 * 16) * (16 * 16) &&
                    enemy_count() == 0)
                {
                    if (p->vx)
                        drop_weapon(p->x / 16, p->y / 16, 1); /* AS3 */
                    else
                        for (u8 k = 0; k < 9; k++)
                            pickup_spawn(0, p->x / 16, p->y / 16,
                                         (s16)(20 + 10 * G.episode));
                    remove_object(OPEN_CHEST,p->anim);
                    p->amount = 1; /* opened */
                    sprite_frame(p->spr, 1);
                    sfx_play(SFX_PICK); /* treasureOpen stand-in */
                }
            }
            continue;
        }

        /* Range is a collection test only. Drops never move. */
        s16 dx=G.px*16-p->x,dy=G.py*16-p->y;
        s16 range=(G.magnetT ? 240 : 14)*16;
        if ((s32)dx*dx+(s32)dy*dy < (s32)range*range)
        {
            if (p->kind == 0)
                G.cash += (s16)((s32)p->amount * (100 + G.goldBonus) / 100);
            else if (p->kind == 7)
            {
                u8 slot = (u8)(p->amount & 0x7F);
                /* Several drops may roll the same gun before collection.
                 * Never replace an owned weapon or reset the starter pair. */
                if (slot<10 && !G.owned[slot])
                {
                    G.owned[slot]=1;
                    w_roll(slot,(p->amount & 0x80)!=0);
                    save_game();
                }
            }
            else if (p->kind == 9)
            {
                /* AS3 TimeRechargePickup: advance every carried
                 * active's recharge by 500 ticks (~8% of the
                 * 6000-tick cooldowns) */
                if (G.magOn)
                    rech500(&G.magT);
                if (G.shockOn)
                    rech500(&G.shockT);
                if (G.invOn)
                    rech500(&G.invT);
                if (G.empOn)
                    rech500(&G.empT);
                if (G.sonicOn)
                    rech500(&G.sonicT);
                if (G.kamOn)
                    rech500(&G.kamT);
                if (G.mineOn)
                    rech500(&G.mineT);
                if (G.rebOn)
                    rech500(&G.rebT);
            }
            else if (p->kind == 10)
            {
                /* AS3 ShieldLargePickup.pickup(): shields += 0.5
                 * fraction = half the pool (port points); the small
                 * shield (kind 1) stays the flat +25 */
                G.shields = (s16)(G.shields + G.shieldsMax / 2);
                if (G.shields > G.shieldsMax)
                    G.shields = G.shieldsMax;
            }
            else
            {
                G.shields += p->amount;
                if (G.shields > G.shieldsMax)
                    G.shields = G.shieldsMax;
            }
            sfx_play(SFX_PICK);
            p->active = false;
            SPR_setVisibility(p->spr, HIDDEN);
        }
    }
}