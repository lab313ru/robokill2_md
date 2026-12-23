"""Run the port's placement code on every static room and entrance using host GCC."""
from pathlib import Path
import os, subprocess, tempfile

src = Path(__file__).resolve().parents[1] / "src"
game = (src/"game.c").read_text()
pickups = (src/"pickups.c").read_text()
loot = pickups[pickups.index("static bool loot_floor"):pickups.index("void pickup_spawn(")]
enemy = (src/"enemies.c").read_text()
worm = enemy[enemy.index("static u16 worm_pose"):enemy.index("void enemies_update(")]
push = enemy[enemy.index("static s16 barrel_push"):enemy.index("static void start_roll(")]
def section(start, end):
    a = game.index(start)
    return game[a:game.index(end, a)]

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work/"genesis.h").write_text("""
#include <stdint.h>
#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef uint32_t u32;
static u16 divu(u32 a,u16 b) {assert(b && a/b<=65535); return a/b;}
static u32 mulu(u16 a,u16 b) {return (u32)a*b;}
""")
    defs = (src/"game.h").read_text()
    macros = "\n".join(line for line in defs.splitlines() if line.startswith(("#define GRID_", "#define TILE ", "#define ROOM_O", "#define MAX_FTILES ")))
    room_index = defs[defs.index("static inline u16 room_index"):].split("}")[0] + "}\n"
    bridge = defs[defs.index("typedef struct",defs.index("#define MAX_FTILES")):defs.index("void draw_bridge_panel")]
    classes=defs[defs.rindex("enum",0,defs.index("E_NONE = 0")):defs.index("E_COUNT")+len("E_COUNT")]+"};"
    test = '#include "levels_data.h"\n#include "landings.h"\n'+macros+'\n' +bridge+classes+"""
#define MAX_ENEMIES 24
typedef struct { int active,cls,x,y,state; } Enemy;
static struct {
    Enemy enemies[MAX_ENEMIES];
    u16 tick,kills;
    const RoomDef *room;
    u8 missionT;
    u8 plan[165],coverHp[165],propHp[165],propHold[165],propThrow[165],propFrm[165];
    s16 px,py,pvx,pvy,subX,subY,aimX,aimY,lockX,lockY;
    s8 roomX,roomY,mapCX,mapCY,died;
    u8 explored[1024],recapture;
    u32 defeated;
    u8 episode,flowDirty,cleared,constrictT,falling,aiming,strafe,beamOn;
    Ftile ftiles[MAX_FTILES];
} G;
static void prop_clear(void) {}
static u8 litCount,coverTime[165],panelEnd;
""" + enemy[enemy.index("static u8 flowDist"):enemy.index("/* Cache the preferred neighbour")].replace("static void enemy_move(Enemy *e, s16 vx, s16 vy);","") + loot + """
static bool enemy_flying(u8 cls) { return false; }
""" + section("static void relocate_near_entry(", "void game_new_room(") + """
static void loot_tests(void)
{
    memset(&G,0,sizeof G);
    memset(G.plan,255,sizeof G.plan);
    G.plan[1]=0; G.plan[2]=0; G.plan[4]=0;
    G.coverHp[2]=1;
    panelEnd=1;
    G.ftiles[0].active=1;
    G.ftiles[0].pi=1;
    G.px=104; G.py=40;
    s16 x=40,y=40;
    place_loot(&x,&y);
    assert(x==104 && y==40);
    G.coverHp[2]=0;
    G.px=72;
    x=56;
    place_loot(&x,&y);
    assert(x==72 && y==40);
    G.propHp[2]=1;
    G.px=104;
    x=72;
    place_loot(&x,&y);
    assert(x==104 && y==40);
    G.propHp[2]=0;
    G.flowDirty=1;
    x=72;
    place_loot(&x,&y);
    assert(x==104 && y==40); /* closer floor across a pit is unreachable */
    panelEnd=0;
    memset(&G,0,sizeof G);
}
""" + section("s16 tile_at(", "/* BG_B carries") + section("static void place_player(", "/* AS3 Shop.getShopInventory") + section("u8 linkedCover[", "/* prop_art_kind") + """
static void load(const RoomDef *room, s8 entry)
{
""" + section("    for (u16 i = 0; i < GRID_W * GRID_H; i++)\n        G.plan[i] =", "    load_objects(room);") + section("    /* Select a preferred location", "    G.pvx = G.pvy = 0;") + """
}
/* Exercise the actual wave placement loop without sprite initialization. */
#define class_id_of(s) 255
#define orig_to_px(x) 0
#define orig_to_py(y) 0
""" + enemy[enemy.index("static bool breach_free("):enemy.index("            e->active = true;",enemy.index("static void wave_at("))] + """
            e->active=true;
            e->x=(ROOM_OX+cell%GRID_W*TILE+8)*16;
            e->y=(ROOM_OY+cell/GRID_W*TILE+8)*16;
            break;
        }
    }
}
#undef orig_to_px
#undef orig_to_py
#undef class_id_of
static void rail_tests(void)
{
    memset(&G,0,sizeof G);
    const EpisodeDef *ep=&episodes[0];
    for(int i=0;i<ep->n;i++)
        if(ep->rooms[i].x==5 && ep->rooms[i].y==-5) G.room=&ep->rooms[i];
    assert(G.room && G.room->plan==16);
    memcpy(G.plan,floor_plans[16],165);
    for(int side=0;side<3;side++)
    {
        G.px=152; G.py=side==0?56:side==1?184:120;
        G.flowDirty=1;
        const u8 *route=loot_routes();
        assert(route[2*15+4]==254 && route[3*15+4]==254);
        for(int seed=0;seed<1024;seed++)
        {
            G.tick=seed; G.kills=seed/3;
            memset(G.enemies,0,sizeof G.enemies);
            Enemy *e=G.enemies;
            e->active=1; e->cls=E_SWARM;
            e->x=G.px*16; e->y=G.py*16;
            relocate_near_entry();
            wave_at(4,E_SWARM,seed%2);
            for(int i=0;i<5;i++)
            {
                int x=(e[i].x/16-ROOM_OX)/TILE, y=(e[i].y/16-ROOM_OY)/TILE;
                assert(e[i].active && x>=0 && x<15 && y>=0 && y<11);
                assert(route[y*15+x]<254);
            }
        }
    }
    puts("15360 reachable room 5,-5 enemy placements passed");
    memset(&G,0,sizeof G);
}
static bool IS_PAL_SYSTEM;
static int entrySide;
static u16 doorFrame=9;
static u8 locks[4];
static const RoomDef *destination;
static const RoomDef *episode_room(s8 x,s8 y) { return destination ? destination : &episodes[0].rooms[0]; }
static void game_new_room(s8 x,s8 y,s8 entry) { entrySide=entry; }
static void beam_hide(void) {}
#define sfx_play(id) ((void)0)
""" + section("static s16 step_axis", "void player_update(") + """
static void move(s16 dx,s16 dy,u16 frames)
{
""" + section("    s16 speed = IS_PAL_SYSTEM", "    G.aiming=!G.strafe") + """
}
""" + defs[defs.index("static inline void player_entry_aim"):defs.index("bool game_has_save")] + """
static void game_crumble_tile(u8 x,u8 y) { G.plan[y*15+x]=255; }
static void draw_bridge_panel(const Ftile *f) {}
""" + pickups[pickups.index("void ftile_spawn("):pickups.index("/* Keys, chests")] + """
static void movement_tests(void)
{
    for(int pal=0;pal<2;pal++)
    {
        IS_PAL_SYSTEM=pal;
        int frames=pal?50:60;
        memset(&G,0,sizeof G);
        panelEnd=0;
        G.px=152; G.py=120;
        ftile_spawn(152,120);
        for (int f=1;f<frames;f++)
        {
            ftile_update();
            move(0,0,1);
            assert(!G.falling && !G.ftiles[0].holed);
        }
        ftile_update();
        move(0,0,1);
        assert(G.falling && G.ftiles[0].holed);
        memset(&G,0,sizeof G);
        memset(G.plan,255,sizeof G.plan);
        G.plan[5*15+6]=0;
        panelEnd=0;
        ftile_spawn(152,120); ftile_spawn(168,120); ftile_spawn(184,120);
        ftile_roll(168,120);
        ftile_update();
        for (int f=1;f<(pal?17:20);f++) ftile_update();
        assert(!G.ftiles[1].holed);
        ftile_update();
        assert(G.ftiles[1].holed && !G.ftiles[2].holed);
        for (int f=0;f<20;f++) ftile_update();
        assert(!G.ftiles[0].holed && G.ftiles[2].holed);
    }
    IS_PAL_SYSTEM=false;
    panelEnd=0;
    puts("Standing, rolling and detached panels passed at 50 and 60 Hz");
    const int dx[]={0,16,0,-16},dy[]={-16,0,16,0};
    for(int d=0;d<4;d++)
    {
        memset(&G,0,sizeof(G));
        G.px=152; G.py=120; entrySide=-1;
        for(int n=0;n<140;n++) move(dx[d],dy[d],1);
        assert(entrySide==-1);
        G.cleared=1;
        locks[d]=1;
        for(int n=0;n<30;n++) move(dx[d],dy[d],1);
        assert(entrySide==-1);
        locks[d]=0;
        for(int n=0;n<30 && entrySide<0;n++) move(dx[d],dy[d],1);
        assert(entrySide==((d+2)%4));
        player_entry_aim(entrySide);
        assert(G.aimX-G.px==dx[d] && G.aimY-G.py==dy[d]);
        G.strafe=1; G.lockX=-9; G.lockY=12;
        player_entry_aim(entrySide);
        assert(G.aimX==G.px-9 && G.aimY==G.py+12);
        assert(d==0 ? G.py<=24 : d==1 ? G.px>=279 : d==2 ? G.py>=215 : G.px<=24);
    }
    for(int pal=0;pal<2;pal++)
    for(int batch=1;batch<=2;batch++)
    for(int diag=0;diag<=1;diag++)
    {
        memset(&G,0,sizeof(G));
        IS_PAL_SYSTEM=pal;
        G.px=90; G.py=60;
        for(int n=0;n<(pal?50:60);n+=batch) move(16,diag*16,batch);
        int r2=(G.px-90)*(G.px-90)+(G.py-60)*(G.py-60);
        assert(r2>=64*64 && r2<=70*70); /* includes acceleration */
    }
    memset(&G,0,sizeof(G));
    G.px=152; G.py=120;
    G.plan[5*15+7]=255;
    G.ftiles[0].active=1;
    G.ftiles[0].pi=7;
    G.ftiles[0].pj=5;
    move(0,0,1);
    assert(!G.falling);
    place_player(152,120);
    assert(G.px!=152 || G.py!=120);
    G.px=152; G.py=120;
    G.ftiles[0].holed=1;
    move(0,0,1);
    assert(G.falling);
    memset(&G,0,sizeof(G));
    G.px=152; G.py=120;
    G.plan[5*15+8]=254;
    for(int n=0;n<30;n++) move(16,0,1);
    assert(!G.falling && G.px<160 && !tile_passable(168,120));
    G.plan[5*15+8]=255;
    for(int n=0;n<20 && !G.falling;n++) move(16,0,1);
    assert(G.falling && G.px>=164);
    /* Approach a corner with just one side of the mech overlapping,
     * slide along the face and reverse out of a partial overlap. */
    for (int type=0;type<3;type++)
    for (int vertical=0;vertical<=1;vertical++)
    for (int sign=-1;sign<=1;sign+=2)
    {
        memset(&G,0,sizeof G);
        if (!type) G.plan[82]=254;
        else if (type==1) G.propHp[82]=7;
        else G.coverHp[82]=37;
        int dx=vertical?0:sign*16,dy=vertical?sign*16:0;
        G.px=vertical?141:152-24*sign;
        G.py=vertical?120-24*sign:109;
        for(int n=0;n<30;n++) move(dx,dy,1);
        assert((vertical?G.py-120:G.px-152)*sign<=-14);
        G.pvx=G.pvy=G.subX=G.subY=0;
        G.px=vertical?152:152-11*sign;
        G.py=vertical?120-11*sign:120;
        for(int n=0;n<15;n++) move(-dx,-dy,1);
        assert((vertical?G.py-120:G.px-152)*sign<-17 && !G.falling);
    }
    puts("Door, movement, obstacle corner, retreat and pit checks passed");
}
static u8 memory[32768];
static u8 save_readByte(u16 n) { assert(n<sizeof memory); return memory[n]; }
static void save_writeByte(u16 n,u8 value) { assert(n<sizeof memory); memory[n]=value; }
static void save_writeWord(u16 n,u16 v) { save_writeByte(n,v>>8); save_writeByte(n+1,v); }
""" + next(line for line in defs.splitlines() if line.startswith("enum { BROKEN_PROP")) + worm + push + section("#define OBJECT_BYTES", "/* Last 64 bytes") + section("static void reset_history(", "void save_game(") + """
static u32 save_readLong(u16 n) { u32 v; memcpy(&v,memory+n,4); return v; }
static void save_writeLong(u16 n,u32 v) { memcpy(memory+n,&v,4); }
#define random rand
""" + room_index + section("#define ENCOUNTER_OFFSET", "/* SRAM 0..4435") + section("void reclaim_rooms(", "static void reset_history(") + """
static int enemies;
static int enemy_count(void){return enemies;}
""" + section("static u8 objective_count(", "void game_room_cleared(") + """
""" + section("static bool active_pad(", "void map_tick(") + """
static void campaign_tests(void)
{
    memset(&G,0,sizeof G);
    for(int ep=0;ep<12;ep++)
    {
        const EpisodeDef *e=&episodes[ep];
        const RoomDef *base=0;
        for(int i=0;i<e->n;i++) if(e->rooms[i].flags&1) base=&e->rooms[i];
        assert(base);
        G.room=base; G.roomX=base->x; G.roomY=base->y; G.cleared=1;
        int here=room_index(G.roomX,G.roomY);
        G.explored[here]=2;
        assert(active_pad(base));
        for(int i=0;i<e->n;i++)
        {
            destination=&e->rooms[i];
            G.mapCX=destination->x; G.mapCY=destination->y;
            int there=room_index(G.mapCX,G.mapCY);
            if(there==here) { assert(travel_state()!=3); continue; }
            for(int state=0;state<2;state++)
            {
                G.explored[there]=state;
                assert(travel_state()!=3);
            }
            G.explored[there]=2;
            int pad=0;
            for(int j=0;j<destination->ncontent;j++)
            {
                const RmSpawn *spawn=&template_spawns[room_content[destination->coff+j].tpl];
                if(spawn->n && !strcmp(class_names[spawn->e[0].cls],"RespawnPoint")) pad=1;
            }
            assert((travel_state()==3)==pad);
            G.explored[here]=1;
            assert(travel_state()!=3);
            G.explored[here]=2;
            G.room=destination;
            assert(active_pad(G.room)==pad);
            G.room=base;
        }
    }
    destination=0;
    puts("Teleport eligibility checked across 12 episodes");
    for(int ep=0;ep<12;ep++)
    {
        const EpisodeDef *e=&episodes[ep];
        const RoomDef *targets[3];
        int n=0;
        for(int i=0;i<e->n;i++)
            if(e->rooms[i].flags&24){assert(n<3);targets[n++]=&e->rooms[i];}
        assert(n==(ep==5||ep==6?3:ep==8?2:1));
        for(int mask=0;mask<(1<<n);mask++)
        {
            memset(&G,0,sizeof G);
            G.episode=ep;
            for(int i=0;i<n;i++)if(mask&(1<<i))
            {
                G.room=targets[i];
                G.explored[room_index(G.room->x,G.room->y)]=2;
            }
            enemies=0;
            maybe_finish();
            assert(!G.missionT);
            G.cleared=true;
            enemies=1;
            maybe_finish();
            assert(!G.missionT);
            enemies=0;
            maybe_finish();
            maybe_finish();
            assert(!!G.missionT==(mask==(1<<n)-1));
        }
    }
    puts("All twelve finish conditions and partial objective subsets passed");
}
static void recovery_tests(void)
{
    memset(&G,0,sizeof G);
    memset(memory,0,sizeof memory);
    G.roomX=2; G.roomY=2;
    G.defeated=7;
    for (u16 i=0;i<episodes[0].n;i++)
    {
        const RoomDef *r=&episodes[0].rooms[i];
        u16 k=room_index(r->x,r->y);
        G.explored[k]=2;
        save_writeLong(ENCOUNTER_OFFSET(k),7);
    }
    reclaim_rooms();
    assert(G.defeated==7);
    for (u16 i=0;i<1024;i++) assert(G.explored[i]!=1);
    G.recapture=1;
    reclaim_rooms();
    assert(G.defeated==0);
    assert(G.explored[room_index(2,3)]==2 && G.explored[room_index(2,2)]==2);
    int count=0;
    for (u16 i=0;i<1024;i++)
        if (G.explored[i]==1) { count++; assert(!save_readLong(ENCOUNTER_OFFSET(i))); }
    assert(count==2);
    puts("Recapture off/on checks passed");
}
static void object_tests(void)
{
    for (int sign=-1;sign<=1;sign+=2)
    {
        assert(!barrel_push(0x30,sign,0) && !barrel_push(0x32,0,sign));
        assert(barrel_push(0x30,0,sign)==sign && barrel_push(0x32,sign,0)==sign);
        assert(!barrel_push(0x30,sign,sign));
    }
    memset(memory,255,sizeof memory);
    for (G.episode=0;G.episode<12;G.episode++)
    {
        reset_history();
        for (int i=0;i<episodes[G.episode].n;i++)
        {
            load_objects(&episodes[G.episode].rooms[i]);
            for(int k=0;k<OBJECT_KINDS;k++)
            {
                for(int c=0;c<165;c++) assert(!object_removed(k,c));
                remove_object(k,(164+i+k)%165);
            }
        }
        for (int i=0;i<episodes[G.episode].n;i++)
        {
            load_objects(&episodes[G.episode].rooms[i]);
            for(int k=0;k<OBJECT_KINDS;k++)
                for(int c=0;c<165;c++) assert(object_removed(k,c)==(c==(164+i+k)%165));
        }
    }
    puts("Barrel axes and room history passed");
}
int main(void)
{
    /* Exercise distance normalization at every square and either side. */
    for (int i=1;i<=32767;i++)
    {
        assert(sqrt_i(i*i-1)==i-1);
        assert(sqrt_i(i*i)==i);
        assert(sqrt_i(i*i+1)==i);
    }
    for (int p=0;p<500;p++)
    {
        assert(worm_pose(p,false)<26 && worm_pose(p,true)<20);
        if (p>80 && p<120 && !(p%8)) assert(worm_pose(p,false)==25);
        if (p>=50 && p<=140 && !(p%20)) assert(worm_pose(p,true)==19);
    }
    rail_tests();
    loot_tests();
    campaign_tests();
    recovery_tests();
    object_tests();
    movement_tests();
    int failures=0,checks=0,drops=0;
    for (int ep=0;ep<12;ep++)
    for (int r=0;r<episodes[ep].n;r++)
    for (int entry=-1;entry<4;entry++)
    {
        const RoomDef *room = &episodes[ep].rooms[r];
        memset(&G,0,sizeof(G));
        G.episode=ep;
        G.flowDirty=1;
        load(room,entry);
        if (entry==-1)
        {
            /* PC and episode_room use the first definition of a coordinate. */
            bool selected=true;
            for (int j=0;j<r;j++)
                if (episodes[ep].rooms[j].x==room->x && episodes[ep].rooms[j].y==room->y)
                    selected=false;
            for (int k=0;k<165;k++)
            {
                /* Check the import before generated door repairs. */
                if (G.propHp[k]) assert(G.propHp[k]==7);
                if (G.coverHp[k]) assert(G.coverHp[k]==37);
                if (selected && (G.coverHp[k] || G.propHp[k]))
                    assert(floor_plans[room->plan][k]<39);
                if (room->plan==1 && k%15>=6 && k%15<=8 && k/15>=4 && k/15<=6)
                    assert(floor_plans[1][k]==23);
                s16 dx=ROOM_OX+k%15*16+7,dy=ROOM_OY+k/15*16+14;
                place_loot(&dx,&dy);
                assert(dx%16==8 && dy%16==8);
                assert(dx>=32 && dy>=32 && dx<272 && dy<208);
                assert(loot_floor((dy/16-2)*15+dx/16-2));
                assert(flowDist[(dy/16-2)*15+dx/16-2]<254);
                drops++;
            }
        }
        int x=G.px,y=G.py;
        int exits=tile_passable(x-16,y)+tile_passable(x+16,y)
                  +tile_passable(x,y-16)+tile_passable(x,y+16);
        checks++;
        if (!tile_passable(x,y) || !exits || in_door_zone(x,y) ||
            (ep==0 && room->x==3 && room->y==1 && entry==-1 && exits!=4))
        {
            printf("Bad spawn episode %d room (%d,%d) entry %d at (%d,%d)\\n",ep,room->x,room->y,entry,x,y);
            failures++;
        }
    }
    printf("%d checks, %d failures\\n",checks,failures);
    printf("%d drop placements passed\\n",drops);
    return failures!=0;
}
"""
    (work/"test.c").write_text(test)
    binary = work/"test.exe"
    subprocess.run([os.environ.get("CC","gcc"), *os.environ.get("CFLAGS","").split(), "-I", work, "-I", src, work/"test.c", src/"levels_data.c", "-o", binary],check=True)
    subprocess.run([binary],check=True)

