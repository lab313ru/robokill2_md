/* RoboKill 2 - Sega Genesis port (SGDK)
 * Title, input and scene transitions. */
#include "shared_tiles.h"
#include <genesis.h>
#include "game.h"
#include "save_bus.h"
#include "combat_fx.h"
#include "res_game.h"
#include "enemies.h"
#include "bullets.h"
#include "pickups.h"
#include "sfx.h"
#include "presentation.h"
#include "finale_art.h"
#include <snd/pcm/snd_pcm4.h>

static u8 currentArea = 255;
static bool fading;
static u16 sceneColors[64];

/* Fade the visible scene, rebuild while blanked, then fade the new
 * palette after the sprite and tile transfers have completed. */
void transition_begin(void)
{
    if (fading) return;
    fading=true;
    PAL_getColors(0,sceneColors,64);
    PAL_fadeOutAll(6,FALSE);
    VDP_setEnable(FALSE);
    PAL_setColors(0,sceneColors,64,DMA);
}

static void transition_end(void)
{
    PAL_getColors(0,sceneColors,64);
    static const u16 black[64]={0};
    PAL_setColors(0,black,64,DMA);
    VDP_setEnable(TRUE);
    PAL_fadeInAll(sceneColors,7,FALSE);
    fading=false;
}

static void load_deck(void)
{
    VDP_loadTileData(deck_tiles,TILE_USER_INDEX,64,DMA);
    VDP_loadTileData(deck_tiles+64*8,TILE_USER_INDEX+98,102,DMA);
}

/* Expand the shared room patterns in small batches while blanked. */
static void room_tiles(const u16 *ids,u16 dest,u16 count)
{
    u32 buffer[32*8];
    while (count)
    {
        u16 n=count>32 ? 32 : count;
        for (u16 i=0;i<n;i++) memcpy(buffer+8*i,area_tiles+8*(*ids++),32);
        VDP_loadTileData(buffer,TILE_USER_INDEX+dest,n,DMA);
        count-=n;
        dest+=n;
    }
}

void room_art(u8 area)
{
    static const u16 *const palettes[] = {area0_pal, area1_pal, area2_pal};
    if (currentArea == area) return;
    currentArea = area;
    /* Only recolor metal shades. Markings and HUD colors stay fixed. */
    static const u16 metal[3][9] = {
        {0x200,0x222,0x422,0x642,0x644,0x864,0xA86,0xCA8,0xECA},
        {0x200,0x222,0x422,0x644,0x646,0x866,0xA88,0xCAA,0xECC},
        {0x200,0x222,0x422,0x642,0x664,0x886,0xAA8,0xCCA,0xEEC}
    };
    PAL_setColors(17, metal[area], 9, DMA);
    PAL_setPalette(PAL3, palettes[area], DMA);
    const u16 *ids=area_index+335*area;
    room_tiles(ids+229,200,72);
    room_tiles(ids+301,64,34);
    room_tiles(ids,272,229);
    load_shot_tiles();
}

/* All doorways reference the same two rotations in VRAM. Updating just
 * the patterns keeps the floor, HUD and wall tilemaps untouched. */
void door_pose(u16 pose,bool queued)
{
    VDP_loadTileData(door_frames+pose*16*8,DOOR_BASE,16,queued ? DMA_QUEUE : DMA);
}

void locked_pose(u16 slot,u8 type,bool side)
{
    VDP_loadTileData(door_frames+((10+type)*16+(side?8:0))*8,TILE_USER_INDEX+slot,8,DMA);
}

void entrance_pose(u16 pose,bool side,bool queued)
{
    VDP_loadTileData(door_frames+(pose*16+(side ? 8 : 0))*8,DOOR_BASE+16,8,queued ? DMA_QUEUE : DMA);
}

static void room_lighting(void)
{
    /* Only the bright fixture / magma entry changes, leaving sprites
     * and navigable surfaces at constant contrast. */
    static const u16 light[3][8] = {
        {0xEA4,0xEC4,0xEC6,0xEE8,0xEEA,0xEE8,0xEC6,0xEC4},
        {0xA4C,0xC6E,0xE8E,0xEAE,0xECE,0xEAE,0xE8E,0xC6E},
        {0x04C,0x06C,0x06E,0x28E,0x4AE,0x28E,0x06E,0x06C}
    };
    if (currentArea < 3 && !(G.tick & 3))
        PAL_setColor(63, light[currentArea][(G.tick >> 2) & 7]);
}

