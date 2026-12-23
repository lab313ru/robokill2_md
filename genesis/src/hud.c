/* The HUD uses 64 tiles on plane A. Each panel is contiguous in VRAM so
 * small updates don't require a full-screen transfer or any sprite slots. */
#include "game.h"
#include "hud_art.h"
#include "pickups.h"

enum { CASH = 0, SHIELD = 8, STATUS = 22, EXP = 40, RANK = 54 };
enum { BLUE, CRITICAL, EXPERIENCE, CHARGE, BOSS };
enum { CLEAR, EXIT_OPEN, FIND_KEY, SHOP, AMBUSH, WAVE, LOW, RANCOR, SHOP_EXIT, LOCKED_DOOR, SHIP_PART };
#define HUD_BASE (TILE_USER_INDEX + 504)

static bool mapped;
static u32 panel[14*8];

void hud_unmap(void)
{
    mapped = false;
}

static void map_panel(u16 first, u16 x, u16 width, u16 pal)
{
    VDP_fillTileMapRectInc(BG_A, TILE_ATTR_FULL(pal, TRUE, FALSE, FALSE,
                                               HUD_BASE + first), x-PLAY_SHIFT/8, 0, width, 2);
}

/* Right-aligned 4x5 digits, composited into the backing before transfer. */
static void number(u16 width, s16 x, u16 y, u16 value, u16 places, u16 ink)
{
    /* Expand a four-bit glyph row into the four palette nibbles in
     * one lookup. All HUD digits fit vertically inside one tile row. */
    static const u16 masks[16]={
        0x0000,0x000F,0x00F0,0x00FF,0x0F00,0x0F0F,0x0FF0,0x0FFF,
        0xF000,0xF00F,0xF0F0,0xF0FF,0xFF00,0xFF0F,0xFFF0,0xFFFF
    };
    u32 color=ink*0x11111111UL;
    do
    {
        u32 glyph = hud_digits[value % 10];
        u16 shift=4*(x&7);
        u32 *dst=panel+((y>>3)*width+(x>>3))*8+(y&7);
        for (s16 dy=4;dy>=0;dy--,glyph>>=4)
        {
            u32 row=masks[glyph&15];
            u32 mask=(row<<16)>>shift;
            dst[dy]=(dst[dy]&~mask)|(color&mask);
            if (shift>16)
            {
                mask=row<<(48-shift);
                dst[dy+8]=(dst[dy+8]&~mask)|(color&mask);
            }
        }
        value /= 10;
        x -= 5;
    } while (--places && value);
}

static void gauge(u16 first, u16 kind, s32 value, s32 limit)
{
    if (limit <= 0) limit = 1;
    if (value < 0) value = 0;
    if (value > limit) value = limit;
    u16 fill=(value*48+limit-1)/limit;
    const u8 *map=hud_gauge_tiles+kind*28;
    for (u16 i=0;i<14;i++)
        memcpy(panel+i*8,hud_gauges+map[i]*8,32);
    for (u16 i=0; i<7 && i*8<fill+4; i++)
    {
        const u32 *full=hud_gauges+map[21+i]*8;
        u16 pixels = fill+4 - i*8;
        u32 mask = pixels >= 8 ? 0xFFFFFFFFUL : 0xFFFFFFFFUL << (32-pixels*4);
        for (u16 y = 1; y <= 4; y++)
        {
            u16 n = (7+i)*8+y;
            panel[n] = (panel[n] & ~mask) | (full[y] & mask);
        }
    }
    if (first == SHIELD)
        number(7,48,2,value,4,kind == BLUE ? 15 : 11);
    else
        number(7,45,2,value*100/limit,3,11);
    /* During play defer transfers to blanking. Copy the scratch
     * panel because another gauge can change in the same update. */
    VDP_loadTileData(panel, HUD_BASE+first, 14, mapped ? DMA_QUEUE_COPY : DMA);
}

void game_draw_hud(void)
{
    static s16 cash, shields, capacity, level;
    static u8 keys, hint, mode;
    static bool locked;
    static s32 progress, goal;
    bool critical = G.shields*5 < G.shieldsMax;
    bool shop = near_shop();
    u8 state = G.cleared ? EXIT_OPEN : CLEAR;
    if (!G.cleared && keys_in_room()) state = FIND_KEY;
    if (!G.cleared && G.episode==5 && part_in_room()) state=SHIP_PART;
    if (needs_key()) state = LOCKED_DOOR;
    if (shop) state = G.cleared ? SHOP_EXIT : SHOP;
    if (G.ambushMsgT) state = AMBUSH;
    if (G.reinMsgT) state = WAVE;
    if (critical && (G.tick & 16)) state = LOW;

    u8 next = G.chargeT ? CHARGE : EXPERIENCE;
    s32 value = G.chargeT ? G.chargeT : G.xp;
    s32 maxValue = G.chargeT ? 300 : G.xpNext;
    for (Enemy *e=G.enemies;e<G.enemies+MAX_ENEMIES;e++)
        if (e->cls==E_RANCOR && e->active)
        {
            state = RANCOR;
            next = BOSS;
            value = e->hp;
            maxValue = 4000;
            break;
        }
    if (!mapped)
    {
        map_panel(CASH,0,4,PAL0);
        map_panel(STATUS,11,9,PAL0);
        map_panel(EXP,20,7,PAL0);
        map_panel(RANK,27,5,PAL0);
    }
    if (!mapped || cash != G.cash)
    {
        cash = G.cash;
        memcpy(panel,hud_cash,sizeof(hud_cash));
        number(4,24,8,cash,5,11);
        VDP_loadTileData(panel,HUD_BASE+CASH,8,mapped ? DMA_QUEUE_COPY : DMA);
    }
    if (!mapped || shields != G.shields || capacity != G.shieldsMax)
    {
        if (!mapped || critical!=(shields*5<capacity))
            map_panel(SHIELD,4,7,critical ? PAL0 : PAL1);
        shields = G.shields;
        capacity = G.shieldsMax;
        gauge(SHIELD,critical ? CRITICAL : BLUE,shields,capacity);
    }
    const u32 *message=hud_states+state*18*8;
    bool changed=!mapped || hint!=state;
    if (changed)
    {
        hint=state;
        VDP_loadTileData(message,HUD_BASE+STATUS,18,mapped ? DMA_QUEUE : DMA);
    }
    if (changed ? G.strafe : locked!=G.strafe)
        VDP_loadTileData(G.strafe ? hud_strafe : message,HUD_BASE+STATUS,2,mapped ? DMA_QUEUE : DMA);
    locked=G.strafe;
    if (!mapped || progress != value || goal != maxValue || mode != next)
    {
        progress = value;
        goal = maxValue;
        mode = next;
        gauge(EXP,mode,progress,goal);
    }
    if (!mapped || level!=G.level || keys!=G.keys)
    {
        level=G.level;
        keys=G.keys;
        memcpy(panel,hud_rank,sizeof(hud_rank));
        number(5,33,2,level,2,11);
        number(5,33,8,keys,3,11);
        VDP_loadTileData(panel,HUD_BASE+RANK,10,mapped ? DMA_QUEUE_COPY : DMA);
    }
    mapped = true;
}
