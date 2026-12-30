## About Phantasy Star Collection Complete

It always bugged me that the GBA got a Phantasy Star Collection and they left IV off of it. So I added IV. At some point I figured if I was going to call it complete I might as well put the Game Gear games and all eight of the Phantasy Star II Text Adventures on there as well.

That puts it at 14 games on one 32 MB GBA ROM. There are also Windows and Linux versions, RetroArch cores, and experimental DS and 3DS builds. To re-iterate, any platform that is not GBA is experimental and needs testing. Nothing bad should happen of course but I can't vouch for the quality of those yet as I did all of my testing in GBA


## AI Disclosure - This was an AI assisted project done over the course of 6 months with heavy personal involvement. 
This series of games is quite dear to me and I will be damned if it came out as slop. There are a few pieces of AI generated art in the added content I ported over that I would LOVE if someone replaced with handmade pieces. Those are placeholders derived from the Generations games as I do not have funds for paying for art unfortunately and I am well, not an artist.

## Licensing - Anyone is free to use any aspect of this for any purpose. This is for the people. I spent real time on it and I hope people enjoy it.

## What this project contains

- **Phantasy Star I, II, III and IV** They're on the first page of the launcher.
- **Phantasy Star Adventure and Phantasy Star Gaiden** Both Game Gear games are under More Games.
- **Phantasy Star II Text Adventures** All eight are under More Games too.
- **Native ARMcode** Future projects can based on this code to be free of any legal issues. Assets are still needed to be provided via way of roms. If you do not have any it should still compile just without the games you did not provide. A full romset is floating around. In case you want to use your own roms, the SHA256-sums of the roms needed is included here below.
- **GBA SuperFW patches** Needed that way you can run it on an actual GBA, those are here as well.

## What I've added