static void title_choices(bool saved, bool confirm, u16 choice)
{
    for (u16 row = 0; row < 3; row++)
    {
        if (confirm && row==2)
        {
            VDP_setTileMapDataRect(BG_B,menu_map+21*40+3,3,21,16,3,40,CPU);
            VDP_fillTileMapRect(BG_A,0,3,21,16,3);
            continue;
        }
        bool disabled = row==1 && !saved;
        u16 variant = disabled ? 2 : (row == choice);
        const u16 *button=button_map+(row*3+variant)*48;
        VDP_setTileMapDataRect(BG_B,button,3,13+row*4,16,3,16,CPU);
        VDP_setTextPalette(disabled ? PAL2 : row == choice ? PAL0 : PAL1);
        const char *label = confirm ? (row ? "REPLACE " : "CANCEL  ")
                                    : row==2 ? "CONTROLS" : (row ? "CONTINUE" : "NEW GAME");
        VDP_drawText(label, 6, 14 + row*4);
    }
    VDP_setTextPalette(PAL3);
    VDP_fillTileMapRect(BG_A, 0, 0, 26, 40, 1);
    if (confirm)
    {
        VDP_fillTileMapRect(BG_B,TILE_SYSTEM_INDEX+1,0,26,40,2);
        VDP_drawText("REPLACE SAVED GAME?", 10, 26);
    }
    else VDP_setTileMapDataRect(BG_B,menu_map+26*40,0,26,40,2,40,CPU);
}

/* Full-screen scenes only, with display blanked for immediate DMA. */
void load_art(const u8 *src,u16 count)
{
    u32 *buf=MEM_alloc(8192);
    u16 tile=TILE_USER_INDEX;
    while (count)
    {
        u16 n=count>256 ? 256 : count;
        u16 size=((u16)src[0]<<8)|src[1];
        aplib_unpack((u8 *)src+2,(u8 *)buf);
        VDP_loadTileData(buf,tile,n,DMA);
        src+=size+2;
        tile+=n;
        count-=n;
    }
    MEM_free(buf);
}

static void title_art(void)
{
    VDP_clearPlane(BG_A,TRUE);
    display_letters();
    load_art(menu_tiles,menu_tiles_count);
    VDP_setTileMapDataRect(BG_B, menu_map, 0, 0, 40, 28, 40, DMA);
    PAL_setColors(0, menu_pal, 64, DMA);
    VDP_setTextPalette(PAL3);
    VDP_drawText("LEVIATHAN FIVE",10,9);
}

