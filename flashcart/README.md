# SuperFW

Back up your save. If you're using the merged R26 build I use, copy [PSC_R26.patch](PSC_R26.patch) next to the .gba on the card. Keep both names the same up to the extension. If you have PSC_R26.gba and PSC_R26.patch, you're done. Don't apply this file with a BPS patcher.

I checked these production builds. The easiest way to tell them apart is the ROM's CRC32. For anything else use the [generator](../docs/PATCHES.md#superfw) on your own ROM.

| File | Layout | ROM CRC32 |
| --- | --- | --- |
| [PSC_R26.patch](PSC_R26.patch) | Merged | 2E429C3A, 7CF77058, 0D83053C |
| [PSC_R26-other-layouts.patch](PSC_R26-other-layouts.patch) | Mainline resized | 0F34875C, F0D4E59E |
| [PSC_R26-other-layouts.patch](PSC_R26-other-layouts.patch) | Stage26 scaled | E1503C53, B3E5D031 |
| [PSC_R26-other-layouts.patch](PSC_R26-other-layouts.patch) | Proportional | 9C81904A, 1A399A38 |

Both files use 32 KiB SRAM and 12 WAITCNT edits. The available space in the ROM differs between the two layouts. Neither enables the in-game menu. I checked the merged patch in an emulator with SuperFW's startup timing. I still need to try it on the actual cart.

Made with [gba-patch-gen](https://github.com/davidgfnet/gba-patch-gen/tree/b236c0084ffc5c236924c3ba3d5d4a8f53abe8c7) by David Guillen Fandos. Its [generator and patch program source](https://github.com/davidgfnet/gba-patch-gen/blob/b236c0084ffc5c236924c3ba3d5d4a8f53abe8c7/tools/patchtool/generator.py) are available under the [GPL](COPYING). The PSC wrapper is [here](../tools/superfw.py).
