# Local verbatim dialogue import (Generation:1 / Generation:2)

## Status

The pack for both games is finished, see [SCRIPT_OPTION.md](SCRIPT_OPTION.md). It was read from the owner's discs by `tools/build_generation_pack.py`; every word in the ROM was compared with it, and it with the disc. This page is for whoever wants to change it or make another one.

Do not publish the pack, exported scripts, generated headers or ROMs.

## Steps

1. Obtain the English dialogue text exports from the owner's authorized files, preserving
   original source IDs, dialogue choice and speaker metadata. The importer does not
   extract ROMs, PS2 disc images or apply binary patches. A binary translation patch alone
   is not an export.
2. Export each title as UTF-8 JSON with an edition identifier and entries with a unique ID
   and the exact visible dialogue string. For example (synthetic test text, not game dialogue):

   ```json
   {"edition":"example test export","entries":[{"id":"test-001","text":"This is a test."}]}
   ```

3. In a private directory outside the repository, generate the entire destination template:
   ```sh
   python source/ingame/gen_script.py --template > /private/path/pack.json
   ```
   Remove an entire game key if no export is available for that title. Set `source` to the
   path of that title's export relative to the pack, and `sha256` to its SHA-256. For every
   destination, replace null with an ordered list of turns. A PS1 turn has
   `{"id":"test-001","speaker":"Tester"}`; a PS2 turn uses a portrait ID 0–7 or 23, or null
   for narration. PS2 TEXT overrides require null speaker. Preserve turn order and actual
   speaker; inspect all trigger conditions against the true scene. Null explicitly disables
   a destination without playing adapted words there. Do not choose unrelated destination
   IDs just to increase coverage.
4. Build (examples; supply paths on your machine):
   ```sh
   python source/build.py BASE_DIR PRIVATE_OUT --generations-pack /private/path/pack.json
   python source/portable/build_portable.py COLLECTION.gba PRIVATE_DESKTOP libretro --generations-pack /private/path/pack.json
   python source/portable/build_portable.py COLLECTION.gba PRIVATE_WINDOWS program --windows --generations-pack /private/path/pack.json
   ```
   GBA output names include the pack identity, and report records edition, source hash,
   mapped and omitted destinations, and unused source IDs. A portable build of such a
   ROM requires the exact same pack (verified via embedded SHA-256 marker); no silent
   fallback. The existing Original/Adapted setting becomes Original/Verbatim only for
   a title with mapped imported text. Always test with a fresh save or new game because
   scene seen-bits persist at the same indices across builds. Preserve existing save files.
5. Review `script-receipt.json`, test every imported route, and compare each page against
   its source. Keep the branch experimental until the actual script, mapping, capacity,
   save compatibility, GBA/Micro, Delta (VBA-M), mGBA, and portable/Windows are verified.

## Wording and capacity contract

Only whitespace is normalized and reflowed to the game window. Characters, capitalization,
apostrophes, punctuation, words and turn order are not rewritten. Unsupported glyphs,
too-wide words, oversize line replacements, invalid portraits, duplicate keys/IDs, missing
destination declarations, unknown IDs and hash mismatch fail closed. Fonts without
necessary glyphs need explicit renderer/font work before importing those entries. The
existing PSII original dialogue font does not support colons. No truncating dialogue to fit:
linker room and runtime buffer constraints are enforced. A full export may exceed GBA
capacity; expand the text tables and capacity deliberately rather than removing words.
The private build output contains generated headers and must not be committed.

## Regression tests

`python tests/test_script_pack.py` exercises the production importer and generator using
synthetic dialogue, negative cases and the actual C decompressor (when gcc is available).
Existing adapted-route emulator tests are not tests of imported scene accuracy. Actual
remake scenes need individual trigger and rendering tests once mapped.