static bool scene_title(void)
{
    controls_load();
    const bool saved = game_has_save();
    bool confirm = false;
    u16 choice = saved ? 1 : 0;
    bool resume = false;
    VDP_setEnable(FALSE);
    title_art();
    title_choices(saved, confirm, choice);
    VDP_setEnable(TRUE);
    u16 previous = 0;
    static const u16 code[]={BUTTON_LEFT,BUTTON_RIGHT,BUTTON_LEFT,BUTTON_RIGHT,
                             BUTTON_C,BUTTON_C,BUTTON_B,BUTTON_A};
    u8 matched=0;
    u16 phase=0;
    const u16 pulse[]={0xE82,0xEA4,0xEC6,0xEE8,0xEEE,0xEE8,0xEC6,0xEA4};
    while (1)
    {
        SYS_doVBlankProcess();
        u16 keys = JOY_readJoypad(JOY_1);
        if (!(phase++&3))
        {
            PAL_setColor(14,pulse[(phase>>2)&7]);
            PAL_setColor(30,pulse[((phase>>3)+3)&7]);
        }
        u16 pressed = keys & ~previous;
        previous = keys;
        if (pressed && !confirm)
        {
            matched=pressed==code[matched] ? matched+1 : pressed==BUTTON_LEFT;
            if (matched==sizeof(code)/sizeof(code[0]))
            {
                matched=0;
                transition_begin();
                PAL_setPalette(PAL1,deck_pal,DMA);
                custom_panel(true,false);
                transition_end();
                bool replace=false;
                while (true)
                {
                    SYS_doVBlankProcess();
                    keys=JOY_readJoypad(JOY_1);
                    pressed=keys & ~previous;
                    previous=keys;
                    if (!pressed) continue;
                    if (pressed&BUTTON_B)
                    {
                        if (!replace) break;
                        replace=false;
                    }
                    else if (saved && !replace && (pressed&BUTTON_START))
                        replace=true;
                    else if ((!replace || (pressed&BUTTON_START)) && custom_step(pressed))
                        goto begin_game;
                    custom_panel(false,replace);
                }
                transition_begin();
                title_art();
                title_choices(saved,false,choice);
                transition_end();
                continue;
            }
        }
        if (confirm && (pressed & BUTTON_B))
        {
            confirm = false;
            choice = 1;
        }
        else if (pressed & (BUTTON_UP | BUTTON_DOWN))
        {
            if (confirm) choice^=1;
            else if (!saved) choice=2-choice;
            else choice=(choice+((pressed&BUTTON_UP)?2:1))%3;
        }
        else if (pressed & (BUTTON_START | BUTTON_A))
        {
            if (choice==2)
            {
                transition_begin();
                PAL_setPalette(PAL1,deck_pal,DMA);
                draw_controls();
                transition_end();
                do
                {
                    SYS_doVBlankProcess();
                    keys=JOY_readJoypad(JOY_1);
                    pressed=keys & ~previous;
                    previous=keys;
                    controls_step(pressed);
                } while (!(pressed&(BUTTON_B|BUTTON_START|BUTTON_A)));
                transition_begin();
                title_art();
                title_choices(saved,false,choice);
                transition_end();
                continue;
            }
            if (!saved) break; /* New Game, no profile to replace */
            if (choice == 1)
            {
                resume = !confirm; /* Continue or confirmed Replace */
                break;
            }
            /* New Game opens confirmation on Cancel. Cancel returns
             * to the main menu with Continue selected. */
            confirm = !confirm;
            choice = confirm ? 0 : 1;
        }
        else continue;
        title_choices(saved, confirm, choice);
    }

begin_game:
    sfx_enter_game();
    VDP_setEnable(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    return resume;
}

static void draw_player_sprite(void)
{
    if (!G.pspr)
    {
        G.pspr = room_sprite(&spr_mech, G.px - 12, G.py - 12,
                               TILE_ATTR(PAL2, TRUE, FALSE, FALSE));
        if (!G.pspr) return;
        SPR_setDepth(G.pspr, -1);
        SPR_setVisibility(G.pspr, VISIBLE);
    }
    static Sprite *target;
    if (!target)
    {
        target = room_sprite(&spr_lock, 0, 0, TILE_ATTR(PAL1, TRUE, FALSE, FALSE));
        if (target) SPR_setDepth(target, -2);
    }
    if (target)
    {
        sprite_frame(target,G.strafe ? 1 : 0);
        SPR_setVisibility(target, G.aiming || G.strafe ? VISIBLE : HIDDEN);
        if (G.strafe)
        {
            static const s8 offset[8]={0,17,24,17,0,-17,-24,-17};
            u8 dir=facing8(G.aimX-G.px,G.aimY-G.py);
            room_position(target,G.px+offset[dir]-12,G.py+offset[(dir+6)&7]-12);
        }
        else room_position(target, G.aimX - 12, G.aimY - 12);
    }
    static Sprite *warning;
    if (!G.cleared && !G.falling && G.shields*2<G.shieldsMax)
    {
        if (!warning)
        {
            warning=room_sprite(&spr_warning,0,0,TILE_ATTR(PAL0,TRUE,FALSE,FALSE));
            if (warning) SPR_setDepth(warning,-3);
        }
        if (warning)
        {
            bool critical=G.shields*5<G.shieldsMax;
            sprite_frame(warning,(critical?2:0)+((G.tick>>(critical?2:3))&1));
            room_position(warning,G.px-16,G.py-16);
        }
    }
    else if (warning)
    {
        SPR_releaseSprite(warning);
        warning=NULL;
    }
    static s16 lastShield;
    static u8 flash;
    if (G.shields < lastShield) flash = 5;
    lastShield = G.shields;
    if (flash)
    {
        flash--;
        PAL_setColor(40, flash ? 0x044E : spr_mech.palette->data[8]);
        PAL_setColor(41, flash ? 0x088E : spr_mech.palette->data[9]);
    }
    s16 x = G.aimX - G.px, y = G.aimY - G.py;
    u8 dir = facing8(x,y);
    u8 step = (G.pvx || G.pvy) ? ((G.tick >> 2) & 3) : 0;
    if (G.falling) sprite_frame(G.pspr,32+(G.falling-1)*10/(IS_PAL_SYSTEM ? 50 : 60));
    else sprite_frame(G.pspr, dir * 4 + step);
    room_position(G.pspr, G.px - 12, G.py - 12);
}

/* Eight bars for PSG. Leave the last chord ringing out over the credits. */
static void victory_score(u16 t)
{
    static const u16 melody[]={
        392,0,523,587,659,0,784,0, 880,0,784,659,587,0,523,0,
        440,523,659,784,880,0,988,0, 1047,0,988,880,784,0,0,0,
        659,0,784,0,1047,0,1175,0, 1319,0,1175,1047,988,0,784,0,
        880,0,1047,880,784,988,1175,0, 1047,0,0,0,0,0,0,0};
    static const u16 chords[][4]={{131,392,523,659},{196,392,494,587},
        {110,330,440,523},{175,349,440,523},{165,392,523,659},
        {196,392,494,587},{175,349,440,523},{131,392,523,659}};
    static u16 onset;
    u16 step=t/10, beat=t%10;
    if (step>=64) { PSG_reset(); return; }
    const u16 *chord=chords[step/8];
    if (!beat)
    {
        if (melody[step])
        {
            PSG_setFrequency(0,melody[step]);
            onset=t;
        }
        PSG_setFrequency(1,chord[0]);
        PSG_setFrequency(2,chord[1+step%3]);
    }
    u16 age=t-onset;
    PSG_setEnvelope(0,age>=45 ? 15 : 6+age/5);
    PSG_setEnvelope(1,step>=60 ? 15 : 10+(t%20)/5);
    PSG_setEnvelope(2,step>=60 ? 15 : 11+beat/3);
}

/* Terminal scene. No more sprite uploads until the title resets VRAM. */
static void campaign_ending(void)
{
    static const s8 bob[]={0,1,2,2,2,1,0,-1,-2,-2,-2,-1};
    static const u16 flame[]={0xEA2,0xEC6,0xEEE,0xEC8};
    u16 previous=JOY_readJoypad(JOY_1);
    transition_begin();
    for (u16 i=0;i<4;i++) SND_PCM4_stopPlay(i);
    PSG_reset();
    VDP_setScreenWidth320();
    fx_stop_shake();
    SPR_clear();
    SYS_doVBlankProcess();
    VDP_clearPlane(BG_A,TRUE);
    load_art(end_tiles,end_tiles_count);
    VDP_setTileMapDataRect(BG_B,end_map,0,0,40,28,40,DMA);
    VDP_setTileMapDataRect(BG_B,opening_map,0,0,40,7,40,DMA);
    VDP_setTileMapDataRect(BG_A,ship_map,10,7,20,10,20,DMA);
    VDP_setHorizontalScroll(BG_A,-240);
    PAL_setColors(0,end_colors,48,DMA);
    PAL_setColors(48,palette_black,16,DMA);
    transition_end();
    u16 phase=0, t=0, frame=0, revealed=0;
    for (;;)
    {
        SYS_doVBlankProcess();
        u16 keys=JOY_readJoypad(JOY_1);
        bool start=(keys & ~previous & BUTTON_START)!=0;
        previous=keys;
        if (start && t>290) break;
        if (start && t<290)
        {
            PAL_interruptFade();
            VDP_setTileMapDataRect(BG_B,end_map,0,0,40,7,40,DMA);
            PAL_setColors(32,end_colors+32,32,DMA);
            t=290;
        }
        s16 remaining=t<180 ? 180-t : 0;
        VDP_setHorizontalScroll(BG_A,-(remaining*remaining/135));
        VDP_setVerticalScroll(BG_A,bob[(phase/10)%12]-remaining/6);
        PAL_setColor(29,flame[(phase/4)%4]);
        PAL_setColor(15,(phase%80)<8 ? 0xEEE : 0x48E);
        /* Reveal the logo outwards from its centre over the original sky. */
        while (t>=120+revealed && t<290 && revealed<20)
        {
            u16 left=19-revealed++, right=39-left;
            VDP_setTileMapDataRect(BG_B,end_map+left,left,0,1,7,40,CPU);
            VDP_setTileMapDataRect(BG_B,end_map+right,right,0,1,7,40,CPU);
        }
        if (t==216) PAL_fadeIn(48,63,end_colors+48,48,TRUE);
        if (t>160)
        {
            u16 shine=phase%180;
            for (u16 i=8;i<=13;i++)
                PAL_setColor(32+i,shine/3==i ? 0xEEE : end_colors[32+i]);
        }
        /* Clock the score and flyby at 60 ticks/s on both video standards. */
        u16 ticks=IS_PAL_SYSTEM && phase%6==4 ? 2 : 1;
        while (ticks--)
        {
            if (frame<=640) victory_score(frame++);
            if (t<300) t++;
            if (++phase==720) phase=0;
        }
    }
    PSG_reset();
    transition_begin();
    while (JOY_readJoypad(JOY_1)&BUTTON_START) SYS_doVBlankProcess();
    SYS_hardReset();
}

int main(bool resetType)
{
    if (!resetType) SYS_hardReset();
    JOY_init();
    VDP_setBackgroundColor(0);
    VDP_setTextPriority(TRUE);
    sfx_init();
    bool resume = scene_title();

    SPR_initEx(767-SHARED_TILES); /* HUD through 599, bombs 600..603, missiles 604..639, rounds 640..648, plasma 649..672 */
    init_shared_tiles();
    PAL_setPalette(PAL0, actor_pal, DMA);
    PAL_setPalette(PAL1, deck_pal, DMA);
    PAL_setPalette(PAL2, spr_mech.palette->data, DMA);
    VDP_setTextPalette(PAL1);
    load_deck();
    VDP_setScreenWidth256();
    game_init(resume);
    VDP_setEnable(TRUE);

    bool paused = false, mapFromPause = false;
    enum { PLAY, PAUSE, MAP_VIEW, SHOP_VIEW, RESULTS };
    u8 menu=PLAY;
    u16 lastFrame = vtimer;
    u16 previous = BUTTON_START;
    while (1)
    {
        /* A busy simulation step can span several video frames. Ignore
         * long loads and never let one step skip a pit or a wall. */
        u16 now = vtimer, frames = now-lastFrame;
        lastFrame = now;
        /* 300 Hz is divisible by PAL, NTSC and the PC simulation rate.
         * Preserve elapsed combat time even when movement must be capped. */
        u16 elapsed = (frames && frames<=12 ? frames : 1)*(IS_PAL_SYSTEM ? 6 : 5);
        if (!frames) frames=1;
        if (frames>4) frames=4;
        sfx_update_fade();
        u16 keys = gameplay_keys(JOY_readJoypad(JOY_1));
        u16 pressed=keys & ~previous;
        bool advance=(pressed & BUTTON_START)!=0;
        /* Release even during a menu. Only a gameplay press may start
         * strafing, so shop and map presses cannot leak into movement. */
        if (!(keys & BUTTON_B)) G.strafe=false;
        if (!G.missionT && !G.mapOpen && !G.shopOpen)
        {
            if (pressed & (BUTTON_START | BUTTON_MODE))
            {
                paused=!paused;
                if (paused) G.gearRow=0;
            }
            else if (pressed & BUTTON_C)
            {
                mapFromPause=paused;
                paused=false;
                G.mapOpen=true;
                G.mapCX=G.roomX;
                G.mapCY=G.roomY;
            }
            else if (!paused && (pressed & BUTTON_B))
            {
                if (!G.falling && near_shop()) G.shopOpen=true;
                else if (!G.falling)
                {
                    G.strafe=true;
                    G.lockX=G.aimX-G.px;
                    G.lockY=G.aimY-G.py;
                    if (!G.lockX && !G.lockY) G.lockY=-16;
                    G.aiming=false;
                }
            }
            else if (paused && (pressed & BUTTON_A))
            {
                G.manualAim=!G.manualAim;
                G.strafe=false;
                save_writeByte(4438,G.manualAim);
                G.aiming=false;
                G.aimX=G.px;
                G.aimY=G.py-16;
                sfx_play(SFX_PICK);
            }
            else if (paused) configure_gear(pressed);
        }

        if (G.missionT)
        {
            if (G.episode!=11 && (!--G.missionT || (advance && menu==RESULTS)))
                mission_advance();
        }
        else if (G.shopOpen)
        {
            if (menu==SHOP_VIEW) shop_tick(pressed);
        }
        else if (G.mapOpen)
        {
            if (menu==MAP_VIEW)
            {
                if (pressed & (BUTTON_C | BUTTON_START))
                {
                    G.mapOpen=false;
                    paused=mapFromPause && !(pressed & BUTTON_START);
                }
                else map_tick(keys,previous);
            }
        }
        else if (!paused)
        {
            G.tick++;
            fx_tick(elapsed);
            cover_tick(frames);
            room_lighting();
            door_tick(elapsed);
            if (G.falling) fall_tick(frames);
            else player_update(keys,frames,elapsed);
            if (!G.falling)
            {
                /* Split each 20 Hz tick into three 60 Hz batches. Every
                 * slot still runs once per tick, including on PAL. */
                static u16 enemyPhase,batch;
                enemyPhase+=elapsed;
                u16 slices=enemyPhase/5,steps=0;
                enemyPhase%=5;
                if (slices>9) slices=9;
                while (slices-- && !G.died)
                {
                    enemies_update(batch);
                    hpbar_tick(batch);
                    if (++batch==3)
                    {
                        batch=0;
                        steps++;
                        ambush_tick();
                        reinforcement_tick();
                    }
                }
                /* Six pixels per step at 37.5 Hz. Visit each intermediate
                 * collision point to keep thin objects hittable under load. */
                u16 units=G.shotPhase+elapsed;
                bullets_update(units/8,steps);
                static u8 beamPhase;
                beam_update((beamPhase+elapsed)/3);
                beamPhase=(beamPhase+elapsed)%3;
                G.shotPhase=units%8;
                /* Keep frame-based world timers at their normal video rate
                 * when a draw spans multiple vertical blanks. */
                for (u16 f=0;f<frames && !G.died;f++)
                {
                    prop_update();
                    ftile_update();
                    pickups_update();
                    lift_pad_update();
                    bot_tick();
                    items_tick();
                }
            }
            else for (u16 f=0;f<frames;f++) ftile_update();

            if (G.died)
            {
                reclaim_rooms();
                G.died = false;
                G.strafe = false;
                G.shields = G.shieldsMax;
                game_new_room(G.roomX, G.roomY, -1);
            }
        }

        if (G.missionT && G.episode==11) campaign_ending();
        previous=keys;
        u8 screen=G.missionT ? RESULTS : G.mapOpen ? MAP_VIEW :
                  G.shopOpen ? SHOP_VIEW : paused ? PAUSE : PLAY;
        bool inMenu=screen!=PLAY;
        bool opening=screen!=menu;
        if (opening) transition_begin();
        if (menu && !inMenu)
        {
            VDP_setScreenWidth256();
            fx_stop_shake();
            VDP_clearPlane(BG_A, TRUE);
            hud_unmap();
        }
        if (inMenu && opening)
        {
            VDP_setScreenWidth320();
            VDP_clearPlane(BG_A, TRUE);
            fx_stop_shake();
        }
        if (menu && !inMenu)
        {
            display_letters();
            u8 area = currentArea;
            currentArea = 255;
            load_deck();
            room_art(area);
        }
        if (menu && !inMenu) draw_room_tilemap();
        if (!inMenu) draw_player_sprite();
        bool resetClock = menu || inMenu;
        menu=screen;
        if (menu) draw_inventory(opening,paused,mapFromPause);
        else game_draw_hud();

        if (menu) SPR_clear();
        else { SPR_update(); draw_shots(); fx_camera(); }
        /* A short overrun can still fit this blank. On NTSC the V
         * counter repeats six lines at 229, so 236 leaves at least
         * 19 lines. Only accept small queues and a fresh V interrupt.
         * Heavy transfers and transitions wait for a full blank. */
        u16 line=GET_VCOUNTER;
        bool early=!menu && !fading && line>=224 && line<=236 &&
            now!=(u16)vtimer && DMA_getQueueSize()<=12 &&
            DMA_getQueueTransferSize()<=1536;
        SYS_doVBlankProcessEx(early ? ON_VBLANK : ON_VBLANK_START);
        if (fading)
        {
            transition_end();
            resetClock=true;
        }
        if (resetClock) lastFrame=(u16)vtimer-1;
    }
    return 0;
}
