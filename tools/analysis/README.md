# Analysis tools

Scripts that map `MCX.EXE` 2.99.7.2601 (`game/disc/MCX.EXE`, see `docs/game-files.md`). They write into the
git-ignored `analysis-output/` or into `docs/`, never into the folder they are run from. Python scripts are stdlib
only; run them with `python3 -I` from the repo root.

The exe carries its own CodeView debug information (`docs/exe.md`), so every function's name, source file and line
come from the exe itself, not from guesswork.

## Rebuilding analysis-output/ from nothing

```
# Ghidra 12.1.4 and JDK 21 (Homebrew: ghidra, openjdk@21). GHIDRA_INSTALL_DIR is Ghidra's libexec folder.
G=$GHIDRA_INSTALL_DIR/support/analyzeHeadless
export JAVA_HOME=<JDK 21 home> GHIDRA_HEADLESS_MAXMEM=6G

# 1. The debug information as a table (every function and data address, source file, line, object file).
python3 -I tools/analysis/exeinfo.py symbols > analysis-output/debug-symbols.tsv

# 2. The Ghidra project. The PE loader applies the public names itself and the demangler turns them into
#    classes and signatures (about 1 minute).
mkdir -p analysis-output/ghidra-project
$G analysis-output/ghidra-project mcx -import game/disc/MCX.EXE
# Steps 2 to 4 take about 4 minutes in all.

# 3. What the loader leaves out: functions at every address the debug information knows, names for those,
#    and "Source: file:line (object)" in every function's plate comment.
$G analysis-output/ghidra-project mcx -process MCX.EXE -scriptPath tools/ghidra \
   -postScript ApplyDebugInfo.java "$PWD/analysis-output/debug-symbols.tsv"

# 3b. The structures of the exe's own debug information (docs/debug-types.h, from cvtypes.py) and the game
#     classes' layouts (docs/game-types.h, from class_fields.py) in place of the demangler's empty placeholders.
$G analysis-output/ghidra-project mcx -process MCX.EXE -noanalysis -scriptPath tools/ghidra \
   -postScript ApplyTypes.java "$PWD/docs/debug-types.h" "$PWD/docs/game-types.h"

# 4. Functions reached only through data pointers (vtables, callback tables), then every function's
#    pseudocode into analysis-output/decomp/0x<addr>.c, and analysis-output/functions.tsv. Each function it
#    makes is marked "Found by: a data pointer" in its plate comment, so a rerun still lists them.
$G analysis-output/ghidra-project mcx -process MCX.EXE -scriptPath tools/ghidra \
   -postScript DumpAll.java "$PWD/analysis-output/decomp"

# 5. The map: docs/symbols.csv and analysis-output/func2file.json.
python3 -I tools/analysis/symbols.py

# 5b. The module map's tables in docs/module-map.md, and analysis-output/modules.tsv.
python3 -I tools/analysis/modmap.py --mc2 <MechCommander 2's Source folder>

# 6. The full disassembly with names: analysis-output/mcx.asm.
python3 -I tools/analysis/disasm.py

# 6b. The platform inventory (needs mcx.asm and functions.tsv): docs/platform.md's tables and
#     analysis-output/platform-calls.tsv; and the x86-only instructions as Ghidra sees them.
python3 -I tools/analysis/platform.py
$G analysis-output/ghidra-project mcx -process MCX.EXE -readOnly -noanalysis -scriptPath tools/ghidra \
   -postScript FindInstructions.java "$PWD/analysis-output/x86-instructions.tsv" CPUID,RDTSC,PUSHFD,IN,OUT,INT3,FLDCW,EMMS,MOVQ

# 6c. The porting order's tables in docs/porting-order.md, and analysis-output/deps.tsv (needs mcx.asm,
#     functions.tsv and func2file.json).
python3 -I tools/analysis/deps.py

# 7. The REA snapshot (REA 6.7.0, which needs Node 24).
rea analyze game/disc/MCX.EXE --provider ghidra --snapshot analysis-output/mcx.snapshot.json --format json
```

Ghidra rejects a project path with a `.claude` component: from a worktree, give the main checkout's
`analysis-output/ghidra-project`.

## The scripts

| Script | What it does |
|---|---|
| `exeinfo.py summary` | The exe's header, compiler stamps (Rich header), imports, debug directory and CodeView contents. The evidence for `docs/exe.md`. |
| `exeinfo.py publics / modules / sources / symbols` | The debug information as TSV: public symbols with addresses; object files and their libraries; source files; and the joined table (address, kind, decorated name, source file, line, library, object) that the Ghidra script and `symbols.py` read. |
| `../ghidra/ApplyDebugInfo.java <symbols.tsv>` | Ghidra post-script: completes the loader's work from the debug information (above, step 3). Safe to rerun. |
| `../ghidra/ApplyTypes.java <header.h> ...` | Ghidra post-script: adds each generated header's structures at their offsets (one category per header, `/debug-types.h`, `/game-types.h`) and puts each in place of the demangler's empty structure of the same name (`PANE` for `_pane`, `BattleMech` for the class's placeholder) everywhere it is used. Safe to rerun. |
| `../ghidra/DumpAll.java <outdir>` | Ghidra post-script: makes functions at code pointers in the data sections that no function holds (16-byte aligned or after padding, so stray numbers don't count; list in `data-pointer-functions.txt`), then decompiles every function into `<outdir>/0x<addr>.c` (headed `// MCX.EXE 2.99.7.2601 @ 0x... name` and the source line) and lists them in `functions.tsv`. |
| `../ghidra/ReportSymbols.java` | Ghidra post-script: counts functions and symbols, and how many are named or still mangled. A quick check of the project. |
| `symbols.py` | `docs/symbols.csv` (every function and data symbol: kind, demangled name, signature, size, source file and line, decorated name) and `analysis-output/func2file.json` (each function's source file). |
| `modmap.py` | The tables of `docs/module-map.md` (every game object file by folder: source, functions, size, addresses, main classes, the MechCommander 2 file of the same name) and `analysis-output/modules.tsv`. Rewrites only between the doc's `<!-- modmap: ... -->` markers. |
| `platform.py` | `docs/platform.md`'s tables (every Windows, DirectX, MCI and Smacker call the game makes, by what the SDL layer stands in for, with its callers) and `analysis-output/platform-calls.tsv` (every site). Follows DirectX interface pointers to name their COM method calls. |
| `../ghidra/FindInstructions.java <out.tsv> <MNEMONICS>` | Ghidra post-script: every instruction with one of the mnemonics, and every write into `.text`, as Ghidra disassembled them (so data in `.text` doesn't count). |
| `deps.py` | `docs/porting-order.md`'s tables: which object files call which (inline header functions and stray method copies moved to their own homes), the rings and layers that gives, the porting steps (set in the script) and every call from a step into a later one (the hooks). Writes `analysis-output/deps.tsv`. |
| `disasm.py` | `analysis-output/mcx.asm`: Apple's objdump with every named address as a header and names beside the addresses instructions use. Grep this and `decomp/` before asking Ghidra or REA. |
