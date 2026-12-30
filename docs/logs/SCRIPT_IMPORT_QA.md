# R26 script-import correction — engineering evidence

Date: 2026-12-28. The supplied source archive contained adaptations, not the actual
Generation:1/2 translation exports. No actual remake dialogue was imported.

- Production importer tests: `python tests/test_script_pack.py`: 4 tests passed, including
  hash/invalid ID/absent mapping/unknown glyph/duplicate export ID/unsupported portrait/
  unsupported PS2 line colon subcases. Tests invoke the real generator and compile the
  C runtime decoder to compare every generated route (including explicitly disabled slots).
- ARM7TDMI link: mainline and Stage26, with and without adapted scripts — all four passed.
- Synthetic pack full GBA builds: mainline and Stage26, 32 MiB each; both linked and completed.
  The fixture was purely synthetic, with 1 mapped PS1 talk and 1 mapped PS2 talk and
  1 mapped replacement line. No game translation or private export was included in those
  builds; they are not release artifacts. The generated marker matched the reported pack hash.
- Linux and Windows portable libretro: built and linked using matching synthetic-pack GBA ROM
  with missing optional MD donors, simple launcher. Linux and MinGW Windows compilers
  compiled all 5 affected generation/menu translation units. MinGW completed the Windows DLL link; no Windows execution was attempted.
- Portable negative paths: missing pack and mismatched valid pack both rejected.
- Final plan-only run produced a digest-qualified build report filename.

Not tested: actual Generation:1 or 2 translations (not supplied); source-ID mapping
or scene accuracy; full script fit; imported dialogue gameplay on mGBA/VBA-M, real
GBA/Micro, Delta, Windows, or portable runtime. Incoming emulator screenshot hashes
should be regenerated/reviewed for the new displayed Adapted/Verbatim label. No prior
qualification was carried over to the imported script option. The full Windows
application has not been qualified. The original source archive and frozen branches
were not modified; these are isolated source-handoff changes only.
