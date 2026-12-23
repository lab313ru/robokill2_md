/* RoboKill 2 Genesis port - core state, rooms, player */
#include "game.h"
#include "save_bus.h"
#include "weapon_stats.h"
#include "combat_fx.h"
#include "res_game.h"
#include "enemies.h"
#include "bullets.h"
#include "pickups.h"
#include "sfx.h"
#include "sram.h"
#include "landings.h"

static void beam_hide(void); /* room reset hides a live beam */

GameState G;

/* AS3 playerMinLevel per weapon class (port slot order per wname);
 * the loadout and the shop stock window both gate on these. */
const u8 wgate[10] = {0, 0, 0, 0, 20, 34, 24, 7, 27, 30};

const RoomDef *episode_room(s8 x, s8 y)
{
    const EpisodeDef *ep = &episodes[G.episode];
    for (u16 i = 0; i < ep->n; i++)
        if (ep->rooms[i].x == x && ep->rooms[i].y == y)
            return &ep->rooms[i];
    return NULL;
}

const RoomDef *episode_start_room(u8 ep)
{
    const EpisodeDef *e = &episodes[ep];
    for (u16 i = 0; i < e->n; i++)
        if (e->rooms[i].flags & (1 << 0))
            return &e->rooms[i];
    return NULL;
}

s16 tile_at(s16 wx, s16 wy)
{
    if (wx < ROOM_OX || wy < ROOM_OY) return -1;
    s16 i = (wx - ROOM_OX) / TILE;
    s16 j = (wy - ROOM_OY) / TILE;
    if (i < 0 || i >= GRID_W || j < 0 || j >= GRID_H)
        return -1;
    return G.plan[j * GRID_W + i];
}

bool tile_passable(s16 wx, s16 wy)
{
    if (wx < ROOM_OX || wy < ROOM_OY) return false;
    /* an intact (not yet crumbled) FallingTile bridges its cell -
     * passable even over a pit (AS3 setPassable(true) while the
     * crumbling counter is < 20). A crumbled tile stops overriding
     * and the pit shows through. */
    s16 bi = (wx - ROOM_OX) / TILE, bj = (wy - ROOM_OY) / TILE;
    if (bi>=GRID_W || bj>=GRID_H) return false;
    u16 k=bj*GRID_W+bi;
    if (G.plan[k]<254 && !G.coverHp[k] &&
        (!G.propHp[k] || G.propHold[k] || G.propThrow[k])) return true;
    for (u8 q=0;q<MAX_FTILES;q++)
        if (G.ftiles[q].active && !G.ftiles[q].holed &&
            G.ftiles[q].pi==bi && G.ftiles[q].pj==bj) return true;
    return false;
}

/* door gap cells: interior edge centers */
static bool in_door_zone(s16 wx, s16 wy)
{
    s16 i = (wx - ROOM_OX) / TILE;
    s16 j = (wy - ROOM_OY) / TILE;
    if (i == 7 && (j == 0 || j == GRID_H - 1))
        return true;
    if (j == 5 && (i == 0 || i == GRID_W - 1))
        return true;
    return false;
}

u8 class_id_of(const char *name)
{
    for (u16 i = 0; i < 64; i++)
    {
        if (class_names[i] == NULL)
            break;
        if (strcmp(class_names[i], name) == 0)
            return i;
    }
    return 0xFF;
}

/* original 800x600 room coords -> genesis px (16px lattice) */
s16 orig_to_px(s16 ox)
{
    s16 i = (ox - 36) / 52;
    if (i < 0) i = 0;
    if (i >= GRID_W) i = GRID_W - 1;
    return ROOM_OX + i * TILE + TILE / 2;
}
s16 orig_to_py(s16 oy)
{
    s16 j = (oy - 40) / 52;
    if (j < 0) j = 0;
    if (j >= GRID_H) j = GRID_H - 1;
    return ROOM_OY + j * TILE + TILE / 2;
}

s16 sqrt_i(s32 v)
{
    if (v <= 0)
        return 0;
    /* Common room distances. Each bin starts at an exact integer
     * root and spans less than one additional unit of distance.
     * One multiply resolves the rounding without a 68000 divide. */
    #include "distance_roots.h"
    if (v < 8192) return distanceRoots[v] >> 7;
    if (v < 0x2000000L)
    {
        u16 r;
        if (v < 0x20000L) r=distanceRoots[v>>4]>>5;
        else if (v < 0x200000L) r=distanceRoots[v>>8]>>3;
        else if (v < 0x800000L) r=distanceRoots[v>>10]>>2;
        else r=distanceRoots[v>>12]>>1;
        if (mulu(r+1,r+1)<=(u32)v) r++;
        return r;
    }
    /* Normalize to eight bits in pairs. The seed is floor(16*sqrt(n)).
     * One 68000 divide and integer correction retain exact distances. */
    static const u8 root[256]={
        0,16,22,27,32,35,39,42,45,48,50,53,55,57,59,61,
        64,65,67,69,71,73,75,76,78,80,81,83,84,86,87,89,
        90,91,93,94,96,97,98,99,101,102,103,104,106,107,108,109,
        110,112,113,114,115,116,117,118,119,120,121,122,123,124,125,126,
        128,128,129,130,131,132,133,134,135,136,137,138,139,140,141,142,
        143,144,144,145,146,147,148,149,150,150,151,152,153,154,155,155,
        156,157,158,159,160,160,161,162,163,163,164,165,166,167,167,168,
        169,170,170,171,172,173,173,174,175,176,176,177,178,178,179,180,
        181,181,182,183,183,184,185,185,186,187,187,188,189,189,190,191,
        192,192,193,193,194,195,195,196,197,197,198,199,199,200,201,201,
        202,203,203,204,204,205,206,206,207,208,208,209,209,210,211,211,
        212,212,213,214,214,215,215,216,217,217,218,218,219,219,220,221,
        221,222,222,223,224,224,225,225,226,226,227,227,228,229,229,230,
        230,231,231,232,232,233,234,234,235,235,236,236,237,237,238,238,
        239,240,240,241,241,242,242,243,243,244,244,245,245,246,246,247,
        247,248,248,249,249,250,250,251,251,252,252,253,253,254,254,255
    };
    u32 n=v;
    if (n<256) return root[n]>>4;
    u16 scale=0;
    if (n>=0x400000UL) { n>>=16; scale=8; }
    if (n>=16384) { n>>=8; scale+=4; }
    if (n>=1024) { n>>=4; scale+=2; }
    if (n>=256) { n>>=2; scale++; }
    u16 x=((u32)root[n]<<scale)>>4;
    x=((u32)x+divu(v,x))>>1;
    while (mulu(x,x)>(u32)v) x--;
    return (s16)x;
}

/* BG_B carries the room. HUD and menus live on transparent BG_A. */
#define LOG_WALL 40
#define LOG_PIT 39
#define PLAN2LOG(b) ((b) < 39 ? (b) : LOG_PIT)

static u16 deck_tile(u16 logical)
{
    return TILE_ATTR_FULL(PAL1, FALSE, FALSE, FALSE, TILE_USER_INDEX + logical * 4);
}

/* The PC door travels for 40 ticks at 100 Hz. Use the same elapsed
 * 300 Hz clock as weapon cooldowns across PAL and NTSC. */
static u16 doorTime,doorFrame;
static s8 closingSide=-1;
static u8 closingFrame;
static void map_doors(void);

static u8 opened[32], locks[4];
static const s8 sideX[]={0,1,0,-1},sideY[]={-1,0,1,0};
static const u16 lockSlot[]={124,132,144,168};
static s8 flying=-1;
static u16 flight;
static s16 fromX,fromY;
static Sprite *keySprite;

static u8 lock_type(const RoomDef *r)
{
    if (!r || !(r->flags&1538) || G.explored[room_index(r->x,r->y)]) return 0;
    /* Mission 3 contains a blue key beyond its own gate. If both
     * other blue gates were paid for first, release this last spur. */
    if (G.episode==2 && r->x==6 && r->y==2 &&
        G.explored[room_index(-1,4)] && G.explored[room_index(1,11)]) return 0;
    u16 id=r-episodes[G.episode].rooms;
    if (opened[id>>3]&(1<<(id&7))) return 0;
    return r->flags&2 ? 1 : r->flags&512 ? 2 : 3;
}

static void cancel_key(void)
{
    if (keySprite) SPR_releaseSprite(keySprite);
    keySprite=NULL;
    flying=-1;
}

static bool has_card(u8 type)
{
    /* Older saves have a total only. Unclassified keys are universal. */
    return G.keyCount[type] || G.keys>G.keyCount[0]+G.keyCount[1]+G.keyCount[2];
}

bool needs_key(void)
{
    if (G.cleared && flying<0)
        for (u8 d=0;d<4;d++)
            if (locks[d] && !has_card(locks[d]-1) &&
                abs(G.px-152-sideX[d]*128)<40 && abs(G.py-120-sideY[d]*96)<40)
                return true;
    return false;
}

static void lock_tick(u16 elapsed)
{
    if (flying<0)
    {
        if (G.falling) return;
        for (u8 d=0;d<4;d++)
        {
            if (!locks[d]) continue;
            s16 dx=G.px-152-sideX[d]*128,dy=G.py-120-sideY[d]*96;
            if (dx<-26 || dx>26 || dy<-26 || dy>26) continue;
            if (!has_card(locks[d]-1)) continue;
            flying=d;
            flight=0;
            fromX=G.px;
            fromY=G.py;
            keySprite=room_sprite(&spr_key,0,0,TILE_ATTR(PAL0,TRUE,FALSE,FALSE));
            sprite_frame(keySprite,locks[d]-1);
            if (keySprite) SPR_setDepth(keySprite,-4);
            sfx_play(SFX_PICK);
            break;
        }
        if (flying<0) return;
    }
    u8 d=flying;
    u16 prev=flight;
    flight+=elapsed;
    if (flight<225)
    {
        if (keySprite)
        {
            s16 x=fromX+(152+sideX[d]*(GRID_W*TILE/2)-fromX)*(s16)flight/225;
            s16 y=fromY+(120+sideY[d]*96-fromY)*(s16)flight/225;
            room_position(keySprite,x-12,y-12-(s16)(flight*(225-flight)/1400));
        }
        return;
    }
    if (prev<225)
    {
        if (keySprite) SPR_setVisibility(keySprite,HIDDEN);
        sfx_play(SFX_DOOR);
    }
    if (flight<345)
    {
        closingFrame=(flight-225)*9/120;
        entrance_pose(closingFrame,d&1,true);
        if (prev<225) map_doors();
        return;
    }
    const RoomDef *dest=episode_room(G.roomX+sideX[d],G.roomY+sideY[d]);
    u16 id=dest-episodes[G.episode].rooms;
    u8 type=locks[d]-1;
    if (G.keyCount[type]) G.keyCount[type]--;
    G.keys--;
    save_keys();
    opened[id>>3]|=1<<(id&7);
    save_writeByte(32712+(id>>3),opened[id>>3]);
    locks[d]=0;
    cancel_key();
    map_doors();
}

void door_tick(u16 elapsed)
{
    if (closingSide>=0)
    {
        doorTime+=elapsed;
        if (doorTime>=120)
        {
            closingSide=-1;
            map_doors();
        }
        else
        {
            u8 frame=9-doorTime*9/120;
            if (frame!=closingFrame)
            {
                closingFrame=frame;
                entrance_pose(frame,closingSide&1,true);
            }
        }
        return;
    }
    if (!G.cleared) return;
    if (doorTime>=120) { lock_tick(elapsed); return; }
    doorTime+=elapsed;
    u16 pose=doorTime>=120 ? 9 : doorTime*9/120;
    if (pose!=doorFrame)
    {
        doorFrame=pose;
        door_pose(pose,true);
    }
}

static void passage(u16 i,u16 j,s8 dx,s8 dy)
{
    if (!episode_room(G.roomX+dx,G.roomY+dy)) return;
    u16 w=dx ? 2 : 4,h=dx ? 4 : 2;
    u8 side=dx ? (dx>0 ? 1 : 3) : (dy>0 ? 2 : 0);
    bool moving=closingSide==side || (flying==side && flight>=225);
    u16 offset=moving ? 16 : locks[side] ? lockSlot[side]-100 : (dx ? 8 : 0);
    /* The lock face is upright even on the bottom wall. */
    bool flipY=dy>0 && (moving || !locks[side]);
    u16 base=TILE_ATTR_FULL(PAL1,0,flipY,dx>0,DOOR_BASE+offset);
    for (u16 y=0;y<h;y++)
        for (u16 x=0;x<w;x++)
        {
            u16 q=(flipY ? h-1-y : y)*w+(dx>0 ? w-1-x : x);
            VDP_setTileMapXY(BG_B,base+q,2*i+x-(!dx)-dx,2*j+y-(!dy));
        }
}

#define PIT_BASE (TILE_USER_INDEX + 272)
#define MARK_BASE (PIT_BASE + 165)
#define RIM_BASE (MARK_BASE + 48)

/* BG_B holds the pit illustration. BG_A adds the shadows and exposed
 * sides of the floor above it, leaving the underlying picture visible. */
static s16 gap_edge(u16 i,u16 j)
{
    u16 k = j * GRID_W + i;
    s16 edge = -1;
    if (j && G.plan[k-GRID_W] != 255) edge = 0;
    else if (j+1 < GRID_H && G.plan[k+GRID_W] != 255) edge = 1;
    else if (i && G.plan[k-1] != 255) edge = 2;
    else if (i+1 < GRID_W && G.plan[k+1] != 255) edge = 3;
    return edge;
}

/* Low priority plane A tiles survive sprite scanline overflow. Only
 * the panel's own cell changes, including when two neighbours fall. */
void draw_bridge_panel(const Ftile *f)
{
    static const u8 bridge_frames[2][5]={{35,39,0,46,47},{41,45,0,46,47}};
    u16 i=f->pi,j=f->pj;
    if (i>=GRID_W || j>=GRID_H) return;
    u16 x=4+2*i,y=4+2*j;
    if (f->active)
        VDP_fillTileMapRectInc(BG_A,deck_tile(bridge_frames[f->horizontal][f->pose]),x,y,2,2);
    else
    {
        s16 edge=gap_edge(i,j);
        if (edge<0) VDP_fillTileMapRect(BG_A,0,x,y,2,2);
        else VDP_fillTileMapRectInc(BG_A,TILE_ATTR_FULL(PAL1,0,0,0,RIM_BASE+edge*4),x,y,2,2);
    }
}

static void draw_gap(u16 rows[2][40], u16 x, u16 i, u16 j)
{
    s16 edge=gap_edge(i,j);
    u16 k=j*GRID_W+i;
    bool rail=G.plan[k]==254;
    u16 sides=0;
    if (rail)
    {
        if (i && G.plan[k-1]<254) sides|=1;
        if (i+1<GRID_W && G.plan[k+1]<254) sides|=2;
        if (j && G.plan[k-GRID_W]<254) sides|=4;
        if (j+1<GRID_H && G.plan[k+GRID_W]<254) sides|=8;
        if (!sides) sides=15;
    }
    for (u16 q = 0; q < 4; q++)
    {
        u16 u = i*2 + (q&1), v = j*2 + (q>>1);
        u16 col = u < 15 ? u : 29-u, row = v < 11 ? v : 21-v;
        rows[q>>1][x+(q&1)] = TILE_ATTR_FULL(PAL3,0,v>=11,u>=15,PIT_BASE+row*15+col);
        if (rail)
        {
            bool h=q&1, b=q>>1;
            u16 arms=(sides & (h ? 2 : 1) ? 1 : 0) | (sides & (b ? 8 : 4) ? 2 : 0);
            VDP_setTileMapXY(BG_A,TILE_ATTR_FULL(PAL1,0,b,h,TILE_USER_INDEX+152+arms),u+4,v+4);
        }
        else if (edge >= 0)
            VDP_setTileMapXY(BG_A,TILE_ATTR_FULL(PAL1,0,0,0,RIM_BASE+edge*4+q),u+4,v+4);
    }
}

static u16 floor_art(u16 i,u16 j,u16 tile)
{
    if (tile>=LOG_PIT) return deck_tile(tile);
    u16 k=j*GRID_W+i;
    u16 rim=(j && G.plan[k-GRID_W]==255 ? 1 : 0)
          | (i+1<GRID_W && G.plan[k+1]==255 ? 2 : 0)
          | (j+1<GRID_H && G.plan[k+GRID_W]==255 ? 4 : 0)
          | (i && G.plan[k-1]==255 ? 8 : 0);
    if (rim) VDP_fillTileMapRectInc(BG_A,deck_tile(rim),4+2*i,4+2*j,2,2);
    u16 part=((j+2)%3)*4+((i+2)&3);
    return TILE_ATTR_FULL(PAL1,0,0,0,MARK_BASE+part*4);
}

static void put_logical(u16 i, u16 j, u8 logical)
{
    u16 base=floor_art(i-2,j-2,logical);
    VDP_fillTileMapRectInc(BG_B,base,i*2,j*2,2,2);
}

static void map_doors(void)
{
    passage(9,1,0,-1);
    passage(9,13,0,1);
    passage(1,7,-1,0);
    passage(17,7,1,0);
}

void draw_room_tilemap(void)
{
    u16 rows[2][40];
    bool sideDoor[2]={episode_room(G.roomX-1,G.roomY)!=NULL,
                      episode_room(G.roomX+1,G.roomY)!=NULL};
    VDP_fillTileMapRect(BG_A, 0, 4, 4, 30, 22);
    VDP_fillTileMapRect(BG_B, 0, 0, 0, 40, 2);
    for (s16 j = -1; j <= GRID_H; j++)
    {
        for (s16 i = -2; i < 18; i++)
        {
            u16 tile = 41;
            if (i >= 0 && i < GRID_W && j >= 0 && j < GRID_H)
            {
                u16 k = j * GRID_W + i;
                tile = G.coverHp[k] ? LOG_WALL : PLAN2LOG(G.plan[k]);
            }
            u16 x = (i + 2) * 2, base = deck_tile(tile);
            if (tile == LOG_PIT)
            {
                draw_gap(rows, x, i, j);
                continue;
            }
            if (tile != 41) base = floor_art(i,j,tile);
            rows[0][x] = base;
            rows[0][x+1] = base + 1;
            rows[1][x] = base + 2;
            rows[1][x+1] = base + 3;
            if (tile == 41)
            {
                for (u16 q = 0; q < 4; q++)
                {
                    u16 col = x + (q & 1);
                    bool end = j == -1 || j == GRID_H;
                    /* Mirror about the deck center (x=152), where both
                     * vertical doors sit. The spare 16px on the right
                     * belong to the outside of the wall, never the pit. */
                    bool right = col >= 19;
                    u16 u = end ? (right ? (col>=38 ? 19 : 37-col) : col)
                                : (right ? 39-col : col+2);
                    u16 v = (q >> 1) ^ (j == GRID_H);
                    u16 row=j*2+(q>>1);
                    bool bottom=end ? j==GRID_H : row>=11;
                    u16 face=bottom ? 21-row : row;
                    /* Only mount the paired hydraulic braces at actual exits.
                     * Else continue the uninterrupted upright wall panels. */
                    if (!end && face>=8 && !sideDoor[right]) face-=5;
                    u16 idx=end ? v*20+u : 40+face*6+u;
                    u16 slot=idx<72 ? 200+idx : 64+(idx-72);
                    rows[q>>1][col]=TILE_ATTR_FULL(PAL1,0,bottom,right,TILE_USER_INDEX+slot);
                }
            }
        }
        VDP_setTileMapDataRect(BG_B, rows[0], 0, (j+2)*2, 40, 2, 40, DMA);
    }
    for (u16 i=0;i<MAX_FTILES;i++)
        if (G.ftiles[i].active) draw_bridge_panel(&G.ftiles[i]);
    door_pose(doorFrame,false);
    for (u8 d=0;d<4;d++)
        if (locks[d]) locked_pose(lockSlot[d],locks[d]-1,d&1);
    if (closingSide>=0) entrance_pose(closingFrame,closingSide&1,false);
    if (flying>=0 && flight>=225) entrance_pose(closingFrame,flying&1,false);
    map_doors();
}

/* FallingTile hole: mark the plan cell as a pit and redraw the
 * tilemap (PLAN2LOG(255)=LOG_PIT). tile_passable(255) is false, so
 * the player and bullets treat the cell as a hole from here on. */
void game_crumble_tile(u8 i, u8 j)
{
    if (i >= GRID_W || j >= GRID_H)
        return;
    /* A bridge over a pit already has the correct background beneath it. */
    G.flowDirty=true;
    if (G.plan[j * GRID_W + i]==255) return;
    G.plan[j * GRID_W + i] = 255;
    draw_room_tilemap();
}

/* Reinforcement rooms (flag 8): down to the last enemy, a wave joins in. */
void reinforcement_tick(void)
{
    if (G.reinArmed && !G.reinDone && enemy_count() == 1)
    {
        if (G.reinT == 0)
            G.reinT = 100;
        else if (--G.reinT == 0)
        {
            G.reinDone = true;
            G.reinMsgT = 90;
            sfx_play(SFX_TRAP);
            for (u8 i = 0; i < 3; i++)
                spawn_wave(1, (G.episode >= 2 && (i & 1)) ? E_BRUTE : E_TROOPER);
        }
    }
    if (G.reinMsgT)
        G.reinMsgT--;
}

/* Ambush rooms (flag 6): countdown on entry, then a surprise wave. */
void ambush_tick(void)
{
    if (G.ambushT)
    {
        /* PC timed ambush: trap alert half a second before the breach. */
        if (--G.ambushT==10)
        {
            G.ambushMsgT=90;
            sfx_play(SFX_TRAP);
        }
        if (!G.ambushT)
        {
            spawn_ambush();
            if (!enemy_count()) game_room_cleared();
        }
    }
    if (G.ambushMsgT)
        G.ambushMsgT--;
}

/* FloorProp art table: template -> sprite sheet/frame.
 * sheet 1 = 16px cell (orig 52px/38px frames 0,1,2,28,31), 2 = 24px
 * (orig 79px frames 4,35,36,37), 3 = 32px (orig 104px frames 29,38);
 * frames 29/37 substitute same-sheet art (prop_30/prop_38 are missing
 * from the extraction). Value = (sheet << 4) | frame-in-sheet;
 * 0 = template is not a prop. */
u8 linkedCover[GRID_W*GRID_H];
static const u8 prop_tpl_art[100] = {
    [2] = 0x10, [6] = 0x20, [18] = 0x13, [21] = 0x11, [22] = 0x12,
    [25] = 0x14, [35] = 0x30, [36] = 0x32, [69] = 0x21, [82] = 0x22,
    [98] = 0x23, [99] = 0x31,
};

/* prop_art_kind[propFrm]: AS3 destructable()/push families
 * from the template's AS3 frame: 1 = crate (frames <=3: drop/trap on
 * death), 2 = barrel (frames 29/30: bullet-pushable, gas splash on
 * blowUp, no drop), 3 = gas tank frame 31 (splash, no drop),
 * 0 = indestructible deco (frames 4, 28, 35-38). */
const u8 prop_art_kind[52] = {
    [0x10] = 1, [0x11] = 1, [0x12] = 1, [0x14] = 3, [0x30] = 2, [0x32] = 2,
};

/* Cover uses plane tiles. Restore only live cells after the flash. */
static u8 coverTime[GRID_W*GRID_H], litCover[GRID_W*GRID_H], litCount;
void cover_tick(u16 frames)
{
    for (u16 n=litCount;n;)
    {
        u16 k=litCover[--n];
        if (coverTime[k]>frames) { coverTime[k]-=frames; continue; }
        coverTime[k]=0;
        litCover[n]=litCover[--litCount];
        if (G.coverHp[k]) put_logical(k%GRID_W+2,k/GRID_W+2,LOG_WALL);
    }
}

/* DestructableCover inherits six health and multiplies it by six.
 * Count through zero as in FloorProp.hasBeenHit. */
bool cover_damage(s16 wx,s16 wy,u8 damage)
{
    s16 i = (wx - ROOM_OX) / TILE, j = (wy - ROOM_OY) / TILE;
    if (i < 0 || i >= GRID_W || j < 0 || j >= GRID_H)
        return false;
    u8 *c = &G.coverHp[j * GRID_W + i];
    if (!*c)
        return false;
    if (damage>=*c)
    {
        *c=0;
        G.flowDirty=true;
        remove_object(BROKEN_COVER,j*GRID_W+i);
        fx_burst(ROOM_OX+i*TILE+8, ROOM_OY+j*TILE+8);
        put_logical(i + 2, j + 2, PLAN2LOG(G.plan[j * GRID_W + i]));
    }
    else
    {
        u16 k=j*GRID_W+i;
        *c-=damage;
        if (!coverTime[k])
        {
            litCover[litCount++]=k;
            put_logical(i+2,j+2,44);
        }
        coverTime[k]=6;
    }
    return true;
}

/* Multi-room goals are protected from recapture and persist in the
 * existing exploration map. Re-entering a site never counts it twice. */
static u8 objective_count(void)
{
    const EpisodeDef *ep=&episodes[G.episode];
    u8 n=0;
    for (u16 i=0;i<ep->n;i++)
    {
        const RoomDef *r=&ep->rooms[i];
        if ((r->flags&16) && G.explored[room_index(r->x,r->y)]==2) n++;
    }
    return n;
}

static u8 quota(void)
{
    return G.episode==8 ? 2 : (G.episode==5 || G.episode==6 ? 3 : 0);
}

static void maybe_finish(void)
{
    if (!G.room || !G.cleared || G.missionT || enemy_count()) return;
    u8 goal=quota();
    if ((G.room->flags&8) || (goal && objective_count()>=goal))
        G.missionT=IS_PAL_SYSTEM ? 200 : 240;
}

void game_room_cleared(void)
{
    /* AS3 doors/finish marking require countKeys()==0 as well as
     * countEnemies()==0: keys left on the floor hold the room
     * un-cleared until picked up (the key-collect path re-runs the
     * check). */
    if (G.ambushT || keys_in_room() || part_in_room())
        return;
    if (!G.cleared)
    {
        G.cleared = true;
        G.explored[room_index(G.roomX,G.roomY)] = 2;
        if (G.recharge && G.shields < G.shieldsMax)
        {
            /* AS3 out-of-combat recharge loop (inCombat == 10) */
            G.shields = (s16)(G.shields + G.shieldsMax / 4);
            if (G.shields > G.shieldsMax)
                G.shields = G.shieldsMax;
        }
        fx_stop_shake();
        if (closingSide>=0)
        {
            closingSide=-1;
            map_doors();
        }
        doorTime=doorFrame=0;
        sfx_play(SFX_DOOR);
        save_game();
        maybe_finish();
    }
}

/* ---- SRAM save profile ---------------------------------------------- */
/* Save version 2 stores weapon tiers, modifiers and item ownership. Treat
 * uninitialized magic find as zero. */
#define SAVE_MAGIC 0x524D
/* One 24-slot encounter per coordinate. An unexplored cell always
 * starts empty, so a new game or episode ignores old SRAM records. */
#define ENCOUNTER_OFFSET(index) (340UL + 4UL*(index))

/* SRAM 0..4435 is the previous save format. One bit per cell per
 * object family, keyed by room ordinal in the current episode. Even
 * 255 rooms fit below the 32 KiB odd-byte cartridge limit. */
#define OBJECT_BYTES ((GRID_W*GRID_H+7)/8)
#define HISTORY 4480
static u8 removed[OBJECT_KINDS*OBJECT_BYTES];
static u16 record;
/* Last 64 bytes are outside even a 255-room object history. */
static u8 mounted(u8 i) { return i ? G.mounts[i-1] : G.weapon; }
static bool eligible(u8 w) { return w<10 && G.owned[w] && G.level>=wgate[w]; }
static u8 gun_id(u8 slot)
{
    u8 w=mounted(slot);
    return w==255 ? 255 : w+10*G.gunCopy[slot];
}
static bool equipped(u8 id)
{
    for (u8 i=0;i<4;i++) if (gun_id(i)==id) return true;
    return false;
}
/* SRAM 32744..32753 stores tiers for copies 1..3, followed by four
 * mount assignments. Copy zero keeps its original save address. */
#define COPY_TIERS 32744
#define COPY_SLOTS 32754
#define COPY_TAG 32758
static void save_gear(void)
{
    for (u8 i=0;i<4;i++)
    {
        save_writeByte(4474+i,mounted(i));
        save_writeByte(COPY_SLOTS+i,G.gunCopy[i]);
    }
    save_writeByte(4478,G.recapture);
    save_writeWord(4472,0x474E);
}
void save_keys(void)
{
    save_writeByte(83,G.keys);
    for (u8 i=0;i<3;i++) save_writeByte(32704+i,G.keyCount[i]);
}

static bool customStart, startRecapture;
static u8 startMission,startGun[4],startLevel[4];
static u8 startRank;


static void edit_gear(u16 pressed,bool persist)
{
    if (pressed&BUTTON_UP) G.gearRow=(G.gearRow+3)%4;
    else if (pressed&BUTTON_DOWN) G.gearRow=(G.gearRow+1)%4;
    else if (pressed&(BUTTON_LEFT|BUTTON_RIGHT))
    {
        u8 slot=G.gearRow;
        bool left=pressed&BUTTON_LEFT;
        u8 w=mounted(slot), copy=G.gunCopy[slot];
        if (w==255) w=10;
        if (!persist)
        {
            /* Cheats keeps an independent tier for each row and type. */
            do w=(w+(left?10:1))%11; while (!slot && w==10);
        }
        else
        {
            /* Group owned copies of a type together in the selector. */
            u8 current=gun_id(slot);
            u8 index=w==10 ? 40 : w*4+copy;
            for (u8 step=0;step<41;step++)
            {
                index=(index+(left?40:1))%41;
                w=index/4;
                copy=index%4;
                if (w==10) { if (slot) break; continue; }
                u8 id=w+10*copy;
                if (id==current) return;
                if (!eligible(w) || copy>=G.owned[w] || equipped(id)) continue;
                if (w==mounted(slot) && G.weaponLvl[id]==G.weaponLvl[current]) continue;
                break;
            }
        }
        G.gunCopy[slot]=copy;
        if (slot) G.mounts[slot-1]=w==10 ? 255 : w;
        else G.weapon=w;
        G.chargeT=G.chargePhase=0;
        memset(G.overdue,0,4);
        if (persist) save_gear();
    }
    else return;
    sfx_play(SFX_PICK);
}

void configure_gear(u16 pressed)
{
    edit_gear(pressed,true);
}

void reclaim_rooms(void)
{
    if (!G.recapture) return;
    const EpisodeDef *ep=&episodes[G.episode];
    u16 here=room_index(G.roomX,G.roomY);
    if (!G.cleared) G.defeated=0;
    u8 left=2;
    u16 start=random()%ep->n;
    for (u16 i=0;i<ep->n && left;i++)
    {
        const RoomDef *r=&ep->rooms[(start+i)%ep->n];
        u16 idx=room_index(r->x,r->y);
        if (idx==here || G.explored[idx]!=2 || (r->flags & (1|8|16|4096|8192))) continue;
        if (!save_readLong(ENCOUNTER_OFFSET(idx))) continue;
        G.explored[idx]=1;
        save_writeLong(ENCOUNTER_OFFSET(idx),0);
        left--;
    }
}

static void reset_history(void)
{
    save_writeWord(4436,0x5343);
    for (u16 i=0;i<32;i++) save_writeByte(4440+i,0);
}

static void load_objects(const RoomDef *room)
{
    u16 id=room-episodes[G.episode].rooms;
    u16 valid=4440+(id>>3);
    u8 flags=save_readByte(valid), mask=1<<(id&7);
    record=HISTORY+id*sizeof(removed);
    for (u16 i=0;i<sizeof(removed);i++)
    {
        if (flags&mask) removed[i]=save_readByte(record+i);
        else { removed[i]=0; save_writeByte(record+i,0); }
    }
    save_writeByte(valid,flags|mask);
}

bool object_removed(u16 kind,u16 cell)
{
    return cell<GRID_W*GRID_H &&
           (removed[kind*OBJECT_BYTES+(cell>>3)] & (1<<(cell&7)))!=0;
}

void remove_object(u16 kind,u16 cell)
{
    if (cell>=GRID_W*GRID_H) return;
    u16 n=kind*OBJECT_BYTES+(cell>>3);
    removed[n]|=1<<(cell&7);
    save_writeByte(record+n,removed[n]);
    G.flowDirty=true;
}

void save_game(void)
{
    save_writeByte(4438,G.manualAim);
    save_writeByte(2, (u8)G.episode);
    save_writeByte(3, (u8)G.level);
    save_writeWord(4, (u16)G.xp);
    /* Extend v2 XP without moving any existing save fields. */
    save_writeByte(77, 0x58);
    save_writeWord(78, (u16)(G.xp >> 16));
    save_writeWord(6, (u16)G.cash);
    save_writeWord(8, (u16)G.shieldsMax);
    save_writeByte(10, (u8)G.roomX);
    save_writeByte(11, (u8)G.roomY);
    for (u8 i = 0; i < 10; i++)
    {
        save_writeByte(12 + i, G.owned[i]);
        save_writeByte(22 + i, G.weaponLvl[i]);
        save_writeByte(COPY_TIERS+i,G.weaponLvl[10+i] | G.weaponLvl[20+i]<<2 |
                       G.weaponLvl[30+i]<<4);
        save_writeByte(32 + i, G.wplug[i]);
        save_writeByte(42 + i, G.wrof[i]);
        save_writeByte(52 + i, G.wspd[i]);
    }
    save_writeWord(COPY_TAG,0x4350);
    save_writeByte(62, (u8)G.goldBonus);
    save_writeByte(63, G.revenge ? 1 : 0);
    save_writeByte(64, G.shieldPct);
    save_writeByte(65, G.recharge ? 1 : 0);
    save_writeByte(66, G.medkit ? 1 : 0);
    save_writeByte(67, G.botOn ? 1 : 0);
    save_writeByte(68, G.magOn ? 1 : 0);
    save_writeByte(69, G.shockOn ? 1 : 0);
    save_writeByte(70, G.invOn ? 1 : 0);
    save_writeByte(71, G.empOn ? 1 : 0);
    save_writeByte(72, G.sonicOn ? 1 : 0);
    save_writeByte(73, G.kamOn ? 1 : 0);
    save_writeByte(74, G.mineOn ? 1 : 0);
    save_writeByte(75, G.rebOn ? 1 : 0);
    save_writeByte(76, G.magicFind);
    /* Optional v2 extension. Four two-bit room states per SRAM byte. */
    save_writeWord(80,0x524C);
    save_writeLong(ENCOUNTER_OFFSET(room_index(G.roomX,G.roomY)),G.defeated);
    save_writeByte(82,G.episode);
    save_keys();
    save_gear();
    for (u16 i=0; i<1024; i+=4)
        save_writeByte(84+i/4,G.explored[i] | G.explored[i+1]<<2 |
                       G.explored[i+2]<<4 | G.explored[i+3]<<6);
    save_writeWord(0, SAVE_MAGIC);
}

