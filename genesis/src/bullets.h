#ifndef BULLETS_H
#define BULLETS_H

#include "game.h"

extern u16 simpleShots;
void load_shot_tiles(void);
void draw_shots(void);
void bullet_targets_changed(void);
void bullets_clear(void);
void bullet_spawn(u8 fromPlayer, s16 x, s16 y, s16 vx, s16 vy, s16 dmg);
Bullet *bullet_spawn_ex(u8 fromPlayer, s16 x, s16 y, s16 vx, s16 vy, s16 dmg,
                     u8 kind, u8 hitPlayer);
void bullets_update(u16 steps,u16 hostile);
void goo_shot(s16 x, s16 y, s16 vx, s16 vy, s16 dmg, u8 landTicks,
              u8 startFrame);
void goo_burst(s16 x, s16 y, s16 dmg);

#endif /* BULLETS_H */