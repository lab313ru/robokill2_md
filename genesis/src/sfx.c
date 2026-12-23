#include "sfx.h"
#include "audio.h"
#include <snd/pcm/snd_pcm4.h>

/* PCM4 volume codes 0..15 give gains of 1/16..16/16. */
static bool scorePlaying;
static u32 fadeStart;
static u16 fadeFrames, fadeStep;

void sfx_init(void)
{
    PSG_reset();
    for (u16 i = 0; i < 4; i++)
        SND_PCM4_setVolume(i, 15);
    scorePlaying=true;
    SND_PCM4_startPlay(pcm_score, sizeof(pcm_score), SOUND_PCM_CH4, TRUE);
}

void sfx_enter_game(void)
{
    fadeStart = vtimer;
    fadeFrames = IS_PAL_SYSTEM ? 100 : 120;
    fadeStep = 0;
    SND_PCM4_setVolume(SOUND_PCM_CH1, 0);
    SND_PCM4_startPlay(pcm_drone, sizeof(pcm_drone), SOUND_PCM_CH1, TRUE);
}

/* Use elapsed video frames even when simulation ticks are slow or paused. */
void sfx_update_fade(void)
{
    if (!fadeFrames) return;
    u32 elapsed = vtimer - fadeStart;
    u16 step = elapsed >= fadeFrames ? 16 : (elapsed * 16) / fadeFrames;
    if (step == fadeStep) return;
    fadeStep = step;
    /* The closest PCM4 gain to the original 0.4 ambience is 6/16. */
    SND_PCM4_setVolume(SOUND_PCM_CH1, (step * 5 + 8) / 16);
    if (step < 16)
        SND_PCM4_setVolume(SOUND_PCM_CH4, 15 - step);
    else
    {
        SND_PCM4_stopPlay(SOUND_PCM_CH4);
        scorePlaying=false;
        SND_PCM4_setVolume(SOUND_PCM_CH4, 15);
        fadeFrames = 0;
    }
}

#define PLAY(sample, channel) SND_PCM4_startPlay(sample, sizeof(sample), channel, FALSE)

/* A rolling barrel can kill several enemies as a bridge collapses.
 * Protect the attack of the explosion from same-frame PCM restarts. */
static u32 blastStart;
static bool blastActive;

static bool blast_playing(void)
{
    if (blastActive && (u32)(vtimer-blastStart)>=(IS_PAL_SYSTEM ? 20 : 24))
        blastActive=false;
    return blastActive;
}

void sfx_play(u8 id)
{
    /* Reserve CH4 through title menus and the full gameplay crossfade. */
    SoundPCMChannel feedback = scorePlaying ? SOUND_PCM_CH2 : SOUND_PCM_CH4;
    static u16 lastWall,priorityStart,lastHit;
    static u8 hold;
    static u16 impactSeed=0x83A7;
    u16 now=vtimer;
    if ((u16)(now-priorityStart)<hold && (id==SFX_WALL || id==SFX_EHIT)) return;
    /* Several pellets can hit during one refresh. Restarting the same
     * PCM channel for each one only stalls the CPU and clips the sound. */
    if (id==SFX_EHIT)
    {
        if (lastHit==now) return;
        lastHit=now;
    }
    if (id==SFX_WALL)
    {
        if ((u16)(now-lastWall)<5 || fadeFrames) return;
        lastWall=now;
        /* Independent variation keeps impacts out of the gameplay RNG. */
        impactSeed=impactSeed*25173U+13849U+now;
        u8 variant=(impactSeed>>8)%3;
        if (variant==0) PLAY(pcm_wall0,feedback);
        else if (variant==1) PLAY(pcm_wall1,feedback);
        else PLAY(pcm_wall2,feedback);
        return;
    }
    if (id==SFX_HATCH || id==SFX_PORTAL)
    {
        /* Share one voice across a brood. Give alerts and portals priority. */
        if ((u16)(now-priorityStart)<hold && !(id==SFX_PORTAL && hold==9)) return;
        priorityStart=now;
        hold=id==SFX_PORTAL ? 18 : 9;
        if (id==SFX_PORTAL) PLAY(pcm_portal,feedback);
        else PLAY(pcm_hatch,feedback);
        return;
    }
    if (id==SFX_CLOSE || id==SFX_DOOR || id==SFX_TRAP || id==SFX_BARREL_FALL)
    {
        priorityStart=now;
        hold=id==SFX_TRAP ? 40 : 20;
    }
    switch (id)
    {
        case SFX_SHOOT: PLAY(pcm_shot, SOUND_PCM_CH2); break;
        case SFX_BARREL_BLAST:
            blastStart=vtimer;
            blastActive=true;
            PLAY(pcm_blast,SOUND_PCM_CH3);
            break;
        case SFX_BOOM:
            if (!blast_playing()) PLAY(pcm_blast,SOUND_PCM_CH3);
            break;
        case SFX_EHIT: PLAY(pcm_impact, feedback); break;
        case SFX_PHURT: PLAY(pcm_hurt, feedback); break;
        case SFX_PICK: PLAY(pcm_pickup, feedback); break;
        case SFX_CLOSE: PLAY(pcm_close,feedback); break;
        case SFX_DOOR: PLAY(pcm_door,feedback); break;
        case SFX_TRAP: PLAY(pcm_trap,feedback); break;
        case SFX_PANEL:
            PLAY(pcm_panel,blast_playing() ? feedback : SOUND_PCM_CH3);
            break;
        case SFX_BARREL_FALL: PLAY(pcm_barrel_fall, feedback); break;
        case SFX_LEVEL: PLAY(pcm_level, feedback); break;
    }
}

/* Mirror the original killSound overrides. Use one pre-mixed sample
 * per family so the impact cannot immediately cut off the growl. */
void sfx_enemy_death(u8 cls)
{
    SoundPCMChannel death=blast_playing() ? SOUND_PCM_CH2 : SOUND_PCM_CH3;
    switch (cls)
    {
        case E_SWARM: case E_LARGECRITTER: case E_CRITTERJUMP:
        case E_NESTSWARM: case E_HOVERSWARM: case E_WASP:
        case E_BULLBAT: case E_BULLBOMB:
            PLAY(pcm_die_small,death); break;
        case E_BRUTE: case E_ROCKETBRUTE: case E_MINIGUNBRUTE:
        case E_RANCOR: case E_GOOTURRET: case E_GOOTURRETSPAWN:
            PLAY(pcm_die_big,death); break;
        case E_NEST:
            PLAY(pcm_die_nest,death); break;
        case E_TROOPER: case E_TROOPERJET: case E_TROOPERCOMMANDER:
            PLAY(pcm_die_trooper,death); break;
        case E_EGG: case E_HOVERTROOPER: case E_MOUNTTURRET:
        case E_FLOORGUN: case E_SCREAMERTURRET: case E_GRUNTRIDERCANNON:
            PLAY(pcm_blast,death); break;
        default:
            PLAY(pcm_die_medium,death); break;
    }
}
