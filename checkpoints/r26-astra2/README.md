# R26 ASTRA2 source checkpoint (2026-12-28)

This source-maintenance checkpoint preserves both GBA lanes (Mainline and Stage26), shared portable source, and the Windows desktop overlay. The default branch's earlier R238 source remains intact. This is a candidate, not a release or a claim of a byte-identical rebuilt ROM.

The owner supplies the original ASTRA2 Source QA archive (SHA-256 102664c14d63e50078390ea6dc689f9a16162a4e25b927f9bca73b1c333a9660). Extract source/, desktop_overlay/ and manifest.json into a separate work directory. From that directory, apply pass2-cumulative.patch, then pass3-recovered.patch with git apply --check before each application. The first patch includes passes 1 and 2. The second reconstructs the prior pass 3 changes from its recorded source edits; the lost original archive and its exact audit fixtures could not be recovered. source-tree-sha256.json identifies the resulting files. controls.json identifies the four archived inputs and is not an output manifest for this checkpoint.

The existing source/build.py and source/portable/build_portable.py are the owner-provided build drivers. Windows uses the latter's --windows target; desktop_overlay is an alternate source overlay and must be applied consistently. No ROMs, generated assets, commercial game scripts, private download links or binaries are committed here.

This checkpoint does not prove native translation, full ROM linkage, emulator behavior or hardware compatibility. Keep both old lanes until selection. Experimental changes will be maintained on a separate branch.
