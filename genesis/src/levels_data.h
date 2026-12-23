#ifndef LEVELS_DATA_H
#define LEVELS_DATA_H

#include <genesis.h>

/* One spawned object instance inside a defaultSet template.
 * x/y are original-pixel coords (room center is 400,300 on a 52px lattice). */
typedef struct
{
    u8 cls;  /* index into class_names */
    s16 x;
    s16 y;
} RmSpawnEnt;

#define RM_MAX_SPAWNS 12

typedef struct
{
    u8 n;
    RmSpawnEnt e[RM_MAX_SPAWNS];
} RmSpawn;

/* Per-room content entry: template id + placement fraction (0..255). */
typedef struct
{
    u8 tpl;
    u8 xf;
    u8 yf;
} RmContent;

/* One room of an episode graph.
 * flags: bit n set when propertiesSet seed n exists in the cell
 *        (0=Start 1=Key0 2=HasKey0 3=Finish 4=PartialFinish 6=Ambush
 *         7=WeaponTreasure 8=Reinforcements 9=Key1 10=Key2 11=EdgeWarning
 *         12=Secret 13=SecretTarget)
 * plan: decalSet floor-plan id (floor_plans[]), 15x11 tile bytes
 * ncontent/coff: room_content[coff .. coff+ncontent) */
typedef struct
{
    s8 x;
    s8 y;
    u16 flags;
    u16 plan;
    u8 ncontent;
    u16 coff;
} RoomDef;

typedef struct
{
    u8 n;
    const RoomDef *rooms;
} EpisodeDef;

extern const char *const class_names[];
extern const u8 floor_plans[][15 * 11];
extern const RmSpawn template_spawns[];
extern const RmContent room_content[];
extern const RoomDef rooms_empty[];
extern const EpisodeDef episodes[12];

#endif /* LEVELS_DATA_H */