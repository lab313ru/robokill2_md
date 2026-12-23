"""Host checks of the actual 20 Hz enemy timers and room speed conversion."""
from pathlib import Path
import os
import subprocess
import tempfile
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from wander_steps import out, steps

assert out.read_bytes() == steps, "Rebuild the wander table with tools/wander_steps.py"

src = Path(__file__).resolve().parents[1]/"src"
code = (src/"enemies.c").read_text()
defs = (src/"game.h").read_text()

def excerpt(text, start, stop):
    i = text.index(start)
    return text[i:text.index(stop,i)]

test = """
#include <assert.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef int16_t s16;
typedef int32_t s32;
typedef struct { int x,y; } RoomDef;
typedef struct { u8 n; RoomDef rooms[10]; } EpisodeDef;
static EpisodeDef episodes[12];
static const u8 wander_steps[7*57*57];
#define room_index(x,y) (x)
typedef struct { u8 cls,state,shootT,toughness; s16 x,y,vx,vy,hp; void *spr; } Enemy;
static struct { u8 episode, explored[10], enemyTick; int px,py; Enemy enemies[1]; } G;
static int shots;
#define bullet_spawn_ex(...) (shots++)
#define enemy_shoot(e,spd) (shots++)
#define los_clear(...) true
#define flow_move(...) ((void)0)
#define retire_enemy(...) abort()
#define SPR_setVisibility(...) ((void)0)
#define player_hit(...) false
#define enemy_count() 1
#define game_room_cleared() abort()
#define sqrt_i(x) 1600
"""
test += excerpt(defs,"enum\n{\n    E_NONE","E_COUNT")+"E_COUNT };\n"
test += excerpt(code,"static u8 first_shot(", "void spawn_enemies_from_room(")
test += """
static void step(Enemy *e)
{
    int i=0, dist=1600, d2=1600*1600, dx=1600, dy=0, px=1600, py=0;
    switch (e->cls) {
"""
ai=code[code.index("void enemies_update("):]
test += excerpt(ai,"        case E_BIGSPIDER:", "        case E_TROOPERJET:")
test += excerpt(ai,"        case E_ROCKETBRUTE:", "        case E_NEST:")
test += """
    }
}
int main(void)
{
    for (int ep=0; ep<12; ep++) {
        episodes[ep].n=10;
        G.episode=ep;
        for(int i=0;i<10;i++) episodes[ep].rooms[i].x=i;
        for(int n=0;n<=10;n++) {
            for(int j=0;j<10;j++) G.explored[j]=j<n;
            set_room_speed();
            assert(wanderSteps && wanderSteps==wander_steps+(stride(90)-15)*57*57);
            double speed=ep ? .8+.15*(ep-1+n*.1)/12 : .7+.01*n;
            for(int s=60;s<=392;s++) {
                double err=stride(s)-s*.01*speed*5*16*16/52;
                assert(err<1.5 && err>-1.5);
            }
        }
    }
    for (int offset=0;offset<200;offset++) {
        Enemy e={.cls=E_MOUNTTURRET,.vx=offset};
        int n=0;
        for (pcPhase=0;pcPhase<200;pcPhase+=5) n+=turret_fire(&e);
        assert(n==5);
    }
    for (int cls=E_ROCKETBRUTE;cls<=E_MINIGUNBRUTE;cls++) {
        Enemy e={.cls=cls,.vx=5};
        shots=0;
        for(int t=10;t<=200;t+=5) {
            int before=shots;
            step(&e);
            assert(shots-before==(cls==E_MINIGUNBRUTE ? !(t%10) : t<200 && !(t%50)));
        }
        assert(!e.vx && shots==(cls==E_MINIGUNBRUTE ? 20 : 3));
    }
    for (int tier=0;tier<=2;tier++) {
        Enemy e={.cls=E_TROOPER,.toughness=tier};
        shots=0;
        for(int i=0;i<60;i++) step(&e);
        assert(shots==60/(6-tier));
    }
    Enemy grunt={.cls=E_SHOOTINGGRUNT};
    shots=0;
    for(int i=0;i<60;i++) step(&grunt);
    assert(shots==8);
    for(int offset=0;offset<5;offset++) {
        int shots=0;
        for(int t=offset;t<500;t+=5)
            if(goo_fire(t)) shots++;
        assert(shots==5);
    }
    puts("Enemy movement, turret phases, brute bursts, SMG tiers, grunt and goo timing passed");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)/"timing.c"
    path.write_text(test)
    exe = path.with_suffix(".exe")
    subprocess.run([os.getenv("CC","gcc"), *os.getenv("CFLAGS","").split(),
                    path,"-o",exe],check=True)
    subprocess.run([exe],check=True)
