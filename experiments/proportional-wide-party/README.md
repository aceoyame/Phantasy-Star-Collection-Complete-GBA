# Stage26 coherent wide-boss scale — experimental

This is an opt-in source-only candidate, separate from the main release and
Generations branch. It does not change Mainline.

After preparing the R26 source using the normal repository bootstrap, apply
`wide-party-scale.patch` from this directory to the prepared source (the root
containing `source/`). Run the same documented GBA build command with
`--coherent-wide-party` added. Stage26 output gets the suffix
`_WIDECOHERENT`; Mainline remains unchanged. The existing optional TA
selection and absent-lane behavior remain available.

Stage26's wide boss path uses 6px enemy/background cells instead of 8px for
IDs 130–135, 139–140, 152. Default party tiles retain 8px cells. This candidate
uses 6px party tile sampling in those battles, keeping the battle party
centres, feet baseline, original pose cache and redraw footprint. It also
uses the matching smaller swing sprite footprint. Neither Igglanova nor
Guilgenova is in the wide-boss category.

Evidence: built Stage26 from a verified aggregate parent, with Mainline absent
and all eight TA entries disabled (CRC32 DA1C3B44, SHA256
fe95810a961a63c240d7a43b7fc2fb4afe080fcd3cd32fc55d286c51a7b47670).
Fresh mGBA debug replays selected all nine wide-boss IDs and the two
ordinary-boss controls, verified the selected enemy and three-member party,
and produced screenshots in both the baseline and candidate. Both ordinary
controls (12, 13) were pixel-identical. Wide-boss static party size changes
are visible. Enemy and background animations may be at different phases.
No full combat, damage, animation, all party size, original hardware,
or Genesis parity qualification has been performed. Do not promote yet.

The GBA build still needs at least one verified aggregate GBA parent; this
is not a raw independent donor-ROM assembler. No game images or ROM data
are included here.

Independent VBA-M debug replays also verified the exact enemy IDs 12, 130
and 132 and the same party count on both builds. Igglanova (12) was
pixel-identical before and after on VBA-M too. The other two captured frames
differ as expected. See the accompanying per-core receipts. These are
entry/display smoke tests rather than complete battle completion.
