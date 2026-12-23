#ifndef SFX_H
#define SFX_H

#include "game.h"

enum
{
    SFX_SHOOT,  /* player blaster blip          */
    SFX_EHIT,   /* bullet hits enemy            */
    SFX_BOOM,   /* enemy death                  */
    SFX_PICK,   /* pickup collected             */
    SFX_PHURT,  /* player took damage           */
    SFX_LEVEL,  /* level up fanfare             */
    SFX_PANEL,
    SFX_BARREL_FALL,
    SFX_DOOR,
    SFX_CLOSE,
    SFX_TRAP,
    SFX_WALL,
    SFX_BARREL_BLAST,
    SFX_PORTAL, SFX_HATCH,
    SFX_COUNT
};

void sfx_init(void);
void sfx_enter_game(void);
void sfx_update_fade(void);
void sfx_play(u8 id);
void sfx_enemy_death(u8 cls);

#endif
