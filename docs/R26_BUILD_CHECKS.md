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

## Display settings and renamed layouts

Run `bash audit/run_display_regressions.sh`. It uses synthetic frames rather than game content, covering all 108 combinations of scale mode, texture filter, scanlines and handheld viewport, and checks the display panel touch targets. It also verifies the resized/scaled preset names, unique combinations, output filenames and legacy R2 filename aliases.

The SDL2 dummy-video runtime test also checks the actual rendered scanline pixels, filtering, window size and hotkeys. The save fixture checks both old and new desktop display settings. All 13 existing fixed regression fixture executions passed with UBSan.

The updated standalone Windows frontend compiles with MinGW-w64, Linux frontend with SDL2 development headers, and 3DS frontend with ARM GCC and the included libctru headers. This is frontend verification, not a new end-to-end game build or a test on handheld hardware. The DS's existing near-full-screen renderer is unchanged.