- **Dungeon maps** Hit L in a dungeon in I through IV and you'll see where you are and where you've been. You can turn this off in each game's options. 
- **Script changes** I left the original scripts selected by default. In I and II you can switch to Generations for extra dialogue, scenes and party conversations. Pick Talk in the game menu or press L outside a dungeon. III has an improved translation option using [ExcalZ's retranslation](https://github.com/ExcalZ/ps3-retranslation).
- **Generations** There are extra quests and conversations when you select the Generations script in I or II. That includes the town dialogue and shopkeepers.
- **Names** There is a toggle in all the games to use the Japanese names for characters instead of their English names
- **Options and New Game Plus** There are settings for things like experience, money, encounters and names depending on the game. I, II, III, IV and Gaiden have New Game Plus.
- **Text Adventure saves** Hit Start at the command list to save, load or delete a save. Each of the eight has its own progress.
- **Phantasy Star IV** This is a complete new port optimized heavily for the GBA. This is where my project started from initially. As a port of IV.
- **Cut Content** I tried to restore as much known beta and cut content as possible. This is an optional toggle in the game options. This includes things like enemies removed in Phantasy Star IV's localization, a couple of spells in II and the snowgem in III. The gem is placed in the game and is functional.
- **Ryuka / Maps** Again, toggle-able. I took a little inspiration from when I played DQ XI again recently to have locations show up on the map if enabled. The map only shows where you have been. Helps that apparently maps were cut content. I used the one motavia map that was there, restored the missing sections of the dezoris map and of course had to make one for Rykros.
- **Improved sound** Sound has been improved in the Phantasy Star II and III GBA roms we had. Sound quality was a known issue with this game. Addtionally, we are now using the SMSPower translation version of the game. The biggest reason was because the version bundled with the collection originally, it did not have any FM support. The collection had PS1 emulated originally so we swapped out the rom and added FM support. For reference, PS II and III were using AOT motorola 68k translation and thus could not have a direct rom swap to improve their sound. I had to improve the sound driver.
- **PC, Linux and Retroarch cores** My biggest goal was preservation by making new source code, especially with newer architectures that do not require knowing how the VDP works along with Motorola 68k or z80 assembly. We now have native arm code. With that said, I have built versions for what I could.
- **DS and 3DS.** I put the dungeon map and party info on the bottom screen. The DS version runs the GBA ROM. The 3DS version is a separate build of the portable code. I will be improving the DS one by hand next as I actually have a DSi I obtained a while ago as well. The 3DS one is basically just a shell that punts the whole GBA one into ram since it's so much more powerful than the GBA.

The [player's guide](docs/PLAYERS_GUIDE.md) covers the controls and settings in more detail.

## Building it - This needs a complete overhaul here but, it IS build-able right now. Hate to say it but telling an AI what to do with this is probably the easiest at the moment. I need to clean up the build a lot. I wanted to get this 1.0 build out for the new year as a gift to everyone.

These commands use Debian 13 packages and Arm GCC 14.2. On Windows I'd do this in [WSL](https://learn.microsoft.com/windows/wsl/install). Run these commands from the top of the repo.

    sudo apt update
    sudo apt install build-essential git python3 python3-pil python3-numpy gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-dev z80asm

The packages are [build-essential](https://packages.debian.org/trixie/build-essential), [Git](https://git-scm.com/), [Python 3](https://www.python.org/), [Pillow](https://python-pillow.org/), [NumPy](https://numpy.org/), [Arm GCC](https://packages.debian.org/trixie/gcc-arm-none-eabi), [Arm binutils](https://packages.debian.org/trixie/binutils-arm-none-eabi), [Newlib headers](https://packages.debian.org/trixie/libnewlib-dev) and [z80asm](https://packages.debian.org/trixie/z80asm).

### Which ROMs do I need? 

LINK: https://drive.google.com/file/d/1OZk4_HP6gUC38d4NKKcJVD8yjRgKouna/view?usp=sharing This is the archive I have of the roms needed. This will be made available in other spots for a while and then removed to give it time to propogate.

If you're just building the merged GBA version, all you need is the scaled R2 file. The resized R2 file is for the resized and proportional layouts. The build accepts the old filenames in the ZIP or the renamed files, PSC_0608_FM_R2_RESIZED.gba and PSC_0608_FM_R2_SCALED.gba. These are earlier builds of this project. The retail GBA cartridge won't work here. The desktop, RetroArch and 3DS builds also use the three Genesis ROMs below.

I keep mine in `PSC_R26_ROMs.zip`. These are the exact filenames and SHA-256 sums so you can check what you've got. The ROMs aren't hosted in this repo. You can use loose files. The ZIP hash changes if you repack it, even if the ROMs are identical.

| ZIP or file inside it | What it's for | SHA-256 |
| --- | --- | --- |
| `PSC_R26_ROMs.zip` | Whole archive | `379f34859190cda9ea5e35abb7ff60d6a3fec5254c9cd4aae5809958bbaa0d9a` |  THIS IS A WHOLE ZIP. YOU WILL BE ABLE TO FIND IT
| `BASE/PSC_0608_FM_R2_MAINLINE.gba` | Resized and proportional | `8132c80bb6bcbb81091727e26672f9597f5726063e2f9d6d45ba9241a4fdf38f` |
| `BASE/PSC_0608_FM_R2_STAGE26.gba` | Merged and scaled | `2745b6fa6756928254bb3ac636591bdea89a64043217245675fe94d398b9d971` |
| `donors/ps2.bin` | Phantasy Star II, USA/Europe Rev A | `a0bd97f5aaa67301923ccc367511606bd3471ea9542919165311d4a23a2b696b` |
| `donors/ps3.bin` | Phantasy Star III, USA/Europe/Korea | `cb837a2b10b8d219d844a55d8ec25581a57152f5ee8361ab62389354170a21d5` |
| `donors/ps4.bin` | Phantasy Star IV, USA | `511f35cc11f88316f8b8940e28ab298bd75a4da193672a80172884d6eb913b6a` |
| `Ready/GBA/PSC_R26.gba` | Finished merged ROM | `f5cb0beed8f42c0f43a93e7bf9ed971d01d90e539d9e94bf72d7232ab0e7b877` |
| `Ready/GBA/PSC_R26.patch` | Matching SuperFW patch | `7aed5d636e683a172ca2e089400d01fbace481d9dc1a084b8daabed691385e0a` |

The [checksum list](tools/r26-inputs/R26_SHA256SUMS.txt) covers the ZIP and each ROM. The ZIP also has `ROM_SHA256SUMS.txt` and `ROM_INSTRUCTIONS.txt`. Run `sha256sum -c ROM_SHA256SUMS.txt` where you extracted it. To check a folder of your own files or ZIPs, run `python3 tools/r26-inputs/verify_roms.py /path/to/folder`.

### GBA

1. Put the R2 files in `BASE` next to this README. If you have the ZIP, extract it here and the folders will line up.
2. Run `bash rebuild.sh gba` for the merged version. This checks the finished ROM against the hash above. For all four layouts run `bash rebuild.sh gba-all`.
3. Look in `out` for the .gba. I use the merged one. It has the scaled battle sizes and bosses and keeps the resized backgrounds for The Edge.

I included the scene pictures, IV effects and both Generations scripts. The game starts on Original. Choose Generations under Script in I or II, or Improved in III. You can change it back whenever you want.

If you want to change the [battle settings](docs/BATTLES_AND_BUILDS.md) yourself, these are the regular build commands. Leave off `--production` to have the debug menus open from the start.

    python3 source/build.py BASE out --production --preset merged-experiment
    python3 source/build.py BASE out --production --require-all-lanes

### Windows, Linux and RetroArch

Put the three matching Genesis images for II, III and IV in `donors`. [These are the hashes](source/portable/programs.py). The names don't matter. Set ROM to the actual .gba you just made. Keep it with the program as `collection.gba`, or load that same ROM as content in RetroArch.

    sudo apt install libsdl2-dev gcc-mingw-w64-x86-64
    ROM=out/PSC_R26-merged-experiment-verbatim-5ae4fbbac78a-production.gba
    python3 source/portable/build_portable.py "$ROM" out/linux program libretro --originals donors --require-all-games --simple-launcher
    python3 source/portable/build_portable.py "$ROM" out/windows program libretro --windows --originals donors --require-all-games --simple-launcher

[SDL2](https://packages.debian.org/trixie/libsdl2-dev) is for the Linux window. [MinGW-w64](https://packages.debian.org/trixie/gcc-mingw-w64-x86-64) builds the Windows files. For the original launcher graphics, run `bash tests/build_vbam.sh` first and leave off `--simple-launcher`. That builds [VBA-M](https://github.com/libretro/vbam-libretro) to capture the launcher. The standalone versions have display settings that are saved between sessions.

| Key | What it does |
| --- | --- |
| F2 | Switch between integer scaling, 4:3, full window and original aspect ratio |
| F3 | Switch between nearest-neighbor and smooth texture filtering |
| F4 | Scanlines off, light or strong |
| F5 | Cycle window resolutions (640×480, 960×720, 1280×960, 1920×1080) |
| F11 | Toggle fullscreen at the desktop resolution |

RetroArch already provides these settings through its Video and Shader menus.

If you've already got the December 30 desktop ZIP, you can also update just the standalone window frontends without rebuilding the game engine. Extract the desktop ZIP and run `bash tools/relink_desktop_display.sh /path/to/Ready out/display` from the source directory with GCC, SDL2 development headers and MinGW-w64 installed. Copy the outputs into their corresponding Ready folders. The Windows frontend needs the new engine DLL in the same folder. Both original RetroArch cores stay unchanged. See [the build checks](docs/R26_BUILD_CHECKS.md) for what was tested.

### DS and 3DS

For the DS, run the following from the same folder.

    sudo apt install autoconf automake libtool pkg-config libfreeimage-dev libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib
    bash source/nds/build.sh

Copy `source/nds/work/phantasy_star.nds` to your card and the GBA build to `/phantasy_star/collection.gba`. [DS setup](docs/NINTENDO_DS.md) has the rest. This fetches [GBARunner3](https://github.com/Gericom/GBARunner3), [libtwl](https://github.com/Gericom/libtwl) and [devkitPro tools and libnds](https://github.com/devkitPro). The extra packages are [Autoconf](https://www.gnu.org/software/autoconf/), [Automake](https://www.gnu.org/software/automake/), [Libtool](https://www.gnu.org/software/libtool/), [pkg-config](https://www.freedesktop.org/wiki/Software/pkg-config/), [FreeImage](https://packages.debian.org/trixie/libfreeimage-dev), [Newlib](https://packages.debian.org/trixie/libnewlib-arm-none-eabi) and [libstdc++](https://packages.debian.org/trixie/libstdc++-arm-none-eabi-newlib). I've included the DS changes and build scripts here. Build the runner locally.

For the 3DS, install [devkitARM and libctru](https://devkitpro.org/wiki/Getting_Started) or use the [included toolkit script](tools/make_3ds_toolkit.sh). Use the ROM and donors from the desktop instructions.

    python3 source/portable/build_portable.py "$ROM" out/3ds --3ds --originals donors --require-all-games --simple-launcher

Put the .3dsx and matching collection.gba in `/3ds/phantasy_star/`. Tap Display on the bottom screen to change scaling, texture filtering, scanlines or the size of the viewport. See [3DS setup](docs/NINTENDO_3DS.md) for sound and controls.

### Patches

If you have the finished .gba you're done. A .bps is another way to get the same ROM from its matching R2 base. Pick one patch and start from a clean base every time. The [patches and rollbacks](patches/) cover all four layouts. Download the source and open [patcher.html](tools/patcher.html) in your browser. It works offline. If you prefer the command line, use your actual .bps filename here.

    python3 tools/bps.py apply BASE/PSC_0608_FM_R2_STAGE26.gba patches/PSC_R26-merged-experiment.bps collection.gba

Run `bash rebuild.sh superfw` to rebuild the merged ROM and generate the matching patch with the [included generator](tools/gba-patch-gen/). I put the [SuperFW .patch files here](flashcart/README.md). You can also [download both in one ZIP](flashcart/PSC_R26_SuperFW_Patches.zip). Put the matching .patch beside the .gba with the same name, for example `collection.gba` and `collection.patch`. Don't feed it to the BPS patcher. See [patch tools](docs/PATCHES.md).

The separate `PSC_R26_SuperFW.zip` has the same ROM and patch in its top folder as `PSC_R26.gba` and `PSC_R26.patch`. The hashes for those two files are in the table above. The ZIP's SHA-256 is `1c30d6f621a720851171c291209037e866f2f74ce373dac706346f357136e5f7`.

### SHA-256 for all four production builds if built correctly.
| File | SHA-256 |
| --- | --- |
| `PSC_R26-resized-verbatim-5ae4fbbac78a-production.gba` | `a69b23857e0227bb8d75db6b5055c50e79ea7653ee934cd164116a07c86e1912` |
| `PSC_R26-merged-experiment-verbatim-5ae4fbbac78a-production.gba` | `f5cb0beed8f42c0f43a93e7bf9ed971d01d90e539d9e94bf72d7232ab0e7b877` |
| `PSC_R26-proportional-verbatim-5ae4fbbac78a-production.gba` | `1c9a01e4ffaa24c5e64b925d2d1e626246af57a89832314deeb4d9f277c2e529` |
| `PSC_R26-scaled-verbatim-5ae4fbbac78a-production.gba` | `16485547e6686dfe0b6d776bafbcf160058a714e15230eb414f03fd7bfd782f7` |

## Older builds

The [R26 checkpoint](https://github.com/aceoyame/Phantasy-Star-Collection-Complete-GBA/tree/r26-candidate/checkpoints/r26-astra2/), [Release 48](https://github.com/aceoyame/Phantasy-Star-Collection-Complete-GBA/blob/r26-candidate/Release48/BUILD.md) and [CP58 notes](https://github.com/aceoyame/Phantasy-Star-Collection-Complete-GBA/blob/r26-candidate/CP58_HANDOFF.md) are still here. The commands above use the current source directory.
