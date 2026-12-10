# Error reports (AssertTest and Fatal)

Every assert, failed check, fatal error and crash in the original ends in one function, `AssertTest`
(`0x0075e800`, the original's `L:\mcx\main.cpp`), which writes a report, shows it in a dialog and does what the
player picks. `Fatal` (`0x00644180`, `L:\mcx\Lib\aError.cpp`) is the usual way in. This is how the original does it
(`MCX.EXE` 2.99.7.2601) and how the port does it (`src/main.cpp`, `src/Lib/aError.cpp`, MC1-25).

## AssertTest(flags, text)

1. An error while a report is under way (`0x0080bb1a` set): a message box, "Unable to continue execution!" (Fatal
   Error), then the game quits. Otherwise the flags go in `ErrorFlags` (`0x0080aa40`) and the text in
   `ErrorExceptionText` (`0x0080b6fc`); a briefing's movies are stopped.
2. **`default.1st`**, in the current folder (the port: the player's write folder, FIX (A), `fixes.md`): the symbol and the source location of the last saved address
   (`SavedContext.Eip`, an exception's), and the text. It is written first, in case the rest of the report fails.
3. The address the report is about: with any of the flags `0x8e` (assert, verify, user break, and `0x02`), the
   address `AssertTest` was called from; then the stack walk (which first steps past `AssertTest`'s own frame), taking one frame more with any of `0x2c` (titled,
   assert, verify) and one more with `0x40`, each replacing the address.
4. The report (up to 8 KB, the text cut to fit):
   - `0x20` (titled): `<ErrorTitle> : <text>`; otherwise the title becomes `ERROR`.
   - `0x04`, `0x08`, `0x10`: `ASSERT (<text>)`, `VERIFY (<text>)`, `EXCEPTION (<text>)`, each also setting the
     title.
   - `0x80`: `USER BREAK`. Otherwise: `Address  : 0x<address>`, the location and file (or "No .PDB file found"), and
     the processor's details.
   - Then the machine's details and the game's (`GetMachineDetails` `0x0075d7b0`, `GetGameDetails` `0x0075e180`).
   A one-line summary (`<file> : (<address>) - <title> : <text>'`) is built along the way and thrown away unused. Whether it was meant as a log line, once, is an open question.
5. **`default.err`** (beside it): the report. Then the cursor is shown (and full screen left) for any but an exception, and the
   dialog (resource 0x69) shows the report.
6. The player's answer (`ErrorReturn` `0x0080ba78`): **continue** (0x3eb) returns 1; **ignore** (3) hides the cursor
   and returns 0; anything else shuts the game down (multiplayer, the mouse timer, sound, DirectDraw, the art file,
   the screen saver's settings put back) and quits with `_exit(1)`. The report's text (`delete[] report.text`) is freed only when `exitGame` returns, which only a test's hook does; after the game's own exit it is not reached.

## Fatal(code, message, message2)

The line is `<code as 8 hex digits> - <message>` when the message is shorter than 0xf9 characters, with `message2`
added when both fit; with no message, `Fatal Error: <code> `. It is reported as an assert (`0x45`: assert, `0x40` and
`0x01`), so its address is taken two frames further up the stack walk. When the player picks continue, the original
breaks into the debugger (`int 3`).

The original leaves its line unset when the message is too long, or there is only `message2`, so the report shows
whatever was on the stack; the port's line starts empty (FIX (bug)).

## The port

`AssertTest` is ported step for step. What it asks of Windows and of the rest of the game goes through
`assertHooks` (FIX (A), `src/main.h`): the symbols and the stack walk (the original reads the exe's debug
information through `imagehlp.dll`), the details, the dialog, the cursor, the shutdown, the exit. Until the
frontend sets them, the defaults write the report on stderr and quit.

`test_assert.py` runs both over every combination of up to three flags, with a text and without, with symbols and
without, answering continue and ignore (1,040 reports), a text longer than the report, and `Fatal` over five
messages. `default.1st`, `default.err`, the result, the flags, the saved address, the title, the report shown and
the hooks' calls must be the same. A quit isn't run (it ends the process).

## The crash report (`src/main.cpp`, `src/mainwin.cpp`, MC1-220)

What a crash writes into `default.err` (after the symbols and the stack) is ported: `GetMachineDetails` (the
executable, the clocks, the user, the machine, the processor, the system, the memory), `GetGameDetails` (the
scenario time and turn, the broadcast frequencies, the mission, the VFX) and `GetFullErrorMessage` (the user's notes
above the report). Their pieces: `DecNumber` ("1,234 bytes  (0 Meg)"), `Hex8Number`, `FixedLengthString << int`,
`GetTime`, `GetExeTime`, `GetSyetemTime` (the time since boot), `GetProcessor` (`ProcessorText` over the CPUID
answers), `GetExceptionMessage` (the NTSTATUS table) and `GetLineFromFile` (a line of a source file, tabs as spaces).
A `FixedLengthString` of size 0 makes the original's append (`0x0075d740`) write one byte before its buffer (the cut text is 0 long, the string is ended at `text[-1]`); the port writes nothing (FIX (A)).

What they ask of Windows goes through `crashHooks`: the clock, the executable's file time, the boot time, the memory,
the executable's path, the processor, the user, the machine and the system. The defaults need only the standard
library (the user and machine names from the environment, the system empty); the SDL frontend sets the path, the
system (`SDL_GetPlatform`) and the memory (`SDL_GetSystemRAM`).

Windows-only, in `src/mainwin.cpp`, never called: the registry, MAPI mail, `imagehlp.dll` (symbols, locations, the
stack walk), the exception filter, the DLL versions, the card scan, the error dialog and the screen grab. They
compile against the stand-ins in `src/win32stub.h` (every call fails) and are kept for the original's text.

`test_crashtext.py` runs the original and the port over the numbers, the times, every exception and MAPI code, the
processor text for nine CPUID answers, the machine and game details at four room sizes, the full message and the
lines of seven files (365 comparisons). `test_crashtext.cpp` covers the same under the address sanitizer, with
every room from 0 up, and the report `AssertTest` writes into the write folder.

## The error functions' comments (`src/Lib/aError.*`, MC1-141)
