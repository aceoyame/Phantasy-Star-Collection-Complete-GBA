# R26 optional-input checkpoint

See [the shared input/build guide](../../tools/r26-inputs/README.md). The original ASTRA2 checkpoint remains the base; this additive maintenance patch applies cleanly after the two original patches. The existing checkpoint commit remains a rollback point. This source-only update has no supplied game ROMs or asset blobs. Windows and portable use a shared builder; the desktop overlay's runtime validation is updated as well.

Fresh test results: all six unit tests and the three runtime registry/link-reference cases passed; the two previous integrity suites passed (21 checks). Both exact R2 base lanes and the one-lane configuration passed input planning. No actual game ROM or production executable was produced by this maintenance pass.
