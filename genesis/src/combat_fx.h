#ifndef COMBAT_FX_H
#define COMBAT_FX_H
#include <genesis.h>

void fx_reset(void);
void fx_stop_shake(void);
void fx_tick(u16 elapsed);
void fx_camera(void);
void fx_explosion(s16 x, s16 y);
void fx_burst(s16 x, s16 y);
void fx_blood(s16 x,s16 y);
void fx_spark(s16 x, s16 y, bool shield);
void fx_muzzle(s16 x, s16 y, s16 dx, s16 dy, bool player,s16 offset);
u8 laser_pose(s16 dx,s16 dy);
u8 facing8(s16 dx, s16 dy);

#endif
