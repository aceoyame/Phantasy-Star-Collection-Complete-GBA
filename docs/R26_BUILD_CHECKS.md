# R26 build checks, 30 December 2026

I built the merged ROM from the included tables after removing the editable dialogue folder in a separate working tree. It matched the ROM I was already using on the SuperFW build. I checked the other three layouts as well.

- The built-in table test regenerated the data from the source records and compared all three files byte for byte. Missing or damaged data stopped the build.
- The independent ROM decoder matched 192 dialogue entries and 339 town entries in each of the four builds.
- The merged ROM passed 8 PS I dialogue, 39 PS II dialogue and 30 menu checks in each of mGBA and VBA-M. I kept screenshots separate from the assertion counts.
- The forward BPS patches recreated the production ROMs. All four rollback patches recovered the matching R2 inputs.
- Linux, Windows and 3DS input checks selected the same dialogue fingerprint as the GBA ROM. I compiled the three dialogue modules for each target without the editable exports.
- Physical consoles, SuperFW hardware, Delta on iOS, Windows gameplay, listening and complete playthroughs are still open.

To check the scripts after building, run the following from the repo root.

    python3 tests/test_script_pack.py
    python3 tests/check_embedded_text.py out/*-verbatim-*-production.gba

For details on DS testing, see the [Tonoe regression](NINTENDO_DS.md#psiv-dungeon-crash-in-r26).
