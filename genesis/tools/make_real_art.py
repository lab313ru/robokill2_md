#!/usr/bin/env python3
"""Build Genesis sprite sheets from the extracted Flash frames.

Downsamples the original art to Genesis sizes and quantizes it against the
shared scene palette (res/palettes/level_a.pal).  Alpha is hard-thresholded
by the quantizer, turning the soft Flash edges into clean pixel art.
"""
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
from PIL import Image, ImageDraw
import md_assets

HERE = os.path.dirname(os.path.abspath(__file__))
IMG = os.path.abspath(os.path.join(HERE, "..", "..", "analysis", "images"))
RES = os.path.join(HERE, "..", "res", "sprite")
PAL = md_assets.load_palette(os.path.join(HERE, "..", "res", "palettes", "level_a.pal"))


def frames(pattern, count=None, stride=1, exclude=None):
    fs = glob.glob(os.path.join(IMG, f"*Embeds_{pattern}*png.png"))
    if exclude:
        fs = [f for f in fs if exclude not in os.path.basename(f)]
    fs.sort(key=lambda p: int(re.search(r"(\d+)_png", p).group(1))
            if re.search(r"(\d+)_png", p) else 0)
    if stride > 1:
        fs = fs[::stride]
    if count:
        fs = fs[:count]
    return fs


def build_hpbar(out):
    # procedural 4-step HP bar: a 2px green fill over a dark track at
    # the TOP of an 8px-tall cell (rescomp cells are multiples of 8),
    # quantized to the shared palette (not extracted art).
    sheet = Image.new("RGBA", (16 * 4, 8), (0, 0, 0, 0))
    for f in range(4):
        w = 16 - f * 4
        cell = Image.new("RGBA", (16, 8), (0, 0, 0, 0))
        px = cell.load()
        for y in range(2):
            for x in range(16):
                px[x, y] = (24, 24, 24, 255)  # dark track
            for x in range(w):
                px[x, y] = (0, 200, 0, 255)   # green fill
        sheet.paste(cell, (f * 16, 0))
    q = md_assets.quantize_fixed(sheet, PAL)
    q.save(os.path.join(RES, out))
    print(f"{out}: 4 frames 16x8 (procedural HP bar)")


def build_mine(out):
    # ProximityMine (AS3 ProximityMine ctor base image, 35x35):
    # nearest-downscale into the 16x16 pickup cell.
    im = Image.open(frames("proximity_mine001", 1)[0]).convert("RGBA")
    im = im.resize((16, 16), Image.NEAREST)
    q = md_assets.quantize_fixed(im, PAL)
    q.save(os.path.join(RES, out))
    print(f"{out}: 1 frame 16x16 from proximity_mine001 (downscale)")


def build_kamibot(out):
    # KamikazeBot companion (AS3 KamikazeBot ctor base image)
    build("kamibot.png", frames("bot_kamikaze", 1), 32, 32)


def build_rebdroid(out):
    # ReboundBot companion (AS3 ReboundBot ctor base image;
    # ItemReboundBot.name() = "PULSE DROID")
    build("rebdroid.png", frames("bot_rebound", 1), 32, 32)


def build_wpn(out):
    # Weapon pickup icon (AS3 PickupWeapon = wep.pickupImage(); the
    # per-weapon icons run 40+ px, too big for the 16x16 pickup
    # cell): nearest-downscale the mid-tier wep_M icon and center it.
    im = Image.open(frames("wep_M", 1)[0]).convert("RGBA")
    im = im.resize((16, 12), Image.NEAREST)
    canvas = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
    canvas.paste(im, (0, 2), im)
    q = md_assets.quantize_fixed(canvas, PAL)
    q.save(os.path.join(RES, out))
    print(f"{out}: 1 frame 16x16 from wep_M (nearest downscale)")


