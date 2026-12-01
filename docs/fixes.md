# Fixes

Every place the rebuild differs from the original program, marked at the line with its kind:

- **FIX (A):** what stops it running on modern macOS, Windows or Linux (DirectX, Win32, x86-only tricks);
- **FIX (B):** what breaks on modern Windows without helpers;
- **FIX (bug):** bugs whose intent is clear (crashes, typos, misplaced data);
- **FIX (trap):** copy protection and anti-tamper, removed.

Fixes that change play sit behind the one bug-fix switch, off for the differential tests. Each has a line in
`CHANGES.md` in plain words.

| Kind | Where | Original address | What and why |
|---|---|---|---|
