#ifndef PICKUPS_H
#define PICKUPS_H

#include "game.h"

void pickups_clear(void);
void place_room_pickups(void);
void pickup_spawn(u8 kind, s16 x, s16 y, s16 amount);
void chest_spawn(s16 x, s16 y, u8 giveW); /* TreasureChest: kind-3 */
void drop_weapon(s16 x, s16 y, u8 rare);  /* kind-7 weapon pickup */
void mine_spawn(s16 x, s16 y);            /* kind-8 proximity mine */
void key_spawn(s16 x, s16 y, u8 variant); /* KeyPlace: kind-4 key */
void crate_spawn(s16 x, s16 y); /* CratePickup: kind-5 crate */
void decal_spawn(s16 x, s16 y, u8 frame); /* FloorDecal: kind-6 decal */
void ftile_spawn(s16 x, s16 y); /* FallingTile: crumble hazard tile */
void ftile_roll(s16 px,s16 py);
void ftile_update(void);        /* per-tick crumble state machine */
bool part_in_room(void);
u8 keys_in_room(void);  /* world keys left = countKeys() parity */
void pickups_update(void);

#endif /* PICKUPS_H */