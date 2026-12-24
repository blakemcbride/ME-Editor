# Makefile - builds the ME editor and its macro compiler on 64-bit Linux and macOS
#
#   make            build/me and build/maccomp
#   make macros     also compile the sample macros into build/macros
#   make check      run the tests (needs python3)
#   make install    install below PREFIX (default /usr/local)
#
# Needs a C compiler and the wide-character version of ncurses. On macOS both
# come with Apple's command line tools (xcode-select --install).
# The DOS makefiles are MESRC/MAKEFILE and COMPSRC/INT.

CC      = gcc
OPT     = -O2 -g
ifeq ($(shell uname -s),Darwin)
LDLIBS  = -lncurses
else
LDLIBS  = -lncursesw
endif
PREFIX  = /usr/local
B       = build

# The code is K&R C which relies on "char" being unsigned. Its many implicit
# ints are fine, but mixing up ints and pointers is not on a 64-bit machine.
CSTD    = -std=gnu89 -funsigned-char -fno-strict-aliasing -fwrapv
# Clang refuses a "return" without a value in functions whose result is unused.
WARN    = -w -Werror=int-conversion -Werror=incompatible-pointer-types \
          -Wno-return-type -Wno-return-mismatch
DEFS    = -DUNIX
ifeq ($(shell uname -s),Darwin)
# Apple's checking versions of the string functions are macros, which K&R
# declarations do not survive, and they stop the program if strings overlap.
DEFS   += -D_FORTIFY_SOURCE=0
endif
CFLAGS  = $(CSTD) $(OPT) $(WARN) $(DEFS)

ME_MODS = appline bookmark braces buffer cfuncall cfunctbl ctype cursor ed \
          entab fdgets help idchar indent input interp intfunc intinput \
          keyboard keyparse killwin lineidx linemark macro main match options \
          pick print queue read screen status string syntax tabs undo unix \
          util window wordwrap world
MC_MODS = idefine intdiags intlex intprog intsym ytab yyerror

ME_OBJS = $(ME_MODS:%=$(B)/me.o/%.o)
MC_OBJS = $(MC_MODS:%=$(B)/maccomp.o/%.o)
ME_HDRS = $(addprefix MESRC/,decls.h defs.h int.h keys.h memem.h ytab.h)
MC_HDRS = $(addprefix COMPSRC/,int.h ytab.h ytoken.h) MESRC/keys.h

# The samples have no extension
MACROS  = $(filter-out HELP MEKEYS.H,$(notdir $(wildcard MACROS/*)))

all: $(B)/me $(B)/maccomp

$(B)/me: $(ME_OBJS)
	@echo "  LD $@"
	@$(CC) $(OPT) $(LDFLAGS) -o $@ $(ME_OBJS) $(LDLIBS)

$(B)/maccomp: $(MC_OBJS)
	@echo "  LD $@"
	@$(CC) $(OPT) $(LDFLAGS) -o $@ $(MC_OBJS)

$(B)/me.o/%.o: MESRC/%.c $(ME_HDRS) | $(B)/me.o
	@echo "  CC $<"
	@$(CC) $(CFLAGS) -D_GNU_SOURCE -DVM -DPALMER -c -o $@ $<

$(B)/maccomp.o/%.o: COMPSRC/%.c $(MC_HDRS) | $(B)/maccomp.o
	@echo "  CC $<"
	@$(CC) $(CFLAGS) -DINTDIAGS -IMESRC -c -o $@ $<

$(B)/me.o $(B)/maccomp.o:
	@mkdir -p $@

macros: $(MACROS:%=$(B)/macros/%.exm)

# The macros are compiled in a copy of their directory, as they include
# each other and the compiler writes its output next to the source.
$(B)/macros/%.exm: MACROS/% $(B)/maccomp | $(B)/macros/MEKEYS.H
	@echo "  MACCOMP $<"
	@install -m 644 $< $(B)/macros
	@cd $(B)/macros && ../maccomp $(<F) > $(<F).log && test -f $(<F).exm || { cat $(<F).log; exit 1; }

$(B)/macros/HELPME.exm: MACROS/MENU     # which it includes

$(B)/macros/MEKEYS.H: MACROS/MEKEYS.H MACROS/MENU
	@mkdir -p $(B)/macros
	@install -m 644 MACROS/MENU MACROS/MEKEYS.H $(B)/macros

check: all macros
	python3 tests/test_me.py

DATA    = $(DESTDIR)$(PREFIX)/share/me

install: all macros
	install -d $(DESTDIR)$(PREFIX)/bin $(DATA)/HELP $(DATA)/MACROS
	install $(B)/me $(B)/maccomp $(DESTDIR)$(PREFIX)/bin
	install -m 644 CONFIG.ME $(DATA)
	install -m 644 HELP/* $(DATA)/HELP
	install -m 644 $(B)/macros/*.exm $(filter-out MACROS/HELP,$(wildcard MACROS/*)) $(DATA)/MACROS

# the user's manual, needs LaTeX
manual: $(B)/manual.pdf

$(B)/manual.pdf: DOC/manual.tex
	@mkdir -p $(B)/doc
	latexmk -pdf -interaction=nonstopmode -halt-on-error -outdir=$(abspath $(B))/doc $< >/dev/null
	cp $(B)/doc/manual.pdf $@

clean:
	rm -rf build

.PHONY: all macros check install manual clean
.DELETE_ON_ERROR:
