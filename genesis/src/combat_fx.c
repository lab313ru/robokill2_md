#include "shared_tiles.h"
#include "combat_fx.h"
#include "bullets.h"
#include "game.h"
#include "res_game.h"
#include "sfx.h"

typedef struct
{
    Sprite *spr;
    u8 frame, remaining;
} Effect;

/* Reserve slots for explosions and the player even during volleys.
 * Effects never take the last sprite budget away from live projectiles. */
static Effect fx[9];
/* A single optional casing, with two diminishing bounces. */
static Sprite *brass;
static s16 brassX,brassY,brassDX,brassDY;
static u8 brassAge;
static u8 shake;
static s16 cameraX;
static bool checkedSpace, enoughSpace;
static bool effect_space(void)
{
    /* VRAM_getFree traverses the allocation map. Leave a reserve for
     * several simultaneous flashes and check it once per frame. */
    if (!checkedSpace)
    {
        enoughSpace=SPR_getFreeVRAM()>=112;
        checkedSpace=true;
    }
    return enoughSpace;
}

static void retire(Effect *e)
{
    if (e->spr) SPR_releaseSprite(e->spr);
    e->spr = NULL;
    e->remaining=0;
}

static void flash_frame(Sprite *spr)
{
    spr->attribut=TILE_ATTR_FULL(PAL0,TRUE,FALSE,FALSE,flashTiles[spr->frameInd]);
}

static bool spawn(u8 first, u8 end, const SpriteDefinition *art, s16 x, s16 y,
                  u8 start, u8 count)
{
    Effect *e = &fx[first];
    for (u8 i = first; i < end; i++)
    {
        if (!fx[i].remaining && fx[i].spr && fx[i].spr->definition==art)
        { e=&fx[i]; break; }
        if (!fx[i].spr) { e = &fx[i]; break; }
        if (fx[i].remaining < e->remaining) e = &fx[i];
    }
    if (e->spr && e->spr->definition==art)
    {
        if (!e->remaining)
        {
            if (SPR_getUsedVDPSprite()+simpleShots>=PLAY_SPRITES-3) return false;
            SPR_setVisibility(e->spr,VISIBLE);
        }
        room_position(e->spr,x,y);
    }
    else
    {
        retire(e);
        bool cached=sharedReady && art==&spr_flash;
        if (SPR_getUsedVDPSprite()+simpleShots>=PLAY_SPRITES-4 || (!cached && !effect_space())) return false;
        e->spr=SPR_addSpriteEx(art,x+PLAY_SHIFT,y,TILE_ATTR(PAL0,TRUE,FALSE,FALSE),
            SPR_FLAG_INSERT_HEAD|(cached ? 0 : SPR_FLAG_AUTO_VRAM_ALLOC|SPR_FLAG_AUTO_TILE_UPLOAD));
        if (!e->spr) return false;
        if (cached) SPR_setFrameChangeCallback(e->spr,flash_frame);
        SPR_setDepth(e->spr,-3);
    }
    e->frame = start;
    e->remaining = count;
    sprite_frame(e->spr, start);
    return true;
}

/* H32 gameplay crops 24 px from the left. Populate every row before
 * enabling tile scrolling, including on resume from a 320 px menu. */
static void scroll_rows(s16 offset,TransferMethod method)
{
    static s16 rows[28];
    rows[0]=rows[1]=PLAY_SHIFT;
    for (u16 i=2;i<28;i++) rows[i]=PLAY_SHIFT+offset;
    VDP_setHorizontalScrollTile(BG_A,0,rows,28,method);
    VDP_setHorizontalScrollTile(BG_B,0,rows,28,method);
}

void fx_stop_shake(void)
{
    shake=0;
    cameraX=0;
    if (VDP_getScreenWidth()==256)
    {
        scroll_rows(0,DMA);
        VDP_setScrollingMode(HSCROLL_TILE,VSCROLL_PLANE);
    }
    else
    {
        VDP_setScrollingMode(HSCROLL_PLANE,VSCROLL_PLANE);
        VDP_setHorizontalScroll(BG_A,0);
        VDP_setHorizontalScroll(BG_B,0);
    }
}

/* Called after both sprite lists are ready, before their queued VBlank DMA.
 * A short impulse followed by a quiet interval keeps chain blasts readable. */
void fx_camera(void)
{
    s16 offset=shake>60 ? 1 : 0;
    if (offset!=cameraX)
    {
        scroll_rows(offset,DMA_QUEUE);
        cameraX=offset;
    }
    if (!offset) return;
    u16 i=0;
    do
    {
        vdpSpriteCache[i].x+=offset;
        i=vdpSpriteCache[i].link;
    } while (i && i<PLAY_SPRITES);
}

