# ABL, the mission and AI scripts

ABL is the small Pascal-like language the game's missions and AI are written in: each mission has a script, each
warrior (every unit's pilot) a "brain", and two libraries hold shared functions. The game compiles every script it
needs when a mission loads, into a compact code its interpreter then runs. This page is the compiler half
(MC1-49); running the code (Ablexec's run half, Ablxexpr, Ablxstmt, Ablxstd) is MC1-50.

The original's sources were `L:\mcx\abl\` (the exe's debug names): Ablscan (the scanner), Ablsymt (the symbol
tables), Abldecl (declarations), Ablexpr and Ablstmt (expressions and statements), Ablrtn (the interface and the
routines), Ablenv (modules and registries), Ablerr (errors), Ablexec (its compile half: the code buffer) and Ablstd
(the built-in functions' argument checks). Their ports are `src/abl/`, every function with its address.
MechCommander 2's source (2006) has a later ABL; it was a cross-check only, never copied.

## What the game does

`Mission::init`, for a mission:

1. `ABLi_init` with `system.cfg`'s sizes: a symbol table heap of 1,023,999 bytes, a stack heap of 511,999, a code
   heap of 307,199, a run-time stack of 20,479, a code buffer of 51,199, 200 modules and 1,000 static variables; no
   debug information, no debugger, no profile.
2. Each library in the mission file's `[ABLibraries]` (`Library0="orders"`, `Library1="miscfunc"` in 103 of
   the 108 missions) through `ABLi_loadLibrary`: `data\missions\<name>.abx`.
3. The mission's `[Script] ScenarioScript` (`data\missions\<name>.abl`) through `ABLi_preProcess`, and a module
   instance of it named "Scenario", with `step` (+0x3c) set to 1.
4. For each warrior (`[Warriors] NumWarriors`, `[WarriorN] Brain`), in `MechWarrior::setBrain` (0x006a2ec0):
   `data\missions\warriors\<brain>.abl` through `ABLi_preProcess` (a brain used by several warriors is compiled
   once; the later ones find it registered) and an instance named "Pilot <brain>".

Each instance is made the same way: `ABLModule::operator_new(0x48)` from `systemHeap`, the constructor written
out inline (id -1, an empty name, handle -1, no static data, +0x2c..+0x44 zero; `returnVal` left as the heap had
it), `init(handle)`, then `setName`. When the mission ends, `ABLi_close` frees everything.

## Memory

FIX (A). The compiler builds everything in three heaps of its own (`AblSymTableHeap`, `AblStackHeap`,
`AblCodeHeap`, the game's `UserHeap`s) and the module instances in `systemHeap`, and in the original links them
with pointers. The port keeps every record exactly as laid out (`src/abl/ablgen.h` has the layouts and offsets),
with each link a 32-bit address, and puts each heap at the address the original's had (`docs/heaps.md`), so a
compiled script's heaps are the same bytes in both. `ablAt` turns an address into memory; an address in none of
the heaps stops the program, where the original would read whatever was there. The one static object a heap points
to, `DummyType` (the type of anything undefined), keeps its original address, 0x007d6b28.

A type of 0 is read in the original at addresses 0..0x1b (a crash). That happens only after an error or with a
function of no type used as a value; here it reads as an empty type (`typNone`). The other places the original
reads or writes past its own memory are guarded the same way and listed in `docs/fixes.md`.

## Starting ABL

`ABLi_init` (0x00623f40) sets every ABL global to its start (the flags: assert and print off, the string
functions on, debug information on until a compile sets it, a loop limit of 100,001), makes the three heaps, the
code buffer (in the code heap), the static variables' size table and the run-time stack (in the stack heap), fills
the scanner's character table, enters the built-in types, constants and functions in the module level's symbol
table, and makes the module registry (`maxModules` entries) and the library registry (10). Asked for the debugger
(the game never is), it stops with a Fatal: the debugger (`abl\Abldbug`) isn't ported.

## Reading the source

The scanner reads a line at a time into a 2,048-byte buffer (`sourceBuffer`), through the game's `File` (so loose
files and the FastFiles both work, `docs/fastfile.md`). At most six files are open at once (the script and its
includes) and 256 read in all; the end of a file is the character 0x7f. `//` comments run to the end of the line,
`/* */` to the closing `*/`. Names are lowercased (A to Z only) before they are looked up, so `Order1Status` and
`order1status` are one name, and so are `T` and `t`.

## Tokens

The reserved words are looked up by length (`reservedWordTable`, 0x0078c0f8). Some tokens have no word: "orders",
"of", "div", "endvar", "endcode", "elsif" and "return" scan as identifiers. `return` is a built-in function;
`elsif` ends a statement but nothing parses it, so it is always an error. A word, a '.' and another word are one
name ("orders.attack": a library's function), except after `endmodule` or `endlibrary`. Anything after the module's
closing '.' is error 66, whose message comes from the run-time table ("Value out of range"): the syntax messages
stop at 61 and the run-time ones follow them in memory.

## Numbers

Digits are added up as a float, one at a time (`value * 10 + digit`, rounded to a float each step); past 20 digits
they are only counted. An integer is that float through `_ftol`, which wraps past 2^31, so 99999999999 compiles as
some other integer; only 0x80000000 itself is "out of range". The exponent never parses: after the 'e' the code
looks at the 'e' itself again, so `1.5e3` is error 7, "Invalid exponent". A number at the very end of a file (no
newline after it) is error 7 too: the end-of-file character is read as an exponent.

## Directives

`#` and a word, anywhere a token can be:

- `#include "file"` opens the file as named; `#include_ "file"` opens it beside the module's first source file
  (how the disc's scripts include `UBInit.abi`, `OConst.abi`, `MiscFunc.ABI`). A missing file is error 3; no
  string after it is error 60. The include's text takes the rest of the line's place: whatever followed the
  directive on its line is dropped.
- `#assert_on`, `#assert_off`, `#print_on`, `#print_off`, `#stringfuncs_on`, `#stringfuncs_off`: while one is off,
  a call to `assert`, `print` or `concat` is checked but leaves no code. `assert` and `print` start off (the game
  has no debugger) and `concat` on.
- Any other word is error 61.

## Symbol tables

Binary trees by name, one per scope, in a display of three levels: 0 the built-ins (and eternal variables), 1 the
module, 2 a function. A deeper scope is error 17 and ends the program. Each node (0x4c bytes) is
a name, its kind (constant, type, variable, value or `@` reference parameter, function), its type, and the kind's
details (a constant's value, a variable's offset, a function's parameters, locals, table and code). A name looked
up and not found is error 13, and is then entered as an undefined name of `DummyType`.

Numbers and strings in the code are entered in the module's table too, once per spelling (the text itself as the
name). A library's names are
reached as `library.name`; every module records the libraries it used (25 at most in the original, see
`docs/fixes.md`).

## Built-in functions

`initSymTable` enters 195 names, in the order they enter the tree: ABL's own (`return`, `print`, `concat`, `abs`,
`random`, `round`, `sqrt`, `trunc`, the module and loop functions, `fatal`, `assert`) and the game's (the unit, group,
order and mission functions the scripts call). 21 of them are orders (a fourth argument of 1 that isn't kept). Two
names share a key: `getpilotwounds` and `setpilotwounds` are both 0x94.

## Declarations

A module or function's declarations come in a fixed order: `const`, `type`, `var`, then (at the module level only)
the functions. A function inside a function is error 45.

- A constant is a number (with a sign), another constant's name, or a string: one character is a char, longer
  an array of chars.
- Types are `integer`, `real`, `char`, `boolean`, a type's name, a type with dimensions (`real[2,3]`), or an
  enumeration (`(red, green, blue)`). A dimension is an integer or an integer constant's name. A number, string or
  sign where a type should be ends the program (`_exit(666)`).
- A variable is plain (the next slot of the routine's stack frame, which starts at 4 after the frame's header),
  `static` (one of the module's static variables, kept between runs), or `eternal` (a slot from the bottom of the
  run-time stack, shared by every module in the session: in the game, by the mission's script and all its
  brains). More than 1,000 static variables is error 56.

## Expressions

Pascal's precedence: `not` first, then `*`, `/`, `div`, `mod`, `and`, then signs and `+`, `-`, `or`, then the
comparisons. The types:

- `*`, `/`, `+`, `-`: two integers give an integer, either a real a real, anything else error 16. So `7 / 2` is 3.
- `and`, `or`, `div`, `mod`: both of one type, any type, else error 16. `and` binds as `*`, `or` as `+`, so
  `a or b and c` is `a or (b and c)` and `x == 1 and y == 2` needs its parentheses.
- `not` checks nothing: `not 3` is an integer.
- Assignment takes the same type, an integer into a real, or a string into one at least as long; else error 31.
  A one-character string is a char, so `s = "a"` into a `char[10]` is error 31.
- A variable followed by `(` is error 15; followed by `.` (a record field: ABL has no records) it ends the program.
- A value parameter takes any expression its type takes; an `@` parameter takes only a variable, of its type
  exactly (else error 41; a variable followed by more of an expression is error 15). Too many or too few arguments
  is error 42.

## Statements

`x = e;`, a call, `if ... then ... [else ...] endif`, `while ... do ... endwhile`, `repeat ... until (...)`,
`for i = a to b do ... endfor`, and `switch (e) case a, b: ... endcase; ... endswitch`. A `for` takes an integer or
enumeration variable (a real is error 16, anything but a variable error 34). A case label is a number, a
constant's name or a string of the switch's type; a real or string constant's name gives no error of its own, then
error 16 as not the switch's type. Each statement is followed by any number of `;`.

Whenever Fatal ends the compile at the first error (always, in the game), some messages can't be reached: a missing
`endmodule`, `endlibrary` or `endfunction` is found as the end of the file (error 4) or as an unexpected token (15)
first, and a statement with no `;` as an unexpected token.

## Standard routines

Ablstd: 188 functions, one per built-in (`stdAbs`, `hbGetId`, ...), each parsing its own arguments, checking each
type, and giving its result's type, then `standardRoutineCall` switching on the built-in's key. They are written
out one by one in the original, with no shared helper, and the port keeps them so (generated from the decompile).
A few differ from the rest: `openfire`, `startvehiclescan`, `getmoveorder`, `getattackorder` and `objwithdraw`
take no arguments and give error 42 on anything before the `;`; `ordermovetocontact` reports a missing `)` as a
missing comma (55); `return` checks its argument against the current function's type.

## The compiled code

The parser writes the code into one buffer (`codeBuffer`) as it goes ("crunching"): each token as a byte, a name
as its node's 4-byte address, a number or string as its literal's node. A statement marker (the byte 'C') goes in
before each statement's first token, and with debug information the file number and line after it. An address
marker ('D') holds 4 bytes for a jump (an `if`'s else, a loop's end), later replaced with the offset to where it
lands. A `switch` ends in a table of its labels' values and branches' offsets. At a routine's end
`createCodeSegment` copies the buffer to a segment of its own in the code heap. Within 100 bytes of the buffer's
end the code is too big: error 18, and the program ends.

## Compiling a module

`ABLi_preProcess` (0x00624390): if the file's name (lowercased in place) is registered already, its index is
returned and nothing is compiled. Otherwise it opens the file (a failure is returned: -1 no name, -2 six files
open, -3 too many files read or not there), parses `module name;` (or `library name;`), the declarations, `code`,
the statements to `endmodule`, and the `.`, makes the code segment, and registers the module: its file name, its
node, its source files' names, the libraries it used, and its static variables' sizes. `ABLi_loadLibrary`
compiles a library the same way and makes its one instance; a library compiled before gives -1.

## Modules

The registry (`ModuleRegistry`, 0x28 bytes an entry) holds every compiled module; `ModuleInstanceRegistry` the
instances. An instance (`ABLModule`, 0x48 bytes in `systemHeap`) has its number, a name of up to 25 characters,
its module's index, and its static variables (a word each; an array's word points to its memory, made in the
stack heap when the instance is made). Finding a function and running one are MC1-50.

## Closing

`ABLi_close` (0x00624ab0) destroys the registries, then the code buffer, the stack and the three heaps whole.
`destroyModuleRegistry` frees the source files' names along a diagonal: entry k's name k, for k = 0, 1, ... while
entry k has more than k files. The rest are never freed one by one; they go with the stack heap.

## Errors

Every error is a Fatal: "SYNTAX ERROR <file> [line n] - (type n) <message>", which in the game stops it. The
numbers are the table in `src/abl/ablerr.cpp`. If a Fatal were ignored (only a test does that), the second error
says "Way too many syntax errors" and ends ABL.

## The disc's scripts

The test compiles every one: the 108 missions in `MISSION.FST` as the game loads them (their libraries, script and
brains; 289 sessions with the scripts no mission names), 783 compiles in all, 1,663 more finding theirs compiled
already. 120 stop with an error, the same in both. Only five of those are missions the game lists: the three demo
missions (E3_0101, E3_0203, MISE303: `pbrain.abl` includes `UBInit.abi`, which uses names it doesn't have),
MIS0801 (`MiscFunc.ABI` used without the libraries) and the multiplayer MP0304 (it includes a file not on the
disc). The other 115 are scripts no mission uses.

## Tests

- `tests/differential/test_abl.py` (`diff_abl`): six missions and six other scripts. `test_abl_all.py`
  (`diff_abl_all`, about 9 minutes): everything. Each session compiles on the original x86 (Unicorn) and on the
  port, and after every step compares the result and counts, how it stopped (Fatal, `_exit`, or not), every ABL
  global, the scanner's buffers and tables, the open files, the module instances, and the three heaps byte for
  byte.
- `tests/differential/test_abl_errors.py` (`diff_abl_errors`): 73 small broken or odd scripts, each written to
  reach one error path (or a clean compile with the quirks above), and a missing file, compared the same way.
  A script with no function name (`function ;`) isn't among them: the original crashes on it (`docs/fixes.md`).
