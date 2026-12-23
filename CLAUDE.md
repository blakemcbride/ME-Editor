# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

Source and binary distribution of ME 2.2, a 1986-89 MS-DOS programmer's text editor by Marc Adler / Magma Software Systems, with its macro compiler. It is 16-bit K&R C plus MASM assembly. This is an archival copy: it is not under version control, and the original files are read-only.

The code is proprietary. `LICENSE` and `README.SRC` prohibit redistributing the editor or its source; modification for personal use is allowed.

- `MESRC/` - the editor (`ME.EXE`)
- `COMPSRC/` - the macro compiler (`MACCOMP.EXE`), which compiles macro source to `.EXM` p-code
- `MACROS/` - sample macro sources in ME's C-like language (no file extension)
- `HELP/`, `MACROS/HELP/` - runtime help pages `MEHELP.n`
- `CHANGES.22` - 2.2 release notes; the best documentation of options, environment variables, hooks and macro functions
- `CONFIG.ME` - runtime defaults, as two-letter option codes

Source files use CRLF line endings (except `MESRC/OPTIONS.C`).

## Building

There is no native Linux build, no test suite and no linter. The code needs a DOS toolchain, which is not included: Microsoft C 5.1 with MASM, or Turbo C with TASM by swapping the commented blocks in the makefiles.

- Editor: `MESRC/MAKEFILE`, target `me.exe`. Large model, unsigned chars (`/J`), with `/DDOS /DPALMER /DVM /DMSC`. All of these matter; the code assumes `char` is unsigned.
- Macro compiler: the makefile is the file named `COMPSRC/INT`. It builds `int.exe`, shipped as `MACCOMP.EXE`. Small model.
- `INT.Y` is the grammar and `YTAB.C` is its generated parser. Regenerating needs a yacc that uses a `yaccpar` skeleton, also not included.

Build file traps:

- `MESRC/LNK` is the linker response file. It expects the assembly objects in `\me\asm\` and `setargv` in `\msc5\`. A new module must be added to both `MAKEFILE` and `LNK`.
- `MESRC/ME` is an older copy of `MAKEFILE` lacking `indent.obj`. `CCALL.BAT` and `MCC.BAT` are an alternative one-file-at-a-time build, and their module list is out of date.
- `JLH.C` and `JLHMOUSE.C` are user contributions that are not in the build. `MISC.C` is in `MAKEFILE` but not in `LNK`.

### Compiling a macro on Linux

The shipped compiler runs under DOSBox. Copy it, the macro, and any `#include`d header (such as `MEKEYS.H`) to a scratch directory, then:

```
SDL_AUDIODRIVER=dummy timeout 30 xvfb-run -a env -u WAYLAND_DISPLAY SDL_VIDEODRIVER=x11 \
  dosbox --noprimaryconf --exit -c "mount c $DIR" -c "c:" -c "maccomp BOX > out.txt"
```

This writes `BOX.EXM`, with compiler messages in `OUT.TXT`. `--exit` is required; ending with `-c exit` alone left DOSBox running until the timeout.

`MACCOMP` flags: `-d` yacc debug, `-s` dump p-code and symbols (only in builds with `/DINTDIAGS`).

## Architecture

### Text storage

A buffer (`BUFINFO`) is a doubly linked list of `LINE` records. With `VM` defined, lines and their text are not addressed by pointer but by `HANDLE`, a 32-bit page id plus offset into the pager in `VM.C`, which swaps pages to a disk file by LRU.

- Get a pointer with `MEM_DEREF` / `MEM_DEREF_LINE` (`MEMEM.H`). Another dereference or allocation may swap the page out and invalidate it, so dereference again or bracket with `MEM_LOCK` / `MEM_UNLOCK`, as `inject()` in `APPLINE.C` does.
- Call `MakePageDirty(handle)` after modifying memory through a pointer, or the change can be lost on swap-out.
- Many functions have parallel `#ifdef VM` / `#else` declarations for the two representations.

### Current-state globals

`currentline`, `firstline`, `lastline`, `currlinenum`, `lastlnum`, `scr_row` and `scr_col` are working copies of fields in `CurrBuffer` and `CurrWindow`. `save_world(SAVE)` and `save_world(RESTORE)` in `WORLD.C` move them back and forth, and must surround any switch of buffer or window. `sync_both()` handles one buffer shown in several windows.

### Commands and keys

`main_loop()` (`MAIN.C`) repeatedly calls `CommandDispatch()` (`KEYBOARD.C`), then `fix_cursor()` and `Cursor_msg()`. Dispatch walks the current `KEYMAP`; multi-key sequences are nested keymaps. A key resolves to a built-in command in `EdFunctions[]`, a compiled user macro, or a recorded keystroke macro. Repeat counts are in `GlobalCount`.

### Display

Editing code marks window rows stale with `set_image_bad()` or its wrappers (`MAKE_LINE_BAD`, `MAKE_WINDOW_BAD`, `END_OF_WIN_BAD`), then calls `refresh()`. `SCREEN.C` redraws only the stale rows. Low-level output is in `VIDEO.C`, `STRDISP2.ASM` and loadable `.DRV` drivers (`DISPDRV.C`).

### Undo

Code that changes text must report it through `UndoInsert`, `UndoDelete` or `UndoInsLine` (`UNDO.C`). Undo is kept per buffer. This is the newer `new_undo` command; the older `undo` command is a separate mechanism that restores lines from a pick buffer.

### Macro language

`COMPSRC` compiles source to an `.EXM` file: magic number, function headers, symbol table, p-code. In the editor, `INTINPUT.C` loads it, `INTERP.C` executes it on a `DATUM` stack, and `INTFUNC.C` / `CFUNCALL.C` implement the built-ins. `Hooks[]` maps the `EVENT_*` numbers in `DEFS.H` to macros.

A macro can call three kinds of built-in, each registered differently:

1. Editor commands: `EdFunctions[]` in `KEYBOARD.C`, and `ed_functions[]` in `COMPSRC/INTLEX.C` with codes from `KEYS.H` / `MEKEYS.H`. The compiler binary-searches `ed_functions[]` and `Reserved[]`, so keep them sorted.
2. Primitives: `primitives[]` in `COMPSRC/INTLEX.C` (names) and `primitives[]` in `MESRC/INTFUNC.C` (implementations). They are matched by position, so an entry must go at the same index in both. Inserting one invalidates existing `.EXM` files.
3. C functions: `C_functions[]` in `CFUNCTBL.C`, looked up by name at run time. This is the simplest way to add a function, as the compiler does not change.

The compiler and editor each have their own copy of `INT.H`, `YTAB.H` and the key codes (`MESRC/KEYS.H`; `MEKEYS.H` in `COMPSRC/` and `MACROS/`). The copies already differ slightly. Token values double as p-code opcodes, so they must agree, and the interpreter relies on the order EQ, NE, GT, GE, LT, LE.

### Portability

Conditional symbols: `DOS`, `OS2`, `MSC`, `TC`, `VM`, `PALMER` (real tab support). `BACKUP.H` and the asynchronous backup code are OS/2 only. The header of `MACHDEP.C` lists the files containing machine-dependent code.
