# SWBFE: crash reports

When the game crashes, SWBF Enhancement writes a crash report to the end of `SWBFE\swbfe.log`
and a minidump to `SWBFE\crashes\crash_<date>_<time>.dmp`.

The report contains:
- **The exception and where it happened.** Addresses inside the game are shown as
  `Battlefront.exe+0x...` together with the static address (image base 0x400000), so they can be
  looked up in a disassembler.
- **For access violations, the memory address that was read or written.**
- **The registers.**
- **The call stack.** It is shown twice: once from the frame-pointer chain, and once as every code
  address found on the stack (noisier, but it also works when frame pointers are missing).
- **What SWBFE did just before the crash.** This covers the last 16 Lua chunks run (with chunk name
  and first line), engine commands, and death events, and whether a Lua call was running at the
  time of the crash.

The minidump opens in Visual Studio (File > Open > File, then "Debug with Native Only") or WinDbg.
It shows the threads, stacks and nearby memory at the moment of the crash.

If the log ends without the line `Game is exiting normally`, the game was ended without a normal
exit. If there is no crash report either, the game probably terminated itself (for example a Lua
error inside a setglobal tag method, which logs "unable to recover; exiting" first), or the
process was killed from outside.

Please send the end of swbfe.log (from the `==== CRASH ====` line) when reporting a crash.
