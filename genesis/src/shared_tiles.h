#ifndef SHARED_TILES_H
#define SHARED_TILES_H
#include <genesis.h>

/* Keep the original projectile addresses. Take the cache from the
 * lower end of the SGDK sprite pool, above the menu and shot tiles. */
#define SHARED_TILES 168
#define SHOT_END (TILE_SPRITE_INDEX-SHARED_TILES)
extern u16 swarmTiles[32],eggTiles[15],flashTiles[16];
extern bool sharedReady;
void init_shared_tiles(void);
#endif
