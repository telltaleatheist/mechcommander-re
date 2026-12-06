# The game's text (cLoadString)

Most of the text the game shows (objectives, menus, messages, the pilots' descriptions in the interface) is in the
exe's string table: 835 strings, ids 1 to 1257, in one language. `cLoadString` (`0x0075aa30`, the original's
`L:\mcx\main.cpp`) gets one: it clears the caller's whole buffer, adds `languageOffset` (`0x0080a86c`, 0 in this
version) to the id, and asks Windows (`LoadStringA`), which copies at most size − 1 characters and ends them. It
returns the count copied, 0 for an id with no string.

## The port

The port can't ask Windows for the running exe's strings, so it reads them from the player's `MCX.EXE` once
(`loadStringResources`, `src/main.cpp`, FIX (A)): the PE file's resource table, its `RT_STRING` entries (type 6; a
string's block is its id/16 + 1, 16 strings to a block, each a length and UTF-16 text), the first language, each string
turned into Windows-1252 as `LoadStringA` does on an English Windows (a unit with no Windows-1252 equivalent becomes
`?`). It returns false when the file is unreadable or has no strings.
`cLoadString` itself is the original's steps.

`test_cloadstring.py` checks it against the original running in the emulator, with `LoadStringA` stood in for by a
reader that doesn't share the port's code: the table as 7-Zip lists it (`7zz x MCX.EXE .rsrc/string.txt`, a newline
written there as `\n`). Every id from 0 to 1259, at sizes 256, 40, 8, 2 and 1, with `languageOffset` 0, 1 and 1000:
the result and the whole buffer must be the same.

Strings 97 (`Pre-Release build`), 153, 154, 853 and 1257 hold newlines.