bool game_has_save(void)
{
    return save_readWord(0) == SAVE_MAGIC &&
           save_readByte(2) < 12 && save_readByte(3) <= 99;
}

static void load_game(void)
{
    G.episode = save_readByte(2);
    if (save_readWord(80)==0x524C && save_readByte(82)==G.episode)
    {
        G.keys = save_readByte(83);
        for (u16 i=0; i<1024; i+=4)
        {
            u8 bits = save_readByte(84+i/4);
            for (u16 j=0; j<4; j++,bits>>=2)
                G.explored[i+j] = (bits&3)==3 ? 0 : bits&3;
        }
    }
    G.level = save_readByte(3);
    /* save fix: game_init's xpNext=1000 is level 0's threshold; a
     * continue from a saved level must not charge the first level-up
     * at 1000 - restore the level-appropriate threshold with the same
     * formula give_xp() uses after a bump (500*n*(n+1), n=level+1). */
    G.xpNext = 500 * (G.level + 1) * (G.level + 2);
    G.xp = (u16)save_readWord(4);
    if (save_readByte(77) == 0x58)
        G.xp |= (u32)save_readWord(78) << 16;
    G.cash = (s16)save_readWord(6);
    G.shieldsMax = (s16)save_readWord(8);
    if (G.shieldsMax < 100)
        G.shieldsMax = 100;
    G.roomX = (s8)save_readByte(10);
    G.roomY = (s8)save_readByte(11);
    bool tiers=save_readWord(COPY_TAG)==0x4350;
    for (u8 i = 0; i < 10; i++)
    {
        G.owned[i] = save_readByte(12 + i);
        if (G.owned[i]>4) G.owned[i]=1;
        /* sanitize like the shieldsMax guard above */
        G.weaponLvl[i] = save_readByte(22 + i);
        if (G.weaponLvl[i] > 3)
            G.weaponLvl[i] = 0;
        if (G.weaponLvl[i]>2) G.weaponLvl[i]=2;
        u8 extra=save_readByte(COPY_TIERS+i);
        for (u8 c=1;c<4;c++,extra>>=2)
            G.weaponLvl[10*c+i]=tiers && (extra&3)<3 ? extra&3 : G.weaponLvl[i];
        G.wplug[i] = save_readByte(32 + i) & 31;
        G.wrof[i] = (G.wplug[i] & 2) ? save_readByte(42 + i) : 0;
        if ((G.wplug[i] & 2) && (G.wrof[i] < 10 || G.wrof[i] > 20))
            G.wrof[i] = 15;
        G.wspd[i] = (G.wplug[i] & 16) ? save_readByte(52 + i) : 0;
        if ((G.wplug[i] & 16) && (G.wspd[i] < 20 || G.wspd[i] > 75))
            G.wspd[i] = 47;
    }
    G.goldBonus = (s16)(save_readByte(62) > 50 ? 0 : save_readByte(62));
    G.revenge = save_readByte(63) ? 1 : 0;
    G.shieldPct = save_readByte(64) > 60 ? 0 : save_readByte(64);
    G.recharge = save_readByte(65) ? 1 : 0;
    G.medkit = save_readByte(66) ? 1 : 0;
    G.botOn = save_readByte(67) ? 1 : 0;
    G.magOn = save_readByte(68) ? 1 : 0;
    G.shockOn = save_readByte(69) ? 1 : 0;
    G.invOn = save_readByte(70) ? 1 : 0;
    G.empOn = save_readByte(71) ? 1 : 0;
    G.sonicOn = save_readByte(72) ? 1 : 0;
    G.kamOn = save_readByte(73) ? 1 : 0;
    G.mineOn = save_readByte(74) ? 1 : 0;
    G.rebOn = save_readByte(75) ? 1 : 0;
    G.magicFind = save_readByte(76) > 40 ? 0 : save_readByte(76);
}

/* A saved room restores its props, but the profile stores no player
 * position. A plan tile alone cannot tell us whether a spawn is clear. */
static void place_player(s16 preferredX, s16 preferredY)
{
    enum { CELLS = GRID_W * GRID_H, BLOCKED = 255 };
    u8 state[CELLS], queue[CELLS];
    s16 best = -1, bestCost = 32767;
    static const s8 step[] = {-1,1,-GRID_W,GRID_W};

    for (s16 k = 0; k < CELLS; k++)
    {
        s16 x = ROOM_OX + (k % GRID_W) * TILE + TILE/2;
        s16 y = ROOM_OY + (k / GRID_W) * TILE + TILE/2;
        state[k] = tile_passable(x,y) ? 0 : BLOCKED;
    }

    for (s16 start = 0; start < CELLS; start++)
    {
        if (state[start]) continue;
        u16 count = 1;
        queue[0] = start;
        state[start] = 1;
        for (u16 n = 0; n < count; n++)
        {
            s16 k = queue[n];
            for (u8 d = 0; d < 4; d++)
            {
                if ((d == 0 && k % GRID_W == 0) ||
                    (d == 1 && k % GRID_W == GRID_W-1)) continue;
                s16 next = k + step[d];
                if (next < 0 || next >= CELLS || state[next] == BLOCKED) continue;
                state[k]++; /* visited cells hold one plus the number of open sides */
                if (state[next]) continue;
                state[next] = 1;
                queue[count++] = next;
            }
        }

        /* Prefer the intended spot in a connected area. Avoid isolated
         * pockets and door triggers even when falling back from a crate. */
        for (u16 n = 0; n < count; n++)
        {
            s16 k = queue[n];
            s16 x = ROOM_OX + (k % GRID_W) * TILE + TILE/2;
            s16 y = ROOM_OY + (k / GRID_W) * TILE + TILE/2;
            s16 cost = abs(x-preferredX) + abs(y-preferredY);
            /* Keep a valid spawn. For replacements, prefer room to move
             * over stopping immediately against another obstacle. */
            if (cost) cost += (5-state[k]) *
                ((preferredX==ROOM_OX+GRID_W*TILE/2 && preferredY==ROOM_OY+GRID_H*TILE/2) ? 3*TILE+1 : TILE+1);
            if (count < 8) cost += (8-count)*512;
            if (in_door_zone(x,y)) cost += 4096;
            /* Walkable bridges connect the islands, but make poor respawns. */
            for (u8 t=0;t<MAX_FTILES;t++)
                if (G.ftiles[t].active && G.ftiles[t].pj*GRID_W+G.ftiles[t].pi==k)
                {
                    cost+=8192;
                    break;
                }
            if (cost < bestCost)
            {
                best = k;
                bestCost = cost;
            }
        }
    }
    if (best >= 0)
    {
        G.px = ROOM_OX + (best % GRID_W) * TILE + TILE/2;
        G.py = ROOM_OY + (best / GRID_W) * TILE + TILE/2;
    }
}

static u8 plugin_count(u8 mask);

/* AS3 Shop.getShopInventory: stock filtered to the shop window
 * (playerMinLevelForShop <= playerLevel + tier, tier +4/+3/+2/+1,
 * and >= playerLevel - 5, PulseGun exempt). Port: 3 stock rows of
 * eligible unowned weapons with modifiers included in the gate,
 * rolled on entering a shop room (AS3 caches per scene
 * visit; the port approximates with per-room-entry rolls). */
static void shop_roll(void)
{
    u8 elig[10], n = 0;
    u8 tier = G.level > 8 ? 4 : (G.level > 5 ? 3 : (G.level > 3 ? 2 : 1));
    for (u8 i=0;i<10;i++)
    {
        if (G.owned[i] || wgate[i]>G.level+tier) continue;
        w_roll(i,0);
        s16 requirement=wgate[i]+plugin_count(G.wplug[i]);
        if (requirement<=G.level+tier && (requirement>=G.level-5 || i==4))
            elig[n++]=i;
    }
    for (u8 j = 0; j < 3; j++)
    {
        G.shopStock[j] = 0xFF;
        if (!n) continue;
        u32 h = (u32)(G.roomX + 16) * 2654435761u ^
                (u32)(G.roomY + 16) * 40503u ^
                (u32)(G.episode + 1) * 2246822519u ^
                ((u32)G.tick * 3266489917u) ^ (j * 668265263u);
        u8 pick=h%n;
        G.shopStock[j]=elig[pick];
        elig[pick]=elig[--n];
    }
}

/* Move enemies clear of the player on entry without placing them on blocked
 * cells. */
static void relocate_near_entry(void)
{
    const u8 *route=loot_routes();
    for (u8 i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *e = &G.enemies[i];
        if (!e->active)
            continue;
        switch (e->cls)
        {
        case E_NEST: case E_SPAWN: case E_BATNEST: case E_VENT:
        case E_EGG: case E_MOUNTTURRET: case E_GOOTURRET:
        case E_GOOTURRETSPAWN: case E_BFG: case E_FLOORGUN:
        case E_SCREAMERTURRET:
            continue; /* AS3 setsImpassable / scenery */
        }
        s32 dx = e->x - (s32)G.px * 16, dy = e->y - (s32)G.py * 16;
        if (dx * dx + dy * dy >= 985 * 985)
            continue;
        u32 h = (u32)(G.tick * 2654435761u + (u32)i * 40503u +
                      (u32)G.kills * 12345u + 1u);
        bool flyer=enemy_flying(e->cls);
        s32 best=0;
        for (u8 k=0;k<20;k++)
        {
            h = h * 1103515245u + 12345u;
            u8 cx = (u8)(1 + ((h >> 8) % (GRID_W - 2)));
            u8 cy = (u8)(1 + ((h >> 16) % (GRID_H - 2)));
            u16 cell=cy*GRID_W+cx;
            if (G.plan[cell]>=254 || (!flyer && route[cell]>=254)) continue;
            s16 tx = (s16)((ROOM_OX + cx * TILE + TILE / 2) * 16);
            s16 ty = (s16)((ROOM_OY + cy * TILE + TILE / 2) * 16);
            s32 ddx = tx - (s32)G.px * 16, ddy = ty - (s32)G.py * 16;
            s32 distance=ddx*ddx+ddy*ddy;
            if (distance<=best || distance<985L*985) continue;
            best=distance;
            e->x=tx;
            e->y=ty;
            if (best>=1969L*1969) break;
        }
        /* If every sampled cell is blocked, keep the original encounter
         * on a reachable tile instead of silently deleting the enemy. */
        if (!best)
        {
            for (u16 cell=0;cell<GRID_W*GRID_H;cell++)
            {
                if (route[cell]>=254 || route[cell]<=best || G.plan[cell]>=254) continue;
                best=route[cell];
                e->x=(ROOM_OX+cell%GRID_W*TILE+TILE/2)*16;
                e->y=(ROOM_OY+cell/GRID_W*TILE+TILE/2)*16;
            }
        }
    }
}

