# Hot Wheels: Velocity X (HOTWHE) decompilation

Started from scratch with [decompdecomp](https://github.com/n-delic/decompdecomp) on [dtk-template](https://github.com/encounter/dtk-template),
the layout GameCube and Wii decomps use. Every build rebuilds `main.dol` and checks it against your copy, byte for byte.

## Building

1. Put your own copy of the game's `main.dol` in `orig/HOTWHE/sys/main.dol` (never commit it).
   SHA-1 of the rebuilt DOL: `227ec09f53e56159b836a4180f85efacde495db6` (`config/HOTWHE/build.sha1`).
2. Configure. With network access, `python configure.py` downloads dtk, objdiff, binutils, the
   CodeWarrior compilers and sjiswrap into `build/tools` and `build/compilers`. Offline, point it at
   tools you already have:

       python configure.py --dtk <dtk.exe> --objdiff <objdiff-cli.exe> --binutils <gc-wii-binutils dir> \
           --compilers <mwcc dir> --sjiswrap <sjiswrap.exe>

3. `ninja` splits the DOL (dtk, from `config/HOTWHE/config.yml`, `splits.txt`, `symbols.txt`),
   compiles `src/`, links, and checks the DOL hash. `ninja progress` prints the match summary;
   `objdiff` (objdiff.json) shows per-function diffs.

Notes:
- After renaming a unit in `splits.txt`, touch `splits.txt` and delete the old
  `build/HOTWHE/obj/<old>.o` and `build/HOTWHE/src/<old>.o`, or the link sees both copies.
- mwldeppc can occasionally hang; run long builds under a timeout (`timeout 2400 ninja`).
- Unit names, function and data names follow the symbol-only ELF of the game (`symbols.txt`
  `scope:local` = `static` in the source). Units that were `.cp`/`.cpp` originally are kept as
  `.c` until they are rewritten as real C++ classes (name mangling).

Compiler: CodeWarrior GC/1.3.2 by default; some units override `mw_version` (SDK, MSL, THP, lg).
