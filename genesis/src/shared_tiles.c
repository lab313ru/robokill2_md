#include "shared_tiles.h"
#include "res_game.h"

u16 swarmTiles[32],eggTiles[15],flashTiles[16];
bool sharedReady;

/* Rescomp aliases identical poses. Upload each distinct tile set once.
 * A changed sheet that exceeds the budget uses normal SGDK streaming. */
static u16 preload(const SpriteDefinition *def,u16 *tiles,u16 count,u16 next)
{
    const Animation *anim=def->animations[0];
    if (anim->numFrame!=count) return 0;
    for (u16 i=0;i<count;i++)
    {
        const TileSet *set=anim->frames[i]->tileset;
        u16 j=0;
        while (j<i && anim->frames[j]->tileset!=set) j++;
        if (j<i) tiles[i]=tiles[j];
        else
        {
            if (next+set->numTile>TILE_SPRITE_INDEX) return 0;
            tiles[i]=next;
            VDP_loadTileSet(set,next,DMA);
            next+=set->numTile;
        }
    }
    return next;
}

void init_shared_tiles(void)
{
    u16 next=preload(&spr_swarm,swarmTiles,32,SHOT_END);
    if (next) next=preload(&spr_egg,eggTiles,15,next);
    if (next) next=preload(&spr_flash,flashTiles,16,next);
    sharedReady=next!=0;
}