void game_new_room(s8 x, s8 y, s8 entry)
{
    const RoomDef *room = episode_room(x, y);
    if (!room)
    {
        room = episode_start_room(G.episode);
        if (!room) return;
        x = room->x;
        y = room->y;
        entry = -1;
    }
    cancel_key();
    if (G.room) transition_begin();
    if (G.room && G.explored[room_index(G.roomX,G.roomY)]==1)
        save_writeLong(ENCOUNTER_OFFSET(room_index(G.roomX,G.roomY)),G.defeated);
    fx_reset();
    /* Keep each room's scenery stable across deaths and revisits. */
    room_art((G.episode/4 + x + y + 61) % 3);
    G.roomX = x;
    G.roomY = y;
    /* AS3 Map: entering a room marks it explored */
    u16 index = room_index(x,y);
    bool secured = G.explored[index] == 2;
    G.defeated = G.explored[index] ? save_readLong(ENCOUNTER_OFFSET(index)) : 0;
    if (!secured) G.explored[index] = 1;
    G.room = room;

    for (u16 i = 0; i < GRID_W * GRID_H; i++)
        G.plan[i] = floor_plans[room->plan][i];
    /* Repair only actual entrances. A plan may be shared by rooms
     * with different exits, so do this before collision and rendering. */
    u16 ordinal=room-episodes[G.episode].rooms;
    for (u16 i=0;i<sizeof(doorFloor)/sizeof(doorFloor[0]);i++)
        if (doorFloor[i][0]==G.episode && doorFloor[i][1]==ordinal)
            G.plan[doorFloor[i][2]]=0;
    for (u16 i = 0; i < GRID_W * GRID_H; i++)
    {
        G.coverHp[i] = 0;
        G.propHp[i] = 0;
        G.propFrm[i] = 0;
    }
    prop_clear();
    litCount=0;
    memset(coverTime,0,sizeof(coverTime));
    u8 cid = class_id_of("DestructableCover");
    u8 pid = class_id_of("FloorProp");
    for (u16 i = 0; i < room->ncontent; i++)
    {
        const RmContent *c = &room_content[room->coff + i];
        s16 ox = (s16)(36 + 780 * (s32)c->xf / 256);
        s16 oy = (s16)(40 + 572 * (s32)c->yf / 256);
        s16 ci = (orig_to_px(ox) - ROOM_OX) / TILE;
        s16 cj = (orig_to_py(oy) - ROOM_OY) / TILE;
        if (ci < 0 || ci >= GRID_W || cj < 0 || cj >= GRID_H)
            continue;
        if (template_spawns[c->tpl].n &&
            template_spawns[c->tpl].e[0].cls == cid)
        {
            G.coverHp[cj * GRID_W + ci] = 37;
            /* defaultSet 52..55 use cover frames 1/2. Frames 0 and 3
             * only take direct hits, never a neighbouring panel's hit. */
            linkedCover[cj*GRID_W+ci]=c->tpl>=52 && c->tpl<=55;
        }
        else if (template_spawns[c->tpl].n &&
                 template_spawns[c->tpl].e[0].cls == pid)
        {
            G.propHp[cj * GRID_W + ci] = 7; /* 6 HP, breaks below zero */
            G.propFrm[cj * GRID_W + ci] = prop_tpl_art[c->tpl];
        }
    }
    load_objects(room);
    G.flowDirty=true;
    for (u16 k=0;k<GRID_W*GRID_H;k++)
    {
        if (G.coverHp[k] && object_removed(BROKEN_COVER,k)) G.coverHp[k]=0;
        if (G.propFrm[k] && object_removed(BROKEN_PROP,k))
            G.propHp[k]=G.propFrm[k]=0;
    }
    enemies_clear();
    bullets_clear();
    pickups_clear();
    pads_lifts_clear();
    hpbar_reset_all(); /* fresh slots get no stale HP bars */
    memset(G.overdue,0,4);
    G.chargePhase = G.shotPhase = 0;
    G.chargeT = 0;     /* charge meter never survives a room change */
    G.beamOn = 0;      /* AS3: the beam object dies with the room */
    beam_hide();
    prop_room_init();
    spawn_enemies_from_room();
    G.revengeDone = 0; /* revenge detonator: once per room visit */

    /* Select a preferred location, then validate it against live collision
     * data for door entries, saved games, teleports and death respawns. */
    if (entry >= 0 && entry < 4)
    {
        static const s8 col[] = {7, GRID_W-2, 7, 1};
        static const s8 row[] = {1, 5, GRID_H-2, 5};
        u16 side = (u16)entry;
        place_player(ROOM_OX + col[side]*TILE + TILE/2,
                     ROOM_OY + row[side]*TILE + TILE/2);
    }
    else
    {
        s16 sx = 400, sy = 300;
        u8 rid = class_id_of("RespawnPoint");
        for (u16 i = 0; i < room->ncontent; i++)
        {
            const RmContent *c = &room_content[room->coff + i];
            if (template_spawns[c->tpl].n && template_spawns[c->tpl].e[0].cls == rid)
            {
                sx = (s16)(36 + 780 * (s32)c->xf / 256);
                sy = (s16)(40 + 572 * (s32)c->yf / 256);
                break;
            }
        }
        place_player(orig_to_px(sx), orig_to_py(sy));
    }
    G.pvx = G.pvy = 0;
    G.entryX = G.px;
    G.entryY = G.py;
    G.subX = G.subY = G.falling = 0;
    player_entry_aim(entry);

    place_room_pickups();
    relocate_near_entry();
    face_room_entry();
    G.ambushT = !secured && (room->flags & (1<<6)) ? 120 : 0;
    G.ambushMsgT = 0;
    G.cleared = !G.ambushT && !enemy_count() && !keys_in_room() && !part_in_room();
    for (u8 d=0;d<4;d++)
        locks[d]=lock_type(episode_room(x+sideX[d],y+sideY[d]));
    closingSide=-1;
    if (!G.cleared && entry>=0 && entry<4)
    {
        static const s8 ex[]={0,1,0,-1},ey[]={-1,0,1,0};
        u16 side=(u16)entry;
        if (episode_room(G.roomX+ex[side],G.roomY+ey[side]))
        {
            closingSide=entry;
            closingFrame=9;
            sfx_play(SFX_CLOSE);
        }
    }
    doorTime=G.cleared ? 120 : 0;
    doorFrame=G.cleared ? 9 : 0;
    if (G.cleared) G.explored[index] = 2;

    draw_room_tilemap();

    /* ShopTile: static shopkeeper object in the room */
    if (G.shopspr)
    {
        SPR_releaseSprite(G.shopspr);
        G.shopspr = NULL;
    }
    G.shopX = G.shopY = -1;
    u8 sid = class_id_of("ShopTile");
    for (u16 i = 0; i < room->ncontent; i++)
    {
        const RmContent *c = &room_content[room->coff + i];
        if (template_spawns[c->tpl].n && template_spawns[c->tpl].e[0].cls == sid)
        {
            s16 ox = (s16)(36 + 780 * (s32)c->xf / 256);
            s16 oy = (s16)(40 + 572 * (s32)c->yf / 256);
            G.shopX = orig_to_px(ox);
            G.shopY = orig_to_py(oy);
            break;
        }
    }
    if (G.shopX >= 0)
    {
        shop_roll(); /* AS3: stock per scene visit */
        G.shopspr = room_sprite(&spr_shop, G.shopX - 12, G.shopY - 12,
                                  TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        SPR_setVisibility(G.shopspr, VISIBLE);
    }
    save_game();
    maybe_finish();
    if (!secured && (room->flags & (1 << 8)))
    {
        G.reinArmed = 1;
        G.reinT = 0;
        G.reinMsgT = 0;
        G.reinDone = false;
    }
    else
    {
        G.reinArmed = 0;
        G.reinT = 0;
        G.reinMsgT = 0;
        G.reinDone = false;
    }
}

void game_init(bool resume)
{
    memset(&G, 0, sizeof(G));
    /* PC PlayerBase.giveDefaultWeapons equips a pair of L1 blasters. */
    memset(G.mounts,255,sizeof(G.mounts));
    if (!resume) { G.mounts[0]=0; G.gunCopy[1]=1; }
    G.shieldsMax = 100;
    G.shields = 100;
    G.level = 0;
    G.xpNext = 500 * 1 * 2; /* 500*n*(n+1) with n=1 */
    G.episode = 0;
    G.enraged = 0; /* AS3 flag lives on the GameLevel instance */
    G.roomX = 2;
    G.roomY = 3;
    /* The first room autosaves the fresh profile only after confirmation. */
    if (resume) load_game();
    G.manualAim=true;
    G.recapture=true;
    if (!resume || save_readWord(4436)!=0x5343) reset_history();
    else G.manualAim=save_readByte(4438)==1;
    bool extended=resume && save_readWord(4472)==0x474E;
    /* The starter pair is permanent inventory. Legacy saves only stored
     * a boolean or a single gun. Keep their chosen sockets unchanged. */
    if (G.owned[0]<2) G.owned[0]=2;
    for (u8 i=0;i<32;i++)
    {
        if (extended) opened[i]=save_readByte(32712+i);
        else { opened[i]=0; save_writeByte(32712+i,0); }
    }
    if (extended)
    {
        G.recapture=save_readByte(4478)==1;
        bool tiers=save_readWord(COPY_TAG)==0x4350;
        for (u8 i=0;i<4;i++)
        {
            u8 w=save_readByte(4474+i);
            if (!eligible(w)) continue;
            u8 c=tiers ? save_readByte(COPY_SLOTS+i) : 0;
            if (c>=G.owned[w] || (i && equipped(w+10*c)))
            {
                for (c=0;c<G.owned[w] && equipped(w+10*c);c++);
                if (c==G.owned[w]) continue;
            }
            G.gunCopy[i]=c;
            if (i) G.mounts[i-1]=w;
            else G.weapon=w;
        }
        u8 remaining=G.keys;
        for (u8 i=0;i<3;i++)
        {
            u8 n=save_readByte(32704+i);
            if (n<=remaining) { G.keyCount[i]=n; remaining-=n; }
        }
    }
    if (!resume && customStart)
    {
        G.recapture=startRecapture;
        G.episode=startMission;
        const RoomDef *st=episode_start_room(startMission);
        G.roomX=st->x; G.roomY=st->y;
        G.weapon=startGun[0];
        memcpy(G.mounts,startGun+1,3);
        for (u8 i=0;i<4;i++)
        {
            u8 w=startGun[i];
            if (w>=10) continue;
            u8 c=0;
            for (u8 j=0;j<i;j++) if (startGun[j]==w) c++;
            G.gunCopy[i]=c;
            if (G.owned[w]<=c) G.owned[w]=c+1;
            G.weaponLvl[w+10*c]=startLevel[i];
            if (G.level<wgate[w]) G.level=wgate[w];
        }
        if (startRank>G.level) G.level=startRank;
        G.shieldsMax=100+10*G.level;
        G.xpNext=500L*(G.level+1)*(G.level+2);
    }
    /* Older saves could clear a parts room without collecting its crate.
     * Reopen only missing objectives. Keep defeated enemies defeated. */
    if (resume && G.episode==5)
    {
        const EpisodeDef *ep=&episodes[5];
        for (u16 i=0;i<ep->n;i++)
        {
            const RoomDef *r=&ep->rooms[i];
            u16 k=room_index(r->x,r->y);
            if (!(r->flags&16) || G.explored[k]!=2) continue;
            load_objects(r);
            for (u16 j=0;j<r->ncontent;j++)
            {
                const RmContent *c=&room_content[r->coff+j];
                if (c->tpl==104 && !object_removed(TAKEN_CRATE,
                    (c->yf*GRID_H/256)*GRID_W+c->xf*GRID_W/256))
                {
                    G.explored[k]=1;
                    save_writeLong(ENCOUNTER_OFFSET(k),0xFFFFFFFFUL);
                }
            }
        }
    }
    G.shields = G.shieldsMax;
    game_new_room(G.roomX, G.roomY, -1);
}

/* ---- charge beam (AS3 ChargeLaserBullet) ------------------------ */

#define BEAM_MAX 20 /* 297 px room diagonal / 16 px steps + 1 = the
                     * MD per-line sprite cap exactly */

static Sprite *g_beamspr[BEAM_MAX];
static bool g_beamvis;

static void beam_hide(void)
{
    g_beamvis = false;
    for (u8 i = 0; i < BEAM_MAX; i++)
        if (g_beamspr[i])
        {
            SPR_releaseSprite(g_beamspr[i]);
            g_beamspr[i]=NULL;
        }
}

/* squared distance from point (px,py) to segment (sx,sy)-(ex,ey),
 * integer projection clamped to the segment */
static s32 seg_dist2(s16 sx, s16 sy, s16 ex, s16 ey, s16 px, s16 py)
{
    s32 dx = ex - sx, dy = ey - sy;
    s32 l2 = dx * dx + dy * dy;
    s32 qx, qy;
    if (!l2)
    {
        qx = sx;
        qy = sy;
    }
    else
    {
        s32 num = (px - sx) * dx + (py - sy) * dy;
        if (num <= 0)
        {
            qx = sx;
            qy = sy;
        }
        else if (num >= l2)
        {
            qx = ex;
            qy = ey;
        }
        else
        {
            qx = sx + num * dx / l2;
            qy = sy + num * dy / l2;
        }
    }
    return (s32)(px - qx) * (px - qx) + (s32)(py - qy) * (py - qy);
}

/* Center overlapping strokes on the same segment used for damage. */
static void beam_draw(s16 ex, s16 ey)
{
    s16 dx = ex - G.px, dy = ey - G.py;
    s16 adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    s16 len = adx >= ady ? adx : ady;
    u8 pose=laser_pose(dx,dy);
    s16 nt=(len+13)/14;
    if (nt>BEAM_MAX) nt=BEAM_MAX;
    s16 n=0;
    for (;n<nt;n++)
    {
        if (!g_beamspr[n])
        {
            g_beamspr[n]=room_sprite(&spr_beamline,0,0,TILE_ATTR(PAL0,TRUE,FALSE,FALSE));
            if (!g_beamspr[n]) break;
        }
        s16 offset=7+14*n;
        if (offset>len-7) offset=len<14 ? len/2 : len-7;
        sprite_frame(g_beamspr[n],pose);
        room_position(g_beamspr[n],G.px+(s32)dx*offset/len-8,G.py+(s32)dy*offset/len-8);
        SPR_setVisibility(g_beamspr[n],VISIBLE);
    }
    for (; n < BEAM_MAX; n++)
        if (g_beamspr[n])
            SPR_setVisibility(g_beamspr[n], HIDDEN);
    g_beamvis = true;
}

/* AS3 ChargeLaserBullet._update: the beam lives 100*charge+15 ticks
 * and damages everything on the player->aim segment every 10th tick
 * past 15 - enemies (collision circle or end proximity) and
 * destructable props (boxDamage 5). It ignores walls and shields
 * (collidesWithWalls=false, hitByShield no-op). Port: one beam slot
 * (a second release replaces the first; AS3 could overlap beams at
 * shallow charge), live endpoints, 8 px segment / 12 px end radii as
 * the port stand-in for AS3's orig-px circles. */
void beam_update(u16 ticks)
{
    if (!G.beamOn)
    {
        if (g_beamvis)
            beam_hide();
        return;
    }
    /* Render the beam once, even when several 100 Hz ticks elapsed. */
    u16 old = G.beamT;
    G.beamT += ticks;
    if (old >= G.beamTT)
    {
        G.beamOn = 0;
        beam_hide();
        return;
    }
    s16 ex = G.aimX, ey = G.aimY;
    /* In manual aim or strafe lock the aim vector is a bearing, usually
     * only 16px long. Intersect it with the room, not the near reticle. */
    if (!G.aiming)
    {
        s16 dx=ex-G.px,dy=ey-G.py;
        s16 wx=dx<0 ? G.px-ROOM_OX : ROOM_OX+GRID_W*TILE-1-G.px;
        s16 wy=dy<0 ? G.py-ROOM_OY : ROOM_OY+GRID_H*TILE-1-G.py;
        if (dx && (!dy || (s32)wx*abs(dy)<=(s32)wy*abs(dx)))
        {
            ex=G.px+(dx<0 ? -wx : wx);
            ey=G.py+(s32)dy*wx/abs(dx);
        }
        else if (dy)
        {
            ey=G.py+(dy<0 ? -wy : wy);
            ex=G.px+(s32)dx*wy/abs(dy);
        }
    }
    if (G.beamT < 15)
    {
        /* linearInterpolateLock(start, end, ticks/15) */
        ex = (s16)(G.px + (ex - G.px) * (s16)G.beamT / 15);
        ey = (s16)(G.py + (ey - G.py) * (s16)G.beamT / 15);
    }
    if (G.beamT>G.beamTT) G.beamT=G.beamTT;
    for (u16 t=(old/10+1)*10; t<=G.beamT; t+=10)
    {
        if (t<=15) continue;
        s16 vx = ex - G.px, vy = ey - G.py;
        s16 ln = sqrt_i((s32)vx * vx + (s32)vy * vy);
        if (!ln)
            ln = 1;
        for (u8 e = 0; e < MAX_ENEMIES; e++)
        {
            Enemy *en = &G.enemies[e];
            if (!en->active || en->cls == E_VENT)
                continue; /* vents: unshootable scenery, like bullets */
            if ((en->cls == E_GOOTURRET || en->cls == E_GOOTURRETSPAWN) &&
                (en->vx < 50 || en->vx > 200))
                continue; /* buried snake turret: collision width 0 */
            s16 dx = en->x / 16, dy = en->y / 16;
            s16 edx = dx - ex, edy = dy - ey;
            if (seg_dist2(G.px, G.py, ex, ey, dx, dy) < 8 * 8 ||
                edx * edx + edy * edy < 12 * 12)
            {
                sfx_play(SFX_EHIT);
                enemy_damage(en,G.beamDmg);
            }
        }
        for (u16 c = 0; c < GRID_W * GRID_H; c++)
        {
            if (!G.propFrm[c] || G.propHold[c] || G.propThrow[c])
                continue;
            if (!prop_art_kind[G.propFrm[c]])
                continue; /* indestructible deco: the laser passes */
            s16 cx = ROOM_OX + (c % GRID_W) * 16 + 8;
            s16 cy = ROOM_OY + (c / GRID_W) * 16 + 8;
            s16 edx = cx - ex, edy = cy - ey;
            if (seg_dist2(G.px, G.py, ex, ey, cx, cy) < 8 * 8 ||
                edx * edx + edy * edy < 12 * 12)
                prop_damage(cx, cy, 5*G.beamOn, (s16)(vx * 16 / ln),
                            (s16)(vy * 16 / ln));
        }
    }
    beam_draw(ex, ey);
}

/* ---- player ------------------------------------------------------------- */

/* WeaponGenerator.addPlugins tests each compatible effect separately.
 * ChargeGrenades and ChargeLaser are independent WeaponBase subclasses. */
static u8 plugin_count(u8 mask)
{
    u8 n=0;
    while (mask) { mask &= mask-1; n++; }
    return n;
}

void w_roll(u8 slot,u8 rare)
{
    u8 allowed=slot==1 ? 18 : slot==3 ? 14 : 31;
    u8 mask=0;
    G.weaponLvl[slot]=rare ? 2 : random()%3;
    if (rare || G.episode)
    {
        /* Rejection sample the PC pool. Bound work even for Grenade,
         * whose only possible rare combination is rate plus speed. */
        if (rare && slot==1) mask=allowed;
        else for (u16 attempt=0;attempt<96;attempt++)
        {
            mask=0;
            for (u8 bit=1;bit<=16;bit<<=1)
                if ((allowed&bit) && random()<6554) mask|=bit;
            u8 n=plugin_count(mask);
            if (rare ? n>=2 : G.episode!=1 || n<=1) break;
        }
        if (rare && plugin_count(mask)<2)
        {
            /* Uniform compatible pair if the bounded sampler exhausted. */
            static const u8 pairs[]={6,10,12,3,5,9,17,18,20,24};
            mask=pairs[random()%(slot==3 ? 3 : 10)];
        }
        if (!rare && G.episode==1 && plugin_count(mask)>1) mask=0;
    }
    G.wplug[slot]=mask;
    G.wrof[slot]=(mask&2) ? 10+random()%11 : 0;
    G.wspd[slot]=(mask&16) ? 20+random()%56 : 0;
}

/* AS3 WeaponBase.rateOfFire(): base * (100 - pct)/100
 * (WeaponPluginRateOfFire). Charge weapons (5-7) gate on charge
 * time, not fireT - the port ROF does not apply to them. */
/* Convert whole PC ticks to 300 Hz units after applying plugins. */
static u8 rof(u8 w,u8 copy)
{
    u16 ticks=stats[w].ticks[G.weaponLvl[w+10*copy]];
    if (G.wplug[w]&2) ticks=ticks*(100-G.wrof[w])/100;
    return ticks*3;
}

static u8 player_fire(u16 late,s16 lateral)
{
    u8 w=G.weapon,interval=rof(w,G.firingCopy);
    u8 power=stats[w].damage[G.weaponLvl[w+10*G.firingCopy]];
    s16 dx = G.aimX - G.px, dy = G.aimY - G.py;
    if (!dx && !dy)
        dx = 16;
    s16 len = sqrt_i((s32)dx * dx + (s32)dy * dy);
    if (!len)
        len = 1;
    s16 ux = divs((s32)dx*96,len), uy = divs((s32)dy*96,len);
    s16 mx0=G.px-uy*lateral/96, my0=G.py+ux*lateral/96;
    /* Slot 1 was Spread on older saves. Preserve the slot and plugins. */
    static const u8 kinds[10]={0,15,0,7,8,0,0,0,13,14};
    u8 count=(w==2 || w==8) ? 4 : 1;
    for (u8 k=0;k<count;k++)
    {
        /* Half-degree angles for the four pellet fans. */
        s16 a=0;
        if (count==4) a=((s16)k*2-3)*(w==2 ? 6 : 5);
        if (w==0 || w==2 || w==4 || w==8 || w==9)
            a+=(s16)((G.tick*37+k*13)%5)-2;
        s16 vx=ux-uy*a/114,vy=uy+ux*a/114;
        if (w==1) { vx=vx*2/3; vy=vy*2/3; }
        Bullet *b=bullet_spawn_ex(1,mx0,my0,vx,vy,power,kinds[w],0);
        if (!b) continue;
        b->weaponBase=power;
        if (w==3 && G.aiming)
        {
            b->hitPlayer=1; /* endpoint selected by auto aim */
            /* LaserBulletBase hits the aim point once after 4..12 PC ticks. */
            s16 duration=len<62 ? 2 : len>=185 ? 5 : 2+(len-62)/41;
            b->life=duration;
            b->vx=(G.aimX-mx0)*16/duration;
            b->vy=(G.aimY-my0)*16/duration;
        }
    }
    /* Carry the unused fraction into the next interval while held. */
    return late<interval ? interval-late : 1;
}

/* ItemRevenge (AS3 "REVENGE DETONATOR"): a carried passive that
 * detonates when the player's health is low, damaging nearby enemies
 * once per room visit (AS3 attributeLow 15 / attributeHigh 160). */
static void revenge_tick(void)
{
    if (!G.revenge || G.revengeDone || G.shields <= 0)
        return;
    if ((s32)G.shields * 100 > (s32)G.shieldsMax * 20)
        return; /* not low enough (<=20% of max) */
    G.revengeDone = true;
    fx_burst(G.px,G.py);
    for (u8 e = 0; e < MAX_ENEMIES; e++)
    {
        Enemy *en = &G.enemies[e];
        if (!en->active || en->cls == E_VENT)
            continue;
        s16 dx = en->x - G.px * 16, dy = en->y - G.py * 16;
        if ((s32)dx * dx + (s32)dy * dy < (s32)(32 * 16) * (32 * 16))
            enemy_damage(en, 40);
    }
}

bool near_shop(void)
{
    s16 dx = G.px - G.shopX, dy = G.py - G.shopY;
    return G.shopX >= 0 && (s32)dx * dx + (s32)dy * dy < 40 * 40;
}

/* 100 PC ticks/s, terminal speed 2 * .2 * .85 / .15, 52:16 tile scale.
 * Integrate signed fractions so even low speeds work in all directions. */
static void release_charge(void)
{
        /* Ignore releases at 20 charge units or below. Higher charge increases
         * beam power or projectile count. */
        s16 dx2 = G.aimX - G.px, dy2 = G.aimY - G.py;
        if (!dx2 && !dy2)
            dx2 = 16;
        s16 ln = sqrt_i((s32)dx2 * dx2 + (s32)dy2 * dy2);
        if (!ln)
            ln = 1;
        fx_muzzle(G.px,G.py,dx2,dy2,true,0);

        if (G.weapon == 5)
        {
            G.beamOn = 1;
            G.beamT = 0;
            G.beamTT = (u16)(G.chargeT / 3 + 15);
            G.beamDmg=stats[5].damage[G.weaponLvl[5+10*G.firingCopy]];
        }
        else if (G.weapon == 6)
        {
            s16 n = (s16)(G.chargeT / 30); /* pct*10, AS3: int-
             * truncated - 0 rockets at charge 21-29 is the faithful
             * dead trigger above the release gate */
            if (n > 10)
                n = 10;
            s16 ux = (s16)(dx2 * 96 / ln), uy = (s16)(dy2 * 96 / ln);
            u8 rd=stats[6].damage[G.weaponLvl[6+10*G.firingCopy]];
            for (s16 k=0;k<n;k++)
            {
                s16 j=(G.tick*13+k*29)%21;
                if (k<=n/2) j=-j;
                Bullet *b=bullet_spawn_ex(1,G.px,G.py,ux-uy*j/57,uy+ux*j/57,rd,10,0);
                if (b)
                {
                    b->weaponBase=rd;
                    b->shotFrame=(30*k/n*3+4)/8;
                }
            }
        }
        else
        {
            /* ClusterGrenade loops while k < 10*charge, rounding up. */
            s16 n=(G.chargeT+29)/30;
            s16 gd=stats[7].damage[G.weaponLvl[7+10*G.firingCopy]];
            Bullet *g = bullet_spawn_ex(1, G.px, G.py, dx2 * 48 / ln,
                                        dy2 * 48 / ln, gd, 11, 0);
            if (g)
            {
                /* A speed plugin changes flight time, not the landing point. */
                s16 speed=sqrt_i((s32)g->vx*g->vx+(s32)g->vy*g->vy);
                if (!speed) speed=48;
                g->life=(ln*16+speed-1)/speed;
                g->vx=dx2*16/g->life;
                g->vy=dy2*16/g->life;
                g->hitMask = (u32)n;
            }
        }
}

/* The projectile factory reads the currently firing gun's plugins.
 * Restore the primary before returning to gameplay or drawing the HUD. */
static void fire_mounts(bool held,u16 elapsed)
{
    static const s8 offsets[4][4]={{0},{-3,3},{0,-5,5},{-2,2,-6,6}};
    u8 primary=G.weapon, count=0, automatic=0, ready=0, chosen=255;
    bool charge=false, fired=false, idle=true;
    s8 side[4];
    for (u8 i=0;i<4;i++) if (mounted(i)!=255) count++;
    u8 pos=0,beams=0;
    u16 beamTotal=0;
    for (u8 i=0;i<4;i++)
    {
        u8 w=i ? G.mounts[i-1] : primary;
        if (w==255) continue;
        side[i]=offsets[count-1][pos++];
        u8 *timer=i ? &G.cooldown[i-1] : &G.fireT;
        u8 cd=*timer;
        *timer=elapsed<cd ? cd-elapsed : 0;
        if (w>=5 && w<=7)
        {
            charge=true;
            if (!held && G.chargeT>20)
            {
                G.weapon=w;
                G.firingCopy=G.gunCopy[i];
                release_charge();
                if (w==5)
                {
                    /* Overlapping beams share art. Round damage per gun. */
                    beamTotal+=pc_damage(G.beamDmg,G.level,G.episode);
                    G.beamDmg=beamTotal;
                    G.beamOn=++beams;
                }
                fired=true;
            }
            continue;
        }
        automatic++;
        if (cd || G.overdue[i]) idle=false;
        if (!held) { G.overdue[i]=0; continue; }
        if (*timer) continue;
        /* Keep the original deadline when another mount has this turn.
         * Prioritize the oldest due shot if different rates coincide. */
        u16 due=G.overdue[i] ? G.overdue[i]+elapsed : cd ? elapsed-cd+1 : 1;
        G.overdue[i]=due>255 ? 255 : due;
        ready++;
        if (chosen==255 || G.overdue[i]>G.overdue[chosen]) chosen=i;
    }
    G.weapon=primary;
    if (chosen!=255)
    {
        G.weapon=mounted(chosen);
        G.firingCopy=G.gunCopy[chosen];
        u8 delay=player_fire(G.overdue[chosen]-1,side[chosen]);
        fx_muzzle(G.px,G.py,G.aimX-G.px,G.aimY-G.py,true,side[chosen]);
        G.weapon=primary;
        if (chosen) G.cooldown[chosen-1]=delay;
        else G.fireT=delay;
        /* A fresh trigger spreads ready barrels across the first cycle.
         * Dual starter blasters are exactly half a period apart. */
        if (idle && ready>1 && ready==automatic)
        {
            u16 rank=1;
            for (u8 j=0;j<4;j++)
                if (j!=chosen && G.overdue[j])
                {
                    u16 phase=rof(mounted(j),G.gunCopy[j])*rank++/ready;
                    if (j) G.cooldown[j-1]=phase;
                    else G.fireT=phase;
                    G.overdue[j]=0;
                }
        }
        G.overdue[chosen]=0;
        fired=true;
    }
    G.firingCopy=G.gunCopy[0];
    if (fired) sfx_play(SFX_SHOOT);
    if (held && charge)
    {
        u16 units=elapsed+G.chargePhase;
        G.chargeT+=units/3;
        G.chargePhase=units%3;
        if (G.chargeT>300) G.chargeT=300;
    }
    else G.chargeT=G.chargePhase=0;
}

static s16 step_axis(s16 input, s16 *velocity, s16 *fraction, u16 frames)
{
    while (frames--)
    {
        s16 delta = input - *velocity;
        *velocity += delta / 4;
        if (delta > -4 && delta < 4) *velocity = input;
        *fraction += *velocity;
    }
    s16 step = *fraction / 256;
    *fraction -= step * 256;
    return step;
}

static bool unsupported(s16 x, s16 y)
{
    return tile_at(x,y)==255 && !tile_passable(x,y);
}

static bool player_space(s16 x, s16 y)
{
    s16 tile=tile_at(x,y);
    if (tile==254) return false; /* PC permanentCollisionMap railing */
    if (tile>=0) return tile==255 || tile_passable(x,y);
    if (!G.cleared || doorFrame<7) return false;
    if (y>=ROOM_OY+5*TILE && y<ROOM_OY+6*TILE)
        return !locks[x<ROOM_OX?3:1] && episode_room(G.roomX+(x<ROOM_OX ? -1 : 1),G.roomY)!=NULL;
    if (x>=ROOM_OX+7*TILE && x<ROOM_OX+8*TILE)
        return !locks[y<ROOM_OY?0:2] && episode_room(G.roomX,G.roomY+(y<ROOM_OY ? -1 : 1))!=NULL;
    return false;
}

static bool enter_passage(void)
{
    if (!G.cleared || doorFrame<7) return false;
    s8 dx = (G.px >= ROOM_OX+GRID_W*TILE+7) - (G.px <= ROOM_OX-8);
    s8 dy = (G.py >= ROOM_OY+GRID_H*TILE+7) - (G.py <= ROOM_OY-8);
    if (!dx && !dy) return false;
    if (locks[dx ? (dx>0?1:3) : (dy>0?2:0)]) return false;
    game_new_room(G.roomX+dx,G.roomY+dy,dx ? (dx>0 ? 3 : 1) : (dy>0 ? 0 : 2));
    return true;
}

void player_update(u16 keys,u16 frames,u16 elapsed)
{
    s16 dx = 0, dy = 0;
    if (keys & BUTTON_LEFT)
        dx -= 16;
    if (keys & BUTTON_RIGHT)
        dx += 16;
    if (keys & BUTTON_UP)
        dy -= 16;
    if (keys & BUTTON_DOWN)
        dy += 16;

    s16 speed = IS_PAL_SYSTEM ? (dx && dy ? 253 : 357) : (dx && dy ? 210 : 298);
    if (G.constrictT) { speed = speed*7/17; G.constrictT--; }
    s16 faceX = G.aimX - G.px, faceY = G.aimY - G.py;
    s16 nx = G.px + step_axis(dx*speed/16,&G.pvx,&G.subX,frames);
    s16 ny = G.py + step_axis(dy*speed/16,&G.pvy,&G.subY,frames);
    /* Check the leading edge on each axis. The trailing edge must
     * never block retreat, even if an obstacle appeared under it. */
    if (nx!=G.px)
    {
        s16 edge=nx+(nx>G.px ? 6 : -6);
        if (player_space(edge,G.py-6) && player_space(edge,G.py+6)) G.px=nx;
        else G.pvx=G.subX=0;
    }
    if (ny!=G.py)
    {
        s16 edge=ny+(ny>G.py ? 6 : -6);
        if (player_space(G.px-6,edge) && player_space(G.px+6,edge)) G.py=ny;
        else G.pvy=G.subY=0;
    }

    if (enter_passage()) return;
    /* As in noExistGreedy(.75), any supported corner saves the mech. */
    if (unsupported(G.px-4,G.py-4) && unsupported(G.px+4,G.py-4) &&
        unsupported(G.px-4,G.py+4) && unsupported(G.px+4,G.py+4))
    {
        G.falling = 1;
        G.strafe = G.aiming = false;
        G.beamOn = 0;
        beam_hide();
        sfx_play(SFX_PHURT);
        return;
    }

    /* Only B fixes the bearing. Aim stays live during fire and charge. */
    G.aiming=!G.strafe && !G.manualAim && player_target();
    if (!G.aiming)
    {
        if (!G.strafe && (dx || dy)) { faceX=dx; faceY=dy; }
        if (!faceX && !faceY) faceY=-16;
        G.aimX=G.px+faceX;
        G.aimY=G.py+faceY;
    }

    fire_mounts(keys & BUTTON_A,elapsed);
    revenge_tick();

}

/* Fall over one second before using the normal room respawn. */
void fall_tick(u16 frames)
{
    G.falling += frames;
    if (G.falling <= (IS_PAL_SYSTEM ? 50 : 60)) return;
    /* Keep the live tilemap, sprites and pickups. Validate the entry in
     * case the bridge or prop layout changed since entering the room. */
    place_player(G.entryX,G.entryY);
    G.pvx = G.pvy = G.subX = G.subY = 0;
    G.aimX = G.px;
    G.aimY = G.py-16;
    G.falling = G.chargeT = 0;
    G.shields = G.shieldsMax;
    if (G.invShield < 30) G.invShield = 30;
}

/* Template 15 is the authored RespawnPoint, including the starting
 * base and a mission 6 room without the usual map flag. */
static bool active_pad(const RoomDef *room)
{
    if (!room || G.explored[room_index(room->x,room->y)]!=2) return false;
    for (u16 i=0;i<room->ncontent;i++)
        if (room_content[room->coff+i].tpl==15) return true;
    return false;
}

static u8 travel_state(void)
{
    if (!active_pad(G.room)) return 0;
    if (!G.cleared || G.falling || G.died || G.missionT) return 1;
    if ((G.mapCX==G.roomX && G.mapCY==G.roomY) ||
        !active_pad(episode_room(G.mapCX,G.mapCY))) return 2;
    return 3;
}

void map_tick(u16 k,u16 prev)
{
    s8 dx = 0, dy = 0;
    if (k & BUTTON_LEFT)
        dx = -1;
    if (k & BUTTON_RIGHT)
        dx = 1;
    if (k & BUTTON_UP)
        dy = -1;
    if (k & BUTTON_DOWN)
        dy = 1;
    if ((dx || dy) &&
        !(prev & (BUTTON_LEFT | BUTTON_RIGHT | BUTTON_UP | BUTTON_DOWN)))
    {
        s8 nx = (s8)(G.mapCX + dx), ny = (s8)(G.mapCY + dy);
        if (nx >= -16 && nx <= 15 && ny >= -16 && ny <= 15)
        {
            G.mapCX = nx;
            G.mapCY = ny;
        }
    }
    if ((k & BUTTON_A) && !(prev & BUTTON_A) && travel_state()==3)
    {
        G.mapOpen=false;
        game_new_room(G.mapCX,G.mapCY,-1);
    }
}

/* returns true if the player died */
bool player_hit(s16 dmg, s16 ax, s16 ay)
{
    if (G.invShield)
        return false; /* AS3 _inShield = 300: invulnerable */
    /* AS3 handleHit episode calibration: damage TAKEN scales down
     * in the late episodes (ep8 x0.9, ep9 x0.8, ep10 x0.7,
     * ep11 x0.6 - factor (17-ep)/10) */
    if (G.episode >= 8 && G.episode <= 11)
        dmg = (s16)((s32)dmg * (17 - G.episode) / 10);
    /* The riot shield reduces hits within 45 degrees of the aim vector. Compare
     * the normalized dot product with 707/1000 and skip coincident positions. */
    if (G.shieldPct)
    {
        s16 fdx = G.aimX - G.px, fdy = G.aimY - G.py;
        s16 sdx = ax - G.px, sdy = ay - G.py;
        s16 flen = sqrt_i((s32)fdx * fdx + (s32)fdy * fdy);
        s16 slen = sqrt_i((s32)sdx * sdx + (s32)sdy * sdy);
        if (flen && slen)
        {
            s32 dot = (s32)fdx * sdx + (s32)fdy * sdy;
            if (dot > 0 && (s32)dot * 1000 > 707 * (s32)flen * (s32)slen)
                dmg = (s16)((s32)dmg * (100 - G.shieldPct) / 100);
        }
    }
    fx_spark(G.px,G.py,true);
    sfx_play(SFX_PHURT);
    G.shields -= dmg;
    if (G.shields < 0)
    {
        if (G.medkit)
        {
            /* AS3 hasMedKit(): death-save heal, medkit consumed */
            G.medkit = 0;
            G.shields = (s16)(G.shieldsMax / 2);
            sfx_play(SFX_PICK);
            return false;
        }
        G.shields = 0;
        G.died = true;
        G.beamOn = 0; /* AS3: beam removed when the player is removed */
        return true;
    }
    return false;
}

void player_give_xp(s16 xp)
{
    if (G.level >= 99) return;
    G.xp += xp;
    while (G.xp >= G.xpNext && G.level < 99)
    {
        G.xp -= G.xpNext;
        G.level++;
        G.shieldsMax += 10;
        G.shields = G.shieldsMax;
        sfx_play(SFX_LEVEL);
        s16 n = G.level + 1;
        G.xpNext = 500 * n * (n + 1);
    }
}

/* ---- HUD ----------------------------------------------------------------- */

static const char *const wname[10]={
    "BLASTER","GRENADE","SHOTGUN","LASER","PULSE GUN","DEVASTATOR",
    "BURST MISSILES","CLUSTER GRENADE","PULSE SHOTGUN","SHREDDER"
};

/* ---- shop ------------------------------------------------------------ */

static s16 shop_price(u8 i)
{
    if (i == 0)
        return 100;
    if (i == 1)
        return 300 + 100 * G.level;
    if (i == 3)
        return 250 + 150 * G.weaponLvl[gun_id(0)];
    if (i == 6)
        return 400; /* ItemShield % (AS3 priceHigh 2400, scaled) */
    if (i == 7)
        return 600; /* ItemRecharge (AS3 priceHigh 5760, scaled) */
    if (i == 8)
        return 500; /* ItemMedkit death-save */
    if (i == 9)
        return 300; /* ItemShootingBot (AS3 priceLow 250/High 5000) */
    if (i == 10)
        return 800; /* ItemMagnet (AS3 priceHigh 3000, scaled) */
    if (i == 11)
        return 1000; /* ItemShockwave (AS3 priceHigh 4000, scaled) */
    if (i == 12)
        return 400; /* ItemActiveShield (AS3 priceLow 600, scaled) */
    if (i == 13)
        return 300; /* ItemEMP (AS3 priceLow 300) */
    if (i == 14)
        return 500; /* ItemSonicPulse (calibrated) */
    if (i == 15)
        return 700; /* ItemKamikaziBot (calibrated) */
    if (i == 16)
        return 500; /* ItemMinelayer (AS3 priceHigh 3000, scaled) */
    if (i == 17)
        return 1000; /* ItemReboundBot (AS3 priceHigh 6000, scaled) */
    if (i == 18)
        return 500; /* ItemMagicFind (AS3 priceHigh 3200, scaled) */
    if (i >= 19)
    {
        u8 w = G.shopStock[i - 19];
        if (w == 0xFF)
            return 0;
        /* AS3 InventoryItem.value() = (inShop?7:1) * _value() with
         * _value() = 100*((playerMinLevel+1)*(1+0.5*plugins)): the
         * port scales the base to income (100*(wgate+2) ~ 1/7 of
         * 700*(minLevel+1)) and adds the plugin multiplier
         * (1 + n/2, n = properPluginCount = popcount(wplug)) */
        s16 p = (s16)(100 * ((s32)wgate[w] + 2));
        u8 n=plugin_count(G.wplug[w]);
        return (s16)(p + p * n / 2);
    }
    if (i == 4)
        return 800; /* ItemMoreGold (AS3 priceHigh 1600, scaled) */
    if (i == 5)
        return 400; /* ItemRevenge (AS3 priceHigh 640, scaled) */
    return 60;
}

static bool shop_locked(u8 i)
{
    if (i == 3 && G.weaponLvl[gun_id(0)] >= 2)
        return true; /* held weapon maxed */
    if (i == 4 && G.goldBonus >= 50)
        return true; /* gold bonus maxed (+50%) */
    if (i == 5 && G.revenge)
        return true; /* revenge already owned */
    if (i == 6 && G.shieldPct >= 60)
        return true; /* shield % capped */
    if (i == 7 && G.recharge)
        return true; /* recharge owned */
    if (i == 8 && G.medkit)
        return true; /* medkit owned */
    if (i == 9 && G.botOn)
        return true; /* companion already summoned */
    if (i == 10 && G.magOn)
        return true; /* magnet owned */
    if (i == 11 && G.shockOn)
        return true; /* shockwave owned */
    if (i == 12 && G.invOn)
        return true; /* invuln owned */
    if (i == 13 && G.empOn)
        return true; /* EMP owned */
    if (i == 14 && G.sonicOn)
        return true; /* sonic owned */
    if (i == 15 && G.kamOn)
        return true; /* kamikaze bot owned */
    if (i == 16 && G.mineOn)
        return true; /* minelayer owned */
    if (i == 17 && G.rebOn)
        return true; /* pulse droid owned */
    if (i == 18 && G.magicFind >= 40)
        return true; /* magic find maxed (+40%) */
    if (i >= 19)
    {
        u8 w = G.shopStock[i - 19];
        if (w == 0xFF || G.owned[w])
            return true; /* sold out or already owned */
    }
    return false;
}

static void shop_buy(u8 i)
{
    if (shop_locked(i)) return;
    s16 p = shop_price(i);
    if (G.cash < p)
        return;
    G.cash -= p;
    if (i == 0)
    {
        G.shields += 50;
        if (G.shields > G.shieldsMax)
            G.shields = G.shieldsMax;
    }
    else if (i == 1)
    {
        G.shieldsMax += 10;
        G.shields = G.shieldsMax;
    }
    else if (i == 3)
    {
        G.weaponLvl[gun_id(0)]++;
    }
    else if (i == 4)
    {
        G.goldBonus += 25;
    }
    else if (i == 5)
    {
        G.revenge = 1;
    }
    else if (i == 6)
    {
        G.shieldPct += 20;
        G.shieldsMax = (s16)(G.shieldsMax + G.shieldsMax * 20 / 100);
        G.shields = G.shieldsMax;
    }
    else if (i == 7)
    {
        G.recharge = 1;
    }
    else if (i == 8)
    {
        G.medkit = 1;
    }
    else if (i == 9)
    {
        G.botOn = 1; /* AS3 useOn: summon the companion */
        G.botX = G.px;
        G.botY = G.py;
    }
    else if (i == 10)
    {
        G.magOn = 1;
        G.magT = 0; /* fires on the next items_tick */
    }
    else if (i == 11)
    {
        G.shockOn = 1;
        G.shockT = 0;
    }
    else if (i == 12)
    {
        G.invOn = 1;
        G.invT = 0;
    }
    else if (i == 13)
    {
        G.empOn = 1;
        G.empT = 0;
    }
    else if (i == 14)
    {
        G.sonicOn = 1;
        G.sonicT = 0;
    }
    else if (i == 15)
    {
        G.kamOn = 1;
        G.kamT = 0;
    }
    else if (i == 16)
    {
        G.mineOn = 1;
        G.mineT = 0;
    }
    else if (i == 17)
    {
        G.rebOn = 1;
        G.rebT = 0;
    }
    else if (i == 18)
    {
        /* AS3 ItemMagicFind ("RARE WEAPON SENSOR", attributeLow 4
         * per copy, chanceMult 1 + sum/100): +4% per purchase,
         * capped +40 (AS3 stacks copies with diminishing returns;
         * the port keeps a single value - documented) */
        if (G.magicFind < 40)
            G.magicFind += 4;
    }
    else if (i >= 19)
    {
        /* AS3 doBuy: the pre-generated stock instance (rolled at
         * shop_roll, priced by its plugins) becomes owned - its
         * stats already live on the slot */
        u8 w=G.shopStock[i-19];
        G.owned[w]++;
        for (u8 m=0;m<3;m++)
            if (eligible(w) && G.mounts[m]==255)
            {
                G.mounts[m]=w;
                G.gunCopy[m+1]=0;
                G.cooldown[m]=G.overdue[m+1]=0;
                break;
            }
    }
    else
    {
        G.shields = G.shieldsMax;
    }
    save_game();
}

void shop_tick(u16 press)
{
    u8 i = G.shopSel;
    if (press & BUTTON_UP) i = i>=6 ? i-6 : (i<4 ? i+18 : i+12);
    if (press & BUTTON_DOWN) i = i<16 ? i+6 : i%6;
    if (press & BUTTON_LEFT) i = (i+21)%22;
    if (press & BUTTON_RIGHT) i = (i+1)%22;
    if (i!=G.shopSel) sfx_play(SFX_PICK);
    G.shopSel = i;
    if (press & BUTTON_B) G.shopOpen=0;
    else if (press & BUTTON_A) shop_buy(G.shopSel);
}

#include "menu_art.h"
#include "lettering.h"

/* Keep the frozen-screen UI compact to leave the SRAM window free. */
#pragma GCC push_options
#pragma GCC optimize ("Os")
/* Menus borrow the frozen room's tiles and pit palette, never sprite VRAM. */
static void ui_stamp(VDPPlane plane,u16 offset,u16 x,u16 y,u16 w,u16 h)
{
    VDP_fillTileMapRectInc(plane,TILE_ATTR_FULL(PAL3,0,0,0,TILE_USER_INDEX+offset),x,y,w,h);
}

static u8 shop_icon(u8 slot)
{
    if (slot<19) return slot;
    u8 w = G.shopStock[slot-19];
    return w<10 ? 19+w : 29;
}

/* Two tile rows, aligned to the title's baseline and centered between
 * the end of the title and the diagonal stripes on the right. */
static void header_cash(void)
{
    char amount[12];
    sprintf(amount,"%u",(u16)G.cash);
    u16 x = 27-(strlen(amount)+1)/2;
    ui_stamp(BG_B,UI_COIN,x,2,2,2);
    for (u16 i=0;amount[i];i++)
        ui_stamp(BG_B,UI_MONEY+(amount[i]-'0')*2,x+2+i,2,1,2);
}

void display_letters(void)
{
    VDP_loadFontData(display_font,96,DMA);
}

static void panel_label(const char *str,u16 x,u16 y)
{
    u16 top[40],bottom[40],n=0;
    while (*str && x+n<40)
    {
        u16 tile=TILE_FONT_INDEX+2*glyph_index[(u8)*str++-32];
        top[n]=TILE_ATTR_FULL(PAL1,1,0,0,tile);
        bottom[n]=top[n]+1;
        n++;
    }
    VDP_setTileMapDataRect(BG_A,top,x,y,n,1,n,CPU);
    VDP_setTileMapDataRect(BG_A,bottom,x,y+1,n,1,n,CPU);
}

static void mount_text(const char *text,u16 x,u16 y);

/* The shop and inventory both reserve UI_NODE for the compact font.
 * Show the actual saved roll, including both numeric percentages. */
/* The pause panel has 48 pixels between its dividers. Compose the
 * modifier list at pixel offsets to center both odd and even counts. */
static u32 bonusRows[6][80];
static u16 bonusTop;
static void stat_line(const char *text,u16 y)
{
    if (!G.shopOpen)
    {
        u16 x=(10-strlen(text))*4;
        while (*text)
        {
            const u32 *glyph=display_font+8*(*text++-32);
            for (u16 j=0;j<7;j++)
            {
                u16 py=bonusTop+y*8+j;
                u32 *dst=&bonusRows[py/8][(x/8)*8+py%8];
                u32 bits=glyph[j] & (j<5 ? 0xffffffffUL : 0xaaaaaaaaUL);
                if (x&4) { *dst|=bits>>16; dst[8]|=bits<<16; }
                else *dst=bits;
            }
            x+=8;
        }
        return;
    }
    u16 row[11],n=0;
    while (*text && n<11)
        row[n++]=TILE_ATTR_FULL(PAL3,1,0,0,TILE_USER_INDEX+UI_NODE+*text++-32);
    VDP_setTileMapDataRect(BG_A,row,32-(n+1)/2,y,n,1,n,CPU);
}

static void show_plugins(u8 w,u16 y)
{
    u8 mask=w<10 ? G.wplug[w] : 0;
    u16 n=mask ? plugin_count(mask) : 1;
    u16 step=n>3 ? 1 : 2;
    if (G.shopOpen)
    {
        VDP_fillTileMapRect(BG_A,0,27,y,11,5);
        y+=(4-(n-1)*step)/2;
    }
    else
    {
        memset(bonusRows,0,sizeof(bonusRows));
        bonusTop=20-(n-1)*step*4;
        y=0;
    }
    if (!mask && w<10) stat_line("NO MODS",y);
    char line[16];
    if (mask&1) { stat_line("PIERCE",y); y+=step; }
    if (mask&2) { sprintf(line,"RATE +%d%c",G.wrof[w],37); stat_line(line,y); y+=step; }
    if (mask&4) { stat_line("KNOCKBACK",y); y+=step; }
    if (mask&8) { stat_line("FREEZE",y); y+=step; }
    if (mask&16) { sprintf(line,"SPEED +%d%c",G.wspd[w],37); stat_line(line,y); }
    if (!G.shopOpen)
    {
        u16 tile=TILE_USER_INDEX+UI_ICON;
        VDP_loadTileData(&bonusRows[0][0],tile,60,DMA);
        VDP_fillTileMapRectInc(BG_A,TILE_ATTR_FULL(PAL1,1,0,0,tile),27,9,10,6);
    }
}

static void shop_panel(bool opening, u8 previous, bool paid)
{
    static const char *const title[] = {
        "SHIELD +50","MAX +10","FULL SHLD","WEAPON UP","GOLD +25%","REVENGE",
        "SHIELD 20%","RECHARGE","MEDKIT","SHOOT BOT","MAGNET","SHOCKWAVE",
        "INVULN","EMP","SONIC","KAMIKAZE","MINES","PULSE BOT","LUCK +4%"
    };
    static const char *const detail[] = {
        "REPAIR","CAPACITY","RESTORE","DAMAGE","CASH BONUS","DETONATOR",
        "CAPACITY","PASSIVE","DEATH SAVE","COMPANION","COLLECTOR","KNOCKBACK",
        "BARRIER","STUN","PULSE","DRONE","TRAPS","COMPANION","RARE LOOT"
    };
    u8 i = G.shopSel, icon = shop_icon(i);
    char buf[24];
    if (!opening)
    {
        VDP_fillTileMapRect(BG_A,0,2+previous%6*4,6+previous/6*4,3,3);
        VDP_fillTileMapRect(BG_A,0,27,5,11,13);
        VDP_fillTileMapRect(BG_A,0,27,19,11,2);
        if (paid) VDP_setTileMapDataRect(BG_B,ui_frame+2*40+23,23,2,10,2,40,CPU);
    }
    if (opening || paid) header_cash();
    if (opening) for (u8 n=0;n<22;n++)
        ui_stamp(BG_B,UI_ICON+9*shop_icon(n),2+n%6*4,6+n/6*4,3,3);
    ui_stamp(BG_A,UI_SELECT,2+i%6*4,6+i/6*4,3,3);
    ui_stamp(BG_B,UI_ICON+9*icon,31,7,3,3);
    if (i>=19 && icon!=29)
    {
        u8 w=icon-19;
        strcpy(buf,wname[w]);
        char *tail=buf;
        while (*tail && *tail!=' ') tail++;
        if (*tail) { *tail++=0; stat_line(tail,6); }
        stat_line(buf,5);
        sprintf(buf,"L%d",G.weaponLvl[w]+1);
        mount_text(buf,28,7);
        show_plugins(w,11);
    }
    else
    {
        const char *name=i<19 ? title[i] : "SOLD OUT";
        panel_label(name,32-strlen(name)/2,12);
        if (i<19) panel_label(detail[i],32-strlen(detail[i])/2,14);
    }
    s16 price = shop_price(i);
    if (icon!=29)
    {
        sprintf(buf,"%d",price);
        u16 left=32-(strlen(buf)+2)/2;
        ui_stamp(BG_A,UI_COIN,left,16,2,2);
        panel_label(buf,left+2,16);
    }
    const char *status = icon==29 ? "EMPTY" : shop_locked(i) ? "OWNED" :
                         G.cash<price ? "LOW CASH" : "BUY";
    panel_label(status,32-strlen(status)/2,19);
    if (!opening) return;
    panel_label("BUY",6,24);
    panel_label("LEAVE",19,24);
}

static u8 room_marker(s8 x,s8 y)
{
    return x==G.roomX && y==G.roomY ? 3 : G.explored[room_index(x,y)];
}

/* Keep the sector grid still until the cursor crosses its boundary.
 * Prepare a scroll in RAM so erased rooms, links and locks change together. */
static s8 mapLeft,mapTop;
static void map_grid(bool opening)
{
    static u16 grid[18][23];
    for (u16 j=0;j<18;j++)
        memcpy(grid[j],ui_frame+(5+j)*40+2,sizeof(grid[j]));
    u16 base=TILE_ATTR_FULL(PAL3,0,0,0,TILE_USER_INDEX);
    for (s8 j=0;j<9;j++)
        for (s8 i=0;i<8;i++)
        {
            s8 x=mapLeft+i,y=mapTop+j;
            const RoomDef *room=episode_room(x,y);
            if (!room) continue;
            u16 links=(j && episode_room(x,y-1) ? 1 : 0) |
                      (j<8 && episode_room(x,y+1) ? 2 : 0);
            u16 tile=base+UI_NODE+room_marker(x,y)*16+links*4;
            u8 lock=lock_type(room);
            grid[j*2][i*3]=lock ? base+UI_LOCK+lock-1 : tile;
            grid[j*2][i*3+1]=(room->flags&24) && G.explored[room_index(x,y)]!=2
                ? base+UI_GOAL : tile+1;
            grid[j*2+1][i*3]=tile+2;
            grid[j*2+1][i*3+1]=active_pad(room) ? base+UI_TELEPORT : tile+3;
            if (i<7 && episode_room(x+1,y)) grid[j*2][i*3+2]=base+UI_LINK;
        }
    VDP_setTileMapDataRect(BG_B,&grid[0][0],2,5,23,18,23,opening ? DMA : DMA_QUEUE);
}

static void map_cursor(s8 oldX,s8 oldY,bool opening)
{
    s8 left=mapLeft,top=mapTop;
    if (opening)
    {
        mapLeft=G.mapCX-4;
        mapTop=G.mapCY-4;
    }
    else
    {
        VDP_fillTileMapRect(BG_A,0,2+3*(oldX-left),5+2*(oldY-top),2,2);
        if (G.mapCX<left) mapLeft=G.mapCX;
        else if (G.mapCX>left+7) mapLeft=G.mapCX-7;
        if (G.mapCY<top) mapTop=G.mapCY;
        else if (G.mapCY>top+8) mapTop=G.mapCY-8;
    }
    if (opening || left!=mapLeft || top!=mapTop) map_grid(opening);
    static const char *const prompt[]={"NO PAD  ","LOCKED  ","PICK PAD","TELEPORT"};
    panel_label(prompt[travel_state()],6,24);
    ui_stamp(BG_A,UI_FOCUS,2+3*(G.mapCX-mapLeft),5+2*(G.mapCY-mapTop),2,2);
}

/* Reuse the frame's plain and ruled rows without changing other menus. */
static void sidebar_rule(u16 row,bool visible)
{
    VDP_setTileMapDataRect(BG_B,ui_frame+(visible?11:10)*40+27,27,row,11,1,40,CPU);
}

static void map_panel(bool fromPause)
{
    char buf[24];
    sprintf(buf,"ZONE %d",G.episode+1);
    panel_label(buf,27,2);
    /* The shop icons are unused while the map is open. */
    VDP_loadTileData(legend_tiles,TILE_USER_INDEX+UI_ICON,sizeof(legend_tiles)/32,DMA);
    sidebar_rule(11,false);
    sidebar_rule(18,false);
    sidebar_rule(16,true);
    map_cursor(0,0,true);
    static const char *const legend[]={"UNKNOWN","VISITED","CLEAR","YOU"};
    for (u8 i=0;i<4;i++)
    {
        ui_stamp(BG_B,UI_NODE+16*(3-i),27,6+i*2,2,2);
        panel_label(legend[3-i],30,6+i*2);
    }
    for (u8 t=0;t<3;t++)
    {
        ui_stamp(BG_B,UI_ICON+4+4*t,27+4*t,18,2,2);
        sprintf(buf,"%d",G.keyCount[t]);
        panel_label(buf,29+4*t,18);
    }
    if (quota())
        sprintf(buf,"%s %d/%d",G.episode==5?"PARTS":G.episode==6?"POWER":"BEACON",objective_count(),quota());
    else strcpy(buf,"OBJECTIVE");
    bool narrow=strlen(buf)>9;
    ui_stamp(BG_B,UI_ICON+(narrow?20:0),27,20,narrow?1:2,2);
    panel_label(buf,narrow?28:29,20);
    ui_stamp(BG_B,UI_ICON+16,27,14,2,2);
    panel_label("WARP PAD",30,14);
    panel_label(fromPause?"PAUSE":"RESUME",19,24);
    ui_stamp(BG_B,UI_START,26,24,4,2);
    panel_label("RESUME",31,24);
}

enum { SPARE_Y=19 };

/* The map node tiles are free during pause. Use a single 8px text
 * row in the center of each 24px icon, including the cursor. */
static void mount_text(const char *text,u16 x,u16 y)
{
    u16 row[10],n=0;
    while (*text && n<10)
        row[n++]=TILE_ATTR_FULL(PAL1,1,0,0,TILE_USER_INDEX+UI_NODE+*text++-32);
    VDP_setTileMapDataRect(BG_A,row,x,y+1,n,1,n,CPU);
}

/* Thirteen cells fit even CLUSTER GRENADE with a half-width space.
 * The first 19 shop icons are unused on both gear screens. */
static void loadout_slot(u8 i,u16 y)
{
    u8 w=mounted(i);
    ui_stamp(BG_B,UI_ICON+9*(w==255?29:19+w),5,y,3,3);
    const char *name=w==255 ? "EMPTY" : wname[w];
    u32 pixels[13*8]={0};
    u16 x=0;
    while (*name)
    {
        char c=*name++;
        if (c==' ') { x+=3; continue; }
        const u32 *glyph=display_font+8*(c-32);
        u32 *dst=pixels+(x/8)*8;
        u16 shift=(x%8)*4;
        for (u16 j=0;j<7;j++)
        {
            dst[j]|=glyph[j]>>shift;
            if (shift && x/8<12) dst[8+j]|=glyph[j]<<(32-shift);
        }
        x+=7;
    }
    u16 tile=TILE_USER_INDEX+UI_ICON+76+i*13;
    VDP_loadTileData(pixels,tile,13,DMA);
    VDP_fillTileMapRectInc(BG_A,TILE_ATTR_FULL(PAL1,1,0,0,tile),9,y+1,13,1);
    if (w<10) ui_stamp(BG_A,UI_SHOP+50+2*G.weaponLvl[gun_id(i)],22,y+1,2,1);
    else VDP_fillTileMapRect(BG_A,0,22,y+1,2,1);
}

static void loadout_cursor(u16 y,bool selected)
{
    mount_text(selected?"+":" ",2,y);
    if (selected) ui_stamp(BG_A,UI_SELECT,5,y,3,3);
    else VDP_fillTileMapRect(BG_A,0,5,y,3,3);
}

/* Ten normal spare cells plus up to three extra copies from Cheats. */
static void loadout_spares(bool opening)
{
    static u8 previous[13];
    u8 list[13],count=0;
    memset(list,255,sizeof(list));
    for (u8 w=0;w<10;w++)
    {
        if (!eligible(w)) continue;
        u8 owned=G.owned[w];
        for (u8 n=0;n<owned && count<13;n++)
            if (!equipped(w+10*n)) list[count++]=w+10*n;
    }
    for (u8 i=0;i<13;i++)
    {
        u8 id=list[i],w=id==255 ? 10 : id%10;
        if (!opening && previous[i]==id) continue;
        previous[i]=id;
        u16 x=3+2*i;
        if (i>=10 && w==10)
        {
            if (opening) continue;
            VDP_setTileMapDataRect(BG_B,ui_frame+40*SPARE_Y+x,x,SPARE_Y,2,2,40,CPU);
            if (x>=25) VDP_setTileMapDataRect(BG_B,pause_bottom+13+(x>26?1:0),
                x>26?27:26,SPARE_Y,x>26?2:1,2,13,CPU);
        }
        else ui_stamp(BG_B,UI_SHOP+4*w,x,SPARE_Y,2,2);
        if (w<10) ui_stamp(BG_A,UI_SHOP+44+2*G.weaponLvl[id],x,SPARE_Y+1,2,1);
        else VDP_fillTileMapRect(BG_A,0,x,SPARE_Y+1,2,1);
    }
}

/* Gear screens reuse the first shop icon cells for the direction buttons. */
static void direction_pair(u16 x,u16 y,bool horizontal)
{
    u16 index=UI_ICON+60+(horizontal ? 8 : 0);
    ui_stamp(BG_B,index,x,y,2,2);
    ui_stamp(BG_B,index+4,x+2,y,2,2);
}

static void loadout_help(void)
{
    VDP_setTileMapDataRect(BG_B,pause_bottom,26,18,13,6,13,CPU);
    sidebar_rule(11,false);
    sidebar_rule(8,true);
    sidebar_rule(14,true);
    direction_pair(27,6,false);
    panel_label("SELECT",31,6);
    direction_pair(27,16,true);
    panel_label("WEAPON",31,16);
    show_plugins(mounted(G.gearRow),9);
}

/* The source maps identify rooms by coordinates. Give each one a
 * permanent ship location, independent of pickups and surviving enemies. */
static const char *room_name(const RoomDef *r)
{
    static const char *const deck[]={
        "CARGO HOLD","COOLANT PUMPS","SERVICE DECK","RELAY STATION",
        "ENGINE ROOM","POWER CORE","CREW QUARTERS","AIR FILTRATION",
        "FUEL DEPOT","TRANSFER BAY","WASTE DISPOSAL","LOWER GANTRY"
    };
    if (r->flags&1) return G.episode ? "LANDING BAY" : "DOCKING BAY";
    if (r->flags&8) return G.episode==11 ? "RANCOR LAIR" : "COMMAND DECK";
    if (r->flags&16) return G.episode==5 ? "PARTS STORAGE" :
        G.episode==6 ? "GENERATOR ROOM" : "BEACON STATION";
    if (G.shopX>=0) return "SUPPLY DEPOT";
    if (r->flags&8192) return "HIDDEN VAULT";
    if (r->flags&4096) return "LIFT ACCESS";
    if (r->flags&128) return "ARMORY";
    if (r->flags&(2|512|1024)) return "SECURITY HUB";
    return deck[r->plan%12];
}

/* Button preferences live outside the campaign slot, after COPY_TAG.
 * Each row lists physical buttons for the logical A, B and C actions. */
#define SCHEME_OFFSET 32760
#define SCHEME_TAG 0xAB60
enum { FIRE_KEY, STRAFE_KEY, MAP_KEY };
static const u16 bindings[][3]={
    {BUTTON_A,BUTTON_B,BUTTON_C}, {BUTTON_A,BUTTON_C,BUTTON_B},
    {BUTTON_B,BUTTON_A,BUTTON_C}, {BUTTON_B,BUTTON_C,BUTTON_A},
    {BUTTON_C,BUTTON_A,BUTTON_B}, {BUTTON_C,BUTTON_B,BUTTON_A}
};
#define SCHEME_COUNT ((u16)(sizeof bindings / sizeof bindings[0]))
static u8 scheme;

void controls_load(void)
{
    u16 index=save_readWord(SCHEME_OFFSET)-SCHEME_TAG;
    scheme=index<SCHEME_COUNT ? index : 0;
}

u16 gameplay_keys(u16 raw)
{
    if (!scheme) return raw;
    const u16 *keys=bindings[scheme];
    u16 result=raw & ~(BUTTON_A|BUTTON_B|BUTTON_C);
    if (raw & keys[FIRE_KEY]) result|=BUTTON_A;
    if (raw & keys[STRAFE_KEY]) result|=BUTTON_B;
    if (raw & keys[MAP_KEY]) result|=BUTTON_C;
    return result;
}

static u16 key_icon(u16 action)
{
    u16 key=bindings[scheme][action];
    return key==BUTTON_A ? UI_BUY : key==BUTTON_B ? UI_BACK : UI_MAP_BUTTON;
}

static void loadout_panel(void)
{
    panel_label("INVENTORY",24,2);
    for (u8 i=0;i<4;i++)
    {
        char number[2]={'1'+i,0};
        mount_text(number,3,6+i*3);
        loadout_slot(i,6+i*3);
    }
    loadout_spares(true);
    char location[40];
    u16 room=1+(G.room-episodes[G.episode].rooms);
    sprintf(location,"ZONE %d-%02d / %s",G.episode+1,room,room_name(G.room));
    panel_label(location,(40-strlen(location))/2,21);
    loadout_cursor(6+G.gearRow*3,true);
    loadout_help();
    ui_stamp(BG_B,UI_START,2,24,4,2);
    panel_label("RESUME",7,24);
    ui_stamp(BG_B,key_icon(FIRE_KEY),15,24,2,2);
    panel_label(G.manualAim ? "AUTO AIM OFF" : "AUTO AIM ON ",18,24);
    ui_stamp(BG_B,key_icon(MAP_KEY),32,24,2,2);
    panel_label("MAP",35,24);
}

static void scheme_icons(void)
{
    char number[]="1/6";
    number[0]+=scheme;
    panel_label(number,22,6);
    for (u16 i=0;i<3;i++)
        ui_stamp(BG_B,key_icon(i),9,10+3*i,2,2);
}

void controls_step(u16 pressed)
{
    u16 direction=pressed & (BUTTON_LEFT|BUTTON_RIGHT);
    if (direction==BUTTON_LEFT)
        scheme=scheme ? scheme-1 : SCHEME_COUNT-1;
    else if (direction==BUTTON_RIGHT)
        scheme=(scheme+1)%SCHEME_COUNT;
    else return;
    save_writeWord(SCHEME_OFFSET,SCHEME_TAG+scheme);
    scheme_icons();
}

void draw_controls(void)
{
    VDP_loadFontData(panel_font,96,DMA);
    /* Tint only the slash in this screen's font. Both glyph shades
     * have bit 1 set, so the mask keeps transparent pixels clear. */
    u16 slash=2*glyph_index['/'-' '];
    u32 separator[16];
    for (u16 i=0;i<16;i++)
        separator[i]=((panel_font[slash*8+i]&0x22222222UL)>>1)*13;
    VDP_loadTileData(separator,TILE_FONT_INDEX+slash,2,DMA);
    PAL_setPalette(PAL3,ui_pal,DMA);
    VDP_loadTileData(ui_tiles,TILE_USER_INDEX,sizeof(ui_tiles)/32,DMA);
    VDP_clearPlane(BG_A,TRUE);
    VDP_setTileMapDataRect(BG_B,ui_frame,0,0,40,28,40,DMA);
    /* Continue the honeycomb across the shared frame's sidebar.
     * The last row includes the rounded corner of the footer. */
    VDP_setTileMapDataRect(BG_B,ui_frame+4*40+12,26,4,13,19,40,CPU);
    VDP_setTileMapDataRect(BG_B,pause_bottom+5*13,26,23,13,1,13,CPU);
    panel_label("CONTROLS",16,2);
    VDP_loadTileData(direction_tiles,TILE_USER_INDEX+UI_ICON+60,16,DMA);
    ui_stamp(BG_B,UI_ICON+68,12,6,2,2);
    panel_label("SCHEME",15,6);
    ui_stamp(BG_B,UI_ICON+72,26,6,2,2);
    scheme_icons();
    panel_label("FIRE / CHARGE",14,10);
    panel_label("HOLD STRAFE / SHOP",14,13);
    panel_label("SECTOR MAP",14,16);
    ui_stamp(BG_B,UI_START,8,19,4,2);
    panel_label("PAUSE / WEAPONS",14,19);
    ui_stamp(BG_B,UI_BACK,16,24,2,2);
    panel_label("BACK",19,24);
}

static void results_panel(void)
{
    char buf[24];
    const EpisodeDef *ep=&episodes[G.episode];
    u16 rooms=0,total=0;
    for (u16 i=0;i<ep->n;i++)
    {
        const RoomDef *r=&ep->rooms[i];
        if (episode_room(r->x,r->y)!=r) continue;
        total++;
        if (G.explored[room_index(r->x,r->y)]==2) rooms++;
    }
    load_art(result_tiles,result_tiles_count);
    VDP_setTileMapDataRect(BG_B,result_map,0,0,40,28,40,DMA);
    sprintf(buf,"%d/%d",rooms,total);
    panel_label(buf,9-(strlen(buf)+1)/2,19);
    sprintf(buf,"%d",G.level);
    panel_label(buf,20-(strlen(buf)+1)/2,19);
    sprintf(buf,"$ %u",(u16)G.cash);
    panel_label(buf,31-strlen(buf)/2,19);
    sprintf(buf,"NEXT ZONE %d",G.episode+2);
    panel_label(buf,17,24);
}

static void gear_tiles(void)
{
    VDP_loadTileData(ui_tiles,TILE_USER_INDEX,UI_SHOP,DMA);
    VDP_loadTileData(display_font,TILE_USER_INDEX+UI_NODE,64,DMA);
    VDP_loadTileData(direction_tiles,TILE_USER_INDEX+UI_ICON+60,16,DMA);
    VDP_loadTileData(rack_tiles,TILE_USER_INDEX+UI_SHOP,sizeof(rack_tiles)/32,DMA);
}

/* Keep Mission selected on entry. Down wraps to the first mount. */
static void custom_cursor(bool selected)
{
    if (G.gearRow<4) loadout_cursor(5+G.gearRow*3,selected);
    else panel_label(selected?"+":" ",3,17+2*(G.gearRow-4));
}

static u8 minimum_rank(void)
{
    u8 gate=0;
    for (u8 i=0;i<4;i++)
    {
        u8 w=mounted(i);
        if (w<10 && wgate[w]>gate) gate=wgate[w];
    }
    return gate;
}

void custom_panel(bool opening,bool confirm)
{
    char text[20];
    if (opening)
    {
        memset(&G,0,sizeof(G));
        /* All four selectors cycle through the complete catalogue. */
        memset(G.owned,4,sizeof(G.owned));
        for (u8 i=0;i<4;i++) G.gunCopy[i]=i;
        G.level=99;
        G.mounts[1]=G.mounts[2]=255;
        G.gearRow=6;
        startRank=0;
        G.recapture=true;
        startMission=0;
        VDP_loadFontData(panel_font,96,DMA);
        PAL_setPalette(PAL3,ui_pal,DMA);
        gear_tiles();
        VDP_clearPlane(BG_A,TRUE);
        VDP_setTileMapDataRect(BG_B,ui_frame,0,0,40,28,40,DMA);
        VDP_setTileMapDataRect(BG_B,pause_bottom,26,18,13,6,13,CPU);
        panel_label("CHEATS MENU",4,2);
        panel_label("INVENTORY",24,2);
        /* Two rows on each side of the divider at pixel 95. */
        direction_pair(27,6,false);
        panel_label("SELECT",31,6);
        direction_pair(27,9,true);
        panel_label("CHANGE",31,9);
        ui_stamp(BG_B,UI_BUY,28,13,2,2);
        panel_label("LEVEL",31,13);
        ui_stamp(BG_B,UI_BACK,28,16,2,2);
        panel_label("BACK",31,16);
        ui_stamp(BG_B,UI_START,3,24,4,2);
    }
    for (u8 i=0;i<4;i++) loadout_slot(i,5+i*3);
    panel_label("PLAYER LV",5,17);
    u8 gate=minimum_rank();
    sprintf(text,"%2d",startRank>gate ? startRank : gate);
    panel_label(text,22,17);
    panel_label("RECAPTURE",5,19);
    panel_label(G.recapture?" ON":"OFF",21,19);
    panel_label("MISSION",5,21);
    sprintf(text,"%2d",startMission+1);
    panel_label(text,22,21);
    custom_cursor(true);
    panel_label(confirm?"REPLACE SAVE?       B CANCEL":"BEGIN NEW GAME              ",8,24);
}

bool custom_step(u16 pressed)
{
    if (pressed&BUTTON_START)
    {
        for (u8 i=0;i<4;i++)
        {
            startGun[i]=mounted(i);
            if (startGun[i]<10) startLevel[i]=G.weaponLvl[gun_id(i)];
        }
        startRecapture=G.recapture;
        customStart=true;
        return true;
    }
    custom_cursor(false);
    if (pressed&BUTTON_UP) G.gearRow=(G.gearRow+6)%7;
    else if (pressed&BUTTON_DOWN) G.gearRow=(G.gearRow+1)%7;
    else if (G.gearRow==4 && (pressed&(BUTTON_LEFT|BUTTON_RIGHT|BUTTON_A)))
    {
        u8 min=minimum_rank(), rank=startRank>min ? startRank : min;
        if (pressed&BUTTON_LEFT) startRank=rank==min ? 99 : rank-1;
        else if (pressed&BUTTON_A) startRank=rank>89 ? 99 : rank+10;
        else startRank=rank==99 ? min : rank+1;
    }
    else if (G.gearRow>=5 && (pressed&(BUTTON_LEFT|BUTTON_RIGHT)))
    {
        bool left=pressed&BUTTON_LEFT;
        if (G.gearRow==5) G.recapture=!G.recapture;
        else startMission=(startMission+(left?11:1))%12;
    }
    else if (G.gearRow<4 && (pressed&BUTTON_A))
    {
        u8 id=gun_id(G.gearRow);
        if (id<40) G.weaponLvl[id]=(G.weaponLvl[id]+1)%3;
    }
    else if (G.gearRow<4) edit_gear(pressed,false);
    return false;
}

void draw_inventory(bool opening, bool paused, bool mapFromPause)
{
    static s16 cash;
    static s8 x,y;
    static u8 selection, lastRow, lastGun;
    static bool lastAim;
    if (opening)
    {
        VDP_loadFontData(panel_font,96,DMA);
        PAL_setPalette(PAL3,ui_pal,DMA);
        if (G.missionT) { results_panel(); return; }
        if (paused)
        {
            /* Reuse the shop and map title VRAM while the loadout is open. */
            gear_tiles();
            VDP_loadTileData(ui_tiles+8*UI_PAUSE,TILE_USER_INDEX+UI_PAUSE,sizeof(ui_tiles)/32-UI_PAUSE,DMA);
        }
        else VDP_loadTileData(ui_tiles,TILE_USER_INDEX,sizeof(ui_tiles)/32,DMA);
    }
    else if (G.missionT)
    {
        static const u16 glow[]={0x4ce,0x6ee,0x8ee,0xaee,0xeee,0xaee,0x8ee,0x6ee};
        PAL_setColor(62,glow[(G.missionT>>2)&7]);
        return;
    }
    else if (paused)
    {
        /* The frozen inventory uses the same planes throughout. Change
         * only the cursor, the edited item or the relevant help text. */
        u8 current=gun_id(G.gearRow);
        if (lastRow!=G.gearRow)
        {
            loadout_cursor(6+lastRow*3,false);
            loadout_cursor(6+G.gearRow*3,true);
        }
        else if (lastGun!=current)
        {
            loadout_slot(G.gearRow,6+G.gearRow*3);
            loadout_spares(false);
        }
        if (lastRow!=G.gearRow || lastGun!=current) show_plugins(mounted(G.gearRow),9);
        if (lastAim!=G.manualAim)
            panel_label(G.manualAim ? "AUTO AIM OFF" : "AUTO AIM ON ",18,24);
        lastAim=G.manualAim;
        lastRow=G.gearRow;
        lastGun=current;
        return;
    }
    else if (!G.mapOpen)
    {
        if (selection!=G.shopSel || cash!=G.cash)
            shop_panel(false,selection,cash!=G.cash);
        selection=G.shopSel;
        cash=G.cash;
        return;
    }
    else
    {
        if (x!=G.mapCX || y!=G.mapCY) map_cursor(x,y,false);
        x=G.mapCX;
        y=G.mapCY;
        return;
    }
    selection=G.shopSel;
    cash=G.cash;
    x=G.mapCX;
    y=G.mapCY;
    VDP_clearPlane(BG_A,TRUE);
    VDP_setTileMapDataRect(BG_B,ui_frame,0,0,40,28,40,DMA);
    ui_stamp(BG_B,paused ? UI_PAUSE : G.mapOpen ? UI_MAP : UI_SHOP,3,2,paused ? 16 : 18,2);
    if (paused)
    {
        lastAim=G.manualAim;
        lastRow=G.gearRow;
        lastGun=gun_id(lastRow);
        loadout_panel();
        return;
    }
    ui_stamp(BG_B,key_icon(FIRE_KEY),3,24,2,2);
    ui_stamp(BG_B,key_icon(G.mapOpen ? MAP_KEY : STRAFE_KEY),16,24,2,2);
    if (G.mapOpen) map_panel(mapFromPause);
    else
    {
        VDP_loadTileData(display_font,TILE_USER_INDEX+UI_NODE,64,DMA);
        shop_panel(true,0,false);
    }
}

#pragma GCC pop_options

/* Keep idle companions spaced around the mech, with a 64-update orbit. */
static void hover_bot(s16 *x,s16 *y,u8 offset)
{
    static const s8 circle[32]={0,5,9,13,17,20,22,24,24,24,22,20,17,13,9,5,
                               0,-5,-9,-13,-17,-20,-22,-24,-24,-24,-22,-20,-17,-13,-9,-5};
    u8 phase=(G.tick>>1)+offset;
    *x=G.px+circle[phase&31];
    *y=G.py+circle[(phase+8)&31]*3/4;
}

void bot_tick(void)
{
    if (!G.botOn)
    {
        if (G.botspr)
        {
            SPR_releaseSprite(G.botspr);
            G.botspr = NULL;
        }
        return;
    }
    if (!G.botspr)
        G.botspr = room_sprite(&spr_bot, G.px - 8, G.py - 8,
                                 TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
    hover_bot(&G.botX,&G.botY,0);
    room_position(G.botspr, G.botX - 8, G.botY - 8);
    if (G.botFireT)
        G.botFireT--;
    s16 ax, ay;
    if (!G.botFireT && enemy_nearest(G.px, G.py, &ax, &ay))
    {
        s16 dx = ax - G.botX, dy = ay - G.botY;
        if (!dx && !dy)
            dx = 16;
        s16 len = sqrt_i((s32)dx * dx + (s32)dy * dy);
        if (!len)
            len = 1;
        bullet_spawn(1, G.botX, G.botY, dx * 96 / len, dy * 96 / len,
                     (s16)(4 + (G.level * 5) / 100));
        G.botFireT = 10; /* AS3 ticks % 10 */
        G.botShots++;
    }
}

/* AS3 ItemActive items: rechargeTime = attribute*100 ticks and a
 * HUD-icon click fires them. The port has no HUD click UI, so an
 * owned active fires AUTOMATICALLY when its cooldown expires
 * (documented deviation); cooldowns stay AS3's 6000 ticks.
 * Magnet: extended pickup range (pickups_update); shockwave:
 * 15 dmg to enemies within ~61 port px (AS3 200 orig px). */
void items_tick(void)
{
    if (G.lgShieldCD)
        G.lgShieldCD--; /* AS3 lastShieldLargeDrop: 1000-tick global
                         * cooldown between large-shield drops */
    if (G.magOn)
    {
        if (G.magT)
            G.magT--;
        else
        {
            G.magnetT = 90;
            G.magT = 6000;
            sfx_play(SFX_PICK); /* shockwave stand-in */
        }
    }
    if (G.shockOn)
    {
        if (G.shockT)
            G.shockT--;
        else
        {
            for (u8 i = 0; i < MAX_ENEMIES; i++)
            {
                Enemy *e = &G.enemies[i];
                if (!e->active || e->cls == E_VENT)
                    continue;
                s16 dx = e->x - G.px * 16, dy = e->y - G.py * 16;
                if ((s32)dx * dx + (s32)dy * dy <
                        (s32)(64 * 16) * (64 * 16))
                    enemy_damage(e, 15);
            }
            /* AS3 FloorProp.hitByShockwave: every prop in radius is
             * thrown (impulse *0.75); port idiom 0.75 px/tick away
             * from the player */
            for (u16 c = 0; c < GRID_W * GRID_H; c++)
            {
                if (!G.propFrm[c] || G.propHold[c] || G.propThrow[c] ||
                    G.propFly[c])
                    continue;
                s16 cx = ROOM_OX + (c % GRID_W) * 16 + 8;
                s16 cy = ROOM_OY + (c / GRID_W) * 16 + 8;
                s16 dx = cx - G.px, dy = cy - G.py;
                if (dx * dx + dy * dy >= 64 * 64)
                    continue;
                s16 l = sqrt_i((s32)dx * dx + (s32)dy * dy);
                if (!l)
                    l = 1;
                G.flowDirty=true;
                prop_throw_start(c);
                G.propPx[c] = cx * 16;
                G.propPy[c] = cy * 16;
                G.propVx[c] = (s16)((s32)dx * 12 / l);
                G.propVy[c] = (s16)((s32)dy * 12 / l);
            }
            sfx_play(SFX_BOOM);
            G.shockT = 6000;
        }
    }
    if (G.invOn)
    {
        if (G.invT)
            G.invT--;
        else
        {
            G.invShield = 300; /* AS3 _inShield = 300 */
            G.invT = 6000;
        }
    }
    if (G.invShield)
        G.invShield--;
    if (G.empOn)
    {
        if (G.empT)
            G.empT--;
        else
        {
            for (u8 i = 0; i < MAX_ENEMIES; i++)
                if (G.enemies[i].active &&
                    G.enemies[i].cls != E_VENT &&
                    !enemy_organic(G.enemies[i].cls))
                    G.enemies[i].stunT = 300; /* AS3 stun() */
            fx_spark(G.px,G.py,true);
            sfx_play(SFX_BOOM);
            G.empT = 6000;
        }
    }
    if (G.sonicOn)
    {
        if (G.sonicT)
            G.sonicT--;
        else
        {
            for (u8 i = 0; i < MAX_ENEMIES; i++)
            {
                Enemy *e = &G.enemies[i];
                if (!e->active || e->cls == E_VENT ||
                    !enemy_organic(e->cls))
                    continue; /* Vent: not an EnemyBase in AS3 */
                s16 dx = e->x - G.px * 16, dy = e->y - G.py * 16;
                if ((s32)dx * dx + (s32)dy * dy <
                        (s32)(64 * 16) * (64 * 16))
                    e->stunT = 300; /* AS3 200 orig px ~ 61 port px */
            }
            sfx_play(SFX_BOOM);
            G.sonicT = 6000;
        }
    }
    if (G.mineOn)
    {
        if (G.mineT)
            G.mineT--;
        else
        {
            mine_spawn(G.px, G.py); /* pickup spawners take px args */
            G.mineT = 6000;
        }
    }
    if (G.kamOn)
    {
        if (G.kamT)
            G.kamT--;
        else if (!G.kamLive)
        {
            G.kamLive = 1;
            G.kx = G.px;
            G.ky = G.py - 16;
            G.kvx = G.kvy = 0;
            G.kamT = 6000; /* AS3 rechargeTime = attribute*100 */
        }
    }
    if (G.kamLive)
    {
        if (!G.kbotspr)
            G.kbotspr = room_sprite(&spr_kamibot, G.kx - 8, G.ky - 8,
                                      TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        s16 ax, ay;
        /* the kamikaze dives at ITS OWN nearest enemy (AS3
         * FlyingBotBase target), not the player's */
        if (enemy_nearest(G.kx, G.ky, &ax, &ay))
        {
            /* enemy_nearest returns PIXELS; kx/ky are pixels; the
             * velocity math works in 1/16 px (AS3 orig-px * 16) */
            s16 dx = (s16)((ax - G.kx) * 16);
            s16 dy = (s16)((ay - G.ky) * 16);
            s16 len = sqrt_i((s32)dx * dx + (s32)dy * dy);
            if (len)
            {
                G.kvx += dx * 4 / len; /* AS3 dx += vec/5 */
                G.kvy += dy * 4 / len;
                if (G.kvx > 48)
                    G.kvx = 48;
                if (G.kvx < -48)
                    G.kvx = -48;
                if (G.kvy > 48)
                    G.kvy = 48;
                if (G.kvy < -48)
                    G.kvy = -48;
            }
            if (len < 3 * 16)
            {
                /* AS3 contact: doSplashDamage(100) + remove */
                for (u8 i = 0; i < MAX_ENEMIES; i++)
                {
                    Enemy *e = &G.enemies[i];
                    if (!e->active)
                        continue;
                    s16 ex = e->x - G.kx * 16, ey = e->y - G.ky * 16;
                    if ((s32)ex * ex + (s32)ey * ey <
                            (s32)(32 * 16) * (32 * 16))
                        enemy_damage(e, 100);
                }
                fx_burst(G.kx,G.ky);
                G.kamLive = 0;
            }
        }
        else
        {
            hover_bot(&G.kx,&G.ky,11);
            G.kvx = G.kvy = 0;
        }
        if (G.kamLive)
        {
            G.kx = (s16)(G.kx + G.kvx / 16);
            G.ky = (s16)(G.ky + G.kvy / 16);
            room_position(G.kbotspr, G.kx - 8, G.ky - 8);
        }
    }
    if (!G.kamLive && G.kbotspr)
    {
        SPR_releaseSprite(G.kbotspr);
        G.kbotspr = NULL;
    }
    /* The rebound bot waits for its cooldown before returning to play. */
    if (G.rebOn)
    {
        if (G.rebT)
            G.rebT--;
        else if (!G.rebLive)
        {
            G.rebLive = 1;
            G.rebx = G.px;
            G.reby = G.py - 16;
            G.rvx = G.rvy = 0;
            G.rebTi = 0xFF;
            G.rebChg = 100; /* AS3 charge starts at 1 */
            G.rebT = 6000; /* AS3 attributeCost 60 * 100 */
        }
    }
    if (G.rebLive)
    {
        if (!G.rebspr)
            G.rebspr = room_sprite(&spr_rebdroid, G.rebx - 8, G.reby - 8,
                                     TILE_ATTR(PAL0, TRUE, FALSE, FALSE));
        if (G.rebChg < 100)
            G.rebChg++; /* AS3 charge += 0.01 per tick */
        u8 ti = 0xFF;
        s16 thp = 0;
        for (u8 i = 0; i < MAX_ENEMIES; i++)
        {
            Enemy *e = &G.enemies[i];
            if (!e->active || i == G.rebTi || !enemy_organic(e->cls) ||
                e->stunT || e->cls == E_VENT)
                continue;
            /* same targetability exclusions as enemy_nearest */
            if ((e->cls == E_GOOTURRET || e->cls == E_GOOTURRETSPAWN) &&
                (e->vx < 50 || e->vx > 200))
                continue;
            if (e->cls == E_FLOORGUN && e->vx < 50)
                continue;
            if (e->hp > thp)
            {
                thp = e->hp;
                ti = i;
            }
        }
        if (ti != 0xFF)
        {
            G.rebTi = ti;
            Enemy *e = &G.enemies[ti];
            /* enemy position is 1/16 px; rebx/reby are px */
            s16 dx = (s16)((e->x / 16 - G.rebx) * 16);
            s16 dy = (s16)((e->y / 16 - G.reby) * 16);
            s16 len = sqrt_i((s32)dx * dx + (s32)dy * dy);
            if (len)
            {
                /* AS3 dx += vec/10 (weaker than kamikaze's /5) */
                G.rvx += dx * 2 / len;
                G.rvy += dy * 2 / len;
                if (G.rvx > 16)
                    G.rvx = 16;
                if (G.rvx < -16)
                    G.rvx = -16;
                if (G.rvy > 16)
                    G.rvy = 16;
                if (G.rvy < -16)
                    G.rvy = -16;
            }
            if (len < 15 * 16 && G.rebChg >= 100)
            {
                /* AS3 pulse: stun organic enemies within 70 orig px
                 * (~21 port px); charge = 0 */
                for (u8 i = 0; i < MAX_ENEMIES; i++)
                {
                    Enemy *e2 = &G.enemies[i];
                    if (!e2->active || e2->cls == E_VENT ||
                        !enemy_organic(e2->cls))
                        continue; /* Vent: not an EnemyBase in AS3 */
                    s16 ex = e2->x - G.rebx * 16;
                    s16 ey = e2->y - G.reby * 16;
                    if ((s32)ex * ex + (s32)ey * ey <
                            (s32)(21 * 16) * (21 * 16))
                        e2->stunT = 300; /* AS3 EnemyBase.stun() */
                }
                fx_spark(G.rebx,G.reby,true);
                sfx_play(SFX_BOOM);
                G.rebChg = 0;
            }
        }
        else
        {
            hover_bot(&G.rebx,&G.reby,21);
            G.rvx = G.rvy = 0;
        }
        if (G.rebLive)
        {
            /* AS3 friction dx *= 0.96, then integrate */
            G.rvx -= G.rvx / 25;
            G.rvy -= G.rvy / 25;
            G.rebx = (s16)(G.rebx + G.rvx / 16);
            G.reby = (s16)(G.reby + G.rvy / 16);
            room_position(G.rebspr, G.rebx - 8, G.reby - 8);
        }
    }
    if (!G.rebLive && G.rebspr)
    {
        SPR_releaseSprite(G.rebspr);
        G.rebspr = NULL;
    }
    if (G.magnetT)
        G.magnetT--;
}

void mission_advance(void)
{
    G.missionT = 0;
    reset_history();
    for (u8 i=0;i<32;i++) { opened[i]=0; save_writeByte(32712+i,0); }
    G.keys = 0;
    memset(G.keyCount,0,3);
    G.episode++;
    G.enraged = 0; /* new level: bugs calm again */
    for (u16 i = 0; i < 32 * 32; i++)
        G.explored[i] = 0; /* per-episode explored map */
    G.lvlReinforced = 0; /* commander call: once per level */
    const RoomDef *st = episode_start_room(G.episode);
    if (st)
        game_new_room(st->x, st->y, -1);
}
