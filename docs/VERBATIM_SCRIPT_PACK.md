# Generations dialogue

Building or playing the collection doesn't require the PS2 discs, a separate pack or a script switch on the command line. The default builders check the three included files against `source/ingame/generations_data.json` before they compile.

- `gen_counts.h` has the counts and menu labels.
- `gen_texts.h` contains the packed text, conditions, game tables and portable data.
- `gen_far.bin` holds the remaining text and dictionary for the GBA layout.

I kept the editable records and their mapping in [dialogue](../source/ingame/dialogue/). The text files named generations_ps1 and generations_ps2 supply the route definitions to the importer. A normal build never falls back to the old Adapted script. Original is still an in-game choice.

## Checking changes

Run these from the repo root.

    python3 tests/test_script_pack.py
    python3 source/ingame/gen_script.py --pack source/ingame/dialogue/pack.json --out work/check
    python3 source/build.py BASE out --production --preset merged-experiment
    python3 tests/check_embedded_text.py out/*merged*.gba

If you edit an export, update its SHA-256 in pack.json. Test custom tables by passing `--generations-pack source/ingame/dialogue/pack.json` to both builders. The portable builder checks the ROM's dialogue fingerprint. When adopting a change, replace the three table files together, refresh the hashes and pack fingerprint in generations_data.json, and update the expected filename and ROM hash in rebuild.sh. Run the checks again.

The comparison test recompiles the editable records and checks them against the included tables. The ROM check independently reads the conversation and town tables back from the finished GBA image.
