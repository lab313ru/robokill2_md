#ifndef ENEMIES_H
#define ENEMIES_H

#include "game.h"

bool blast_pushable(u8 cls);
void enemies_clear(void);
u8 enemy_count(void);
void spawn_enemies_from_room(void);
void face_room_entry(void);
void spawn_ambush(void);
void spawn_wave(u8 n, u8 cls);
void prop_clear(void);
void prop_room_init(void);
const u8 *loot_routes(void);
extern u8 rollingProps;
bool prop_damage(s16 wx, s16 wy, s16 dmg, s16 vx, s16 vy);
void prop_update(void);
void prop_throw_start(u16 c);
void enemies_update(u16 batch);
void lift_pad_update(void); /* pads open lifts; lifts teleport */
void pads_lifts_clear(void); /* room-change release for pads/lifts */
bool player_target(void);
bool enemy_nearest(s16 x, s16 y, s16 *ax, s16 *ay);
bool enemy_organic(u8 cls);
bool enemy_flying(u8 cls);
bool enemy_swarm(u8 cls);
void drop_bands(s16 *sc, s16 *bc, s16 *bw, s16 *br);
void weapon_hit(Enemy *e,s16 dmg);
void enemy_damage(Enemy *e, s16 dmg);
void hpbar_tick(u16 batch);       /* per-enemy HP bar position/frame */
void hpbar_reset_all(void);  /* room-load release */
void critter_deliver(s16 x, s16 y); /* kind-6 grenade effect=0 landing */

#endif /* ENEMIES_H */