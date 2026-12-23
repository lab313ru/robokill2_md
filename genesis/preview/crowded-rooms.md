# Crowded room performance

Genesis Plus GX in NTSC mode, 410 display refreshes per room. The counter records gameplay updates per second. The display refreshes at about 59.92 Hz even when an update takes more than one refresh. Both builds use identical controller input at the same video frames, manual aim, level 36, extra shields and four identical L3 weapons without modifiers. The test includes deaths and room fades. Changes in frame timing can change which attacks connect.

## Four Shredders

The average across eleven rooms went from 50.3 to 54.8 updates per second.

| Mission | Room | Previous | Optimized |
|---|---|---:|---:|
| 3 | −1, 9 | 58.3 | 58.8 |
| 4 | 5, −7 | 44.9 | 52.2 |
| 3 | 1, 3 | 56.7 | 58.3 |
| 10 | 1, 5 | 55.2 | 52.9 |
| 6 | 0, −3 | 50.6 | 55.4 |
| 5 | 5, −3 | 36.7 | 46.3 |
| 12 | 8, 0 | 56.6 | 55.1 |
| 11 | −4, 2 | 55.1 | 58.6 |
| 12 | 9, −4 | 56.9 | 59.8 |
| 6 | 1, 3 | 38.0 | 51.7 |
| 7 | −4, 6 | 44.4 | 53.5 |

Mission 12 room (8, 0) included a death and 29-refresh gap in the optimized run. The prior build had a death in mission 4. The minigun and both 24-enemy rooms had no deaths during the timing sample. Over the first 210 refreshes, those three rooms recorded 46 mount cooldown increases and 70 AI ticks each on the previous build. The optimized build recorded 46 increases and 69–70 AI ticks. The one-tick variation comes from sampling the clock between AI updates.

## Four-weapon stress tests

The average across these 20 runs went from 34.5 to 44.7. The minigun room is mission 5 (5, −3). The swarm room is mission 6 (1, 3). The test presses Start at refresh 120, right at 179, holds A for 210 refreshes at 190, turns left at 443, and holds A again from 450. The measurement covers refreshes 190 through 599.

| Weapon | Minigun before | Minigun after | Swarm before | Swarm after |
|---|---:|---:|---:|---:|
| Blaster | 28.5 | 39.8 | 31.3 | 40.3 |
| Grenade | 34.5 | 44.3 | 35.7 | 49.8 |
| Shotgun | 34.1 | 45.5 | 34.8 | 39.0 |
| Laser | 40.8 | 47.4 | 40.0 | 53.6 |
| Pulse Gun | 26.2 | 36.5 | 32.2 | 42.1 |
| Devastator | 29.1 | 44.4 | 43.1 | 51.2 |
| Burst Missiles | 37.1 | 45.9 | 42.8 | 50.4 |
| Cluster Grenade | 27.2 | 41.2 | 43.4 | 55.1 |
| Plasma Shotgun | 29.7 | 36.4 | 24.4 | 32.9 |
| Shredder | 36.7 | 46.3 | 38.0 | 51.7 |

Bouncing plasma pellets still put the most pressure on collision testing and the 64-sprite display limit. Projectile movement, hit order and damage checks still run for shots that cannot fit on screen.

## Implementation

Swarm, egg and muzzle flash graphics share 168 resident tiles. The remaining dynamic sprite pool has 599 tiles. The wander table stores the original integer division results. Regenerate it with `tools/wander_steps.py` if the speed range changes. Small queued transfers can use the start of a vertical blank already in progress. Large transfers wait for the next full blank. The combat clock continues to use elapsed video time.
