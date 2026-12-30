# File viewers for Worldgroup: DOS and NT

C reconstructions of two shipped viewer DLLs. Both build byte-identical to the vendor file
(`cmp -s` exit 0). Last clean rebuild of both: 2026-12-22.

| | `dos/` | `nt/` |
|---|---|---|
| Product | Cheersoft Fileviewer 2.0b, Worldgroup 2 for DOS | Worldgroup Text File Viewer 1.00 for Windows NT |
| Built file | `dos/out/CHRVIEW2.DLL` | `nt/out/DANTXT.DLL` |
| Format | 16-bit NE, Phar Lap 286 DOS-Extender | 32-bit PE |
| Size | 24,213 | 8,192 |
| SHA-256 (built = reference) | `a43701854bda0951ef3039fc5fd63e596d6caa281ce6dd26c18d762570e514fa` | `1a106208335642745e1bc68e97fedc2b890b515c85aa1bf640cc7c5cca1a3cba` |
| `cmp -s` | exit 0 | exit 0 |
| Source | `dos/src/CHRVIEW2.C` | `nt/src/DANTXT.C` |

Both are third-party modules for Galacticomm's server; neither is Galacticomm's own code.

## Build

    cd dos && python3 -I tools/build.py
    cd nt  && python3 -I tools/build.py

Each run empties `obj/` and `out/`, builds, prints the size, SHA-256 and `cmp -s` status, and exits 0
only on an exact match. The scripts check the SHA-256 of the compiler, linker and main libraries first.
Nothing changes the DLL after the linker has written it.

`src/CHRVMSG.H` and `src/DANTXTM.H` (message numbers) are written by the builds from `ref/*.MSG`.

## Where the references come from

- `dos/ref/CHRVIEW2.DLL`: `Fileviewer 2.0 DOS.zip` > `CHRVIEW2.ZIP` > `CHRVIEW2.DLL` (dated 1996-04-15).
- `nt/ref/DANTXT.DLL`: `Worldgroup Text File Viewer (NT) [nt txt].zip` > `SETUP.EXE` (a Wise installer),
  the deflate stream at offset 0xfd22.

Both hashes were taken again directly from the archives. The archives were only read.

## Toolchains

**DOS**, under headless DOSBox Staging, with the kits mounted read-only:

- Borland C++ 4.52 `BCC`, TLINK 7.00. The reference's NE header carries linker version 6.1, which is what
  this TLINK writes. Borland C++ 3.1 (TLINK 5.1) gives different code and a different header.
- Flags: `-2 -P-c -d -mh! -h -Tt -DTSC_C -DPHARLAP -K -c -Ob -Oe -Os -k- -Ol -Op -g0`
- Link: `C0PHDLL` and `PHAPI` (Phar Lap, BC4 directory), then the Worldgroup 2.0 SDK's `GALIMP` and
  `GSBLIMP`; options `/Twd /s /n`. The .DEF file is the one word `PROTMODE`.
- Worldgroup 2.00 SDK headers.

**NT**, under Wine with `WINEPREFIX=nt/wineprefix` and `WINEDLLOVERRIDES=winemenubuilder.exe=d`:

- Borland C++ 5.0, files of February 1996: `BCC32`, TLINK32 1.6.72. The August 1996 kit's start-up code
  does not match.
- Flags: `-c -w- -3 -a4 -WM -D_RTLDLL -d -K -k- -DGCWINNT`; link `-Tpd -ap -c -m -V3.10`
- TLINK32 runs under libfaketime at 1996-11-15 15:42:22, the time in the reference's PE header.
- That kit's `INCLUDE` lacks `sys/`, so the run-time headers come from a later BC5 kit.

The kits are used in place from elsewhere in this workspace (paths at the top of each `build.py`), so the
builds do not run without the workspace.

## Checks

- `cmp -s` exit 0 and equal SHA-256 for both, from clean rebuilds.
- No inline assembler, and no run of three or more raw hex bytes, in `src/` (grep; the DOS build also
  enforces it).
- **Not done:** neither DLL has been loaded in a Worldgroup server.

