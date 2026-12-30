# File Viewers (`CHRVIEW2.DLL (DOS) / DANTXT.DLL (NT)`)

Unified MajorBBS / Worldgroup source repository (DOS + NT + support utilities).

## Status Summary

| Field | Value |
|---|---|
| **Module / Game** | File Viewers |
| **DLL / Binary ID(s)** | `CHRVIEW2.DLL (DOS) / DANTXT.DLL (NT)` |
| **Version(s)** | WG DOS & NT |
| **DOS Platform** | Yes (BC++ 3.1/4.52 NE16) |
| **NT Platform** | Yes (BC++ 5.0 PE32) |
| **DOS Byte-Exact** | Whole-DLL Exact |
| **NT Byte-Exact** | Whole-DLL Exact |
| **Humanization** | Full |
| **Source Unification** | Already unified single `src/` with `#ifdef` (DOS + NT) |
| **Support Utilities** | None |

## Build & Verification

```bash
python3 build.py                 # build & verify all targets (DOS, NT, utils)
python3 build.py --target dos    # DOS only (or BUILD_TARGET=dos)
python3 build.py --target nt     # NT only  (or BUILD_TARGET=nt)
python3 build.py --target utils  # support utilities only
```

Original per-target handoff and recovery notes are preserved in `dos/`, `nt/`, `utils/`, or `docs/`.

## Known Original Bugs & DOS/NT Divergences (For Future Light-Patch Pass)

> Kept verbatim in this repository to preserve byte-exactness (`cmp -s` exit 0). Planned for cleanup in a future light-patch branch.

- **DOS→NT uppercase type macros / search-and-replace artifacts:** Uses `CHAR, INT, LONG, USHORT` (often from lazy DOS 16-bit `int`/`long` → NT Win32 search-and-replace porting).
- **Preserved original bugs / `(sic)` quirks:**
  - `CHRVIEW2.C`: /* (sic) Preserve the preceding completion case falling through to the default. */
  - `CHRVIEW2.C`: /* (sic) The vendor records parsed input even when the open used a supplied name. */
  - `CHRVIEW2.C`: /* (sic) The vendor records parsed input even when the open used a supplied name. */
  - `CHRVIEW2.C`: /* (sic) The vendor prepares this prompt without sending it. */
  - `CHRVIEW2.C`: /* (sic) The vendor returns a local buffer; keep the original lifetime bug. */
  - `DANTXT.C`: /* (sic) Retain the vendor callback and its empty conditional body. */

