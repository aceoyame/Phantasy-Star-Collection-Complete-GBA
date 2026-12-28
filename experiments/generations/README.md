# Generations experiment — phase 1 (2026-12-28)

Parent is the R26 ASTRA2 checkpoint commit 0418190660b35315be832f45a37f729937fdf105. This patch is exclusively for the experiment branch.

PS1 Options and PS2 START now expose a Generations entry independent of cut content, debug, NG+ and the existing revival route. Selecting it opens an optional, read-only party resource overview with a PSC-designed low-health advisory (25% of maximum HP). It reports current HP and MP/TP, skips unoccupied or invalid entries, and never heals the party or changes progress, inventory, settings or saves. Normal Options remain available. Existing debug access checks and NG+ availability remain intact. This is an original quality-of-life feature inspired by remake-era convenience, not a reproduction of the PS2 remake or any of its story, art, music or exact game data.

Start from a verified checkpoint source tree. Run git apply --check followed by git apply with generations.patch. Copy generations_fixture.c to audit/ and execute bash /path/to/run.sh. The patch can be reversed; alternatively keep using the checkpoint branch.

Validation: isolated production-code fixture runs with UBSan, both passing. ARM7TDMI menu link for Mainline and Stage26 passed with 209 and 201 bytes remaining respectively (after reserving effect-color tables), and 936 bytes remaining in the lists section on each. No full ROM built, no gameplay replay, no Windows executable build. Actual menu accessibility, layout and hardware timing require integration QA. No remake resources bundled. Future work: user-selected original convenience mechanics or user-authored additions, tested independently.
