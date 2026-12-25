# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

Source and binary distribution of ME 2.2, a 1986-89 MS-DOS programmer's text editor by Marc Adler / Magma Software Systems, with its macro compiler. It is 16-bit K&R C plus MASM assembly, ported to 64-bit Linux and macOS. The first commit holds the original distribution unchanged.

Marc Adler released it under the MIT License (`LICENSE`). The original terms, which prohibited redistribution, are in the first commit.

- `MESRC/` - the editor (`me`)
- `COMPSRC/` - the macro compiler (`maccomp`), which compiles macro source to `.exm` p-code
- `MACROS/` - sample macro sources in ME's C-like language (no file extension)
- `HELP/`, `MACROS/HELP/` - runtime help pages `MEHELP.n`
- `CHANGES.22` - 2.2 release notes; the best documentation of options, environment variables, hooks and macro functions
- `DOC/manual.tex` - the user's manual: tutorial, reference and macro language; `make manual` writes `build/manual.pdf`. Blocks after `%!macro NAME` are complete macros and should compile
- `CONFIG.ME` - runtime defaults, as two-letter option codes
- `tests/` - the test suite

Files used by the Linux build have lowercase names and LF line endings. Uppercase files in `MESRC/` and `COMPSRC/` are DOS-only originals (CRLF) and are not compiled on Linux.

## Building

```
make            # build/me and build/maccomp (gcc or clang, and ncursesw)
make check      # also compiles the sample macros, then runs the tests
make manual     # build/manual.pdf from DOC/manual.tex (needs LaTeX)
make install    # PREFIX=/usr/local, DESTDIR supported
python3 tests/test_me.py undo           # only tests with "undo" in the name
make B=/tmp/asan OPT="-O1 -g -fsanitize=address,undefined"
ME_BINARY=/tmp/asan/me ASAN_OPTIONS=detect_leaks=0:log_path=/tmp/asan/log python3 tests/test_me.py
```

`tests/dos_results.json` holds editing macros with the files the original DOS `ME.EXE` wrote for them; the Linux build must write the same, except for the few in `BETTER_THAN_DOS` in `test_me.py`, where the undo of DOS is wrong or takes back cursor movements, `fsubst` leaves a line end within a line or misses a match behind a deleted one, or `change_option` does not move the tab stops. `tests/medrive.py` types at the editor through a pseudo-terminal.

The build uses `-w` because K&R C gives thousands of harmless warnings, but mixing ints and pointers is an error. Functions which return a pointer or a `HANDLE` must be declared before use, or the value is cut to 32 bits.

### macOS

