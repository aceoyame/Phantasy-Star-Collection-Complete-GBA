# Phantasy Star Collection Complete

It always bugged me that the GBA got a Phantasy Star Collection and they left IV off of it. So I added IV. At some point I figured if I was going to call it complete I might as well put the Game Gear games and all eight of the Phantasy Star II Text Adventures on there as well.

That puts it at 14 games in one 32 MB GBA ROM. I still want this to work on an actual GBA, right down to the Micro. There are also Windows and Linux versions, RetroArch cores for both, and experimental DS and 3DS builds.

This is R26. I'm still testing it. Back up your save before trying a new build.

## What's on here

- **Phantasy Star I, II, III and IV.** They're on the first page of the launcher.
- **Phantasy Star Adventure and Phantasy Star Gaiden.** Both Game Gear games are under More Games.
- **Phantasy Star II Text Adventures.** Anne, Rudger, Kinds, Shilka, Amia, Huey, Eusis and Nei. They're under More Games too.

## What I've added

- **Dungeon maps.** Hit L in a dungeon in I through IV and you'll see where you are and where you've been. You can turn this off in each game's options. IV's world map is separate.
- **Script.** I left the original scripts selected by default. In I and II you can switch to Adapted for extra dialogue, scenes and party conversations. Pick Talk in the game menu or press L outside a dungeon. In II you can put the people you leave at home to work or have them train. III has an Improved option using [ExcalZ's retranslation](https://github.com/ExcalZ/ps3-retranslation).
- **Generations.** If you have the matching [disc dialogue pack](docs/SCRIPT_OPTION.md), I and II use Generations in place of Adapted. That adds the mapped remake dialogue, townspeople and quests. You don't need the pack to get the Script option.
- **Nei.** Yes, you can save her in II. You can do it on your first playthrough with either script. You have to actually take her places and talk to people. I put the [details here](docs/PLAYERS_GUIDE.md#saving-nei-phantasy-star-ii) if you want the spoilers.
- **Options and New Game Plus.** There are settings for things like experience, money, encounters and names depending on the game. Gaiden in particular needed an encounter rate option. I, II, III, IV and Gaiden have New Game Plus.
- **Text Adventure saves.** Hit Start at the command list to save, load or delete a save. Each of the eight has its own progress.
- **Phantasy Star IV.** Start brings up the menu with Save and Options. R is your party menu. I also kept a few different ways to size the battles since fitting a Genesis game on a GBA screen is a bit of a tradeoff.
- **DS and 3DS.** I put the dungeon map and party info on the bottom screen. The DS version runs the GBA ROM. The 3DS version is a separate build of the portable code.

The [player's guide](docs/PLAYERS_GUIDE.md) covers the controls and settings in more detail. Here's [what still needs testing](docs/OPEN_ISSUES.md).

## Building it

These commands use Debian 13 packages and Arm GCC 14.2. On Windows I'd do this in [WSL](https://learn.microsoft.com/windows/wsl/install). Run these commands from the top of the repo.

    sudo apt update
    sudo apt install build-essential git python3 python3-pil python3-numpy gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-dev z80asm

The packages are [build-essential](https://packages.debian.org/trixie/build-essential), [Git](https://git-scm.com/), [Python 3](https://www.python.org/), [Pillow](https://python-pillow.org/), [NumPy](https://numpy.org/), [Arm GCC](https://packages.debian.org/trixie/gcc-arm-none-eabi), [Arm binutils](https://packages.debian.org/trixie/binutils-arm-none-eabi), [Newlib headers](https://packages.debian.org/trixie/libnewlib-dev) and [z80asm](https://packages.debian.org/trixie/z80asm).

### GBA

This part is important. The current builder starts with the **FM R2 project builds**. A stock copy of Phantasy Star Collection won't work as the base. The ROMs aren't in Git.

1. Make a folder called `BASE`. Put `PSC_0608_FM_R2_MAINLINE.gba` and `PSC_0608_FM_R2_STAGE26.gba` in it. You only need Stage26 for the merged build.
2. Optional in the Git checkout. If you want the updated IV breath effects and Flash and Rajago timing, import the two drawings once with `python3 tools/import_poses.py /path/to/R26_Source.zip`. An R26 ROM with the breath fix works too. Skip this if you already have both .4bpp files in source/repairs. Without them the builder keeps the original effects.
3. Build the version you want. If you're just going to play it, this is the one I'd use.

    ```sh
    python3 source/build.py BASE out --production --preset merged-experiment
    ```

Look in `out` for the .gba. The merged version uses the Stage26 battle sizes and keeps the Mainline backgrounds for The Edge. If you want both of the older layouts, run the following instead.

    python3 source/build.py BASE out --production --require-all-lanes

That gives you Mainline (-resized) and Stage26 (-scaled). There's a [proportional preset and individual battle settings](docs/BATTLES_AND_BUILDS.md) as well. Leave off `--production` if you want the debug menus open from the start.

If you have the optional scene pictures, put them in `source/art/pictures`. The local Generations pack goes in `private_generation` at the top of the repo. The builder uses it automatically. The finished GBA ROM doesn't need either folder on the cart.

### Windows, Linux and RetroArch

Put the three matching Genesis images for II, III and IV in `donors`. [These are the hashes](source/portable/programs.py). The names don't matter. Set ROM to the actual .gba you just made. Keep it with the program as `collection.gba`, or load that same ROM as content in RetroArch.

    sudo apt install libsdl2-dev gcc-mingw-w64-x86-64
    ROM=out/PSC_R26-merged-experiment-production.gba
    python3 source/portable/build_portable.py "$ROM" out/linux program libretro --originals donors --require-all-games --simple-launcher
    python3 source/portable/build_portable.py "$ROM" out/windows program libretro --windows --originals donors --require-all-games --simple-launcher

[SDL2](https://packages.debian.org/trixie/libsdl2-dev) is for the Linux window. [MinGW-w64](https://packages.debian.org/trixie/gcc-mingw-w64-x86-64) builds the Windows files. For the original launcher graphics, run `bash tests/build_vbam.sh` first and leave off `--simple-launcher`. That builds [VBA-M](https://github.com/libretro/vbam-libretro) to capture the launcher. Press F2 to change the picture size and F11 for full screen in the standalone versions.

### DS and 3DS

For the DS, run the following from the same folder.

    sudo apt install autoconf automake libtool pkg-config libfreeimage-dev libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib
    bash source/nds/build.sh

Copy `source/nds/work/phantasy_star.nds` to your card and the GBA build to `/phantasy_star/collection.gba`. [DS setup](docs/NINTENDO_DS.md) has the rest. This fetches [GBARunner3](https://github.com/Gericom/GBARunner3), [libtwl](https://github.com/Gericom/libtwl) and [devkitPro tools and libnds](https://github.com/devkitPro). The extra packages are [Autoconf](https://www.gnu.org/software/autoconf/), [Automake](https://www.gnu.org/software/automake/), [Libtool](https://www.gnu.org/software/libtool/), [pkg-config](https://www.freedesktop.org/wiki/Software/pkg-config/), [FreeImage](https://packages.debian.org/trixie/libfreeimage-dev), [Newlib](https://packages.debian.org/trixie/libnewlib-arm-none-eabi) and [libstdc++](https://packages.debian.org/trixie/libstdc++-arm-none-eabi-newlib). I've included the DS changes and build scripts here. Build the runner locally.

For the 3DS, install [devkitARM and libctru](https://devkitpro.org/wiki/Getting_Started) or use the [included toolkit script](tools/make_3ds_toolkit.sh). Use the ROM and donors from the desktop instructions.

    python3 source/portable/build_portable.py "$ROM" out/3ds --3ds --originals donors --require-all-games --simple-launcher

Put the .3dsx and matching collection.gba in `/3ds/phantasy_star/`. See [3DS setup](docs/NINTENDO_3DS.md) for sound and controls.

### Patches

If you have the finished .gba you're done. A .bps is another way to get the same ROM from its matching R2 base. Pick one patch and start from a clean base every time. Download the source and open [patcher.html](tools/patcher.html) in your browser. It works offline. If you prefer the command line, use your actual .bps filename here.

    python3 tools/bps.py apply BASE/PSC_0608_FM_R2_STAGE26.gba merged.bps collection.gba

I put the [SuperFW .patch files here](flashcart/README.md). You can also [download both in one ZIP](flashcart/PSC_R26_SuperFW_Patches.zip). Put the matching .patch beside the .gba with the same name, for example `collection.gba` and `collection.patch`. Don't feed it to the BPS patcher. See [patch tools](docs/PATCHES.md).

## What I tested

I built this with the disc dialogue and again with just the R2 base. If you build the merged version from this checkout with just Stage26 you should get CRC32 `0D83053C`. With the disc pack, pictures and updated IV effects I got `2E429C3A`.

I ran the merged game in mGBA and VBA-M. I checked the Script options, menu rows, dungeon map switches and Nei's first playthrough route in both. I also checked the Linux core and moving saves between versions. I caught a [DS crash in IV](docs/NINTENDO_DS.md#psiv-dungeon-crash-in-r26) in the Tonoe basement. The same walk now works in the test build of melonDS and I can switch the bottom screen between the party and the map in all four games.

I still need time on the actual consoles, SuperFW, Delta and Windows. I haven't played all 14 games start to finish on this build. Back up your saves.

## Older builds

The [R26 checkpoint](https://github.com/aceoyame/Phantasy-Star-Collection-Complete-GBA/tree/r26-candidate/checkpoints/r26-astra2/), [Release 48](https://github.com/aceoyame/Phantasy-Star-Collection-Complete-GBA/blob/r26-candidate/Release48/BUILD.md) and [CP58 notes](https://github.com/aceoyame/Phantasy-Star-Collection-Complete-GBA/blob/r26-candidate/CP58_HANDOFF.md) are still here. The commands above use the current source directory.
