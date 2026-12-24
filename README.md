# ME 2.2

**A programmer's text editor with a compiled macro language, written by Marc Adler of
Magma Software Systems, 1986–1989.**

ME was written for MS-DOS. This repository holds its source code and a port to 64-bit Linux
and macOS.

## About the author

ME is the work of **Marc Adler**. He designed and wrote the editor, its macro language and
compiler, and many of the sample macros, and published them through his company, Magma Software
Systems. He supplied the source to his customers, invited them to adapt it to their own needs, and
asked for their improvements in return. As he put it in [README.SRC](README.SRC), he hoped to
"make ME the top editor for PC programmers".

The design is his. The port exists only because he wrote ME well and let its users see how it
works. Mistakes made in the port are not his.

## Features

- Several files at once, in horizontal and vertical windows
- Streams of text, lines and rectangles, with ten pick buffers
- Search and replace with patterns
- Undo, bookmarks, word wrap and automatic indentation
- Keystroke recording, which can also be written out as macro source
- A C-like macro language, compiled by `maccomp`, that can add commands and reassign any key

## Building

On Linux you need `make`, GCC and the wide-character version of ncurses. On macOS, Apple's command line
tools have everything: `xcode-select --install`.

```sh
make                 # build/me and build/maccomp
make check           # run the tests (needs Python 3)
make manual          # build/manual.pdf (needs LaTeX with latexmk)
sudo make install    # installs in /usr/local; set PREFIX to change that
```

### On a Mac

The macOS version is new. It compiles for Apple Silicon and Intel, but has not been run on a Mac yet.

- ME uses `Alt` a lot. In Terminal, turn on *Settings > Profiles > Keyboard > Use Option as Meta key*; in
  iTerm2, set the Option key to *Esc+*.
- Hold `fn` for the function keys, unless the system settings make them standard function keys.
- macOS itself uses `F11` and `Ctrl` with the arrow keys. Turn those shortcuts off in the system settings
  if you want them in ME.

## Getting started

```sh
build/me file.c
```

| Key | Action |
|---|---|
| `Alt-H` | Help |
| `F10` | Write the file |
| `Ctrl-D` | Close the window, or exit |
| `F5` / `F6` | Search / replace |
| `F7` | Mark one end of a block |
| `Alt-2` / `Alt-4` | Split the window horizontally / vertically |
| `Ctrl-/` | Undo |
| `Esc` | Cancel a question |

The user's manual, [DOC/manual.tex](DOC/manual.tex), has a tutorial, a full reference and a guide to
the macro language. Default settings are in [CONFIG.ME](CONFIG.ME).

### A first macro

Put this in a file named `HELLO`:

```c
init()
{
  assign_key("hello", "ALT-J");
}

hello()
{
  insert("Hello from ME");
}
```

Compile it, load it, and press `Alt-J`:

```sh
build/maccomp HELLO
build/me -lHELLO file.txt
```

## What is here

| Path | Contents |
|---|---|
| `MESRC/` | The editor |
| `COMPSRC/` | The macro compiler |
| `MACROS/` | Sample macros |
| `HELP/` | Help pages |
| `DOC/` | The user's manual for the Linux and macOS version |
| `tests/` | Tests, including comparisons with the original DOS editor |
| [CHANGES.22](CHANGES.22) | The original release notes for 2.2 |

The first commit is the original distribution, unchanged, including the DOS programs, which
have since been removed. The port differs from it in a
few keys, has no mouse support, and does not share compiled macro files with DOS. The DOS build has
not been tried since the port.

## Credits

- **Marc Adler, Magma Software Systems** – author of ME
- **Larry Hinsley** – design of the DOS mouse interface (`MESRC/JLHMOUSE.C`)
- **Jim Mochel**, The Oakland Group – the `EXIT` macro
- **Blake McBride** – the `SELECTB` macro and some of those in `MISC`; the port to Linux and macOS

## Copyright and license

ME is copyright © 1986–1989 Marc Adler, Magma Software Systems. Marc Adler has kindly released it under
the [MIT License](LICENSE).

The original terms, in [LICENSE.1986](LICENSE.1986) and [README.SRC](README.SRC), are kept only as
history. The MIT License replaces them, and also the older notices in some source files, such as "All
Rights Reserved" and the non-commercial terms in `MESRC/undo.c`.