The differences are under `__APPLE__` in `unix.c` and `Darwin` in the `Makefile`. It has only been cross-compiled (`zig cc -target aarch64-macos`, with Apple's `curses.h` and `libncurses.tbd`), not run on a Mac. Test the build with `CC=clang` as well as gcc: in a function defined with a prototype, a `char` parameter called without one is not cut down to a byte by clang, nor on Apple Silicon.

### DOS

The DOS build needs Microsoft C 5.1 with MASM, or Turbo C with TASM by swapping the commented blocks in the makefiles. It has not been tried since the port, which kept the DOS code under `#ifndef UNIX` but not everywhere.

- Editor: `MESRC/MAKEFILE`, target `me.exe`. Large model, unsigned chars (`/J`), with `/DDOS /DPALMER /DVM /DMSC`.
- Macro compiler: the makefile is the file named `COMPSRC/INT`. It builds `int.exe`, shipped as `MACCOMP.EXE`. Small model.
- `int.y` is the grammar and `ytab.c` is its generated parser, edited by hand for Linux.

DOS build file traps:

- `MESRC/LNK` is the linker response file. It expects the assembly objects in `\me\asm\` and `setargv` in `\msc5\`. A new module must be added to both `MAKEFILE` and `LNK`.
- `MESRC/ME` is an older copy of `MAKEFILE` lacking `indent.obj`. `CCALL.BAT` and `MCC.BAT` are an alternative one-file-at-a-time build, and their module list is out of date.
- `JLH.C` and `JLHMOUSE.C` are user contributions that are not in the build. `MISC.C` is in `MAKEFILE` but not in `LNK`.

### Compiling a macro

`maccomp BOX` writes `BOX.exm`; load it with `me -lBOX file` or ALT-P in the editor. The Linux `.exm` format has 32-bit ints and 64-bit longs, so it is not interchangeable with DOS `.EXM` files.

`maccomp` flags: `-d` yacc debug, `-s` dump p-code and symbols.

To compare with the original programs, take `ME.EXE` or `MACCOMP.EXE` out of the first commit (`git show ed7ac0d:ME.EXE`), as they are no longer in the tree, and run them in DOSBox on a copy in a scratch directory. `--exit` is required; ending with `-c exit` alone left DOSBox running until the timeout.

```
SDL_AUDIODRIVER=dummy timeout 30 xvfb-run -a env -u WAYLAND_DISPLAY SDL_VIDEODRIVER=x11 \
  dosbox --noprimaryconf --exit -c "mount c $DIR" -c "c:" -c "maccomp BOX > out.txt"
```

## Architecture

### Text storage

A buffer (`BUFINFO`) is a doubly linked list of `LINE` records. With `VM` defined, lines and their text are not addressed by pointer but by `HANDLE`, a 32-bit page id plus offset into the pager in `VM.C`, which swaps pages to a disk file by LRU. On Linux a `HANDLE` is simply a 64-bit pointer (`memem.h`), nothing is swapped, and `VM.C` is not used; the rules below still matter for DOS.

- Get a pointer with `MEM_DEREF` / `MEM_DEREF_LINE` (`memem.h`). Another dereference or allocation may swap the page out and invalidate it, so dereference again or bracket with `MEM_LOCK` / `MEM_UNLOCK`, as `inject()` in `appline.c` does.
- Call `MakePageDirty(handle)` after modifying memory through a pointer, or the change can be lost on swap-out.
- Many functions have parallel `#ifdef VM` / `#else` declarations for the two representations.

### Current-state globals

`currentline`, `firstline`, `lastline`, `currlinenum`, `lastlnum`, `scr_row` and `scr_col` are working copies of fields in `CurrBuffer` and `CurrWindow`. `save_world(SAVE)` and `save_world(RESTORE)` in `world.c` move them back and forth, and must surround any switch of buffer or window. `sync_both()` handles one buffer shown in several windows.

### Commands and keys

`main_loop()` (`main.c`) repeatedly calls `CommandDispatch()` (`keyboard.c`), then `fix_cursor()` and `Cursor_msg()`. Dispatch walks the current `KEYMAP`; multi-key sequences are nested keymaps. A key resolves to a built-in command in `EdFunctions[]`, a compiled user macro, or a recorded keystroke macro. Repeat counts are in `GlobalCount`.

### Display

Editing code marks window rows stale with `set_image_bad()` or its wrappers (`MAKE_LINE_BAD`, `MAKE_WINDOW_BAD`, `END_OF_WIN_BAD`), then calls `refresh()`. `screen.c` redraws only the stale rows. `show_changes()`, called after each command, redraws the other windows on a buffer whose `changes` count has moved; the undo routines count for text, and code that sets a mark does so itself. Low-level output is in `VIDEO.C`, `STRDISP2.ASM` and loadable `.DRV` drivers (`DISPDRV.C`) on DOS, and in `unix.c` (curses) on Linux.

### Undo

Code that changes text must report it, before the change, through `UndoInsert`, `UndoDelete`, `UndoDelLine` (a whole line) or `UndoInsLine` (`undo.c`). They want screen columns, not positions in the text; `linecol()` and `lineidx()` convert, and differ on lines with tabs. The marks of a block are screen columns too. Undo is kept per buffer. This is the newer `new_undo` command; the older `undo` command is a separate mechanism that restores lines from a pick buffer.

### Macro language

`COMPSRC` compiles source to an `.EXM` file: magic number, function headers, symbol table, p-code. In the editor, `intinput.c` loads it, `interp.c` executes it on a `DATUM` stack, and `intfunc.c` / `cfuncall.c` implement the built-ins. `Hooks[]` maps the `EVENT_*` numbers in `defs.h` to macros.

A macro can call three kinds of built-in, each registered differently:

1. Editor commands: `EdFunctions[]` in `keyboard.c`, and `ed_functions[]` in `COMPSRC/intlex.c` with codes from `keys.h` / `mekeys.h`. The compiler binary-searches `ed_functions[]` and `Reserved[]`, so keep them sorted.
2. Primitives: `primitives[]` in `COMPSRC/intlex.c` (names) and `primitives[]` in `MESRC/intfunc.c` (implementations). They are matched by position, so an entry must go at the same index in both. Inserting one invalidates existing `.EXM` files.
3. C functions: `C_functions[]` in `cfunctbl.c`, looked up by name at run time. This is the simplest way to add a function, as the compiler does not change.

The compiler and editor each have their own copy of `int.h` and `ytab.h`, which differ slightly. On Linux both use `MESRC/keys.h` for the key codes; `mekeys.h` in `MACROS/` is a copy for macros. F11 and F12 have different codes on Linux, and CTRL-N, CTRL-P and CTRL-K are extra keys for `nextwindow`, `prevwindow` and `deleol`. Token values double as p-code opcodes, so they must agree, and the interpreter relies on the order EQ, NE, GT, GE, LT, LE.

### Portability

Conditional symbols: `UNIX` (Linux and macOS), `__APPLE__`, `DOS`, `OS2`, `MSC`, `TC`, `VM`, `PALMER` (real tab support). `unix.c` replaces all machine-dependent modules and the assembly: screen, keyboard, files, shell commands and memory. `BACKUP.H` and the asynchronous backup code are OS/2 only. The header of `MACHDEP.C` lists the files containing machine-dependent code.
