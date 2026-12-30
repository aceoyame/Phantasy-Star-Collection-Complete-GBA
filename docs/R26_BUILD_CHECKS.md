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

### Desktop binary relink

For the Windows and Linux desktop ZIP, I rebuilt the standalone frontends using the already released R26 core as the engine. No game program translation or ROM changes were made. The Linux program links to the existing .so with a relative library path. On Windows, the new frontend links to a separate engine DLL copied from the exact old core, adding seven collection API exports in a new read-only PE section. The tool verifies the old core hash, preserves every original section byte and all 25 original exports, and leaves the original RetroArch DLL untouched. The regular full-source build remains unchanged.

The Linux release executable started against the packaged R26 input with the SDL dummy video and audio drivers, accepted F2/F3/F4/F5, saved the new settings, and exited cleanly. The SDL synthetic renderer fixture and all 13 fixed UBSan fixtures also passed. The Windows executable links with MinGW-w64; its import table resolves to the new engine DLL. Native Windows execution is not verified: Wine failed before starting the guest, and the Windows test devices were offline. The 3DS renderer objects compile for ARMv6K with the included libctru headers; no new linked .3dsx was produced. The existing handheld ZIP is unchanged.

Build the two desktop frontends again from the exact previous desktop package with:

    bash tools/relink_desktop_display.sh /path/to/extracted-desktop/Ready out/display

This frontend-only relink requires the exact released cores, not donor ROMs. The full-source build procedure above is still the usual way to build the whole project.

### 1.0 3DS release build

Built the complete 3DS executable with the bundled devkitPro sources and ARM GCC, using the exact R26 collection input and all three verified donor inputs. The linked ELF contains the updated scaler and display panel functions. The 3DSX header and archive checksum were verified.

3DSX SHA-256: `6839e51f79a838f2b69458d956d0c87d2d80e150c6825ea857b1242bd1b6d3a2`

Handheld ZIP SHA-256: `0859afaee0819f514f730c0c9e2d918c3f6df7576c212dd8c5d39a4dcce8a076`

The handheld archive retains the original GBA and DS files. Physical 3DS testing remains outstanding.
