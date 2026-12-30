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

## Preservation & Rights Disclaimer

I claim **no ownership, copyright, or rights of any kind** over this software or this reconstructed source code. All rights remain with the original author(s) and rights holder(s).

This full decompilation is shared solely for historical preservation, education, bug fixing, and keeping decades-old software running on modern systems where the original source code is no longer publicly available. With modern LLMs, anyone can already decompile legacy binaries like this on their own—by sharing the finished reconstruction, I hope to save others from repeating the exact same compute-heavy experiments, wasting time, money, and electricity, and driving up power and GPU prices for everyone else.

- **If you are the original rights holder and lost your source code:** You are completely free to take this reconstruction and make it your own.
- **If you are the original rights holder and do not want this code hosted here:** Please contact me and I will gladly remove the reconstructed source code right away. If removed, I will replace it with a deterministic decompiler and script pipeline so that anyone who already owns an original binary can regenerate the code locally without needing an LLM—avoiding the wasted power, money, time, and hardware/energy cost of repeating the work.