void fx_reset(void)
{
    for (u8 i = 0; i < 9; i++) retire(&fx[i]);
    if (brass) { SPR_releaseSprite(brass); brass=NULL; }
    fx_stop_shake();
}

void fx_tick(u16 elapsed)
{
    checkedSpace=false;
    shake=shake>elapsed ? shake-elapsed : 0;
    if (brass)
    {
        static const u8 arc[]={0,3,5,6,6,5,3,0,2,3,2,0,1,0};
        if (++brassAge>=sizeof(arc))
        {
            SPR_releaseSprite(brass);
            brass=NULL;
        }
        else
        {
            s16 drift=brassAge<8 ? brassAge : 8+(brassAge-8)/2;
            room_position(brass,brassX+brassDX*drift/10,
                            brassY+brassDY*drift/10-arc[brassAge]);
            sprite_frame(brass,(brassAge>>1)&3);
        }
    }
    for (u8 i = 0; i < 9; i++)
    {
        Effect *e = &fx[i];
        if (!e->spr || !e->remaining) continue;
        if (--e->remaining) sprite_frame(e->spr, ++e->frame);
        /* Reuse impact sprites through a sustained burst, but give
         * their slots back when enemy rounds approach the SAT limit. */
        else if ((i>=6 || e->spr->definition==&spr_spark) &&
                 SPR_getUsedVDPSprite()+simpleShots<PLAY_SPRITES-8)
            SPR_setVisibility(e->spr,HIDDEN);
        else retire(e);
    }
}

void fx_explosion(s16 x, s16 y)
{
    spawn(0, 3, &spr_burst, x-16, y-16, (G.tick & 1) ? 15 : 0, 12);
    if (!shake) shake=70; /* 10/300 s of movement, 60/300 s settling */
}

void fx_burst(s16 x, s16 y)
{
    fx_explosion(x,y);
    sfx_play(SFX_BOOM);
}

void fx_blood(s16 x,s16 y)
{
    /* Share spark slots so a burst cannot crowd out live bullets. */
    spawn(3,6,&spr_drops,x-12,y-12,0,10);
}

void fx_spark(s16 x, s16 y, bool shield)
{
    spawn(3, 6, &spr_spark, x-8, y-8, shield ? 5 : 0, 5);
}

/* A line is symmetric under reversal. Quantize its minor-axis slope
 * in eighths so a 16px beam segment misses the ray by at most half a pixel. */
u8 laser_pose(s16 x,s16 y)
{
    s16 ax=abs(x),ay=abs(y);
    if (!ax && !ay) return 8;
    s16 major=ax>=ay ? ax : ay;
    s16 minor=ax>=ay ? ay : ax;
    s16 slope=(minor*8+major/2)/major;
    return (ax>=ay ? 8 : 25)+((x<0)!=(y<0) ? -slope : slope);
}

u8 facing8(s16 x, s16 y)
{
    s16 ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (ay * 5 < ax * 2) return x > 0 ? 2 : 6;
    if (ax * 5 < ay * 2) return y > 0 ? 4 : 0;
    if (x > 0) return y > 0 ? 3 : 1;
    return y > 0 ? 5 : 7;
}

void fx_muzzle(s16 x, s16 y, s16 dx, s16 dy, bool player,s16 offset)
{
    static const s8 v[8] = {0,7,10,7,0,-7,-10,-7};
    u8 d = facing8(dx,dy);
    s16 u = v[d], w = v[(d+6)&7];
    /* Use the same barrel as the projectile. */
    static u8 shot;
    if (player && G.weapon<=2 && (G.weapon || !(++shot&3)) && !brass &&
        SPR_getUsedVDPSprite()+simpleShots<PLAY_SPRITES-10 && effect_space())
    {
        brassDX=offset>0 ? -w : w;
        brassDY=offset>0 ? u : -u;
        brassX=x-4+brassDX;
        brassY=y-4+brassDY;
        brassAge=0;
        brass=room_sprite(&spr_brass,brassX,brassY,TILE_ATTR(PAL0,TRUE,FALSE,FALSE));
        if (brass) SPR_setDepth(brass,35);
    }
    s16 reach = player ? 15 : 11;
    spawn(player ? 6 : 7, player ? 7 : 9, &spr_flash,
          x-8+(u*reach-w*offset)/10, y-8+(w*reach+u*offset)/10, 2*d, 2);
}