## Notes on the source

Names are descriptive, except those in the export tables, message files and SDK. Identical bytes do not
prove identical source; several statements could be written another way and compile the same.

Forms that the exact match depends on (DOS):

- `tagfile`: a result variable, with `TSHFIN` falling through into `default`.
- `moveview`: the `return;` after the switch.
- `!(usaptr->ansifl&ANSON)`, not `== 0`; `base=name=path`; `?:` in `alcfiles`.

In NT `danread`, early returns instead of nested `else if`.

Vendor faults, kept because the bytes require them:

- DOS `dblpct` returns a pointer to a local buffer.
- DOS `viewname` opens its argument but records and lists `margv[0]`.
- DOS `addfile`, step 2 with no input: the prompt is prepared but `outprf` is not called.
- NT `danwrite`, `danxfer`, `danabort` contain empty `if`s; writes are always refused.

## Before sharing

`ref/` holds vendor files, and `gencode` (DOS) and `chkactv` (NT) contain the vendors' activation checks.
Keep this folder out of the clean-room repositories.

`dos/obj`, `dos/out`, `nt/obj`, `nt/out` and `nt/wineprefix` are generated. Nothing was committed.

The DOS archive also contains two DOS builds of DANTXT (11,294 and 10,524 bytes); they were not attempted.

## Readability polish and permanent audit (2026-12-22)

Both editions have consistent file banners and a complete purpose/side-effect contract
above each function. Vendor lifetime faults, filename bookkeeping, the omitted prompt send,
callback no-ops and intentional fallthrough are marked `(sic)` at their preservation points.
The NT module defines no private structs; its agent/module objects use SDK-defined types.

| DLL | Placeholder identifiers | Function address contracts | Private struct field offsets | Audit regression tests | Clean rebuild / literal `cmp -s` | Verified SHA-256 |
|---|---:|---:|---:|---:|---|---|
| `CHRVIEW2.DLL` | 0 | 50/50 | 16/16 | 17/17 pass | pass / exit 0 | `a43701854bda0951ef3039fc5fd63e596d6caa281ce6dd26c18d762570e514fa` |
| `DANTXT.DLL` | 0 | 8/8 | 0/0 | 17/17 pass | pass / exit 0 | `1a106208335642745e1bc68e97fedc2b890b515c85aa1bf640cc7c5cca1a3cba` |

Run from this directory:

```sh
python3 -I tools/audit.py --self-test
python3 -I tools/audit.py --rebuild
```

The ordinary audit command without `--rebuild` checks the current build. The file-viewer
entry point runs both editions. Each DLL's `tools/audit-results.json` records measured
coverage and the complete-file digest. Audit failures report rule names rather than C bodies.

Earlier verification established executable identity but did not enforce source readability
contracts. The new lexer-based audit checks every authored C/header file, pairs each function
with its own final `Original address:` line, verifies every private field's `+0xNN` annotation,
and rejects placeholder identifiers, unannotated jumps, assembly emitters and raw hex runs.
There are zero jumps, unauthorized assembly constructs or raw hex runs in these sources.
Mutation tests cover missing/wrong function contracts, missing/wrong offsets, extra functions,
message-number changes, split signatures, comments/literals and concatenated byte strings.

`tools/polish-evidence.json` freezes compiler-emitted `offsetof`/`sizeof` results and the
original MAP locations. Fresh linker maps check the public function locations. For private
NT functions, `tools/address-witness.MAP` was obtained from a separate diagnostic build
that exposed function linkage and was itself verified byte-identical before its addresses
were used. The source retains its shipped linkage. NT addresses include the verified
PE image base and code RVA. Evidence digests protect the witness maps and message constants;
token digests also confirm that source changes comprise identifier renames and comments.
Renew the evidence deliberately if changing executable C tokens or struct layouts.

All DLLs are untouched linker output and match the complete reference, including export
names/ordinals and headers. Existing compiler warnings remain the same categories.
Private startup routines are preserved without documenting their internal logic.
No third-party assets were added for this polish, and no git commits or pushes were made.
