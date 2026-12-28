# Generations option — phase 3 (experimental only)

PS I and II party planners now have a fourth gear view. It counts occupied equipment slots, including both hands if occupied, without claiming an empty slot is an error. HP advice takes existing status fields into account; down or invalid health retains precedence. These are original convenience additions, not copied remake content. The two existing patch phases remain prerequisites. The branch inherits GBA's selectable Text Adventures from the main source path.

Host navigation, state immutability, capacity, conditions, and invalid/duplicate-slot fixtures passed. ARM menu linkage fit Mainline and Stage26 with 29 and 21 bytes remaining after effect-colour data, and 308 bytes in the list region. This is a source candidate; it is not yet a qualified gameplay build.

Both 32 MiB TA00 GBA binaries were subsequently built from the prepared
source (see build-receipt.json). Fresh mGBA field tests in PS I and II on
both lanes traversed all four distinct views, wrapped to the exact initial
screen, closed the menu, and preserved the sampled party RAM region.
The two gear screens were visually checked. See runtime-smoke-*.json and
runtime_smoke.py. The runtime test depends on the owner QA test harness.
This is a menu smoke test, not a full PS I/II playthrough or remake parity
claim.
