# Patches

If you've got the finished GBA ROM you can ignore the BPS files. They just let you make that same ROM from an older build. They won't change a save.

## BPS

Pick the matching [BPS patch](../patches/). Open [patcher.html](../tools/patcher.html) locally in your browser after downloading the source. Pick the base, pick one .bps and save the result. The patcher checks all three CRCs. It doesn't upload anything.

| Patch name contains | Start with |
| --- | --- |
| resized or proportional | PSC_0608_FM_R2_RESIZED.gba |
| scaled or merged-experiment | PSC_0608_FM_R2_SCALED.gba |
| rollback | The exact R26 ROM named by the patch. This restores the base. |

The original R2 archive still has the old MAINLINE and STAGE26 filenames for the resized and scaled bases respectively. The BPS patcher checks the contents, not the base filename.

Don't stack patches. Keep your originals. The retail GBA cartridge won't match either of those bases.

The command line version uses [Python 3](https://www.python.org/) with no extra packages. Use your actual file names.

    python3 tools/bps.py apply base.gba update.bps collection.gba
    python3 tools/bps.py make base.gba collection.gba update.bps

Choose a new output name each time. The second command verifies its own patch against the target before saving it.

## SuperFW

Back up your save first. Put the finished .gba and the matching .patch together on the card. Keep the stems identical, e.g. PSC_R26.gba and PSC_R26.patch. Check for hidden extensions in Windows. Use the sidecar for that exact build. The game uses 32 KiB SRAM. The SuperFW file supplies the WAITCNT edits and save type at load time. Leave the ROM intact. The DS launcher, desktop builds and emulators use the normal ROM.

If you change the build, regenerate the sidecar with [gba-patch-gen](https://github.com/davidgfnet/gba-patch-gen) and Python 3. The wrapper checks the Script build marker and SRAM detection. It leaves the in-game menu and RTC patches off. This command writes collection.patch beside collection.gba.

    PYTHONPATH=tools/gba-patch-gen/tools python3 tools/superfw.py collection.gba
    python3 tools/gba-patch-gen/tools/dump_patch.py collection.patch

The current ROMs produce 12 WAITCNT edits. Check the output again on hardware after any build change.
