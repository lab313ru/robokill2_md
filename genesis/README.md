# Playing RoboKill 2

[Build instructions](../README.md) · [Performance measurements](preview/crowded-rooms.md)

Use a 4:3 display. Rooms run at 256×224 and menus at 320×224. The title music fades into the gameplay drone over two seconds.

## Controls

![Default controller layout](preview/controls-c.png)

Choose **Controls** on the title screen. Use Left and Right to cycle through six layouts. The cartridge saves each change immediately in SRAM, independently of campaign progress. The table shows scheme 1. In-game prompts follow the selected layout. Title controls remain fixed.

| Input | In the room | In menus |
| --- | --- | --- |
| D-pad | Move and aim | Select a slot with Up or Down and change equipment with Left or Right |
| A | Hold to fire, release to discharge a charged weapon | Toggle auto aim in Inventory, buy in the shop or choose a warp pad |
| B | Hold to strafe or press near the vendor to enter the shop | Leave the shop |
| C | Open the sector map | Open the map from Inventory or return to the previous screen |
| Start | Open Inventory | Resume gameplay or advance past mission results |

Hold the strafe button to keep your current firing direction while moving. The gold padlock shows that the direction is locked. Holding the button through a doorway preserves the lock. Auto aim defaults to off.

## Campaign and saves

Start a new campaign with two L1 Blasters. Continue restores the current mission, room, inventory, map progress and auto aim preference. Starting over asks for confirmation before replacing a save. When testing SRAM, boot the ROM normally and choose Continue instead of loading an emulator state.

You can travel between visited rooms with warp pads. A visited room can still contain enemies. Leaving loot behind does not prevent a room from being cleared.

Gold stars on the map identify unfinished objectives. In mission 6, collect a ship part at each of three sites and clear the enemies. In mission 7, clear all three generator rooms. Mission 9 has two beacon rooms. The map counts each objective once, including after Continue. Older saves can revisit missed ship parts. The other nine missions have one finish room each.

### Cheats menu

On the title screen tap **Left, Right, Left, Right, C, C, B, A**. Release between presses. In Cheats Menu, use Up and Down to select a mount, Player LV, Recapture or Mission. Left and Right change the selection. On Player LV, A adds ten levels up to 99. The minimum follows the highest weapon requirement. You start at full shields with 100 plus 10 points per player level.

A cycles the selected weapon through L1, L2 and L3. The first mount requires a weapon. Each copy keeps its own level in the spare rack and on Continue. All copies of the same weapon share their mods. Mods come attached to weapons found or purchased during play. Weapons selected in Cheats Menu start without mods.

Start begins the run. If a save exists, press Start again to replace it. B cancels the prompt and B again returns to the title without changing the save.

Recapture can be changed only in Cheats Menu. New Game and Cheats Menu default to ON. Continue restores the saved setting. When enabled, death resets the current fight and can return enemies to up to two previously cleared combat rooms. Retaken rooms appear visited on the map. Destroyed objects stay destroyed. Falling and ordinary room changes never trigger recapture.

## Weapons

Equipped weapons fire in turns. Inventory shows spare copies, and each copy keeps its own upgrade level. Charge weapons reach full charge after three seconds.

Select a gun in the shop or a mount in Inventory to see its modifiers. Standard weapons have no random bonuses. Normal rolls in mission 1 are standard and mission 2 allows one bonus. Later missions roll each compatible modifier independently at 10%. Rare chest weapons are always L3 with at least two bonuses, even early in the campaign. Modifiers add 50% of the base shop price each. The port saves one modifier roll per weapon family. Weapon levels are saved separately for each copy.

Pierce lets direct shots hit successive targets. Freeze stops a susceptible enemy once for one second. Knockback pushes movable enemies. Rate shortens automatic firing intervals by 10–20% before rounding to PC ticks. Speed increases projectile speed by 20–75%. The PC generator excludes Pierce, Knockback and Freeze for Grenade and excludes Pierce and Speed for Laser. Charge time is fixed. Splash and beam pulses do not trigger bullet-contact bonuses.

The PC values below are ordered L1 / L2 / L3. Intervals are in seconds before rate plugins. Damage is per hit, pellet, rocket, bomblet or beam pulse.

| Weapon | Interval | Base damage |
|---|---|---|
| Blaster | 0.20 / 0.17 / 0.14 | 1 / 2 / 3 |
| Grenade | 0.60 / 0.70 / 0.80 | 10 / 20 / 30 |
| Shotgun (4 pellets) | 0.50 / 0.60 / 0.70 | 2 / 3 / 5 |
| Laser | 0.80 | 35 / 45 / 55 |
| Pulse Gun | 0.20 | 10 / 15 / 20 |
| Devastator | Release, then pulses every 0.10 | 40 / 55 / 70 |
| Burst Missiles | Release, up to 10 rockets | 40 / 55 / 70 |
| Cluster Grenade | Release, up to 10 bomblets | 20 / 35 / 60 |
| Pulse Shotgun (4 pellets) | 0.50 | 13 / 18 / 24 |
| Shredder | 0.30 | 40 / 55 / 70 |