def build_charge3(out, prefix, w, h):
    # AS3 _inGameImage [S,M,H][level] for the charge-family bullets
    # (ChargeLaser c_lazer_*, ChargeRockets c_missile_*, ChargeGrenades
    # c_grenade_*): 3-frame sheet, each level center-padded
    # into the cell, rot90 (the vertical streaks fly horizontally).
    # Supersedes the single-M-frame sheets and the chargeBeam crop.
    build(out, [frames(f"{prefix}_{s}", 1)[0] for s in ("S", "M", "H")],
          w, h, rot=90, pad=True)


def build_prop(out, names, cell):
    # FloorProp sheets: nearest-downscale each extracted prop
    # image into the cell and hstack; quantized to the shared palette.
    fr = []
    for n in names:
        im = Image.open(frames(n, 1)[0]).convert("RGBA")
        im = im.resize((cell, cell), Image.NEAREST)
        fr.append(md_assets.quantize_fixed(im, PAL))
    canvas = Image.new("P", (cell * len(fr), cell))
    canvas.putpalette(fr[0].getpalette())
    for i, f in enumerate(fr):
        canvas.paste(f, (i * cell, 0))
    canvas.save(os.path.join(RES, out))
    print(f"{out}: {len(fr)} frames {cell}x{cell}")


