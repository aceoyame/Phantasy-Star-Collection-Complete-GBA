# R26 build inputs (all maintained targets)

The R26 source-maintenance path works the same for Mainline, Stage26, Linux/portable, Windows and the separate Generations experiment. Missing **optional** files are not fatal. An available file with the wrong identity is not substituted for a correct one.

## Identify your own inputs

Run with Python 3.8+:

    python tools/r26-inputs/verify_roms.py /path/to/local/inputs --report input-report.json

The checker also inspects existing ZIP members without extracting them. Names are not used as proof of identity. The checker matches exact size, CRC-32 and SHA-256. It reports missing inputs, recognized archived collection controls, and unrecognized same-size files. Add `--strict` to require both reference GBA parents and all three optional MD donors. SHA256SUMS.txt and rom-inputs.json record the exact locally verified reference set. Keep ROMs in a separate private directory and never commit them. The manifest ZIP contains identifiers and the checker only. For a personal reference ZIP, use your own verified local dumps and your operating system’s archive command; include the manifest and SHA256SUMS.txt. Never distribute the game data with Git.

| Build target | Minimum current input | Optional |
|---|---|---|
| GBA Mainline | Exact Mainline R2 aggregate parent | Stage26 parent |
| GBA Stage26 | Exact Stage26 R2 aggregate parent | Mainline parent |
| Portable / Linux | One compatible built 32 MiB collection image | PSII+III+IV originals independently; any embedded TA group members |
| Windows | Same as portable | Same as portable |
| Generations experiment | Same inputs as corresponding target | Same optional inputs |

Mainline and Stage26 are two lanes of one GBA source driver. A missing lane no longer prevents building the other. An individual GBA lane still requires its intact, hash-pinned aggregate input. GBA now accepts the same TA inclusion controls: `--adventures none` disables all eight, and `--ta-mask 0x84` selects only bits 2 and 7. Disabled rows retain the original indices for save compatibility, show MISSING in the launcher, and cannot dispatch. With mask zero, the builder skips the TA repair stages. Embedded payloads are retained in the fixed aggregate parent; this is an omission from play and repair work, not a raw-cartridge-only packer. Portable/Windows auto mode honors the written GBA selection marker. The portable/Windows pipeline needs the aggregate for PS I, Adventure, Gaiden and other shared assets; standalone cartridge imports for every game and a GBA build assembled independently from raw ROMs are not implemented. In particular the eight text adventures are embedded in the aggregate, and this builder does not accept individual external TA ROMs. `--adventures none` omits all eight from portable/Windows; `auto` omits genuinely missing entries, and malformed nonzero pointers are errors.

## Prepare and build R26

The existing Git repository's historical source is retained. The R26 maintenance source changes are tracked as patches; a verified owner-supplied ASTRA2 Source QA archive is still required. It is not included in Git, and the current repository is not a fully standalone donor-only build. Use:
    
    python tools/r26-inputs/prepare_source.py /path/to/ASTRA2_SOURCE_QA.zip /path/to/r26-work

For the experiment branch only, append `--generations`. The preparer checks the archive SHA-256, applies the checkpoint patches, verifies the source-tree hash inventory, applies the optional-input patch and, if requested, the two experimental patches. It unpacks only source and overlay files plus the manifest. Do not put ROMs or generated outputs into the Git checkout.

From the prepared working tree:

    python source/build.py /path/to/base-dir /path/to/gba-output --plan-only
    python source/build.py /path/to/base-dir /path/to/gba-output --production

For a GBA build without the text adventures, append `--adventures none`; for a subset, append `--ta-mask MASK`. The partial output has a TAxx suffix and the build report records both lane masks. Use a new output directory for each build. Strict mode is `--require-all-lanes`. Supply the base filenames in SHA256SUMS.txt.

For portable desktop (one built collection image, not a raw MD ROM):

    python source/portable/build_portable.py /path/to/built-collection.gba /path/to/desktop-output --originals /path/to/optional-md-donors --adventures auto --plan-only
    python source/portable/build_portable.py /path/to/built-collection.gba /path/to/desktop-output --originals /path/to/optional-md-donors --adventures auto

Append `--windows` for the Windows cross-build. The same shared source handles incomplete game sets. The desktop overlay is available for existing overlay workflows; do not mix unrelated versions. `--adventures none` intentionally disables all TA entries. `--require-all-games` requires three matched MD originals and all eight embedded TAs. `--expected-sha256 HASH` pins the collection file. A missing game is disabled in the launcher and is not linked as an executable program. Each build writes an input/build report; an input plan is not a build success. Put ROMs, generated assets and binaries outside the repository.

## Validation

Synthetic host regressions cover every 8-bit availability mask, absent/corrupt TA data, exact donor identity, generated headers, runtime registry gates, launcher game-index stability, and references to selected compiled units. Both GBA base files passed size/CRC/SHA preflight; a single-lane plan passed. For the experiment, host fixtures cover read-only party health/resource and bag views, invalid/duplicate slots, navigation, and base menu mapping. ARM menu linkage passed for both lanes, with 65/57 bytes left in the code reservation after effect-colour data, and 480 in the lists reservation. Both TA00 GBA source builds completed as 32 MiB images and passed 16 blocked-confirmation checks, wrap navigation and a valid Adventure dispatch per lane on both mGBA and VBA-M. A two-title gate was independently tested on owner-supplied archived images using both emulators. Full desktop executable and wider gameplay/hardware qualification remain pending. Historical branch source is left intact; these common tools give each branch the same separate R26 preparation path.
