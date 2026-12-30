# R26 build inputs (all maintained targets)

The R26 source-maintenance path works the same for Resized, Scaled, Linux/portable, Windows and 3DS. Missing **optional** files are not fatal. An available file with the wrong identity is not substituted for a correct one.

## Identify your own inputs

Run with Python 3.8+:

    python tools/r26-inputs/verify_roms.py /path/to/local/inputs --report input-report.json

The checker also inspects existing ZIP members without extracting them. Names are not used as proof of identity. The checker matches exact size, CRC-32 and SHA-256. It reports missing inputs, recognized archived collection controls, and unrecognized same-size files. Add `--strict` to require both reference GBA parents and all three optional MD donors. SHA256SUMS.txt and rom-inputs.json record the exact locally verified reference set. Keep ROMs in a separate private directory and never commit them. The manifest ZIP contains identifiers and the checker only. For a personal reference ZIP, use your own verified local dumps and your operating system’s archive command; include the manifest and SHA256SUMS.txt. Never distribute the game data with Git.

| Build target | Minimum current input | Optional |
|---|---|---|
| GBA Resized | Exact Resized R2 aggregate parent | Scaled parent |
| GBA Scaled | Exact Scaled R2 aggregate parent | Resized parent |
| Portable / Linux | One compatible built 32 MiB collection image | PSII+III+IV originals independently; any embedded TA group members |
| Windows | Same as portable | Same as portable |


Resized and Scaled are two lanes of one GBA source driver. A missing lane no longer prevents building the other. An individual GBA lane still requires its intact, hash-pinned aggregate input. GBA now accepts the same TA inclusion controls: `--adventures none` disables all eight, and `--ta-mask 0x84` selects only bits 2 and 7. Disabled rows retain the original indices for save compatibility, show MISSING in the launcher, and cannot dispatch. With mask zero, the builder skips the TA repair stages. Embedded payloads are retained in the fixed aggregate parent; this is an omission from play and repair work, not a raw-cartridge-only packer. Portable/Windows auto mode honors the written GBA selection marker. The portable/Windows pipeline needs the aggregate for PS I, Adventure, Gaiden and other shared assets; standalone cartridge imports for every game and a GBA build assembled independently from raw ROMs are not implemented. In particular the eight text adventures are embedded in the aggregate, and this builder does not accept individual external TA ROMs. `--adventures none` omits all eight from portable/Windows; `auto` omits genuinely missing entries, and malformed nonzero pointers are errors.

## Build R26

Follow the [current instructions](../../README.md). The source tree already includes the scripts, scene pictures and IV effects. The older prepare_source.py is for recreating the ASTRA2 checkpoint only.

The original R2 ZIP and older checkpoint files keep their original filenames and checksums. For new builds use RESIZED and SCALED; the build driver also recognizes the old names.