def build(out, srcs, w, h, key_black=False, rot=0, pad=False):
    imgs = []
    for p in srcs:
        im = Image.open(p).convert("RGBA")
        if key_black:
            # some Flash frames ship an opaque black matte instead of alpha;
            # punch it out so the quantizer maps it to index 0 (hardware
            # sprite transparency).
            px = im.load()
            for y in range(im.height):
                for x in range(im.width):
                    r, g, b, a = px[x, y]
                    if max(r, g, b) < 40:
                        px[x, y] = (0, 0, 0, 0)
        if rot:
            im = im.rotate(rot, expand=True)
        if pad:
            # center-paste into the cell without resizing (no stretch/clip)
            canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
            canvas.paste(im, ((w - im.width) // 2, (h - im.height) // 2), im)
            imgs.append(canvas)
        else:
            imgs.append(im.resize((w, h), Image.LANCZOS))
    sheet = Image.new("RGBA", (w * len(imgs), h), (0, 0, 0, 0))
    for i, im in enumerate(imgs):
        sheet.paste(im, (i * w, 0), im)
    q = md_assets.quantize_fixed(sheet, PAL)
    q.save(os.path.join(RES, out))
    print(f"{out}: {len(imgs)} frames {w}x{h} from {os.path.basename(srcs[0])}..")


def main():
    os.makedirs(RES, exist_ok=True)
    build("player_body.png", frames("player_head00", 8), 24, 24)
    build("grunt.png", frames("grunt_walk", 4, 5), 24, 32)
    build("shooter.png", frames("runner_walk", 4, 5), 24, 32)
    build("trooper.png", frames("trooper_torso_walk", 4, 5), 24, 32)
    build("brute.png", frames("Brute_climb", 4, 5), 24, 32)
    build("rocketbrute.png", frames("Brute_rocket_torso", 6, 3), 24, 32)
    build("trooperjet.png", frames("trooper_jet_fly0", 4, 3), 24, 32)
    build("troopercommander.png", frames("trooper_com_walk", 4, 5), 24, 32)
    build("hovertrooper.png", frames("hover_troop0", 6, 1), 24, 32)
    build("runnerhero.png", frames("runner_hero_walk", 4, 3), 24, 32)
    # closed chest = Embeds.treasure_png (exact name - frames()'s trailing
    # *png.png glob does not match it); open = treasure008 (final frame of
    # the opening sequence; the AS3 treasure_open embed is missing from the
    # extraction, see README-port art notes)
    build("chest.png", [sorted(glob.glob(os.path.join(IMG,
                    "*Embeds_treasure_png.png")))[0],
                    frames("treasure008", 1)[0]], 32, 24)
    # lift lid anim secret_lift001-024 (AS3 imageSet, +1 frame / 5 ticks);
    # port sheet = closed + 3 open steps; the SecretLiftFloor frame
    # (secret_lift_floor) is missing from the extraction -> the floor
    # lift reuses the open frame.
    build("lift.png", [frames("secret_lift001", 1)[0],
                       frames("secret_lift008", 1)[0],
                       frames("secret_lift016", 1)[0],
                       frames("secret_lift024", 1)[0]], 24, 32)
    build("pad.png", [frames("pressure_pad_active", 1)[0],
                      frames("pressure_pad_disabled", 1)[0]], 32, 32)
    build("key.png", [frames("key1", 1)[0], frames("key2", 1)[0],
                      frames("key3", 1)[0]], 24, 24)
    # Rancor: the torso walk cycle (beast_torso001-020, moveAnim) is
    # MISSING from the extraction -> the sheet uses the fire frames as
    # idle/attack poses (frame 0 = idle) plus 4 shout frames; the
    # separate Beast_legs child is skipped (single-sprite port enemies).
    build("rancor.png", [frames("Beast_fire001", 1)[0],
                         frames("Beast_fire002", 1)[0],
                         frames("Beast_fire003", 1)[0],
                         frames("Beast_fire004", 1)[0],
                         frames("Beast_fire005", 1)[0],
                         frames("Beast_fire006", 1)[0],
                         frames("Beast_fire007", 1)[0],
                         frames("Beast_fire008", 1)[0],
                         frames("Beast_shout001", 1)[0],
                         frames("Beast_shout002", 1)[0],
                         frames("Beast_shout003", 1)[0],
                         frames("Beast_shout004", 1)[0]], 48, 40)
    build("bigbolt.png", [frames("big_turret_bullet", 1)[0]], 8, 40)
    # GruntRider family: the 20-frame grunt_rider_walk cycle, stride 3
    # -> 7 frames (56x80 cells; true RGBA frames - no key_black). The
    # Armed subclass reuses the same sheet (its AS3 ctor imageSet IS
    # the walk frames); the twin GruntRiderCannon children get their
    # own 2-frame sheet (Rider_Cannon_Right + Rider_Cannon_Left,
    # 16x40; frame order = the stable vx side flag).
    build("rider.png", frames("grunt_rider_walk", 7, 3), 56, 80)
    build("ridercannon.png", [frames("Rider_Cannon_Right", 1)[0],
                              frames("Rider_Cannon_Left", 1)[0]], 16, 40)
    # Wasp: wasp001-008 buzz cycle (19x12 RGBA -> 24x16 cells).
    build("wasp.png", frames("wasp00", 8, 1), 24, 16)
    # BFG: bfg_turret single frame (52x52 RGBA -> 56x56 cell). The
    # bfg_base plate child is skipped (single-sprite port enemies).
    build("bfg.png", frames("bfg_turret", 1, 1), 56, 56)
    # BigSpider pair: CCG body + the RunnerGrenade bullet share the
    # runner_grenade sheet (4 frames); SpiderSpit body = runner_gun.
    build("grenade.png", frames("runner_grenade0", 4, 1), 32, 40)
    build("spitgun.png", frames("runner_gun", 1, 1), 32, 40)
    # CratePickup: part_crate single image (40x35 RGBA -> 40x40 cell).
    build("crate.png", frames("part_crate", 1, 1), 40, 40)
    # FloorDecal: 8 frames sampled evenly from the 93 decal embeds
    # (52x52 RGBA -> 56x56 cells).
    build("decal.png", frames("decal_", 8, 12, exclude="free"), 56, 56)
    # BullBatBomb released bomb: 16-frame fall cycle (bat_bomb001-016).
    build("batbomb.png", frames("bat_bomb0", 16, 1), 32, 32)
    # FallingTile crumble hazard tiles: full 32-frame wobble+crumble
    # cycle at port px (orig 70x52 -> ~21x16; 24x16 cell).
    build("falling_tile.png", frames("falling_tile_", 32), 24, 16)
    # Laser bolt (weapon 3): p_lazer_M rotated horizontal and
    # center-padded into a 24x16 cell (rot/pad - no stretch, no clip),
    # so the laser reads distinctly from the blaster bolt.
    build("laserbolt.png", frames("p_lazer_M", 1), 24, 16, rot=90, pad=True)
    build("pulse.png", frames("pulsebullet_M", 1), 32, 8, rot=90, pad=True)
    build_charge3("rocket.png", "c_missile", 24, 16)
    build_charge3("cgren.png", "c_grenade", 32, 16)
    build("cbomb.png", frames("cluster_bomb001", 1), 16, 16, pad=True)
    build("plasma.png", frames("knockback_M", 1), 24, 8, rot=90, pad=True)
    build_charge3("chargebolt.png", "c_lazer", 32, 32)
    build_prop("prop16.png", ["prop_01", "prop_02", "prop_03", "prop_29",
                              "prop_32"], 16)
    build_prop("prop24.png", ["prop_05", "prop_36", "prop_37", "prop_37"], 24)
    build_prop("prop32.png", ["prop_39", "prop_39"], 32)
    # Rolling barrel: the AS3 static barrel frame (prop_30) is
    # missing from the extraction, so kind-2 props previously rendered the
    # prop_39 gear substitute. The barrel_roll embeds ARE the real barrel
    # (20-frame rotation cycle); ship 10 evenly-sampled frames at 32x32 for
    # both the static pose (frame 0) and the roll animation.
    build_prop("barrelroll.png",
               ["barrel_roll%03d" % i for i in range(1, 21, 2)], 32)
    build_hpbar("hpbar.png")
    # GruntRider family: the 20-frame grunt_rider_walk cycle, stride 3
    # -> 7 frames (56x80 cells; true RGBA frames - no key_black). The
    # Armed subclass reuses the same sheet (its AS3 ctor imageSet IS
    # the walk frames); the twin GruntRiderCannon children get their
    # own 2-frame sheet (Rider_Cannon_Right + Rider_Cannon_Left,
    # 16x40; frame order = the stable vx side flag).
    # GruntRider family: the 20-frame grunt_rider_walk cycle, stride 3
    # -> 7 frames (56x80 cells; true RGBA frames - no key_black). The
    # Armed subclass reuses the same sheet (its AS3 ctor imageSet IS
    # the walk frames); the twin GruntRiderCannon children get their
    # own 2-frame sheet (Rider_Cannon_Right + Rider_Cannon_Left,
    # 16x40; frame order = the stable vx side flag).
    build("nest.png", frames("Nest_spawn", 4, 4), 32, 32)
    build("shop.png", frames("alien00", 4, 2), 24, 24)
    build("spawnpod.png", frames("egg0", 4, 1), 24, 24)
    build("bomber.png", frames("bomber_walk", 4, 5), 24, 24)
    build("bombersmall.png", frames("bomber_small", 4, 5), 16, 16)
    build("bull.png", frames("bull_walk", 4, 5), 32, 32)
    build("bullbat.png", frames("bat_bull", 4, 2), 24, 24)
    build("bullgunner.png", frames("bull_gunner", 1), 40, 40)
    build("hoverswarm.png", frames("bat0", 16, 1), 24, 24)
    # CritterJump: runner2_walk stride-2 (10) + runner2_jump arc (5).
    build("critterjump.png", frames("runner2_walk", 10, 2) + frames("runner2_jump", 5, 1), 24, 24)
    # Vent: 4 static variants (49x60 art -> 40x48 cells, LANCZOS like
    # bullgunner's 85x85). _mask files excluded: movement overlays only.
    build("vent.png", frames("vent_", 4, 1, "_mask"), 40, 48)
    # NestSwarm: Spawn_b021-035 crawl cycle (Spawn_b020 is missing from
    # the extraction; 38x60 -> 32x48 cells, vent precedent).
    build("nestswarm.png", frames("Spawn_b0", 15), 32, 48)
    # Goo splat: goo001-030 flight/splat/pool cycle (28x42 -> 24x40).
    build("goo.png", frames("goo", 30), 24, 40)
    # MountableTurret: single static frame (25x36 -> 24x40; the base-plate
    # child Mountable_Turret_Base is skipped - documented deviation).
    build("mountturret.png", frames("mountable_turret", 1), 24, 40)
    # GooTurret: snake_emerge001-009 (rise, frames 0-8) + snake_rest001-017
    # (firing cycle, frames 9-25); 46x70 -> 40x56. The original indexes
    # imageSet[17] of a 17-image rest set at fireFrame()==17 (AS3 holds the
    # last frame) - the port clamps to 16.
    build("gooturret.png", frames("snake_emerge", 9) + frames("snake_rest0", 17), 40, 56)
    # GooTurretSpawn: snake_b_emerge001-020 vomit cycle; 56x70 -> 40x56.
    build("gooturretspawn.png", frames("snake_b_emerge", 20), 40, 56)
    # Terran turret pair: FloorGun = emerge floor patch + deployed twin
    # gun (48x48 cells). The original's 17 emerge frames are near-identical
    # dark floor patches (RGB jitter only, identical alpha) - one stands in.
    build("floorgun.png", frames("floor_gun001", 1) + frames("floor_gun_turret", 1), 48, 48)
    # ScreamerTurret: mount plate + head composited on one canvas (both
    # 52x40 -> 48x40; the original draws the mount as a base child).
    _m = Image.open(frames("screamer_mount", 1)[0]).convert("RGBA")
    _h = Image.open(frames("screamer", 1, exclude="mount")[0]).convert("RGBA")
    _c = Image.new("RGBA", _m.size, (0, 0, 0, 0))
    _c.alpha_composite(_m)
    _c.alpha_composite(_h)
    _t = os.path.join(RES, "_screamer_comp.png")
    _c.save(_t)
    build("screamer.png", [_t], 48, 40)
    os.remove(_t)
    # Terran bolts: HulkBullet = additive particle bolt (5x22 -> 8x24, no
    # rotation); SpiderShot = spider_shot001 head (top 16px of the 5x77
    # tail strip -> 8x16).
    build("hulkbolt.png", frames("particle", 1), 8, 24, True)
    _s = Image.open(frames("spider_shot001", 1)[0]).convert("RGBA").crop((0, 0, 5, 16))
    _t = os.path.join(RES, "_spider_head.png")
    _s.save(_t)
    build("spidershot.png", [_t], 8, 16)
    os.remove(_t)
    build("swarm.png", frames("bat0", 4, 4), 16, 16)
    # Egg: 3 variants x 5 wobble frames (AS3 Egg uses curFrame 0..frameLimit,
    # max 4, of the egg1/egg2/egg3 arrays; egg3 frames are 52x52 -> 40x40).
    build("egg.png", frames("egg0", 5, 1) + frames("egg_spawn0", 5, 1) + frames("egg_spawn_b", 5, 1), 32, 32)
    build("cash.png", frames("cash_S", 1), 16, 16)
    build("shieldpk.png", frames("shieldpickup_01", 1), 16, 16)
    # TimeRechargePickup (AS3 ctor baseim = rechargepickup_01,
    # 16x16 single-frame randomSet; the minelayerglow child is
    # skipped - no child system)
    build("trech.png", frames("rechargepickup_01", 1), 16, 16)
    build_wpn("wpn.png")
    build_mine("mine.png")
    build_kamibot("kamibot.png")
    build_rebdroid("rebdroid.png")
    # ShootingBot companion (AS3 ShootingBot ctor base image)
    build("bot.png", frames("bot_shooter", 1), 32, 32)
    build("bullet.png", frames("blasterbullet_S", 1), 8, 8)
    build("ebullet.png", frames("trooperbullet_1", 1), 8, 8, True)


if __name__ == "__main__":
    main()