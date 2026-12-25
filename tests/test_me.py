#!/usr/bin/env python3
"""Tests of the Linux build of ME.

  python3 tests/test_me.py [word ...]     only the tests with these words

Two kinds of tests:
 * dos_results.json has editing macros with the file that the original DOS
   ME.EXE wrote after running each. The Linux build must write the same.
 * The keyboard tests below run ME in a pseudo-terminal and type at it.

ME_BINARY names another editor binary to test, such as a sanitizer build.
"""
import json, os, signal, stat, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from medrive import *

MACCOMP = ROOT + '/build/maccomp'
A = b'one\ntwo\nthree\nfour\nfive\n'
SH_F6, SH_F7, ALT_F7, ALT_F8, ALT_F9, SH_F10 = (
    '\x1b[17;2~', '\x1b[18;2~', '\x1b[18;3~', '\x1b[19;3~', '\x1b[20;3~',
    '\x1b[21;2~')
ALT2 = alt('2')
TESTS = []


def test(name):
    def add(f):
        TESTS.append((name, f))
        return f
    return add


def equal(got, want):
    if got != want:
        raise AssertionError('got  %.400r\n    want %.400r' % (got, want))


def edit(name, before, keys, after, args=[], **kw):
    """Edits a file with some keys; it must then contain 'after'."""
    def f(d):
        open(d + '/f', 'wb').write(before)
        m = Me(args + ['f'], d, **kw).keys(*keys)
        m.keys(EXIT)
        try:
            if m.p.poll() is None:          # asks only if it was modified
                m.keys('y')
        except AssertionError:              # it was just about to end
            if m.p.poll() != 0:
                raise
        equal(m.end(), 0)
        equal(open(d + '/f', 'rb').read(), after)
    TESTS.append((name, f))


# ---------------------------------------------------- the same as in DOS
dos = json.load(open(ROOT + '/tests/dos_results.json'))


def macro_source(body):
    return ('init()\n{\n  int n, i;\n  string s;\n  ' +
            body.replace('; ', ';\n  ') + '\n'
            '  insert(sprintf("[%d,%d,%d]", currlinenum(), currcol(),'
            ' lastlinenum()));\n'
            '  clear_mark();\n  writefile("OUT");\n'
            '  set_buffer_modified(currbuf(), 0);\n  ungetc(4);\n}\n')


# Here the undo of DOS loses text or mixes up the lines, and ours must not
R = '  three words here\nfour fourteen (x (y) z)\n\nfive\tand\ttabs\nlast line\n'
BETTER_THAN_DOS = {
    'goline(3); delline(); command(136);': 'one\ntwo\n[3,1,7]' + R,
    'goline(2); setcol(2); mark(); goline(4); setcol(5); ungetc(\'d\'); '
    'mark(); command(136); insert("|");': 'one\nt\n|[3,2,7]' + R,
    'goline(2); command(194); command(195); command(195); command(136); '
    'insert("|"); command(136); command(136); insert("^");':
        'one\n^[2,2,6]' + R,
    # These undo a movement of the cursor in DOS, and only changes here
    'goline(2); insert("abc"); command(136); command(136); insert("|");':
        'one\n|[2,2,7]two\n' + R,
    'goline(2); command(136); insert("|");': 'one\n|[2,2,7]two\n' + R,
    'goline(4); setcol(6); insert("\\n"); command(136); insert("|");':
        'one\ntwo\n' + R.replace('four ', 'four |[4,7,7]'),
    'goline(2); command(187); down(); command(187); command(136); '
    'command(136); insert("|");': 'one\n|[2,2,7]two\n' + R,
    # In DOS '^' does not match an empty line, though '$' does
    'fsubst("^", "> ", 0);': '[1,1,7]' + ''.join(
        '> %s\n' % s for s in ('one\ntwo\n' + R).split('\n')[:-1]),
    'fsubst(" *", "_", 0);':        # the same for what can match nothing
        '[1,1,7]_one\n_two\n_three_words_here\n_four_fourteen_(x_(y)_z)\n_\n'
        '_five\tand\ttabs\n_last_line\n',
    # In DOS a match directly behind one which was deleted is missed
    'fsubst("e", "", 0);':
        '[1,1,7]on\ntwo\n  thr words hr\nfour fourtn (x (y) z)\n\nfiv\tand\ttabs\nlast lin\n',
    # DOS leaves the line ends within the lines, so that it has only 7 of them
    'fsubst("o", "a\\nb", 0);':
        '[1,1,12]a\nbne\ntwa\nb\n  three wa\nbrds here\nfa\nbur fa\nburteen (x (y) z)\n\n'
        'five\tand\ttabs\nlast line\n',
    # In DOS the cursor goes to a column of the last line which was searched
    'goline(7); rsubst("t", "T", 0);':
        ('one\ntwo\n' + R).replace('t', 'T').replace('last', '[7,1,7]last')
                          .replace('lasT', '[7,1,7]last'),
    # In DOS the tab stops stay where they were
    'change_option("ta", 4); goline(6); goeol(); insert(itoa(currcol()));':
        'one\ntwo\n' + R.replace('tabs', 'tabs17[6,19,7]')}


def dos_test(t):
    def f(d):
        open(d + '/CONFIG.ME', 'w').write(dos['config'])
        open(d + '/T', 'w').write(macro_source(t['macro']))
        open(d + '/F', 'w').write(dos['text'])
        subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=10)
        equal(Me(['F', '-lT'], d, env={'ME': d}, rows=25, cols=80).end(), 0)
        equal(open(d + '/OUT', encoding='latin-1').read(),
              BETTER_THAN_DOS.get(t['macro'], t['result']))
    return f


for t in dos['tests']:
    TESTS.append(('dos ' + t['macro'], dos_test(t)))

# ---------------------------------------------------- files stay intact
LONG = b'\t'.join(b'%d' % i for i in range(3000)) + b'\n'
edit('file crlf', b'a\r\nb\r\n', ['X'], b'X\r\nb\r\n')
edit('file crlf no final newline', b'a\r\nb', ['X'], b'X\r\nb')
edit('file mixed line ends', b'a\r\nb\nc\r\n', ['X'], b'X\r\nb\nc\r\n')
edit('file no final newline', b'a\nb', ['X'], b'X\nb')
edit('file long lines', A + LONG + A, ['X'], b'X' + (A + LONG + A)[1:])
edit('file many lines', A * 60000, ['X'], b'X' + (A * 60000)[1:])
edit('file high bytes', bytes(range(1, 256)).replace(b'\n', b'') + b'\nq\n',
     [DOWN, 'X'], bytes(range(1, 256)).replace(b'\n', b'') + b'\nX\n')
edit('file null bytes', b'a\n\0b\0\n', [' ', 'X'], b'X\n\0b\0\n')
edit('file utf-8 input', A, [INS, 'é'], 'é'.encode() + A)
edit('file empty', b'', [INS, 'new'], b'new\n')
edit('file emptied', A, ['\x1b', '5', DELLINE], b'')
edit('file emptied and written', A, ['\x1b', '5', DELLINE, WRITE, '\r'], b'')


@test('file new and empty is not asked about')
def _(d):
    equal(Me(['g'], d).keys(INS, 'a', BS, EXIT).end(), 0)
    equal(os.listdir(d), [])


@test('file emptied has a backup')
def _(d):
    open(d + '/f', 'wb').write(A)
    equal(Me(['f'], d).keys('\x1b', '5', DELLINE).save(), 0)
    equal(open(d + '/f.bak', 'rb').read(), A)


@test('file permissions, link and backup')
def _(d):
    open(d + '/real', 'wb').write(A)
    os.chmod(d + '/real', 0o750)
    os.symlink('real', d + '/f')
    equal(Me(['f'], d).keys('X').save(), 0)
    equal(open(d + '/real', 'rb').read(), b'X' + A[1:])
    equal(stat.S_IMODE(os.stat(d + '/real').st_mode), 0o750)
    equal(os.path.islink(d + '/f'), True)
    equal(open(d + '/f.bak', 'rb').read(), A)


@test('file cannot be written')
def _(d):
    if os.getuid() == 0:
        return
    open(d + '/f', 'wb').write(A)
    os.chmod(d + '/f', 0o444)
    m = Me(['f'], d).keys('X', EXIT, 'y', ' ')
    equal(m.p.poll(), None)                 # still there, nothing is lost
    m.keys(WRITE, 'g\r')
    equal(open(d + '/g', 'rb').read(), b'X' + A[1:])
    m.keys(EXIT)
    m.keys('n', 'y')                        # don't save; yes, I am sure
    m.end()
    equal(open(d + '/f', 'rb').read(), A)


@test('file saved on hangup')
def _(d):
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys('X')
    m.p.send_signal(signal.SIGHUP)
    m.end()
    equal(any(open(d + '/' + n, 'rb').read() == b'X' + A[1:]
              for n in os.listdir(d)), True)


# ---------------------------------------------------- the keyboard
edit('key overstrike', A, ['X'], b'X' + A[1:])
edit('key insert', A, [INS, 'ab\rcd'], b'ab\ncd' + A)
edit('key delete', A, [DEL, DEL], A[2:])
edit('key backspace', A, [DOWN, BS], b'onetwo\nthree\nfour\nfive\n')
edit('key delete line and undo', A, [DELLINE, UNDO, 'x'], b'x' + A[1:])
edit('key search', A, [SEARCH, 'four\r', 'X'], A.replace(b'four', b'Xour'))
edit('key search fails', A, [SEARCH, 'zzz\r', ' ', 'X'], b'X' + A[1:])
edit('key substitute', A, [SUBST, 'o\r', '0\r', 'n'], A.replace(b'o', b'0'))
edit('key substitute, asking', A, [SUBST, 'o\r', '0\r', 'y', 'y', 'n', 'y'],
     b'0ne\ntwo\nthree\nf0ur\nfive\n')
edit('key mark and pick', A, [MARK, DOWN, DOWN, MARK, 'p', PASTE],
     b'one\ntwo\nt\nhree\nfour\nfive\n')
TEN = b''.join(b'line%d\n' % i for i in range(1, 11))
edit('mark, lines inserted above it', TEN,
     [DOWN, DOWN, MARK, UP, UP] + [INSLINE] * 5 + [DOWN] * 3 + [MARK, 'd'],
     b'\n\n\nine3\n' + TEN[18:])
edit('mark, lines inserted above it, undo', TEN,
     [DOWN, DOWN, MARK, UP, UP] + [INSLINE] * 5 + [DOWN] * 3 +
     [MARK, 'd', UNDO], b'\n' * 5 + TEN)
edit('mark, lines deleted above it', TEN,
     [DOWN] * 7 + [MARK] + [UP] * 7 + [DELLINE] * 5 + [DOWN] * 3 +
     [MARK, 'd'], b'line6\nline7\nine9\nline10\n')
edit('mark in a pick buffer which is then replaced', TEN,
     [CUT, alt('2'), '$0\r', MARK, '\x0e', CUT, '\x10', MARK, MARK, '\x1b',
      alt('1'), 'X'], b'Xine3\n' + TEN[18:])
edit('mark, rectangle, lines inserted above it', TEN,
     [DOWN, DOWN, SH_F7, UP, UP] + [INSLINE] * 2 + [DOWN] * 3 +
     [SH_F7, 'd', 'd'], b'\n\nline1\nine2\nine3\n' + TEN[18:])
edit('key rectangle', b'abcdef\nghijkl\n',
     [RIGHT, SH_F7, RIGHT, RIGHT, DOWN, SH_F7, 'd', 'd'], b'aef\ngkl\n')
edit('key mark lines', A, [ALT_F7, DOWN, ALT_F8, CUT, DOWN, PASTE],
     b'three\none\ntwo\nfour\nfive\n')
edit('key duplicate', A, [ALT_F9], b'one\n' + A)
edit('key go to line', A, [alt('g'), '3\r', 'X'], A.replace(b'thr', b'Xhr'))
edit('key quote', A, [INS, alt('q'), '\x01'], b'\x01' + A)
edit('key keystroke macro', A, [CAPTURE, 'X', HOME, DOWN, CAPTURE, ' ',
                              PLAY],
     b'Xne\nXwo\nthree\nfour\nfive\n')
edit('key split windows', A, [alt('2'), '\r', DELLINE, '\x1b*', DELLINE,
                              alt('1')], b'three\nfour\nfive\n')
edit('key split vertically', A, [RIGHT] * 30 + [alt('4'), '\r', DELLINE,
                                                alt('1')], A[4:])
edit('key options, version, help', A,
     [alt('o'), '\x1b', alt('v'), ' ', alt('h'), '3', '\x1b', 'X'],
     b'X' + A[1:])


@test('key read file')
def _(d):
    open(d + '/f', 'wb').write(A)
    open(d + '/g', 'wb').write(b'x\ny\n')
    equal(Me(['f'], d).keys(SH_F10, 'g\r').save(), 0)
    equal(open(d + '/f', 'rb').read(), b'x\ny\n' + A)


@test('key shell command')
def _(d):
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys(alt('x'), 'echo hi > made\r', '\r', 'X')
    equal(m.save(), 0)
    equal(open(d + '/made').read(), 'hi\n')
    equal(open(d + '/f', 'rb').read(), b'X' + A[1:])


@test('key capture command output')
def _(d):
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys('\x18', 'echo cap; echo ture\r', WRITE, 'o\r')
    equal(open(d + '/o', 'rb').read(), b'cap\nture\n')
    m.p.kill()
    m.p.wait()


@test('start finds CONFIG.ME and help without $ME')
def _(d):
    if os.environ.get('ME_BINARY'):         # not in its place
        return
    open(d + '/f', 'wb').write(b'\tx\n')
    m = Me(['f'], d, env={'ME': ''}).keys(alt('h'))
    equal('FUNCTION' in m.text() or 'CURSOR' in m.text().upper(), True)
    m.p.kill()
    m.p.wait()


@test('macro samples all compile')
def _(d):
    names = [f for f in os.listdir(ROOT + '/MACROS')
             if f not in ('HELP', 'MEKEYS.H')]
    equal([n for n in names
           if not os.path.exists(ROOT + '/build/macros/%s.exm' % n)], [])


@test('macro box sample')
def _(d):
    open(d + '/f', 'wb').write(b'abc\ndef\n\n')
    m = Me(['f', '-l' + ROOT + '/build/macros/BOX'], d)
    m.keys(SH_F7, RIGHT, RIGHT, DOWN, '\x02')
    equal(m.save(), 0)
    equal(open(d + '/f', 'rb').read(), b'/***\n*ab*c\n*de*f\n***/\n\n')


edit('key delete to end of line', b'one two\nx\n', [RIGHT, '\x0b'], b'o\nx\n')


@test('key next and previous window')
def _(d):
    for n in 'fgh':
        open(d + '/' + n, 'wb').write(A)
    m = Me(['f', 'g', 'h'], d)
    m.keys('0', '\x0e', '1', '\x0e', '2', '\x10', LEFT, '3')
    for n in range(3):
        m.keys(WRITE, '\r', '\x0e')
    m.p.kill()
    m.p.wait()
    equal(sorted(open(d + '/' + n, 'rb').read()[:1] for n in 'fgh'),
          [b'0', b'2', b'3'])


# Marking a block must not change the tabs
T = b'all:\n\tcc a.c\t# x\n\tcc b.c\t\tyy\nlast\n'
TX = b'X' + T[1:]
M = [DOWN, MARK, DOWN, MARK]            # marks "\\tcc a.c\\t# x", "\\t"
RM = [DOWN, SH_F7, DOWN, RIGHT, SH_F7]  # columns 1-3 or 1-9 of these lines
for ta in (2, 8):
    C = 'ta %d\ner 0\nai 0\n\n' % ta
    def tabs(name, keys, after, before=T, C=C, ta=ta):
        def f(d):
            open(d + '/CONFIG.ME', 'w').write(C)
            open(d + '/f', 'wb').write(before)
            equal(Me(['f'], d, env={'ME': d}).keys(*keys).save(), 0)
            equal(open(d + '/f', 'rb').read(), after)
        TESTS.append(('tabs %d %s' % (ta, name), f))
    HOMEX = [alt('g'), '1\r', 'X']
    tabs('mark and escape', M + ['\x1b'] + HOMEX, TX)
    tabs('mark and copy', M + ['c'] + HOMEX, TX)
    tabs('mark rectangle and copy', RM + ['c'] + HOMEX, TX)
    tabs('copy and paste', M[:3] + [END, MARK, 'c', alt('g'), '4\r', PASTE],
         T[:-5] + T[5:-5] + b'last\n')
    tabs('delete', M + ['d'], b'all:\ncc b.c\t\tyy\nlast\n')
    tabs('delete within a line',
         [DOWN, RIGHT, MARK, RIGHT, RIGHT, MARK, 'd'],
         T.replace(b'cc a', b'a'))
    tabs('delete within a line and undo',
         [DOWN, RIGHT, MARK, RIGHT, RIGHT, MARK, 'd', UNDO], T)
    tabs('delete to the end of line and undo',
         [DOWN, RIGHT, '\x0b', UNDO], T)
    tabs('rectangle deleted and undone', RM + ['d', 'd', UNDO], T)
    tabs('rectangle blanked and undone', RM + ['d', 'b', UNDO], T)
    tabs('write a block', M + ['w'] + ['\x15', BS, 'g\r'] + HOMEX, TX)
    tabs('indent right and left', M + ['i', RIGHT, LEFT, '\r'] + HOMEX, TX)
    tabs('indent right', M + ['i', RIGHT, '\r'],
         T.replace(b'\tcc', b'\t\tcc' if ta == 2 else b'\t  cc'))
    tabs('indent left', M + ['i', LEFT, '\r'],
         T.replace(b'\tcc', b'cc' if ta == 2 else b'      cc'))
tabs('rectangle of a tab stop', [DOWN, SH_F7, UP] + [RIGHT] * 7 + [SH_F7, 'd', 'd'],
     b'8\tb\nq\n', b'01234567' b'8\tb\n\tq\n')
edit('indent left one blank', b' abc\nabc\n   abc\n',
     [MARK, DOWN, DOWN, MARK, 'i', LEFT, '\r'], b'abc\nabc\n abc\n')


# One undo takes back one command
U = b'one two\n\tthree\tx\n\n  four five six\nabc\n\tlast\n'
SH_F8, SH_F9 = '\x1b[19;2~', '\x1b[20;2~'
CMDS = {
    'delete line': DELLINE, 'delete 3 lines': ['\x1b', '3', DELLINE],
    'cut': CUT, 'cut 2 lines': ['\x1b', '2', CUT], 'cut and append': SH_F8,
    'cut marked lines': ALT_F7 + DOWN + ALT_F8 + CUT,
    'cut lines which are apart': ALT_F7 + DOWN * 2 + ALT_F7 + CUT,
    'delete marked lines': ALT_F7 + DOWN + ALT_F8 + DELLINE,
    'delete block': MARK + DOWN * 2 + RIGHT + MARK + 'd',
    'delete block marked upwards': MARK + UP + RIGHT + MARK + 'd',
    'delete rectangle': SH_F7 + DOWN + RIGHT * 2 + SH_F7 + 'dd',
    'blank rectangle': SH_F7 + DOWN * 2 + RIGHT * 2 + SH_F7 + 'db',
    'blank rectangle upwards': SH_F7 + UP + RIGHT * 6 + SH_F7 + 'db',
    'indent': MARK + DOWN + MARK + 'i' + RIGHT * 2 + '\r',
    'unindent': MARK + DOWN * 2 + MARK + 'i' + LEFT + '\r',
    'read file': SH_F10 + 'g\r', 'paste': SH_F9 + DOWN + PASTE,
    'delete to end of line': '\x0b', 'type past the end': END + RIGHT * 5 + 'Q'}


def undo_test(keys, line, col):
    def f(d):
        open(d + '/CONFIG.ME', 'w').write('ta 8\ner 0\nai 0\nin 0\n\n')
        open(d + '/f', 'wb').write(U)
        open(d + '/g', 'wb').write(b'g1\n\tg2\n')
        m = Me(['f'], d, env={'ME': d})
        m.keys(alt('g'), '%d\r' % line, RIGHT * col,
               *(keys if isinstance(keys, list) else [keys]))
        m.keys(UNDO, WRITE, '\r')
        m.p.kill()
        m.p.wait()
        equal(open(d + '/f', 'rb').read(), U)
    return f


for n, keys, want in (
        ('skips movements', ['X', DOWN, DOWN, RIGHT, UNDO], b''),
        ('at the start', ['X', UNDO, DOWN, UP, UNDO, ' '], b''),
        ('of what is typed at two times', ['X', LEFT, RIGHT, 'Y', UNDO], b'X'),
        ('twice', ['X', DOWN, UP, 'Y', UP, DOWN, UNDO, DOWN, UNDO], b''),
        ('after many movements', ['X'] + [DOWN + UP] * 40 + [UNDO], b'')):
    edit('undo ' + n, U, [INS] + keys, want + U,
         env={'ME': ROOT, 'MEFLAGS': '-uc20'})


for n, k in CMDS.items():
    for line, col in ((1, 0), (2, 2), (3, 0), (5, 1), (6, 1)):
        TESTS.append(('undo %s at %d,%d' % (n, line, col),
                      undo_test(k, line, col)))

def mark_test(keys, line, col, undo):
    """After a save, ME must ask again exactly if the text has changed"""
    def f(d):
        open(d + '/CONFIG.ME', 'w').write('ta 8\ner 0\nai 0\nin 0\n\n')
        open(d + '/f', 'wb').write(U)
        open(d + '/g', 'wb').write(b'g1\n\tg2\n')
        m = Me(['f'], d, env={'ME': d})
        keys_ = [alt('g'), '%d\r' % line, RIGHT * col,
                 *(keys if isinstance(keys, list) else [keys])]
        if undo:
            m.keys(*keys_, WRITE, '\r', UNDO)
        else:
            m.keys('Q', UNDO, WRITE, '\r', *keys_)
        m.keys(WRITE, 'o\r', EXIT)
        asked = 'save it?' in m.text()
        if asked:
            m.keys('n', 'y')
        equal(m.end(), 0)
        equal(asked, open(d + '/o', 'rb').read() != open(d + '/f', 'rb').read())
    return f


for n, k in dict(CMDS, **{
        'type': 'Q', 'insert': [INS, 'Q'], 'enter': '\r', 'tab': [INS, '\t'],
        'backspace': BS, 'delete': DEL, 'delete word': '\x1b[3;2~',
        'join lines': END + DEL, 'join lines with backspace': HOME + BS,
        'insert line': INSLINE, 'add line': '\x1b[1;2Q',
        'duplicate': '\x1b[20;3~', 'restore': [DELLINE, WRITE, '\r', alt('u')],
        'replace': [SUBST, 'e\r', 'E\r', 'n'],
        'replace, asking': [SUBST, 'e\r', 'E\r', 'y', 'y', 'q'],
        'replace nothing': [SUBST, 'zzz\r', 'E\r', 'n'],
        'quote': [alt('q'), 'Q'], 'move': DOWN + RIGHT, 'copy': SH_F9,
        'search': [SEARCH, 'six\r']}).items():
    for line, col in ((1, 0), (3, 0), (4, 3)):
        for undo in (False, True):
            TESTS.append(('asks after %s%s at %d,%d' % (
                n, ' undone' * undo, line, col),
                mark_test(k, line, col, undo)))


@test('save clears the mark')
def _(d):
    open(d + '/f', 'wb').write(A)
    for name in ('', './f', d + '/f'):              # ways to name the file
        m = Me(['f'], d).keys(INS, 'X', WRITE, name + '\r', EXIT)
        equal(m.end(), 0)
    equal(open(d + '/f', 'rb').read(), b'XXX' + A)


@test('save of a part or a copy keeps the mark')
def _(d):
    open(d + '/f', 'wb').write(A)
    for keys in ([WRITE, 'o\r'], [alt('w'), 'p\r'],
                 [ALT_F7, alt('w'), 'q\r'],
                 [MARK, DOWN, MARK, 'w', 'r\r']):
        m = Me(['f'], d).keys('X', HOME, *keys)
        m.keys(EXIT)
        equal('save it?' in m.text(), True)
        m.keys('n', 'y')
        equal(m.end(), 0)
    equal(open(d + '/f', 'rb').read(), A)


@test('save makes a backup')
def _(d):
    def read(n):
        return open(d + '/' + n, 'rb').read()
    open(d + '/f', 'wb').write(A)
    open(d + '/g', 'wb').write(b'old\n')
    m = Me(['f'], d).keys(INS, 'X', WRITE, '\r')
    equal([read('f'), read('f.bak')], [b'X' + A, A])
    m.keys(WRITE, '\r')                         # nothing new to save
    equal(read('f.bak'), A)
    m.keys(WRITE, 'g\r')
    equal('replace it?' in m.text(), True)
    m.keys('n', ' ')
    equal([read('g'), os.path.exists(d + '/g.bak')], [b'old\n', False])
    m.keys(WRITE, 'g\r', 'y')
    equal([read('g'), read('g.bak')], [b'X' + A, b'old\n'])
    equal(m.keys(EXIT).end(), 0)


@test('save of a part over its own file asks')
def _(d):
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys(MARK, DOWN, MARK, 'w', 'f\r')
    equal('replace it?' in m.text(), True)
    m.keys('n', ' ', EXIT)
    equal(m.end(), 0)
    equal(open(d + '/f', 'rb').read(), A)


@test('save with bk 0 makes no backup')
def _(d):
    open(d + '/CONFIG.ME', 'w').write('bk 0\n')
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d, env={'ME': d}).keys('X', WRITE, '\r', EXIT)
    equal(m.end(), 0)
    equal(os.path.exists(d + '/f.bak'), False)


@test('file: a directory is not opened')
def _(d):
    os.mkdir(d + '/dir')
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys(INS, ALT2, 'dir\r')
    equal('That is a directory' in m.text(), True)
    m.keys(' ', 'X')                    # still in f, in one window
    equal(m.save(), 0)
    equal(open(d + '/f', 'rb').read(), b'X' + A)
    m = Me(['dir', 'f'], d).keys(' ')
    m.keys(INS, 'Y')
    equal(m.save(), 0)
    equal(open(d + '/f', 'rb').read(), b'YX' + A)
    m = Me(['dir'], d).keys(' ', 'dir\r', ' ', 'f\r')   # asks for another
    m.keys(INS, 'Z')
    equal(m.save(), 0)
    equal(open(d + '/f', 'rb').read(), b'ZYX' + A)


@test('file: an unreadable one is not opened')
def _(d):
    if os.getuid() == 0:
        return
    open(d + '/f', 'wb').write(A)
    open(d + '/g', 'wb').write(A)
    os.chmod(d + '/g', 0o200)
    m = Me(['f'], d).keys(INS, ALT2, 'g\r')
    equal("Can't read that file" in m.text(), True)
    m.keys(' ', 'X')
    equal(m.save(), 0)
    equal(open(d + '/f', 'rb').read(), b'X' + A)
    os.chmod(d + '/g', 0o600)
    equal(open(d + '/g', 'rb').read(), A)


@test('asks if another program has changed the file')
def _(d):
    def read():
        return open(d + '/f', 'rb').read()
    ASK = 'Another program has changed'
    for keys in ([WRITE, '\r'], [EXIT, 'y']):
        open(d + '/f', 'wb').write(A)
        m = Me(['f'], d).keys(INS, 'X')
        open(d + '/f', 'wb').write(b'other\n')
        m.keys(*keys)
        equal(ASK in m.text(), True)
        m.keys('n', ' ')
        equal(read(), b'other\n')
        m.keys('Y', *keys)
        m.keys('y')
        equal(read(), b'XY' + A)
        equal(open(d + '/f.bak', 'rb').read(), b'other\n')
        if m.p.poll() is None:
            m.keys('Z', WRITE, '\r')            # our own change is no other
            equal(m.text().count(ASK), 2)
            m.keys(EXIT)
        equal(m.end(), 0)
    m = Me(['new'], d).keys('X')                # made since we were started
    open(d + '/new', 'wb').write(b'other\n')
    m.keys(WRITE, '\r')
    equal(ASK in m.text(), True)
    m.keys('y', EXIT)
    equal(m.end(), 0)


def open_twice(args, keys, name='f', before=A):
    """X and Y are typed into what is one file; both must be in it"""
    def f(d):
        os.mkdir(d + '/s')
        for n in (name, 'g') if before else ('g',):
            open(d + '/' + n, 'wb').write(before or A)
        m = Me(args, d, env={'ME': ROOT, 'MEPATH': d + '/s'})
        m.keys(*[k.replace('$D', d) for k in keys])
        try:
            for i in range(3):          # one for each window
                seen = len(m.text())
                m.keys(EXIT)
                if 'save it?' in m.text()[seen:]:
                    m.keys('y')
        except AssertionError:          # it ended at the last window
            pass
        equal(m.end(), 0)
        got = open(d + '/' + name, 'rb').read()
        equal([got.count(b'X'), got.count(b'Y')], [1, 1])
        equal(open(d + '/g', 'rb').read(), A)
    return f


for n, args, keys in (
        ('./f', ['f'], [INS, 'X', ALT2, './f\r', 'Y']),
        ('f', ['f'], [INS, 'X', ALT2, 'f\r', 'Y']),
        ('full path', ['f'], [INS, 'X', alt('4'), '$D/f\r', 'Y']),
        ('path with ..', ['f'], [INS, 'X', ALT2, 's/../f\r', 'Y']),
        ('from another window', ['f', 'g'],
         [ALT2, './f\r', INS, 'X', '\x0e', ALT2, 'f\r', 'Y']),
        ('twice on the command line', ['f', './f'], [INS, 'X', 'Y'])):
    TESTS.append(('file opened twice, ' + n, open_twice(args, keys)))
TESTS.append(('file opened twice, new', open_twice(
    ['n'], [INS, 'X', ALT2, './n\r', 'Y'], 'n', None)))
TESTS.append(('file opened twice, in MEPATH', open_twice(
    ['f'], [INS, 'X', ALT2, 'f\r', 'Y'], 's/f')))


for n, keys, want in (
        ('', 'aaa bbb ccc', b'aaa bbb \nccc'),
        ('long first word', 'abcdefghijklmn op qr', b'abcdefghijklmn \nop qr'),
        ('long words', 'abcdefghijkl mnopqrstuvwx yz',
         b'abcdefghijkl \nmnopqrstuvwx \nyz'),
        ('indented', '   abcdefghijkl mn', b'   abcdefghijkl \nmn'),
        ('one word', 'abcdefghijklmnop', b'abcdefghijklmnop')):
    edit('word wrap key ' + n, b'\n', [alt('m'), '10\r', '\x17', INS] + list(keys),
         want + b'\n', env={'ME': ROOT, 'MEFLAGS': '-ai0'})


edit('save, then delete the only line', b'abc\n', ['X', WRITE, '\r', DELLINE],
     b'')


B = b''.join(b'%05d abc\n' % i for i in range(3000))
V = b'abcdef\nabcd\nab\n\nlast\n'         # blank out columns 5-6 of 4 lines
KV = [RIGHT * 4, SH_F7, DOWN * 3, RIGHT, SH_F7, 'd', 'b']
edit('blank rectangle on short lines', V, KV, b'abcd  \nabcd  \nab\n\nlast\n')
edit('undo blank rectangle on short lines', V, KV + [UNDO, HOME, 'X'],
     b'X' + V[1:])
edit('undo cut then older change', A, [DOWN, DOWN, 'Z', UP, UP, HOME, CUT, UNDO],
     A.replace(b'thr', b'Zhr'))
edit('undo cuts one by one', A, [CUT, CUT, CUT, UNDO], A[8:])
edit('undo with a count', A, [INS, 'abc', '\x1b', '3', UNDO, 'X'], b'X' + A)
edit('undo big cut', B, ['\x1b', '2500', CUT, UNDO, 'X'], b'X' + B[1:])
edit('undo big replace', B, [SUBST, 'abc\r', 'X\r', 'n', UNDO, 'X'],
     b'X' + B[1:])
TT = b'\ta\ta\tq\n\t\ta a\n'
for n, old, new, answer, done in (
        ('all', 'a', 'b', 'n', TT.replace(b'a', b'b')),
        ('longer', 'a', 'xyz', 'n', TT.replace(b'a', b'xyz')),
        ('asking', 'a', 'xyz', 'yyyny', b'\txyz\txyz\tq\n\t\ta xyz\n'),
        ('nothing', 'a', '', 'n', TT.replace(b'a', b'')),
        ('from tab', '\\t', '.', 'n', TT.replace(b'\t', b'.')),
        ('to tab', 'a', '\\t', 'n', TT.replace(b'a', b'\t'))):
    k = [SUBST, old + '\r', new + '\r'] + list(answer)
    edit('tabs replace ' + n, TT, k, done)
    edit('undo replace on lines with tabs, ' + n, TT,
         ['X'] + k + [UNDO, alt('g'), '2\r', 'Y'],
         b'Xa\ta\tq\nY\ta a\n')
edit('undo big indent', B, [MARK, CTRL_PGDN, MARK, 'i' + RIGHT + '\r', UNDO, 'X'],
     b'X' + B[1:])
Z = b''.join(b'%06d ' % i + b'z' * 90 + b'\n' for i in range(16000))
edit('undo cut of 1.5 MB', Z, ['\x1b', '15000', CUT, UNDO, 'X'], b'X' + Z[1:])
edit('undo when old text is gone', Z,
     ['\x1b', '6000', CUT, '\x1b', '6000', CUT, UNDO, UNDO, ' ', 'X'],
     b'X' + Z[98 * 6000 + 1:])
edit('read file at line 2', A, [DOWN, SH_F10, 'f\r', 'X'],
     b'one\nX' + A[1:] + A[4:])


W = b'0123456789' * 13 + b'\n'
for n in (30, 38, 40, 41):
    edit('narrow terminal %d' % n, W, [END, 'X', HOME, 'Y', END, LEFT, 'Z'],
         b'Y' + W[1:-1] + b'Z\n', cols=n)
    edit('narrow terminal typing %d' % n, b'\n', ['a' * 100, HOME, 'X'],
         b'X' + b'a' * 99 + b'\n', cols=n)


def no_file_test(call):
    def f(d):
        open(d + '/f', 'wb').write(A)
        open(d + '/T', 'w').write('init()\n{\n  %s;\n}\n' % call)
        subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=10)
        m = Me(['-lT', 'f'], d)
        equal('none is open yet' in m.text(), True)
        equal(m.keys(' ', 'X').save(), 0)
        equal(open(d + '/f', 'rb').read(), b'X' + A[1:])
    return f


def compiler(name, source, message, rc, files={}):
    """What maccomp says, and whether it leaves a file"""
    def f(d):
        for n, s in dict(files, T=source).items():
            open(d + '/' + n, 'w').write(s)
        r = subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                           capture_output=True, text=True, timeout=10)
        equal([r.returncode, r.stdout], [rc, message + '\n'])
        equal(os.path.exists(d + '/T.exm'), rc == 0)
    TESTS.append(('maccomp ' + name, f))


compiler('includes itself', '#include T\n',
         'T(1) : #include files are nested too deep', 1)
compiler('includes in a circle', '#include U\n',
         'T(1) : #include files are nested too deep', 1,
         {'U': '#include T\n'})
compiler('error leaves no file', 't()\n{\n  goto x;\n}\n',
         'T(4) : Undefined label x', 1)


compiler('continue outside a loop', 't()\n{\n  switch (1) { case 1: continue; }\n}\n',
         'T(3) : continue is not in a loop', 1)
compiler('break outside a loop', 't()\n{\n  break;\n}\n',
         'T(3) : break is not in a loop or switch', 1)


compiler('unfinished comment', 't()\n{\n  insert("a"); /* ab * / \n}\n\n',
         'the comment which starts in T(3) has no end', 1)
compiler('unfinished comment in an include', '#include "I"\nt() { } /* */\n',
         'T(1) : the comment which starts in I(2) has no end', 1,
         {'I': 'int i;\n/* x\n'})
compiler('comments', '/**/ /***/ /* a ** b **/\nt() { /*/ x */ }\n/* end */',
         'The compiled macro is in file T.exm', 0)
compiler('function twice', 't() { }\nu() { }\nt() { insert("a"); }\n',
         'T(3) : function t is defined twice', 1)


compiler('parameter twice', 'h(a) { }\ng(a, b, a)\n  int a;\n{ }\n',
         'T(2) : the parameter a is there twice', 1)


for n, source, message in (
        ('two defaults', 't() { switch (1) { default: ; default: ; } }',
         'a switch can have only one default'),
        ('declared as two types', 'int y; string y; t() { }',
         'y is declared twice, and not as the same'),
        ('declared as an array and not', 'int y[3], y; t() { }',
         'y is declared twice, and not as the same'),
        ('huge array', 'int y[1073741825]; t() { }',
         'the size of the array y is wrong'),
        ('subscript without an array', 'int x; t() { return x[2]; }',
         'x is not an array'),
        ('goto without a label', 't() { goto ; }',
         'goto needs the name of a label'),
        ('string too long', 't() { insert("' + 'k' * 1024 + '"); }',
         'the string is too long')):
    compiler(n, source, 'T(1) : ' + message, 1)


def nested(n):
    return 't() { insert(' + 'itoa(atoi(' * n + '"7"' + '))' * n + '); }\n'


compiler('calls nested 11 deep', nested(5),
         'T(1) : Function calls are nested too deep', 1)
compiler('calls nested 9 deep', nested(4),
         'The compiled macro is in file T.exm', 0)
compiler('calls nested 10 deep', nested(4).replace('"7"', 'chr(55)'),
         'The compiled macro is in file T.exm', 0)


def macro(name, source, text, keys, want, message=''):
    """F11 runs t() of the macro, then the keys follow"""
    def f(d):
        open(d + '/f', 'wb').write(text)
        open(d + '/T', 'w').write(
            source + '\ninit() { assign_key("t", "F11"); }\n')
        subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=10)
        m = Me(['-lT', 'f'], d)
        m.keys('\x1b[23~')
        equal(message in m.text(), True)
        m.keys(*keys)
        equal(m.save(), 0)
        equal(open(d + '/f', 'rb').read(), want)
    TESTS.append(('macro ' + name, f))


macro('writes over a file without asking',
      't() { writefile("g"); writefile("g"); insert("Q"); }', A, [], b'Q' + A)
macro('define of a name as itself',
      '#define AA AA\nt() { AA = 4; insert(itoa(AA)); insert(itoa(AA+1)); }',
      A, [], b'45' + A)
macro('defines in a circle',
      '#define AA BB\n#define BB (AA)\n#define ONE 1\n#define TWO (ONE+ONE)\n'
      'int x;\nt() { insert(itoa(AA + BB + TWO)); insert(itoa(TWO * TWO)); }',
      A, [], b'24' + A)
macro('define used again at its end',
      '#define LAST n\nint n;\n#define SUM LAST + LAST\n'
      't() { n = 3; insert(itoa(SUM+LAST)); insert(itoa(LAST)); }',
      A, [], b'93' + A)
for name, loop in (
        ('for', 'for (i = 1; i <= 5; i++) { %s }'),
        ('while', 'i = 0; while (i < 5) { i++; %s }'),
        ('loops', 'for (j = 1; j <= 1; j++) { for (i = 1; i <= 5; i++) { %s }'
         ' if (j == 1) continue; insert("BAD"); }')):
    macro('continue in a switch, ' + name, 'int i, j;\nt() { ' + loop % (
        'switch (i) { case 2: continue; case 3: switch (1) { case 1: continue; }'
        ' case 4: break; default: insert("d"); } if (i == 5) continue; '
        'insert(itoa(i));') + ' }', A, [], b'd14d' + A)
macro('continue in a switch before another loop', '''int i, j;
t() {
  for (i = 1; i <= 3; i++) {
    switch (i) { case 2: continue; }
    insert(itoa(i));
    for (j = 0; j != 2; j++) { switch (j) { case 0: continue; } insert("."); }
    while (j-- > 0) insert("-");
    insert("X");
  }
}''', A, [], b'1.--X3.--X' + A)
macro('long else if chain', 'int i;\nt() { i = 900; ' + 'else '.join(
    'if (i == %d) insert("%d");\n' % (n, n) for n in range(1000)) + ' }',
      A, [], b'900' + A)
macro('long switch', 'int i;\nt() { i = 900; switch (i) {\n' + ''.join(
    'case %d: insert("%d"); break;\n' % (n, n) for n in range(1000)) + ' } }',
      A, [], b'900' + A)
macro('decimal codes', 't() { insert("\\065\\66\\0067x\\0689\\2551"); '
      'insert(chr(\'\\065\')); insert(itoa(\'\\0\')); insert("\\65"); }',
      A, [], b'ABCxD9\xff1A0A' + A)
macro('marked_line after inserting above it',
      't() { gobof(); down(); mark(); gobof(); insline(); insline(); '
      'insert(itoa(marked_line())); clear_mark(); }',
      A, [], b'4\n\n' + A)
for name, loop in (('while', 'while (1) i = 1;'), ('for', 'for (;;) ;'),
                   ('if', 'again: if (i < 1) goto again;')):
    macro('endless loop is interrupted, ' + name,
          'int i;\nt() { i = 0; insert("a"); ' + loop + ' }', A,
          ['\x1c', 'y', 'X'], b'aX' + A[1:])


macro('repeated without end is interrupted', 't() { }', A,
      ['\x1b', '2000000000', '\x1b[23~', '\x1c', 'y', 'X'], b'X' + A[1:])


@test('macro in an endless loop, text saved on SIGTERM')
def _(d):
    open(d + '/f', 'wb').write(A)
    open(d + '/T', 'w').write('t() { insert("Q"); while (1) ; }\n'
                              'init() { assign_key("t", "F11"); }\n')
    subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                   capture_output=True, timeout=10)
    m = Me(['-lT', 'f'], d).keys('\x1b[23~')
    m.p.send_signal(signal.SIGTERM)
    m.end()
    equal(open(d + '/f.bk2', 'rb').read(), b'Q' + A)


@test('capture of a command in an enlarged window')
def _(d):
    for keys in [], [alt('2'), 'g\r']:
        open(d + '/f', 'wb').write(A)
        m = Me(['f'], d).keys(*keys)
        m.keys('X', alt('+'), '\x18', 'echo hello\r')
        equal('capture.out' in m.text(), True)
        m.keys(alt('1'), 'Y')
        equal(m.p.poll(), None)
        m.p.kill()
        m.end()


for pat, want in (('}$', b'a {\nX\nb$X\n'), ('^}', b'a {\nX\nb$}\n'),
                  ('$}', b'a {\n}\nbX\n'), ('}+', b'a {\nX\nb$X\n'),
                  ('}|a', b'X {\nX\nb$X\n'),
                  ('{b|a}?}', b'a {\n}\nX\n'),
                  ('{ \\\\{$}', b'aX\n}\nb$}\n')):
    macro('unmatched brace ' + pat,
          't() { gobof(); fsubst("%s", "X", 0); }' % pat,
          b'a {\n}\nb$}\n', [], want)
macro('unmatched brace, ignoring case',
      't() { gobof(); ignore_case(1); fsubst("}", "X", 0); ignore_case(0); }',
      b'a {\n}\nb$}\n', [], b'a {\nX\nb$X\n')
HIDDEN = ('t() { int b, c; c = currbuf(); %s '
          'b = create_buffer("h"); setcurrbuf(b); insert("H"); '
          'setcurrbuf(c); insert("Q"); }\n'
          'init() { assign_key("t", "F11"); }\n')


def hidden_test(name, keys, f, h, extra=''):
    @test('hidden buffer, ' + name)
    def _(d):
        for n, s in ('f', A), ('h', b'h\n'), ('T', (HIDDEN % extra).encode()):
            open(d + '/' + n, 'wb').write(s)
        subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=10)
        m = Me(['-lT', 'f'], d).keys('\x1b[23~', *keys)
        equal(m.end(), 0)
        equal(open(d + '/f', 'rb').read(), f)
        equal(open(d + '/h', 'rb').read(), h)


hidden_test('saved at exit', [EXIT, 'y', 'y'], b'Q' + A, b'Hh\n')
hidden_test('not saved', [EXIT, 'y', 'n', 'y'], b'Q' + A, b'h\n')
hidden_test('exit cancelled', [EXIT, 'y', '\x1b', ' ', 'X', EXIT, 'y', 'y'],
            b'QX' + A[1:], b'Hh\n')
hidden_test('reedit cancelled', ['\x1b', '\x04', 'y', '\x1b', EXIT, 'y'],
            b'Q' + A, b'Hh\n')
hidden_test('its window was removed',
            [EXIT, 'y', 'y'], b'Q' + A, b'Hh\n',
            'open_window("h"); remove_window(get_window_id()); setcurrbuf(c);')


for cond, want in (('i', b'3'), ('!j', b'3'), ('i > 0', b'3'), ('-i', b'3'),
                   ('i--', b'3'), ('', b'5'), ('1', b'5'), ('0', b'0'),
                   ('l', b'3'), ('s', b'0'), ('chk()', b'3'), ('a[i+1]', b'3')):
    macro('for with the condition "%s"' % cond,
          'int i, j, n, a[9]; long l; string s;\nchk() { return i; }\n'
          't() { n = 0; j = 0; l = 3; s = ""; for (i = 1; i < 9; i++) a[i] = i - 1; '
          'i = 3; for (; %s; ) { n++; if (n >= 5) break; %s l = l - 1; '
          'if (!i) j = 1; } insert(itoa(n)); }' %
          (cond, '' if cond == 'i--' else 'i--;'), A, [], want + A)
macro('local with the name of a global',
      'int n; string s; int a[3];\n'
      'g() { int n; int s; string a; n = 9; s = 8; a = "x"; insert(a); '
      'insert(itoa(n + s)); }\nh() { insert(itoa(n)); insert(s); insert(itoa(a[2])); }\n'
      't() { n = 5; s = "S"; a[2] = 7; g(); h(); }', A, [], b'x175S7' + A)
macro('parameter with the name of a global',
      'int n, k; string s;\n'
      'g(k, n, s) { insert(sprintf("%d%d%d ", k, n, s)); n = 0; }\n'
      'h(s, n) int s; string n; { insert(sprintf("%d%s ", s, n)); }\n'
      't() { n = 5; k = 6; s = "S"; g(1, 2, 3); h(4, "x"); '
      'insert(sprintf("%d%d%s", n, k, s)); }', A, [], b'123 4x 56S' + A)
macro('globals and locals', 'int n;\ng() { int i, j; i = 1; j = 2; n = i + j; }\n'
      'int m, q[2];\nt() { int i; g(); i = n; m = 4; q[1] = i; '
      'insert(sprintf("%d%d%d", i, m, q[1])); }', A, [], b'343' + A)
macro('assignment operators on a long',
      'long l; int i;\nsay() { insert(sprintf("%ld ", l)); }\n'
      't() { l = 100000; l = l * 100000; l -= 1; say(); l += 1; say(); '
      'l /= 10; say(); l *= 3; say(); l %= 7; say(); i = 17; i -= 3; i /= 2; i %= 4; '
      'insert(itoa(i)); }', A, [],
      b'9999999999 10000000000 1000000000 3000000000 4 3' + A)
macro('smallest int divided by -1',
      't() { int a, b; a = -2147483647 - 1; b = -1; insert(itoa(a / b)); '
      'insert(" "); insert(itoa(a % b)); insert(" "); insert(itoa(7 / b)); '
      'insert(itoa(7 % b)); a /= b; insert(itoa(a)); }', A, [],
      b'-2147483648 0 -70-2147483648' + A)
for n, use in enumerate(('a = 5', 'a++', '++a', 'a--', '--a', 'a += 2', 'n = a',
                         'insert(itoa(a))', 's = "x"', 'insert(s)', 'l = 1',
                         'if (a) n = 1', 'a[a] = 1')):
    compiler('array without a subscript, ' + use,
             'int a[3], n; string s[3]; long l[3];\nt()\n{\n  %s;\n}\n' % use,
             'T(4) : the array %s needs a subscript' %
             ('s' if 's = ' in use or '(s)' in use else use[0] if use[0] == 'l' else 'a'), 1)
macro('array as a parameter', 'g(a) int a[3]; { a[1] = 2; }\nt() { g(5); }',
      A, [' ', 'X'], b'X' + A[1:], 'An array needs a subscript')
macro('arrays with a subscript',
      'int a[3]; string s[2]; long l[2];\n'
      't() { int i; for (i = 1; i <= 3; i++) a[i] = i * 2; s[1] = "x"; s[2] = s[1]; '
      'l[2] = a[3]; a[a[1]] = 7; '
      'insert(sprintf("%d%d%d%s%ld", a[1], a[2], a[3], s[2], l[2])); }',
      A, [], b'276x6' + A)
macro('extra arguments are ignored',
      'g() { return 5; }\nh(a) { int b; b = 3; return a * 10 + b; }\n'
      's(a, b) string a; { return a; }\n'
      't() { g(9); insert(itoa(g())); g("x", 8); insert(itoa(g())); '
      'h(1, 2, 7, 8); insert(itoa(h(4, 6))); insert(itoa(h(2))); '
      'insert(s("p", 1, "q")); insert(s("r")); }', A, [],
      b'554323pr' + A)
for name, key in (('SHIFT-F7', SH_F7), ('SH-F7', SH_F7), ('shift-f7', SH_F7),
                  ('ctrl-t', '\x14'), ('CTRL-T', '\x14'), ('^t', '\x14'),
                  ('alt-a', alt('a')), ('ALT-A', alt('a')), ('enter', '\r'),
                  ('SHIFT-TAB', '\x1b[Z'), ('Shift-Del', '\x1b[3;2~'),
                  ('<f5>', F[5]), ('five', '5')):
    macro('key name ' + name,
          'u() { insert("U"); }\nt() { insert(itoa(assign_key("u", "%s"))); }' % name,
          A, [key], b'1U' + A)
macro('key names which do not exist',
      't() { insert(sprintf("%d%d%d%d%d", assign_key("up", "CTRL-"), '
      'assign_key("up", "ALT"), assign_key("up", "SHIFT-Q"), assign_key("up", ""), '
      'assign_key("up", "SHIFT-F7-AND-A-LOT-OF-OTHER-THINGS"))); }',
      A, [], b'00000' + A)
# The answer of the hook is taken at once, without Enter
for name, hook, typed in (
        ('with a parameter', 'k(s) string s; { return strcat(s, "ur"); }', 'fo'),
        ('without a parameter', 'k() { return "four"; }', 'e')):
    macro('help at a prompt ' + name, hook + '\nt() { add_hook(30, "k"); }', A,
          [SEARCH, typed, alt('h'), UP, UP, UP, SEARCH, typed, alt('h'), 'Y'],
          b'one\ntwo\nthree\nYour\nfive\n')


H = b'xx\nHello\nhello hEllO\nend\n'
for pat, want in (('[h-z]e', b'xx\n-llo\n-llo -llO\nend\n'),
                  ('[^E]l', b'xx\nHe-o\nhe-o hE-O\nend\n'),
                  ('\\\\hE', b'xx\n-llo\n-llo -llO\nend\n'),
                  ('\\\\(l\\\\)\\\\1', b'xx\nHe-o\nhe-o hE-O\nend\n'),
                  ('\\\\(hello\\\\) \\\\1', b'xx\nHello\n-\nend\n')):
    macro('ignoring case, ' + pat,
          't() { gobof(); ignore_case(1); fsubst("%s", "-", 0); }' % pat, H, [], want)
CASE = '\x1b[15;3~'
edit('ignoring case for the same pattern', H,
     [SEARCH, 'hello\r', UP, UP, CASE, ' ', SEARCH, '\r', 'X'],
     b'xx\nXello\nhello hEllO\nend\n')
edit('ignoring case no longer', H,
     [CASE, ' ', SEARCH, 'hello\r', UP, CASE, ' ', SEARCH, '\r', 'X'],
     b'xx\nHello\nXello hEllO\nend\n')
edit('ignoring case after Esc', H,
     [CASE, ' ', SEARCH, 'HELLO\r', UP, SEARCH, '\x1b', SEARCH, '\r', 'X'],
     b'xx\nXello\nhello hEllO\nend\n')
for pat, sub, text, want in (
        ('b*', '-', b'abc\n', b'-a-c\n'), ('^', '> ', b'ab\n\nc\n', b'> ab\n> \n> c\n'),
        ('^', '', b'ab\nc\n', b'ab\nc\n'), ('b*', '', b'abbc\n', b'ac\n'),
        ('b', 'bb', b'abbc\n', b'abbbbc\n'), ('$', ';', b'ab\nc\n', b'ab;\nc;\n')):
    # Each one approved, and all at once, must give the same
    edit('replacing an empty match, %s by "%s"' % (pat, sub), text,
         [SUBST, pat + '\r', sub + '\r', 'y', 'y', 'y'] + ['y'] * (sub == '> '), want)
    edit('replacing all empty matches, %s by "%s"' % (pat, sub), text,
         [SUBST, pat + '\r', sub + '\r', 'n'], want)
K = b'x' + b'K' * 3000 + b'\nabc\n'
edit('replacing by a group which does not exist', K,
     [SEARCH, '\\(K\\)\\(K\\)\r', SUBST, 'b\r', '<\\2>\r', ' ', 'X'],
     b'xX' + K[2:])
edit('replacing by a group which matched nothing', b'xab\nb\n',
     [SUBST, '{x\\(a\\)|q}b|b\r', '<\\1>\r', 'n'], b'<a>\n<>\n')
macro('replacing by a group which does not exist',
      't() { insert(itoa(fsubst("b", "<\\\\1>", 0))); }',
      A, ['X'], b'0X' + A[1:])
macro('replacing with an illegal pattern',
      't() { fsubst("{b", "abc", 0); insert("Q"); }', A, ['X'], b'QX' + A[1:])
edit('group from the line before', b'abc\nabd\nxx\nabc\nabc\n',
     [SEARCH, '^\\(???\\)\\n\\1\r', 'X'], b'abc\nabd\nxx\nXbc\nabc\n')
for key, want in (('d', TEN[:12] + b'X' + TEN[32:]), ('c', TEN[:12] + b'X' + TEN[13:])):
    edit('block marked upwards, ' + key, TEN,
         [DOWN] * 5 + [MARK] + [UP] * 3 + [MARK, key, 'X'], want)
edit('Esc when asked how to delete a rectangle', TEN,
     [CUT, SH_F7, DOWN, RIGHT, SH_F7, 'd', '\x1b', PASTE], TEN)
edit('Esc when asked how to cut a rectangle', TEN,
     [CUT, SH_F7, DOWN, RIGHT, SH_F7, 'p', '\x1b', PASTE], TEN)
P = b'ccc\naaa bbb\nddd\n'
edit('append a piece of a line to a line', P,
     [CUT, MARK, RIGHT, RIGHT, MARK, 'a', DOWN, PASTE],
     b' bbb\nccc\naaa\nddd\n')
edit('append a piece of a line to another', P,
     [DOWN, MARK, RIGHT, RIGHT, MARK, 'p', RIGHT, MARK, RIGHT, RIGHT, MARK, 'a',
      LEFT, DOWN, PASTE], b'ccc\n \naaa\nbbb\nddd\n')
edit('append a piece of a line to an empty pick buffer', P,
     [MARK, RIGHT, MARK, 'a', DOWN, PASTE], b'c\nccaaa bbb\nddd\n')
macro('struct in a function',
      'int a, s;\ng(p) int p; { int q; struct s { int a, b; string c; }; int d; q = 1; d = 2; '
      's.a = 3; s.b = 4; s.c = "c"; insert(sprintf("%d%d%d%d%d%s", p, q, d, s.a, s.b, s.c)); '
      'a = 5; }\nh() { int d; d = 8; s = 6; insert(itoa(d)); }\n'
      't() { a = 1; g(7); h(); insert(sprintf("%d%d", a, s)); }', A, [], b'71234c856' + A)
macro('global struct',
      'int x;\nstruct s { int a, b; };\nint a;\n'
      't() { int b; x = 1; s.a = 2; s.b = 3; a = 4; b = 5; g(); }\n'
      'g() { insert(sprintf("%d%d%d%d", x, s.a, s.b, a)); }', A, [], b'1234' + A)
compiler('struct in a struct', 'struct s\n{\n  struct t { int a; };\n};\nt()\n{\n}\n',
         'T(3) : a struct cannot contain another one', 1)
compiler('struct with a name in use', 't()\n{\n  int s;\n  struct s { int a; };\n}\n',
         'T(4) : the name s is already used', 1)
macro('global after a function',
      'g() { int v; string w; v = 1; w = "a"; }\nint v; string w;\n'
      't() { v = 5; w = "b"; g(); insert(itoa(v)); insert(w); h(); }\n'
      'int g2, z;\nh() { z = 4; insert(sprintf("%d%d", v, z)); }', A, [], b'5b54' + A)
for name, code, want in (
        ('after a loop', 'goto lab; while (c < 3) if (c < 9) c++; lab: insert(itoa(c));', b'0'),
        ('after a for loop', 'goto lab; for (c = 1; c < 3; c++) if (c < 9) n++; lab: insert(itoa(c));', b'0'),
        ('after an if', 'goto lab; if (!c) c = 7; lab: insert(itoa(c));', b'0'),
        ('after an if in an if', 'if (!c) if (c) c = 5; lab: c++; if (c < 4) goto lab; insert(itoa(c));', b'4'),
        ('at the end', 'insert("a"); goto lab; insert("b"); lab: }\nx() { insert("c");', b'a'),
        ('at the end of a loop', 'while (c < 3) { c++; if (c == 2) goto lab; insert(itoa(c)); lab: }', b'13'),
        ('before a loop', 'lab: while (n < 2) { n++; insert("a"); } if (!c) { c = 1; n = 0; goto lab; }', b'aaaa'),
        ('twice', 'goto b; a: b: c++; if (c < 3) goto a; insert(itoa(c));', b'3'),
        ('in a switch', 'switch (c) { case 0: goto lab; case 1: insert("x"); lab: case 2: insert("y"); }', b'y')):
    macro('label ' + name, 'int c, n;\nt() { %s }' % code, A, [], want + A)
macro('++ on a string', 'int x;\nt() { x = strcat("abc", "d"); x++; x = 1; insert("Q"); }',
      A, [' ', 'X'], b'X' + A[1:], "can't be used on a string")
macro('get_key_assignment without a key',
      't() { insert(get_key_assignment()); insert(get_key_assignment(4)); }', A, [], b'exit' + A)
macro('keyboard_push and a recorded key',
      't() { assign_key("u", "F10"); }\n'
      'u() { keyboard_push(); assign_key("down", "CTRL-T"); assign_key("up", "CTRL-R"); '
      'keyboard_pop(1); }', A,
      [F[4], 'XY', F[4], ' ', '\x1b[1;2S', '\x14', '\x1b', '\x1b[21~', '\x14', '\x14'],
      b'XYXYXY\ntwo\nthree\nfour\nfive\n')
macro('long given to a string function',
      'long l;\nunsigned long u;\nx() { return strcat("zz", "yy"); }\n'
      't() { x(); l = 5; insert(strcat("a", l)); l = 100000; l = l * 100000; insert(strcat(l, "b")); '
      'insert(l); u = l; insert(sprintf(" %s %d ", l, l)); insert(sprintf(l)); '
      'insert(itoa(strlen(l))); insert(repstr("c", l - l + 3)); insert(u); }',
      A, [], b'a510000000000b10000000000 10000000000 10000000000 1000000000011ccc10000000000' + A)
macro('long given to a command', 'long l;\nt() { l = 3; goline(l); insert("Q"); }',
      A, [], b'one\ntwo\nQthree\nfour\nfive\n')
macro('clear_positions frees the positions',
      't() { int i; for (i = 0; i < 100; i++) { save_position(); save_position(); clear_positions(); } '
      'goline(3); save_position(); goline(5); restore_position(); insert("Q"); }',
      A, [], b'one\ntwo\nQthree\nfour\nfive\n')
macro('positions of two buffers',
      't() { int a, b, n; a = currbuf(); b = create_buffer("h"); goline(2); save_position(); '
      'setcurrbuf(b); insert("x\\n"); bookmark("a"); clear_positions(); insert("y\\n"); '
      'gobof(); goline("a"); n = currlinenum(); set_buffer_modified(b, 0); setcurrbuf(a); insert(itoa(n)); }',
      A, [], b'one\n2two\nthree\nfour\nfive\n')
@test('recorded keys written as source code')
def _(d):
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys(INS, F[4], 'a"b\\', '\r', '\\n%', DOWN, F[4], ' ', '\x1b[1;2R', 'T\r', 't\r')
    m.p.kill()
    m.end()
    open(d + '/T', 'a').write('\ninit() { assign_key("t", "F11"); }\n')
    r = subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=10)
    equal(r.returncode, 0)
    m = Me(['-lT', 'f'], d).keys('\x1b[23~')
    equal(m.save(), 0)
    got = open(d + '/f', 'rb').read()
    # The same keys typed give the same text
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys(INS, 'a"b\\', '\r', '\\n%', DOWN)
    equal(m.save(), 0)
    equal(got, open(d + '/f', 'rb').read())


compiler('long name after goto', 't()\n{\n  goto %s;\n}\n' % ('x' * 900),
         'T(4) : Undefined label ' + 'x' * 900, 1)
compiler('number too large', 't()\n{\n  insert(3000000000);\n}\n',
         'T(3) : the number 3000000000 is too large', 1)
compiler('hexadecimal number too large', 't()\n{\n  insert(0x100000000);\n}\n',
         'T(3) : the number 0x100000000 is too large', 1)
macro('largest numbers', 't() { insert(sprintf("%d %d %d %d", 2147483647, -2147483648, 0xffffffff, 00012)); }',
      A, [], b'2147483647 -2147483648 -1 12' + A)
compiler('function name too long', 'a234567890123456789012()\n{\n}\n',
         'T(3) : the function name a234567890123456789012 is too long', 1)
macro('longest function name', 'a23456789012345678901() { insert("Q"); }\nt() { a23456789012345678901(); }',
      A, [], b'Q' + A)


@test('maccomp disk full')
def _(d):
    if not os.path.exists('/dev/full'):         # macOS has none
        return
    open(d + '/T', 'w').write('t() { }\n')
    os.symlink('/dev/full', d + '/T.exm')
    r = subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                       capture_output=True, text=True, timeout=10)
    equal([r.returncode, "Can't write the output file" in r.stdout], [1, True])


# The jump back of this while has 277 as its address, which is also the code of JMP
macro('switch which ends with the address 277',
      't() { int i, n; %s i++; switch (1) { case 1: while (i) { i = 0; n++; if (n > 9) return; } } '
      'insert(itoa(n)); }' % ('i; ' * 88), A, [], b'1' + A)
macro('array elements keep their type',
      'int a[3]; long l[2]; string s[3];\n'
      't() { a[1] = "77"; l[1] = "-5000000000"; s[1] = 5; l[2] = 6; s[2] = l[2]; s[3] = "x"; '
      'insert(sprintf("%d %ld %s %s%s", a[1], l[1], s[1], s[2], s[3])); }',
      A, [], b'77 -5000000000 5 6x' + A)
macro('address of an array element 0', 'int a[3];\nt() { ltrim(&a[0]); }', A, [' ', 'X'],
      b'X' + A[1:], 'Bad subscript')
macro('insert mode after an error', 't() { command(210); g(1 / 0); }\ng(n) int n; { }',
      A, [' ', 'X'], b'X' + A[1:], 'Division by zero')
for flag in '-lNOPE', '-LNOPE':
    @test('missing macro file ' + flag)
    def _(d, flag=flag):
        open(d + '/f', 'wb').write(A)
        m = Me([flag, 'f'], d)
        equal("Can't open macro file [NOPE]" in m.text(), True)
        m.keys(' ', 'X')
        equal(m.save(), 0)
        equal(open(d + '/f', 'rb').read(), b'X' + A[1:])
for pat, text, want in (
        ('{a|ab}c', b'xabc ac\n', b'x- -\n'), ('{a|ab}{c|bcd}{d*}$', b'abcd\n', b'-\n'),
        ('{{a|ab}|b}{c|bc}d', b'abcd bcd\n', b'- -\n'), ('{ab}*b', b'ababb abb\n', b'- -\n'),
        ('{?*,|?}b', b'a,b cb\n', b'- -\n'), ('{a|b|c}+d', b'abcd xd\n', b'- xd\n'),
        ('x{\\\\n|y}a', b'xya x\nab\n', b'- x\nab\n')):
    macro('choices in a pattern, ' + pat, 't() { gobof(); fsubst("%s", "-", 0); }' % pat,
          text, [], want)
macro('goline outside the file',
      't() { goline(3); insert(itoa(goline(0))); insert(itoa(goline("$-5"))); insert(itoa(goline("$-20"))); '
      'insert(itoa(goline("-3"))); insert(itoa(goline(6))); insert("|"); insert(itoa(goline("-2"))); '
      'goline("+1"); insert(itoa(goline("$-4"))); insert("Q"); }', A, [],
      b'1Q1one\ntwo\n00000|three\nfour\nfive\n')
edit('end of line searched again', A, [SEARCH, '$\r', SEARCH, '\r', SEARCH, '\r', 'X'],
     b'one\ntwo\nthreeX\nfour\nfive\n')
edit('end of line searched again backwards', A,
     [DOWN, DOWN, DOWN, SEARCH, '$\r', '\x1b[15;2~', '\r', 'X'], b'one\ntwo\nthreeX\nfour\nfive\n')
edit('empty line searched backwards', b'a\n\nb\n\nc\n',
     [DOWN] * 4 + ['\x1b[15;2~', '^$\r', '\x1b[15;2~', '\r', 'X'], b'a\nX\nb\n\nc\n')
edit('last character searched backwards', A,
     [DOWN] * 3 + ['\x1b[15;2~', 'e\r', '\x1b[15;2~', 'e$\r', 'X'], b'one\ntwo\nthreX\nfour\nfive\n')


@test('delete at the end of the file does not change it')
def _(d):
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys(*[DOWN] * 4, SEARCH, '$\r', '\x1b[3~', EXIT)
    equal(m.end(), 0)                   # without a question


edit('repeat count too large', A, ['\x1b', '3000000000 ', ' ', 'X'], b'X' + A[1:])
edit('repeat count too large for an int', A, ['\x1b', '99999999999999999999 ', ' ', 'X'], b'X' + A[1:])


@test('another file after -g')
def _(d):
    open(d + '/f', 'wb').write(A)
    open(d + '/g', 'wb').write(A)
    m = Me(['-g4', 'f'], d).keys('\x1b', '\x04', 'g\r', 'X')
    equal(m.save(), 0)
    equal(open(d + '/g', 'rb').read(), b'X' + A[1:])


for name, answer in ('Esc', '\x1b'), ('a directory', 'dir\r'):
    @test('another file, but %s is given' % name)
    def _(d, answer=answer):
        open(d + '/f', 'wb').write(A)
        os.mkdir(d + '/dir')
        m = Me(['f'], d).keys(DOWN, 'X', '\x1b', '\x04', 'y', answer)
        if answer != '\x1b':
            m.keys(' ')
        m.keys('Y')
        equal(m.save(), 0)
        equal(open(d + '/f', 'rb').read(), b'one\nXYo\nthree\nfour\nfive\n')


edit('rectangle written to a file keeps the type of the pick buffer', TEN,
     [DELLINE, SH_F7, RIGHT, DOWN, SH_F7, 'w', 'q\r', '\x1bu', 'X'],
     b'X' + TEN[1:])


@test('tabs in another window than the current one')
def _(d):
    open(d + '/f', 'wb').write(b'a\tb\n' + b'x' * 203 + b'\n')
    m = Me(['f'], d).keys(alt('o'), 'ta 7\r', '\x04', alt('2'), '\r', DOWN, END)
    n = len(m.out)
    m.keys(alt('r'))                    # which must not change the screen
    equal(m.out[n:], b'')
    m.p.kill()
    m.end()


@test('bad option')
def _(d):
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys(alt('o'), 'ta 4\r')
    equal('bad option' in m.text(), False)
    m.keys('zz 4\r')
    equal('bad option' in m.text(), True)
    m.p.kill()
    m.end()


macro('find_buffer by another name',
      't() { insert(itoa(find_buffer("./f") == currbuf())); }', A, [], b'1' + A)
macro('prevword over empty lines', 't() { gobof(); down(); down(); down(); '
      'prevword(); insert("X"); }', b'one two\n\n\n\n', [], b'one Xtwo\n\n\n\n')
for pat, want in (('x*$', b'aY\nbY\nY\ncxxdY\n'), ('$', b'axxxY\nbxY\nY\ncxxdY\n'),
                  ('^x*$', b'axxx\nbx\nY\ncxxd\n'), ('xx*$', b'aY\nbY\n\ncxxd\n'),
                  ('[a-c]*$', b'axxxY\nbxY\nY\ncxxdY\n')):
    macro('replace key ' + pat, 't() { gobof(); fsubst("%s", "Y", 0); }' % pat,
          b'axxx\nbx\n\ncxxd\n', [], want)
macro('search key x*$', 't() { gobof(); fsearch("x*$"); insert("|"); '
      'down(); setcol(1); fsearch("x*$"); insert("|"); }', b'ab\ncx\n', [], b'ab|\nc|x\n')
macro('create_buffer of a directory is 0',
      't() { insert(itoa(create_buffer("/"))); }', A, [], b'0' + A)
for n, code, want in (
        ('arithmetic', 'a = 2000000000; a = a + a; b = a * 3 - 1; '
         'insert(sprintf("%ld %ld %ld %ld ", a, b, b / a, b % 7)); '
         'b = -a; insert(sprintf("%ld %ld", b, 5 - b));',
         b'4000000000 11999999999 2 %d -4000000000 4000000005'
         % (11999999999 % 7)),
        ('comparison', 'a = 5; b = 6; insert(itoa(a < b)); insert(itoa(a == b)); '
         'insert(itoa(a >= 5)); insert(itoa(7 > b)); insert(itoa(a != 5)); '
         'insert(itoa(!a)); insert(itoa(a && 0)); insert(itoa(0 || b));',
         b'10110001'),
        ('conditions', 'a = 3; while (a) { insert("x"); a--; } if (a) '
         'insert("BAD"); b = 2147483647; b++; b += 1; '
         'insert(sprintf("%ld", b));', b'xxx2147483649'),
        ('bits', 'a = 1; a = a << 40; insert(sprintf("%ld %ld %ld %ld", a, '
         'a >> 38, (a | 5) & 7, ~a));', b'%d 4 5 %d' % (1 << 40, ~(1 << 40))),
        ('arrays', 'c[1] = -3; c[2] = c[1] * 1000000; c[3] = c[2] * 1000; '
         'insert(sprintf("%ld %ld", c[1], c[3]));', b'-3 -3000000000'),
        ('extremes', 'a = 1; a = a << 63; b = a / -1; insert(itoa(a == b)); '
         'insert(sprintf("%ld", a % -1));', b'10')):
    macro('long ' + n, 'long a, b;\nlong c[3];\nt() { ' + code + ' }', A, [],
          want + A)
macro('long division by zero', 'long a;\nt() { a = 1; a = a / 0; }',
      A, [' ', 'X'], b'X' + A[1:], 'Division by zero')
# The bookmarks a and b are in two lines, some lines go away and come back
for n, a, b, code in (
        ('its line', 2, 4, 'goline(2); delline();'),
        ('the first line', 1, 2, 'goline(1); delline();'),
        ('the last line', 5, 4, 'goline(5); delline();'),
        ('the line before it', 3, 5, 'goline(2); delline();'),
        ('three lines', 2, 4, 'goline(2); delline(); delline(); delline();'),
        ('the end', 4, 5, 'goline(4); delline(); delline();'),
        ('all lines', 1, 5, 'gobof(); for (i=0; i<5; i++) delline();'),
        ('a line break', 3, 2, 'goline(2); goeol(); delchar();'),
        ('a line break backwards', 3, 4, 'goline(3); setcol(1); backspace();')):
    macro('undo keeps the bookmark, ' + n,
          'int i;\nt() { goline(%d); setcol(2); bookmark("a"); goline(%d); '
          'setcol(3); bookmark("b"); %s for (i = 0; i < 9 && '
          'lastlinenum() < 5; i++) command(136); goline("a"); insert("X"); goline("b"); '
          'insert("Y"); }' % (a, b, code), A, [],
          b''.join((l[:1] + b'X' + l[1:] if i == a else
                    l[:2] + b'Y' + l[2:] if i == b else l)
                   for i, l in enumerate(A.splitlines(True), 1)))
macro('define of nothing', '#define NONE\n#define BLANKS  \t \nint i;\n'
      '#define TWO(2)\nt() { NONE i = NONE TWO BLANKS; insert(itoa(i)); NONE }\n'
      '#define LAST', A, [], b'2' + A)
macro('bookmark', 't() { down(); bookmark("a"); bookmark("B"); gobof(); '
      'goline("a"); insert("X"); }', A, ['Y'], b'one\nXY' + A[5:])
for hook, keys in ((0, ['X', ' ']), (8, [LEFT, ' ']), (9, [LEFT, ' ']), (31, [' '])):
    macro('hook %d which fails is removed' % hook,
          'h() { return 1/0; }\nt() { add_hook(%d, "h"); }' % hook, A,
          keys + [HOME, 'Y'], b'Y' + A[1:])
macro('hook which fails once', 'h() { delete_hook(9); return 1/0; }\n'
      't() { add_hook(9, "h"); }', A, ['X', ' ', 'Y'], b'XY' + A[2:])
macro('hook with an unknown function', 'h() { nosuch(1); }\n'
      't() { add_hook(9, "h"); }', A, ['X', ' ', 'Y'], b'XY' + A[2:])
macro('hook which runs a command', 'h() { insert("h"); command(205); }\n'
      't() { add_hook(9, "h"); }', b'abcdef\n', [LEFT], b'hahbcdef\n')    # and at the exit
macro('repeat count after an error', 't() { setcount(5); nosuch(1); }', A,
      [' ', 'X', 'Y'], b'XY' + A[2:])


@test('macro hook 1 which fails lets ME end')
def _(d):
    open(d + '/f', 'wb').write(A)
    open(d + '/T', 'w').write('init() { add_hook(1, "h"); }\nh() { return 1/0; }')
    subprocess.run([MACCOMP, 'T'], cwd=d, capture_output=True, timeout=10)
    m = Me(['-lT', 'f'], d).keys(EXIT)
    equal('hook 1 is removed' in m.text(), True)
    equal(m.keys(' ', EXIT).end(), 0)


macro('buffer after an error', 't() { setcurrbuf(create_buffer("zz")); '
      'insert("Q"); set_buffer_modified(currbuf(), 0); nosuch(1); }', A,
      [' ', 'X'], b'X' + A[1:])
macro('error in a hook at a prompt, insert mode', 'h(s) string s; { nosuch(1); }\n'
      't() { add_hook(30, "h"); }', A, [INS, SEARCH, alt('h'), ' ', 'XY'], b'XY' + A)


@test('macro error in a hook at a prompt leaves the backup on')
def _(d):
    open(d + '/f', 'wb').write(A)
    open(d + '/T', 'w').write('init() { change_option("ab", 1); change_option("sv", 5); '
                              'add_hook(30, "h"); }\nh(s) { nosuch(1); }')
    subprocess.run([MACCOMP, 'T'], cwd=d, capture_output=True, timeout=10)
    m = Me(['-lT', 'f'], d).keys(SEARCH, alt('h'), ' ', *'abcdefghij')
    equal(os.path.exists(d + '/f.bk2'), True)
    equal(m.save(), 0)


macro('assignment operators in expressions', '''int x, y;
sub(a, b) int a, b; { return a - b; }
g() { return x += 1; }
s() { insert(itoa(x)); insert(","); }
t() {
  x = 1; insert(itoa(10 + (x += 1))); s();
  insert(itoa(10 + g())); s();
  insert(itoa(sub(50, x -= 1))); s();
  insert(sprintf("%d %d,", 10 + (x *= 7), x %= 5)); s();
  y = x += 3; insert(itoa(y)); s();
  y = 0; x = 100; while (x -= 1) y++; insert(itoa(y)); s();
}''', A, [], b'122,133,482,24 4,4,77,990,' + A)
macro('return out of an expression', 'int i, n;\ng(s) string s; {'
      ' for (i = 0; i < 9; i++) switch (i) { case 5: return i; } }\n'
      't() { insert(itoa(10 + g("a") * g("b"))); }', A, [], b'35' + A)
macro('number compared with a string', '''int n; long l; string s;
t() {
  n = 5; s = "5"; l = 1; l = l << 40;
  insert(itoa(n == s)); insert(itoa(s == n)); insert(itoa(n != s));
  insert(itoa(n == "")); insert(itoa(0 == "")); insert(itoa(n < "4"));
  insert(itoa(10 < s)); insert(itoa(l == "1099511627776"));
  switch (7) { case "": insert("a"); break; case "7": insert("b"); }
}''', A, [], b'11000011b' + A)
edit('recorded key which contains itself', A,
     [CAPTURE, 'q', CAPTURE, ' ', '\x1b[1;2S', 'q', '\x1b', DOWN, HOME, 'q', ' ', 'X'],
     b'qne\nXwo\n' + A[8:])
for n, code in (('once', 'keyboard_push(); keyboard_set(0); keyboard_pop(1); '),
                ('twice', 'keyboard_push(); keyboard_push(); keyboard_set(1); '
                 'keyboard_pop(1); keyboard_pop(1); ')):
    macro('keyboard_pop after keyboard_set, ' + n, 't() { ' + code +
          'keyboard_push(); insert(itoa(keyboard_pop(1))); }', A, [LEFT, 'X'],
          b'X' + A)
macro('keyboard_push copies key sequences', '''t() {
  assign_key("gobol", "CTRL-T", 'e'); insert(itoa(keyboard_push()));
  assign_key("goeof", "CTRL-T", 'e'); keyboard_push(); keyboard_pop(1);
  insert(itoa(keyboard_pop(1)));
}''', A, ['\x14e', 'X'], b'X0' + A)
@test('macro init on a key and for a hook')
def _(d):
    open(d + '/f', 'wb').write(A)
    open(d + '/T', 'w').write(
        'int n;\ninit() { n = assign_key("init", "F2"); add_hook(9, "init"); '
        'assign_key("t", "F11"); }\nt() { insert(itoa(n)); }\n')
    subprocess.run([MACCOMP, 'T'], cwd=d, capture_output=True, timeout=10)
    m = Me(['-lT', 'f'], d).keys('\x1b[23~', LEFT, F[2], 'X', DOWN)
    equal(m.save(), 0)
    equal(open(d + '/f', 'rb').read()[-len(A):], A)


macro('fast_insert with an insert hook', '''string s;
h() { s = strcat(repstr("Z", 9), repstr("Y", 9)); }
t() { add_hook(0, "h"); fast_insert("abc\tdef\\nghi"); }''', A, [],
      b'abc\tdef\nghi' + A[3:])
macro('buffer numbers which do not exist', 't() { insert(itoa(setcurrbuf(-11))); '
      'insert(itoa(delete_buffer(-11))); insert(itoa(show_buffer(-12))); '
      'insert(itoa(get_buffer_modified(-2000000000))); }', A, [], b'000-1' + A)


@test('macro exit from a pick buffer without a window')
def _(d):
    open(d + '/f', 'wb').write(A)
    open(d + '/T', 'w').write('t() { setcurrbuf(-10); }\n'
                              'init() { assign_key("t", "F11"); }\n')
    subprocess.run([MACCOMP, 'T'], cwd=d, capture_output=True, timeout=10)
    equal(Me(['-lT', 'f'], d).keys('\x1b[23~', EXIT).end(), 0)


macro('change_option of the tabs', 't() { change_option("ta", 4); setcol(2); '
      'insert(itoa(currcol())); }', b'\tx\n', [HOME, RIGHT, RIGHT, 'X'], b'1\tX\n')
macro('command() of a key which is assigned', 'u() { command(205); insert("u"); }\n'
      't() { assign_key("u", 205); command(205); command(\'X\'); u(); }', A, [],
      b'oXeu' + A[3:])
macro('command() does not run the hooks for commands', 'h() { insert("h"); }\n'
      't() { add_hook(8, "h"); command(205); delete_hook(8); }', A, ['X'],
      b'oXe' + A[3:])
macro('typed codes above 127, assigned or not', 't() { toggle_7_bit(); '
      'ungetc(134); ungetc(205); }', A, ['X'], b'\xcd\x86X' + A[3:])
macro('chg_picknum leaves nothing behind',
      't() { chg_picknum(3); insert(itoa(getbufnum())); }', A, ['X'], b'3Xne' + A[3:])
macro('arguments which are not needed', 't() { chg_picknum(3, 4); gobof("abc"); '
      'fsearch("t", "zz"); insert("|"); }', A, ['X'], b'one\n|Xwo' + A[7:])
macro('keys put back by a called macro stay', 'u() { ungetc(\'P\'); }\n'
      't() { domacro("u", "x"); }', A, ['X'], b'PXe' + A[3:])
for name, code, want in (
        ('exit("y")', 'exit("y")', b'Qne' + A[3:]),
        ('exit("n", "y")', 'exit("n", "y")', A),
        ('close_window("y")', 'open_window("g"); insert("G"); close_window("y"); '
         'exit("y")', b'Qne' + A[3:]),
        ('close_window("n", "y")', 'open_window("g"); insert("G"); '
         'close_window("n", "y"); exit("y")', b'Qne' + A[3:])):
    def f(d, code=code, want=want):
        open(d + '/f', 'wb').write(A)
        open(d + '/T', 'w').write('t() { delchar(); insert("Q"); %s; }\n'
                                  'init() { assign_key("t", "F11"); }\n' % code)
        subprocess.run([MACCOMP, 'T'], cwd=d, capture_output=True, timeout=10)
        equal(Me(['-lT', 'f'], d).keys('\x1b[23~').end(), 0)
        equal(open(d + '/f', 'rb').read(), want)
        if 'window("' in code:
            equal(os.path.exists(d + '/g'), 'close_window("y")' in code)
    TESTS.append(('macro ' + name, f))
macro('fsubst of UTF-8 text', 't() { fsubst("\\208\\175", "e", 0); gobof(); '
      'fsubst("a", "\\200\\144\\211", 0); }', 'Яa Яb\n'.encode(), [],
      b'e\xc8\x90\xd3 eb\n')
macro('every byte in an argument', 'int i;\nstring s;\n'
      't() { for (i = 9; i < 256; i++) if (i != 10 && i != 92 && i != 38) '
      's = strcat(s, chr(i)); fsubst("two", s, 0); }', A, [],
      A.replace(b'two', bytes(i for i in range(9, 256) if i not in (10, 92, 38))))
macro('longest argument', 'string s;\nt() { s = repstr("k", 1023); '
      'fsubst("two", s, 0); goline(4); insert("|"); goline(repstr("3", 30)); }', A, ['X'],
      b'one\n' + b'k' * 1023 + b'\nthree\n|Xour\nfive\n')
macro('remove_window of the only window', 't() { insert(itoa(remove_window('
      'get_window_id()))); create_window(2, 2, 8, 30); insert(itoa('
      'remove_window(get_window_id()))); insert("Q"); }', A, ['X'], b'00QXne' + A[3:])
macro('window without a buffer', 't() { create_window(2, 2, 8, 30); nextwindow(); '
      'insert("Q"); explode_window(); unexplode_window(); }', A,
      ['\x0e', ' ', '\x10', ' ', 'X'], b'QXne' + A[3:])
macro('remove_window of a window with text', '''int b, c, w;
t() {
  b = currbuf(); c = create_buffer("g"); w = create_window(2, 2, 8, 30);
  attach_window(w, c); insert("gg\\n"); insert(itoa(remove_window(w)));
  set_buffer_modified(c, 0); setcurrbuf(c); insert("h"); insert(currline());
  set_buffer_modified(c, 0); setcurrbuf(b); insert("Q"); insert(itoa(currbuf() == b));
}''', A, ['X'], b'1Q1Xne' + A[3:])
macro('longest string', 't() { insert(itoa(strlen("%s"))); }' % ('k' * 1023), A, [],
      b'1023' + A)
macro('goto with a comment and a define', '#define OUT out\nt() { insert("a"); '
      'goto /* x */ OUT; insert("b"); out: insert("c"); }', A, [], b'ac' + A)
macro('default in capitals', 't() { switch (1) { case 2: insert("a"); '
      'Default: insert("b"); } }', A, [], b'b' + A)
macro('strings with && || ! and as a subscript', '''int a[3]; string s;
t() {
  s = "x"; insert(itoa(s && 1)); insert(itoa("" || 0)); insert(itoa(s != "" && s));
  insert(itoa("" || s)); insert(itoa(!s)); insert(itoa(!""));
  a[1] = 4; a[2] = 5; s = "2"; insert(itoa(a[s])); a["3"] = 6; insert(itoa(a[3]));
}''', A, [], b'10110156' + A)
for n, code in (('-', 's = -s'), ('~', 'n = ~s'), ('+', 'n = s + 1'), ('*', 'n = 2 * s'),
                ('+ long', 'l = 1; l = l + s')):
    macro('operator on a string ' + n, 'int n; long l; string s;\nt() { s = "a"; '
          + code + '; }', A, [' ', 'X'], b'X' + A[1:], 'can only be used on numbers')
for code in ('strlen(&x)', 'sprintf("%d", &x)', 'gobof(&x)'):
    macro('address given to ' + code, 'int x;\nt() { ' + code + '; }', A, [' ', 'X'],
          b'X' + A[1:], 'given an address')
macro('shifts by too much', '''int m; long l, n;
s(x) { insert(sprintf("%d ", x)); }
t() {
  m = -8; l = 1; n = -1;
  s(1 << 31 >> 31); s(1 << 32); s(1 << -1); s(8 >> 32); s(m >> 1); s(m >> 40); s(m >> -1);
  s(l << 64); s(n >> 64); s(n << 64); s(l << 62 >> 62);
}''', A, [], b'-1 0 0 0 -4 -1 -1 0 -1 0 1 ' + A)
macro('unsigned long stays unsigned', '''long l; unsigned long u; int n;
t() {
  l = -1; u = l; insert(itoa(u > 0)); l = u; insert(itoa(l < 0));
  u = -5; insert(itoa(u > 0)); n = u; n = -1; insert(itoa(n < 0));
}''', A, [], b'1111' + A)
for code, n in (('strupper(5)', 1), ('strupper()', 1), ('fast_insert(3)', 1), ('unlink()', 1),
                ('add_hook(1)', 2), ('add_hook(1, 2)', 2), ('get_option(1)', 1),
                ('display(1, 1, 9, 7, 5)', 5)):
    macro('wrong argument of ' + code, 't() { ' + code + '; }', A, [' ', 'X'], b'X' + A[1:],
          'Argument %d of %s must be a string' % (n, code.split('(')[0]))
macro('odd numbers for C functions', '''t() {
  display(1000, 1000, 2000, 7, "abc"); display(-5, -5, 2000, 7, "abc");
  move_cursor(1000, 1000); move_cursor(-9, -9); delete_hook(-3); delete_hook(999);
  add_hook(-1, "t"); add_hook(999, "t"); isalpha(-1); isalpha(70000); vidsetcursor(1000, -1);
  remove_window(-1); sleep(-1); set_word_delimiter("_"); insert(strupper("ab"));
}''', A, [], b'AB' + A)
macro('assign_key with the code 168', 'u() { insert("u"); }\nt() { insert(itoa('
      'assign_key("u", 168, \'z\'))); ungetc(\'z\'); ungetc(168); }', A, ['X'],
      b'1uX' + A[1:])
macro('assign_key with 168 alone', 'u() { insert("u"); }\nt() { insert(itoa('
      'assign_key("u", 168))); ungetc(168); }', A, ['X'], b'1uX' + A[1:])
def bad_key_hook(d):
    for end, hook in (('', 1), ('return 1;', 1), ('return 0;', 1), ('', 0)):
        open(d + '/f', 'wb').write(A)
        open(d + '/T', 'w').write('init() { %s }\nh() { insert("H"); %s }\n'
                                  % ('add_hook(2, "h");' * hook, end))
        subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=10)
        m = Me(['-lT', 'f'], d)
        m.keys('\x14')
        equal('Illegal Command' in m.text(), not hook)
        m.keys(*([] if hook else [' ', 'X']))
        equal(m.save(), 0)
        equal(open(d + '/f', 'rb').read()[:1], b'H' if hook else b'X')


TESTS.append(('hook for an unassigned key', bad_key_hook))
macro('codes 6 and 7 in the new text', '''t() {
  fsubst("two", strcat(chr(6), strcat("a", chr(7))), 0); goline(1);
  fsubst("t\\\\(hr\\\\)ee", strcat(chr(7), strcat("&\\\\1", chr(6))), 0);
}''', A, [], A.replace(b'two', b'\x06a\x07').replace(b'three', b'\x07threehr\x06'))
macro('longest new text of codes 6', 't() { fsubst("two", repstr(chr(6), 1023), 0); }',
      A, [], A.replace(b'two', b'\x06' * 1023))
macro('calls itself without end', 't() { t(); }', A, [' ', 'X'], b'X' + A[1:],
      'nested too deep')
macro('calls itself in turn without end', 't() { u(1); }\nu(n) { t(); }', A,
      [' ', 'X'], b'X' + A[1:], 'nested too deep')
macro('domacro calls itself without end', 't() { domacro("t"); }', A, [' ', 'X'],
      b'X' + A[1:], 'nested too deep')
macro('calls itself 900 deep',
      't() { insert(itoa(down2(900))); }\n'
      'down2(n) int n; { if (n == 0) return 7; return down2(n - 1); }',
      A, [], b'7' + A)


G = 'int b, c;\nt() { b = currbuf(); c = create_buffer("g"); '
for name, body, want in (
        ('the only one', 'insert(itoa(delete_buffer(b))); ', b'0' + A),
        ('the current one', 'setcurrbuf(c); insert("zz"); delete_buffer(c); '
         'insert("Q"); ', b'Q' + A),
        ('the current one, then back', 'setcurrbuf(c); insert("zz"); '
         'delete_buffer(c); setcurrbuf(b); insert("Q"); ', b'Q' + A),
        ('another one', 'insert("P"); delete_buffer(c); insert("Q"); ',
         b'PQ' + A),
        ('one in a window', 'insert("P"); show_buffer(c); insert("zz"); '
         'delete_buffer(c); insert("Q"); ', b'PQ' + A),
        ('one in a window, then back', 'show_buffer(c); '
         'delete_buffer(c); show_buffer(b); insert("Q"); ', b'Q' + A),
        ('one in another window', 'show_buffer(c); setcurrbuf(b); '
         'insert("P"); delete_buffer(c); insert("Q"); ', b'PQ' + A),
        ('one in a window of its own', 'attach_window('
         'create_window(3, 5, 9, 40), c); delete_buffer(c); insert("Q"); ',
         b'Q' + A),
        ('one that does not exist', 'insert(itoa(delete_buffer(77))); ',
         b'0' + A)):
    src = G + body + 'message("%d", get_window_size()); }'
    if name == 'the only one':
        src = src.replace('c = create_buffer("g"); ', '')
    macro('delete buffer, ' + name, src, A, ['\x1b', '1', LEFT], want)
macro('delete buffer shown in the only window',
      'int c;\nt() { c = create_buffer("g"); delete_buffer(currbuf()); '
      'insert(filename()); setcurrbuf(find_buffer("g")); writefile("f"); }',
      A, [], b'g\n')


for call in ('insert("x")', 'gobof()', 'currline()', 'command(187)',
             'fast_insert("x")'):
    TESTS.append(('macro without a file ' + call, no_file_test(call)))


edit('close window, line deleted in the other one', A,
     [ALT2, '\r', INSLINE, DEL, EXIT, INS, 'X'], b'X' + A)
edit('close window, first line deleted', A,
     [ALT2, '\r', DELLINE, EXIT, INS, 'X'], b'X' + A[4:])
edit('close window, last lines deleted', A,
     [DOWN, DOWN, DOWN, DOWN, ALT2, '\r', DOWN, DOWN, DOWN, DELLINE,
      DELLINE, EXIT, INS, 'X'],
     b'one\ntwo\nXthree\n')
edit('close window, the other one keeps its line', A,
     [DOWN, ALT2, '\r', DOWN, DOWN, INS, 'Y', EXIT, 'X'],
     b'one\nXtwo\nYthree\nfour\nfive\n')


for n in 300, 600:                  # one or both edges are beyond column 255
    edit('restore a window scrolled sideways, %d' % n, b'x' * n + b'\nq\n',
         [ALT2, '\r', END, alt('='), alt('='), INS, 'Q', EXIT],
         b'x' * n + b'Q\nq\n', cols=80)


# The new text must not be changed again. Each letter of "a+" is a match of
# its own, as in DOS.
for pat, new, before, after in (
        ('a+', '&&', 'a' * 40, 'a' * 80),
        ('[0-9]+', '(&)', 'x123 45', 'x(1)(2)(3) (4)(5)'),
        ('a*b', '&b', 'aab ab', 'aabb abb'),
        ('{ab}+', '&ab', 'ababab', 'ab' * 6),
        ('\\\\(a\\\\)\\\\1', 'ab', 'aaaa', 'abab'),
        ('aa', 'ab', 'aaaaa', 'aabab'),
        ('aa', 'aaa', 'aaaa', 'aaaaaa'),
        ('ab', 'b', 'aab', 'ab'),
        (' +$', '', 'ab   ', 'ab')):
    macro('rsubst %s by %s in %s' % (pat, new, before),
          't() { goeof(); goeol(); rsubst("%s", "%s", 0); fsearch("b|a|x"); }' %
          (pat, new), ('%s\n%s\n' % (before, before)).encode(), [],
          ('%s\n%s\n' % (after, after)).encode())
edit('key substitute backward, asking', b'aaaa\n',
     [END, SH_F6, 'a+\r', '&&\r', 'y', 'y', 'n', 'y', 'y'], b'aaaaaaaa\n')
edit('key substitute backward, search afterward', b'aab\nabab\n',
     [DOWN, END, SH_F6, 'b\r', 'c\r', 'n', HOME, SEARCH, 'c\r', INS, 'X'],
     b'aac\naXcac\n')


G4 = ('t() { int n, i, j; n = create_buffer("G"); j = currbuf(); '
      'i = create_window(5, 5, 15, 40, 7); attach_window(i, n); %s }')
macro('window attached, back to the first buffer', G4 % 'setcurrbuf(j); ', A,
      ['X', EXIT, ' ', '\x0e', EXIT], b'X' + A[1:])
macro('window attached twice',
      G4 % 'attach_window(i, j); attach_window(i, n); setcurrbuf(j); ', A,
      ['X', '\x0e', EXIT], b'X' + A[1:])
macro('window attached to the buffer it shows',
      G4 % 'attach_window(i, n); ', A, [EXIT, 'X'], b'X' + A[1:])
macro('buffer without a window is left at the end',
      't() { setcurrbuf(create_buffer("G")); }', A, ['X'], b'X' + A[1:])


def delete_in_windows(name, bodies, keys, shown):
    """The functions are on ALT-J to ALT-P. ME must go on, and the
    buffer which is current then must be a whole one."""
    def f(d):
        open(d + '/f', 'wb').write(A)
        open(d + '/T', 'w').write('int n;\n' + ''.join(
            't%d() { %s }\n' % (i, b) for i, b in enumerate(bodies)) +
            'init() {\n' + ''.join('assign_key("t%d", "ALT-%s");\n' % (i, c)
                                   for i, c in enumerate('JKLMNOP'[:len(bodies)])) + '}\n')
        equal(subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                             capture_output=True, timeout=10).returncode, 0)
        m = Me(['-lT', 'f'], d)
        m.keys(*[alt('jklmnop'[k]) if isinstance(k, int) else k for k in keys])
        m.keys(INS, 'X', WRITE, 'OUT\r')
        equal(m.p.poll(), None)
        equal(open(d + '/OUT', 'rb').read(), shown)
        m.p.kill()
        m.end()
    TESTS.append(('delete buffer in windows ' + name, f))


delete_in_windows('which have no neighbour', [
    'n = create_window(8, 3, 25, 54, 5); attach_window(n, currbuf()); '
    'open_vertical("H"); nextwindow(); open_window(""); '
    'delete_buffer(currbuf()); '], [0, '\x0e', '\x0e'], b'X\n')
delete_in_windows('which have no neighbour, after others were removed', [
    'n = create_window(1, 4, 24, 56, 0); attach_window(n, currbuf()); ',
    'open_window("G"); ', 'open_vertical(""); ', 'nextwindow(); ',
    'remove_window(get_window_id()); ',
    'n = find_buffer("G"); if (n) delete_buffer(n); '],
    [0, 1, 2, '\x0e', 3, 4, 5], b'X' + A)


for before, new, over, undos in (
        ('abcdef', 'XYZ', 'XYZdef', 1), ('ab', 'XYZWV', 'XYZWV', 1),
        ('abc', 'XYZ', 'XYZ', 1), ('', 'XYZ', 'XYZ', 1),
        ('a\tb c', 'XYZ', 'XYZ c', 1), ('abcdefgh', 'XY\tYZ', 'XY\tYZefgh', 3)):
    for undo in 0, undos:
        macro('fast_insert %r over %r, undo %d' % (new, before, undo),
              't() { fast_insert("%s"); }' % new.replace('\t', '\\t'),
              (before + '\nq\n').encode(), [UNDO] * undo,
              ((before if undo else over) + '\nq\n').encode())
macro('fast_insert in insert mode, undo', 't() { command(210); '
      'fast_insert("XYZ"); }', b'abcdef\n', [UNDO, 'Q'], b'Qbcdef\n')


# The columns in the undo records are those of the old tab stops
for how, change in (
        ('ta 4', 'change_option("ta", 4);'), ('tabs', 'tabs("5 9 13");'),
        ('none', 'tabs("");'),
        ('ta 4 and 8', 'change_option("ta", 4); change_option("ta", 8);')):
    for body, n in (
            ('right(); command(210); insert("Q");', 1),
            ('goeol(); insert("Q");', 1),
            ('goeol(); left(); delchar();', 1),
            ('goeol(); left(); delchar(); %s goeol(); insert("Z");' % change, 2),
            ('goeol(); left(); insert("\\n");', 1),
            ('delline();', 1)):
        macro('undo after tabs %s, %s' % (how, body),
              't() { change_option("ta", 8); %s %s }' % (body, change),
              b'\tab\tcd\nq\n', [UNDO] * n, b'\tab\tcd\nq\n')
    macro('undo after tabs %s, cursor' % how,
          't() { change_option("ta", 8); right(); insert("Q"); %s }' % change,
          b'\tab\tcd\nq\n', [UNDO, 'X'], b'\tXb\tcd\nq\n')
edit('key undo after another tab option', b'\tab\tcd\n',
     [alt('o'), 'ta 8\r', '\x1b', RIGHT, INS, 'Q', alt('o'), 'ta 4\r', '\x1b',
      UNDO, 'X'], b'\tXab\tcd\n')


# The option bt writes blanks as tabs, and must not move the text. The tabs
# within the line count too.
for text, want in (
        (b'a\tb       x', b'a\tb\tx'),
        (b'a\tb        x', b'a\tb\t x'),
        (b'a\tb      x', b'a\tb      x'),
        (b'abc     x', b'abc\tx'),
        (b'abcd         x', b'abcd\t     x'),
        (b'\t        x', b'\t\tx'),
        (b'  \t  \t    x', b'  \t  \t    x'),
        (b'a "b    c"  \td       x', b'a "b    c"  \td\tx'),
        (b'a' * 300 + b'     x', b'a' * 300 + b'     x')):
    macro('blanks to tabs %r' % text[-30:],
          't() { change_option("ta", 8); change_option("bt", 1); }',
          text + b'\nq\n', [DOWN, 'X'], want + b'\nX\n')


@test('blanks to tabs do not move the text')
def _(d):
    import random
    r = random.Random(5)
    rows = [''.join(r.choice(['\t', ' ', '   ', '       ', 'a', 'bc', "'", '"'])
                    for _ in range(r.randint(1, 60))) for _ in range(400)]
    for ta in 2, 4, 8:
        open(d + '/f', 'w').write('q\n' + '\n'.join(rows) + '\n')
        open(d + '/CONFIG.ME', 'w').write('ta %d\nbt 1\nrt 1\n' % ta)
        equal(Me(['f'], d, env={'ME': d}).keys('X').save(), 0)
        got = open(d + '/f').read()
        equal([s.expandtabs(ta) for s in got.split('\n')],
              [s.expandtabs(ta) for s in ['X'] + rows + ['']])


compiler('quote between functions', 'a() { insert("x"); }\n"\nc() { nonsense( }\n',
         'T(2) : missing quote in line 2', 1)
compiler('quote missing in a function', 'a()\n{\n  insert("x);\n}\n',
         'T(3) : missing quote in line 3', 1)
compiler('quote missing at the end', 'a() { insert("x',
         'T(1) : missing quote in line 1', 1)
for src in 'a() { }\n\0\nc() { }\n', 'a() { }\nc() { insert("x\0y"); }\n':
    compiler('null character %r' % src, src,
             'T(2) : there is a null character in the source', 1)


for name, body, want in (
        ('to the end of the last line', 'goline(2); setcol(3); mark(); '
         'goline(5); goeol(); ', b'one\ntw|\n'),
        ('to the end of a line', 'goline(2); setcol(3); mark(); goline(4); '
         'goeol(); ', b'one\ntw|\nfive\n'),
        ('backward', 'goline(4); goeol(); mark(); goline(2); setcol(3); ',
         b'one\ntw|\nfive\n')):
    macro('block_command ' + name, 't() { %s block_command(\'d\'); '
          'insert("|"); }' % body, A, [], want)


for name in 'T', 'G':                   # one which exists, and a new one
    macro('create_buffer("%s"), cursor' % name,
          't() { goline(2); setcol(3); create_buffer("%s"); insert("|"); }' %
          name, A, [], b'one\ntw|o\nthree\nfour\nfive\n')


for keys, want in ((['abcd', '\x1b'], b'[]'), (['abcd', EXIT], b'[]'),
                   (['\x1b'], b'[]'), (['\r'], b'[]'), (['abcd\r'], b'[abcd]')):
    macro('get_tty_str and keys %r' % keys, 't() { string s; '
          's = get_tty_str("q:"); insert(sprintf("[%s]", s)); }',
          A, keys, want + A)


for cmd, want in (('goline 3', b'one\ntwo\n|three\nfour\nfive\n'),
                  ('goline +2', b'one\ntwo\n|three\nfour\nfive\n'),
                  ('goline  4 77', b'one\ntwo\nthree\n|four\nfive\n'),
                  ('insert hello there', b'hello there|' + A),
                  ('fsearch three', b'one\ntwo\n|three\nfour\nfive\n'),
                  ('fsubst t,T,0', b'|one\nTwo\nThree\nfour\nfive\n'),
                  ('down', b'one\n|two\nthree\nfour\nfive\n')):
    macro('domacro of a command, ' + cmd,
          't() { domacro("%s"); insert("|"); }' % cmd, A, [], want)
    if not cmd.startswith('fsubst'):
        edit('key run a command, ' + cmd, A, [alt('p'), cmd + '\r', INS, '|'],
             want)
macro('domacro of a command, result',
      't() { int n; n = domacro("fsearch three"); insert(itoa(n)); }', A, [],
      b'one\ntwo\n1three\nfour\nfive\n')
macro('domacro of a command in a command\'s argument',
      't() { domacro("goline 2"); goline(4); insert("|"); }', A, [],
      b'one\ntwo\nthree\n|four\nfive\n')
macro('domacro of an unknown name', 't() { domacro("nosuch 3"); }', A, [' ', 'X'],
      b'X' + A[1:], "Can't open macro file [nosuch]")


for call, keys, want in (
        ('fsubst("[ab", "x", 0)', [], 0), ('rsubst("[ab", "x", 0)', [], 0),
        ('capture_dos("")', [], -1), ('goline("a")', [], 0),
        ('ask(1)', ['\x1b'], 0), ('ask(2)', ['\x1b'], 0),
        ('ask(2)', ['o\r', '\x1b'], 0), ('ask(3)', ['\x1b'], -1),
        ('ask(4)', ['\x1b'], -1)):
    macro('result of a command which fails, %s %r' % (call, keys),
          'ask(n) { setprompt(1); if (n == 1) return goline(); '
          'if (n == 2) return fsubst(); if (n == 3) return capture_dos(); '
          'return os_command(); }\n'
          't() { int n; n = %s; setprompt(0); insert(itoa(n)); }' % call, A, keys,
          b'%d' % want + A)
macro('result of goline to a bookmark',
      't() { int n; goline(3); bookmark("b"); gobof(); n = goline("b"); '
      'insert(itoa(n)); }', A, [], b'one\ntwo\n1three\nfour\nfive\n')


macro('assign_key of an unknown function, sequence',
      't() { insert(itoa(assign_key("nosuch", "F5", \'e\'))); }', A,
      [SEARCH, 'four\r', 'X'], b'0one\ntwo\nthree\nXour\nfive\n')
macro('assign_key of an unknown function, recording',
      't() { insert(itoa(assign_key("nosuch", 20))); }', A,
      [CAPTURE, 'X', CAPTURE, ' ', '\x1b[1;2S', '\x14\x1b', '\x1b[23~', '\x14'],
      b'0X0X' + A[2:])
macro('assign_key takes the key from a sequence',
      't() { assign_key("down", 20, \'e\'); assign_key("nosuch", 20); '
      'assign_key("nosuch", 20, \'f\'); }', A, ['\x14e', 'X'],
      b'one\nXwo\nthree\nfour\nfive\n')


for name, body, want in (
        ('home', 'show_buffer(-1); home();', A),
        ('open_window', 'show_buffer(-1); open_window("");', A),
        ('attach_window', 'show_buffer(-3); '
         'attach_window(create_window(3, 3, 9, 40), -1); home();', A),
        ('typed into', 'show_buffer(-1); insert("ab\\ncd");', b'ab\ncd\n' + A)):
    macro('empty pick buffer shown, ' + name,
          't() { int n; %s for (n = 0; n < 6; n++) if (currbuf() < 0) '
          'close_window(); else nextwindow(); gobof(); %s insert("|"); }' %
          (body, 'paste();' if want != A else ''), A, [],
          b'|' + want)


for pat, new, text, want in (
        ('\\(a\\){\\(b\\)}', '<\\1\\2>', b'ab', b'<ab>'),
        ('{\\(a\\)}\\(b\\)', '\\2\\1', b'ab', b'ba'),
        ('\\(a\\){\\1}', '-', b'xaa', b'x-'),
        ('\\(a\\(b\\)\\2\\)', '\\2\\1', b'abb', b'babb'),
        ('{\\(a\\)|\\(b\\)}\\(c\\)', '\\2\\1', b'acbc', b'cacb'),
        ('{\\(a\\)\\(b\\)|\\(c\\)}\\(d\\)', '<\\3\\1>', b'abdcd', b'<da><dc>'),
        ('\\(a\\)c|\\(b\\)d', '\\1', b'acbd', b'ab'),
        ('{{\\(a\\)}\\(b\\)}{\\(c\\)}', '\\3\\2\\1', b'abc', b'cba')):
    edit('group inside braces, %s' % pat, text + b'\n',
         [SUBST, pat + '\r', new + '\r', 'n'], want + b'\n')
for pat in '\\(a{b\\)}', '{\\(a}\\)', '{a|\\1}\\(b\\)', '{\\(a\\)|\\1}', '\\(a\\1\\)':
    edit('group inside braces, illegal %s' % pat, b'ab\n',
         [SUBST, pat + '\r', ' ', 'X'], b'Xb\n')


for name, body, want in (
        ('fsubst', 'goline(2); setcol(3); fsubst("a", "bb", 0);', b'xa\nya|bb\n\nzbb\n'),
        ('rsubst', 'goline(2); setcol(3); rsubst("a", "b", 0);', b'xb\nyb|b\n\nza\n'),
        ('fsubst with \\c', 'goline(2); setcol(3); fsubst("z\\\\ca", "q", 0);',
         b'xa\nya|a\n\nq\n'),
        ('fsubst of nothing', 'goline(2); setcol(3); fsubst("k", "q", 0);',
         b'xa\nya|a\n\nza\n'),
        ('fsubst, line now short', 'goline(2); setcol(4); fsubst("$", "", 0); '
         'rsubst("a", "", 0);', b'x\ny|\n\nza\n')):
    macro('cursor stays, ' + name, 't() { %s insert("|"); }' % body,
          b'xa\nyaa\n\nza\n', [], want)
edit('cursor stays where g was pressed', b'xa\nyaa\n\nza\n',
     [SUBST, 'a\r', 'b\r', 'y', 'y', 'g', INS, '|'], b'xb\ny|bb\n\nzb\n')


L = b'xa\n\nba\n\nca\n'
for pat, new, want, n in (
        ('$', '!', b'xa!\n!\nba!\n!\nca!\n', 5), ('^$', 'E', b'xa\nE\nba\nE\nca\n', 2),
        ('a$', 'A', b'xA\n\nbA\n\ncA\n', 3), ('a', 'aa', b'xaa\n\nbaa\n\ncaa\n', 3),
        ('$|x', '!', b'!a!\n!\nba!\n!\nca!\n', 6), ('[a-c]', '', b'x\n\n\n\n\n', 5)):
    macro('rsubst at line ends, %s' % pat,
          't() { int n; goeof(); goeol(); n = rsubst("%s", "%s", 0); gobof(); '
          'gobol(); insert(itoa(n)); }' % (pat, new), L, [], b'%d' % n + want)
    edit('rsubst at line ends, asking, %s' % pat, L,
         [alt('g'), '$\r', END, SH_F6, pat + '\r', new + '\r', 'y'] + ['y'] * n, want)
edit('rsubst at line ends, some refused', L,
     [alt('g'), '$\r', END, SH_F6, '$\r', '!\r', 'y', 'n', 'y', 'n', 'y', 'y'],
     b'xa!\n!\nba\n!\nca\n')


LW = b'w1 w2 w3 w4 w5 w6 w7 w8 w9 x1 x2 x3 x4 x5 x6 x7 x8 x9 y1 y2\nend\n'
for ta in (4, 8):
    for name, before, keys, want in (
            ('a tab at the margin', b'\n', 'aaaa bbbb cccc dddd\teeee ffff',
             b'aaaa bbbb cccc dddd\t\neeee ffff|\n'),
            ('a tab before it', b'\n', 'aaaa bbbb\tdd eeeee ff',
             b'aaaa bbbb\tdd \neeeee ff|\n'),
            ('a word of one letter', b'\n', 'foo   a barbarbarbarbar x',
             b'foo   a \nbarbarbarbarbar x|\n'),
            ('a long line', LW, [RIGHT] * 15 + list('NEWWORD OK'),
             b'w1 w2 w3 w4 w5 \nNEWWORD OK|w6 w7 w8 w9 x1 \n'
             b'x2 x3 x4 x5 x6 x7 \nx8 x9 y1 y2\nend\n'),
            ('undo', LW, [RIGHT] * 15 + list('NEWWORD OK') + [UNDO] * 10 +
             [alt('g'), '1\r', HOME], b'|' + LW)):
        def f(d, ta=ta, before=before, keys=keys, want=want):
            open(d + '/CONFIG.ME', 'w').write('ta %d\ner 0\nai 0\n\n' % ta)
            open(d + '/f', 'wb').write(before)
            m = Me(['f'], d, env={'ME': d})
            equal(m.keys(alt('m'), '20\r', '\x17', INS, *keys, '|').save(), 0)
            equal(open(d + '/f', 'rb').read(), want)
        TESTS.append(('word wrap and %s, tabs %d' % (name, ta), f))


RT = b'one\ntwo two\nthree\nfour two\nfive\nsix\nseven\n'
for name, keys, source in (             # what F4 records is written as source
        ('search', [SEARCH, 'three\r', 'X'], 'fsearch("three");\n  fast_insert("X");'),
        ('correction in an answer', [SEARCH, 'fob', BS, 'ur\r', 'X'], 'fsearch("four");'),
        ('search given up', [SEARCH, 'fo', '\x1b', 'X'], 'ungetc(27);'),
        ('moving in an answer', [SEARCH, 'our', HOME, INS, 'f\r', 'X'], 'fsearch();'),
        ('insert mode', [INS, 'ab"\\\'c\rd'], r'''insert("ab\"\\\'c\rd");'''),
        ('overstrike', ['ab', DOWN, 'c'], 'fast_insert("ab");'),
        ('undo', [DELLINE, 'X', UNDO], 'command(136);  /* new_undo */'),
        ('count', ['\x1b', '3', DELLINE, '\x1b', '12', 'z'],
         'setcount(3);\n  delline();\n  setcount(1);\n  fast_insert("zzzzzzzzzzzz");'),
        ('replace', [SUBST, 'two\r', '2\r', 'n', 'X'], 'fsubst("two", "2", 0);'),
        ('replace, correction', [SUBST, 'o', BS, 'e\r', '3\r', 'n', 'X'],
         'fsubst("e", "3", 0);'),
        ('replace, moving', [SUBST, 'wo', HOME, INS, 't\r', '2\r', 'n', 'X'],
         "ungetc('0');"),
        ('replace, asking', [SUBST, 'two\r', '2\r', 'y', 'y', 'n', 'y', 'X'],
         'fsubst("two", "2", 1);'),
        ('replace, stopped', [SUBST, 'two\r', '2\r', 'y', 'y', 'q', INS, 'X'],
         "ungetc('q');"),
        ('block', [MARK, DOWN, RIGHT, MARK, 'd'], "ungetc('d');\n  mark();"),
        ('go to line, quote', [alt('g'), '3\r', alt('q'), '\x01', '5'],
         'goline("3");\n  fast_insert("\\00015");'),
        ('bookmark', [DOWN, alt('b'), 'k', DOWN, DOWN, alt('g'), 'k\r', 'X'],
         'bookmark("k");'),
        ('pick', [CUT, DOWN, PASTE], 'cut();\n  down();\n  paste();'),
        ('options', [alt('o'), 'ta 3\r', '\r', '\t', 'X'], 'options("ta 3", "");'),
        ('long text', [INS] + ['0123456789' * 9] * 2, 'insert("0123456789')):
    def f(d, keys=keys, source=source):
        results = []
        open(d + '/f', 'wb').write(RT)
        m = Me(['f'], d).keys(CAPTURE, *keys, CAPTURE, ' ', '\x1b[1;2R', 'T\r', 't\r')
        equal(m.save(), 0)
        results.append(open(d + '/f', 'rb').read())
        text = open(d + '/T').read()
        equal(source if source in text else text, source)
        open(d + '/T', 'a').write('\ninit() { assign_key("t", "F11"); }\n')
        subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=10)
        open(d + '/f', 'wb').write(RT)
        equal(Me(['-lT', 'f'], d).keys('\x1b[23~').save(), 0)
        equal(open(d + '/f', 'rb').read(), results[0])
    TESTS.append(('recording as source, ' + name, f))


@test('recording as source, keys of a macro and names of commands')
def _(d):
    # each command which has a key is known to the compiler, or written by its key
    names = subprocess.run(['sed', '-n', '/^EDFUNCTIONS/,/^};/s/^[^"]*"\\([a-z_0-9]*\\)".*/\\1/p',
                            ROOT + '/MESRC/keyboard.c'], capture_output=True).stdout
    source = open(ROOT + '/MESRC/macro.c', encoding='latin-1').read()
    by_key = source[source.index('NoFunction[] ='):].split('};')[0]
    for n in names.decode().split():
        if '"%s"' % n not in by_key and n not in ('self_insert', 'windebug', 'vmdebug'):
            open(d + '/T', 'w').write('t() { %s(); }' % n)
            r = subprocess.run([MACCOMP, '-s', 'T'], cwd=d, capture_output=True,
                               text=True, timeout=10).stdout
            equal((n, 'EDFUNCTION' in r), (n, True))
            os.remove(d + '/T')
    open(d + '/f', 'wb').write(RT)
    open(d + '/M', 'w').write('u() { ungetc(\'Q\'); insert(get_tty_str("x")); }\n'
                              'init() { assign_key("u", "F11"); }\n')
    subprocess.run([MACCOMP, 'M'], cwd=d, capture_output=True, timeout=10)
    m = Me(['-lM', 'f'], d)
    m.keys(CAPTURE, '\x1b[23~', 'ab\r', DOWN, CAPTURE, ' ', '\x1b[1;2R', 'T\r', 't\r')
    m.p.kill()
    m.p.wait()
    equal(open(d + '/T').read(), 't()\n{\n%s  u();\n  down();\n}\n' % ''.join(
        '  ungetc(%s);\n' % c for c in ('13', "'b'", "'a'")))


for name, source in (('only', 'int a;'), ('last', 'f() { up(); }\nint a, b[3];\nstring s;\n'),
                     ('struct', 'f() {}\nstruct p { int x; };\n/* end */\n')):
    compiler('globals at the end, ' + name, source, 'The compiled macro is in file T.exm', 0)
for name, source, message in (
        ('without ;', 'int a', 'T(1) : syntax error near column 0'),
        ('unfinished function', 'int a;\nf() { up();', 'T(2) : syntax error near column 0'),
        ('name of a function', 'int a; f', 'T(1) : syntax error near column 0'),
        ('unknown member', 'f() {}\nx.y\ng( }\n', 'T(2) : x.y is not in a struct')):
    compiler('globals at the end, ' + name, source, message, 1)


@test('macro globals at the end, used by another file')
def _(d):
    open(d + '/f', 'wb').write(A)
    open(d + '/G', 'w').write('init() { }\nstring s;\nint n[3];\n')
    open(d + '/O', 'w').write('int only;\n')
    open(d + '/T', 'w').write(
        'string s;\nint n[3];\nint only;\nt() { s = "ab"; n[3] = 5; only = 6; u(); }\n'
        'u() { insert(sprintf("%s%d%d", s, n[3], only)); }\n'
        'init() { loadmacro("G"); loadmacro("O"); assign_key("t", "F11"); }\n')
    for n in 'GOT':
        subprocess.run([MACCOMP, n], cwd=d, capture_output=True, timeout=10)
    equal(Me(['-lT', 'f'], d).keys('\x1b[23~').save(), 0)
    equal(open(d + '/f', 'rb').read(), b'ab56' + A)


for pat, new, text, want in (
        ('{\\(a\\)b}*\\(a\\)', '<\\1\\2>', b'ababa', b'<aa>'),
        ('{\\(a\\|b\\)}*c', '\\1', b'aa|bc', b'aa|b'),
        ('{\\([ab]\\)x}*c', '<\\1>', b'axbxaxc', b'<a>'),
        ('{\\([ab]\\)x}*bxc', '<\\1>', b'axbxbxc', b'<b>'),
        ('{\\(a\\)c|\\(b\\)|xy}z', '<\\1>', b'acxyz', b'ac<>'),
        ('{\\(a\\)?|ab}c', '<\\1>', b'abc', b'<a>'),
        ('{\\(a\\)??|ab}c', '<\\1>', b'abc', b'<>')):
    edit('group of a failed attempt, %s' % pat, text + b'\n',
         [SUBST, pat + '\r', new + '\r', 'n'], want + b'\n')
edit('\\c of a failed attempt', b'ac  xy\n', [SEARCH, '{a\\cb|xy}\r', 'X'], b'ac  Xy\n')
edit('\\c of a failed attempt, repeated', b'aqaqab\n', [SEARCH, '{a\\cq}*ab\r', 'X'],
     b'aqaXab\n')
E9 = b'a\n\nb\n\n'
edit('^ matches an empty line', E9, [SUBST, '^\r', '> \r', 'n'], b'> a\n> \n> b\n> \n')
edit('^ matches an empty line, asking', E9, [SUBST, '^\r', '>\r', 'y', 'y', 'y', 'n', 'y'],
     b'>a\n>\nb\n>\n')
edit('^ matches an empty line, nothing put there', E9, [SUBST, '^\r', '\r', 'y'] +
     ['y'] * 4 + ['X'], b'a\n\nb\nX\n')
edit('^ matches an empty line, backward', E9,
     [alt('g'), '$\r', END, SH_F6, '^\r', '!\r', 'n'], b'!a\n!\n!b\n!\n')
edit('^ matches an empty line, search', E9, [DOWN, SEARCH, '^\r', 'X', SEARCH, '\r', 'Y',
                                              SEARCH, '\r', 'Z'], b'a\nX\nY\nZ\n')


for name, body, want in (
        ('setbufnum(10)', 'n = setbufnum(10) + 10 * setbufnum(9) + 100 * setbufnum(-1);', b'10'),
        ('repstr of nothing', 's = repstr("", 2000000000); n = strlen(s);', b'0'),
        ('ctags', 'ctags(); ctags("x", 3); n = 7;', b'7'),
        ('value of an assignment to an element', 'n = (a[1] = "77") + 1;', b'78'),
        ('value of an assignment to a long element', 'n = (l[2] = "78") + 1;', b'79'),
        ('value of an assignment to a string element', 'n = (b[1] = 5) + 1;', b'6'),
        ('get_key_assignment by name', 's = get_key_assignment("F1");', b'delline0'),
        ('get_key_assignment by code', 's = get_key_assignment(187);', b'delline0'),
        ('get_key_assignment, no such key', 's = get_key_assignment("NOKEY");', b'0'),
        ('sprintf converts strings', 's = sprintf("%d %d %ld|", "12", "A", "5");', b'12 65 5|0'),
        ('change_option, too large', 'change_option("sh", 7); change_option("sh", 256); '
         'change_option("sh", -1); n = get_option("sh");', b'7'),
        ('change_option, color', 'change_option("fg", 6); change_option("fg", 300); '
         'change_option("fg", 16); n = get_option("fg");', b'6'),
        ('change_option, yes', 'change_option("bt", 256); n = get_option("bt");', b'1'),
        ('addresses', 'n = (&n == &i) + 10 * (&n == &n) + 100 * (&a[1] != &a[2]);', b'110')):
    macro('small, ' + name, 't() { int n, i, a[3]; long l[3]; string s, b[2]; s = ""; '
          'n = 0; %s insert(sprintf("%%s%%d", s, n)); }' % body, A, [], want + A)
macro('small, get_key_assignment of a recording',
      't() { insert(get_key_assignment(20)); }', A,
      [HOME, CAPTURE, LEFT, CAPTURE, ' ', '\x1b[1;2S', '\x14\x1b', '\x1b[23~'],
      b'(recording)' + A)
macro('small, stack underflow', 't() { int n; n = u(); }\nu() { }', A, [' ', 'X'],
      b'X' + A[1:], 'Interpreter stack underflow')
for name, source, message, rc in (
        ('0x', 't() { insert(itoa(0x)); }', 'T(1) : there are no digits behind 0x', 1),
        ('2147483648', 't() { insert(itoa(2147483648)); }',
         'T(1) : the number 2147483648 is too large', 1),
        ('-2147483648', 't() { insert(itoa(-2147483648 + 2147483647 + 0x80000000)); }',
         'The compiled macro is in file T.exm', 0),
        ('no parameter', 't(a)\nint a, b;\n{ int c; }',
         'T(2) : warning: b is not a parameter, so it is a local variable\n'
         'The compiled macro is in file T.exm', 0),
        ('two cases', 't(a)\nint a;\n{\n  switch (a)\n  {\n    case 1: up();\n'
         '    case \'a\': break;\n    case 97: down();\n  }\n}',
         'T(9) : a switch has two cases with the same value', 1),
        ('two switches', 't(a)\nint a;\n{ switch (a) { case 1: switch (a) { case 1: up(); '
         'case 2: up(); } case 2: up(); } }', 'The compiled macro is in file T.exm', 0)):
    compiler('small, ' + name, source, message, rc)


for name, seq in (
        ('Ctrl-Right, Ctrl-Left', ['\x1b[1;5C', '\x1b[1;5C', 'X', '\x1b[1;5D', 'Y']),
        ('Ctrl-End, Ctrl-Home', ['\x1b[1;5F', 'X', '\x1b[1;5H', 'Y'])):
    @test('keys which the terminfo entry lacks, ' + name)
    def _(d, seq=seq):
        got = []
        for term in ('xterm-256color', 'xterm-r6', 'vt100'):
            open(d + '/f', 'wb').write(A)
            Me(['f'], d, env={'TERM': term}).keys(*seq).save()
            got.append(open(d + '/f', 'rb').read())
        equal(got[1:], got[:1] * 2)
        equal(got[0] != A, True)

# ---------------------------------------------------- counts and free space
for name, keys, want in (
        ('last line', [DOWN] * 4 + ['\x1b', '3', DELLINE], b'one\ntwo\nthree\nfour\n'),
        ('line before it', [DOWN] * 3 + ['\x1b', '9', DELLINE], b'one\ntwo\nthree\n'),
        ('and undo', [DOWN] * 3 + ['\x1b', '9', DELLINE, UNDO], A),
        ('and old undo', [DOWN] * 3 + ['\x1b', '9', DELLINE, alt('u')],
         b'one\ntwo\nfour\nfive\nthree\n')):
    edit('count beyond the end, ' + name, A, keys, want)
for command in 'delline', 'cut', 'cut_append':
    macro('count beyond the end, ' + command,
          't() { goline(4); setcount(3); %s(); }' % command, A, [], b'one\ntwo\nthree\n')
macro('count beyond the end, the pick buffer',
      't() { setcount(99); delline(); undo(); }', A, [], A + b'\n')

for name, line, keys, want in (
        ('', b'if (x)', [END, RIGHT, RIGHT, RIGHT, BS, 'X'], b'if (x)  X'),
        ('up to the text', b'if (x)', [END, RIGHT, RIGHT, BS, BS, BS, 'X'], b'if (xX'),
        ('behind a tab', b'a\t', [END, RIGHT, RIGHT, BS, BS, 'X'], b'a\tX'),
        ('empty line', b'', [RIGHT, RIGHT, BS, 'X'], b' X'),
        ('and undo', b'if (x)', [END, RIGHT, BS, BS, UNDO], b'if (x)')):
    edit('backspace in free space ' + name, line + b'\nfoo();\n', keys, want + b'\nfoo();\n')
macro('backspace in free space', 't() { setcol(10); backspace(); insert(itoa(currcol())); }',
      A, [], b'one     9' + A[3:])

AZ = b'abcdefghijklmnopqrstuvwxyz\n'
macro('backspace with a count',
      't() { setcol(20); setcount(3); backspace(); insert("|"); backspace(); }',
      AZ, [], b'abcdefghijklmntuvwxyz\n')
macro('backspace with a count, and undo',
      't() { setcol(20); setcount(3); backspace(); }', AZ, [UNDO] * 3, AZ)
macro('backspace with a count joins lines',
      't() { goline(3); setcol(2); setcount(3); backspace(); }', A, [],
      b'one\ntwhree\nfour\nfive\n')

macro('recording which one macro starts and ends',
      't() { capture(); insert("k"); capture(); capture(); capture(); insert("l"); }',
      A, [], b'kl' + A)
macro('recording which is played before it has begun',
      't() { capture(); play_macro(); play_macro(); capture(); insert("k"); }',
      A, [HOME, CAPTURE, 'z', CAPTURE, ' ', PLAY], b'zzne' + A[3:])

for name, hook, body, want in (
        ('the line', 'delline();', 'insert("ab");', A[8:]),
        ('the last line', 'delline();', 'goline(5); insert("abcd");', b'one\n'),
        ('the end of the line', 'gobol(); deleol();', 'setcol(3); insert("a\\tb");', b'\n' + A[4:]),
        ('and inserts a line', 'delline(); insline();', 'insert("a\\tbc");',
         b'\n' + A[4:]),
        ('nothing but goes down', 'down();', 'insert("ab"); insert("c");', b'aone\nbtwo\ncthree\nfour\nfive\n'),
        ('nothing', 's = strcat("x", "y"); s = strcat(s, s);', 'insert("abcd");', b'abcd' + A)):
    macro('hook for a typed character deletes ' + name,
          'string s;\nhk() { %s }\nt() { add_hook(0, "hk"); %s delete_hook(0); }'
          % (hook, body), A, [], want)
macro('hook for a typed character deletes the buffer',
      'hk() { delete_buffer(currbuf()); }\n'
      't() { int b; b = currbuf(); setcurrbuf(create_buffer("g")); add_hook(0, "hk");'
      ' insert("ab"); delete_hook(0); show_buffer(b); }', A, [], b'b' + A)          # the b is typed in f

macro('address of an array is assigned',
      'int a[4];\nt() { int i; for (i = 1; i <= 4; i++) a[i] = 0x41414141; p = &a; '
      'q = p = &a; insert(itoa(q == p)); insert(itoa(q == &a)); }', A, [], b'11' + A)
macro('address of an array is no text',
      'int a[4];\nt() { a[1] = 0x41414141; q = p = &a; insert("x"); insert(q); }',
      A, [' '], b'x' + A, 'Only a C function can be given an address')

F_H = 'f() { }\ng() { return; }\nh() { int n; %s return 5; }\nk(n) int n; { if (n) k(n - 1); }\n'
macro('function without a result in a nested call',
      F_H % 'n = 1 + f();' + 't() { insert("a"); insert(itoa(10 + (20 + h()))); }',
      A, [' ', 'X'], b'aXne' + A[3:], 'Interpreter stack underflow')
macro('functions without a result which are only called',
      F_H % 'f(); g(); n = 3; f(); k(9); if (n) f();' +
      't() { insert(itoa(10 + (20 + h()))); f(); insert(itoa(1 + h() * h())); }',
      A, [], b'3526' + A)
macro('macro after an error in a nested expression',
      F_H % 'n = 1 + f();' + 'int c;\nt() { if (!c++) insert(itoa(10 + (20 + h()))); '
      'insert(itoa(h2() + 1)); }\nh2() { return 7; }',
      A, [' ', '\x1b[23~'], b'8' + A)

macro('help at a prompt in a nested expression',
      'k(s) string s; { return strcat(s, "2"); }\nask() { return atoi(get_tty_str("n? ")); }\n'
      't() { add_hook(30, "k"); insert(itoa(1000 + (100 + ask()))); }', A,
      ['4', alt('h')], b'1142' + A)

def search_strings(name, cases, text=A):
    macro('pattern, ' + name, 't() {\n%s}' % ''.join(
        'insert(itoa(search_string("%s", "%s"))); insert(" ");\n'
        % (s, p.replace('\\', '\\\\')) for s, p, _ in cases), text, [],
        b''.join(b'%d ' % n for _, _, n in cases) + text)


search_strings('repetition in a repeated group', (
    ('abb', '{ab*}*b', 0), ('a1b22c', '{[a-z][0-9]*}*2c', 0), ('bbbacb', '{?*}*?$', 0),
    ('babccabb', 'b*{{a}a*{{?*}{?*a}*}|c*}*c+', 0), ('aaaacbaa', '{?*c*}*b', 0),
    ('foo bar baz', '{[a-z ]+}+baz', 0), ('xabababb', '{\\(ab*\\)}*\\1b', 1),
    ('aaaa', '{{a*}*{a*}*}*b', -1), ('aab', '{\\(x\\)}*\\1b', 2)))
for name, pattern, text, want in (
        ('long line', '{a*}*b', b'a' * 3000 + b'\n', b'0'),
        ('very long match', '{{a}*b*}*c', b'ab' * 40000 + b'c\n', b'1'),
        ('many positions', '{{a}*|{a}*b}*c', b'a' * 400 + b'\n', b'0'),
        ('group which did not match', '{\\\\(x\\\\)}*\\\\1b', b'aab\n', b'1')):
    macro('pattern, repeated group, ' + name,
          't() { int n; n = fsearch("%s"); gobol(); insert(itoa(n > 0)); }' % pattern,
          text, [], want + text)

def sample(name, macros, text, keys, want):
    """A macro of MACROS/, with its keys"""
    edit('macro sample %s, %s' % (macros, name), text, keys, want,
         args=['-l' + ROOT + '/build/macros/' + macros])


W = b'one two three\nsix seven\neight nine\n'
J = b'one%stwo%sthree\nsix%sseven\neight%snine\n' % (b' ' * 27, b' ' * 27, b' ' * 57, b' ' * 56)
sample('justifies the last paragraph', 'WP', W, [alt('j')], J)
sample('justifies a paragraph', 'WP', W + b'\na b\n', [alt('j')], J + b'\na b\n')
for name, text, margin, want in (
        ('the last paragraph', W, '12', b'one two\nthree six\nseven eight\nnine\n'),
        ('a paragraph', W + b'\na b\n', '80', W[:-1].replace(b'\n', b' ') + b'\n\na b\n'),
        ('to one column', b'ab c\nd\n', '1', b'ab\nc\nd\n'),
        ('a word beyond the margin', b'a supercalifragilistic b c\nd\n', '10',
         b'a\nsupercalifragilistic\nb c d\n'),
        ('words beyond the margin', b'X' * 20 + b' ' + b'Y' * 20 + b'\nz\n', '10',
         b'X' * 20 + b'\n' + b'Y' * 20 + b'\nz\n')):
    sample('reformats ' + name, 'WP', text, [alt('k'), margin + '\r'], want)

@test('macro sample COLS, a block up to the last line')
def _(d):
    open(d + '/f', 'wb').write(b'abcd\nefgh\nijkl\n')
    m = Me(['-l' + ROOT + '/build/macros/COLS', 'f'], d)
    m.keys(RIGHT, MARK, DOWN, DOWN, RIGHT, '\x03', HOME, UP, UP, '\x10', EXIT)
    equal(m.keys('y', 'n', 'y').end(), 0)        # not the buffer of the macro
    equal(open(d + '/f', 'rb').read(), b'bcabcd\nfgefgh\njkijkl\n')

S = b'one\ntwo\ntea\n\ntwist two\n'
sample('Enter ends the search', 'ISRCH', S, ['\x13', 't', 'w', ENTER, 'X'],
       S.replace(b'two', b'Xwo', 1))
sample('Enter marks to the end of the paragraph', 'SRCHMARK', S, [alt('m'), ENTER, 'd'],
       b'twist two\n')
sample('Enter ends the drawing', 'DRAW', S, [alt('d'), 'd', UP, UP, ENTER, 'X'],
       b'\xc4\xc4X' + S[3:])


def shows(name, macros, keys, text, files={}):
    """After the keys, the text must appear on the screen"""
    @test('macro sample %s, %s' % (macros, name))
    def _(d):
        for n, s in dict(files, f=S).items():
            open(d + '/' + n, 'wb').write(s)
        m = Me(['-l' + ROOT + '/build/macros/' + macros, 'f'], d).keys(*keys[:-1])
        m.out = b''
        m.keys(keys[-1])
        equal(text in m.text(), True)
        m.p.kill()
        m.p.wait()


# The list is on line 1 or 2 of 2, and the line which was picked is marked
shows('Enter shows the line', 'SRCHLIST', ['\x13', 'tw\r', DOWN, ENTER], 'twist two')
shows('Enter chooses a file', 'HELPME', [alt('h'), DOWN, ENTER], 'the third', {
    'help.mnu': b'MENU m 3, 10, 9, 40\n{\n  First ->show_file f2\n  Second ->show_file f3\n}\n',
    'f2': b'the second\n', 'f3': b'the third\n'})

sample('a comment moves to the left', 'COMMENTS', b'   x = 1;' + b' ' * 60 + b'/* far */\n',
       [alt('c')], b'   x = 1;' + b' ' * 45 + b'/* far */\n')
sample('all comments are aligned', 'COMMENTS',
       b'X' * 60 + b'     /* q */\nb /* r */\n/* s */\n', [alt('a')],
       b'X' * 60 + b'  /* q */\nb' + b' ' * 53 + b'/* r */\n/* s */\n')
sample('a comment behind blanks', 'COMMENTS', b'X' * 60 + b'   \n', [alt('c'), 'z'],
       b'X' * 60 + b'/* z*/\n')
sample('a comment behind a long line', 'COMMENTS', b'X' * 70 + b'\n', [alt('c'), 'z'],
       b'X' * 70 + b'/* z*/\n')

sample('a line of blanks ends a paragraph', 'WP', W + b'   \na b\n', [alt('j')], J + b'   \na b\n')
sample('a line of blanks ends a paragraph too', 'WP', W + b'   \na b\n', [alt('k'), '80\r'],
       W[:-1].replace(b'\n', b' ') + b'\n   \na b\n')
sample('centers without the old blanks', 'WP', b'  mid  \nx\n', ['\x03', UP, '\x03'],
       b' ' * 37 + b'mid\nx\n')

CB = b'if (a) {\n  x;\n  while (b) {\n    y;\n  }\n  z;\n'
for name, text, line, want in (
        ('the line of its brace', CB[:35] + b'w\n', 5, CB[:35] + b'  }\n  w\n'),
        ('not that of a closed one', CB + b'w\n', 7, CB + b'}\nw\n'),
        ('no brace', b'x\ny\n', 2, b'x\n}\ny\n')):
    @test('macro sample MISC, } goes below ' + name)
    def _(d, text=text, line=line, want=want):
        open(d + '/f', 'wb').write(text)
        open(d + '/T', 'w').write('t() { cbrace_on(); rbrace(); }\n'
                                  'init() { assign_key("t", "F11"); }\n')
        subprocess.run([MACCOMP, 'T'], cwd=d, capture_output=True, timeout=10)
        m = Me(['-l' + ROOT + '/build/macros/MISC', '-lT', 'f'], d)
        equal(m.keys(*[DOWN] * (line - 1), '\x1b[23~').save(), 0)
        equal(open(d + '/f', 'rb').read(), want)

for n in 1, 3:
    tags = ''.join('fun%d\tg\t/^fun%d()$/\n' % (i, i) for i in range(n)).encode()
    shows('list of %d functions' % n, 'CTAGS', ['\x14', ENTER], 'fun%d' % (n - 1), {'TAGS': tags})
    shows('last of %d functions' % n, 'CTAGS', ['\x14', ENTER] + [DOWN] * (n - 1) + [ENTER],
          'found it', {'TAGS': tags, 'g': b'x\nfun%d()\nfound it\n' % (n - 1)})

for name, bakdir, file, want in (
        ('to BAKDIR', '/b', 'f.c', '/b/f.BAK'), ('to BAKDIR with a slash', '/b/', 'f.c', '/b/f.BAK'),
        ('from another directory', '/b', 's.d/f.c', '/b/f.BAK'),
        ('of a file without an extension', '/b', 's.d/f', '/b/f.BAK'),
        ('without BAKDIR', None, 'f.c', '/f.BAK')):
    @test('macro sample EXIT, copy ' + name)
    def _(d, bakdir=bakdir, file=file, want=want):
        os.mkdir(d + '/b')
        os.mkdir(d + '/s.d')
        open(d + '/' + file, 'wb').write(A)
        m = Me(['-l' + ROOT + '/build/macros/EXIT', file], d,
               env={'BAKDIR': d + bakdir} if bakdir else {})
        equal(m.keys('X').save(), 0)
        equal(open(d + want, 'rb').read(), b'X' + A[1:])
        equal([n for n in os.listdir(d) if '\\' in n], [])

sample('no pattern leaves the cursor alone', 'SRCHLIST', S, [DOWN, '\x13', ENTER, 'X'],
       S.replace(b'two', b'Xwo', 1))
sample('Esc goes back', 'SRCHLIST', S, [DOWN, '\x13', 'tw\r', ENTER, '\x1b', 'X'],
       S.replace(b'two', b'Xwo', 1))

search_strings('nothing in an empty line', (
    ('', 'x*', 0), ('', '{ab|c*}', 0), ('', 'x+', -1), ('', '?', -1), ('ab', 'x*', 0)))
for name, call, want in (
        ('forward', 'fsubst("x*", "-", 0)', b'-one\n-\n-\n-two\n'),
        ('backward', 'goline(4); rsubst("x+|^$", "-", 0)', b'one\n-\n-\ntwo\n'),
        ('by nothing', 'fsubst("x*", "", 0)', b'one\n\n\ntwo\n'),
        ('by two lines', 'fsubst("x*", "a\\nb", 0)', b'a\nbone\na\nb\na\nb\na\nbtwo\n')):
    macro('replaces nothing in an empty line, ' + name, 't() { %s; }' % call,
          b'one\n\n\ntwo\n', [], want)

for name, before, keys, after in (
        ('changed back', b'\n', [INS, 'a', BS], b'\n'), ('changed', b'\n', [INS, 'a'], b'a\n'),
        ('CR LF', b'\r\n', [INS, 'a', BS], b'\r\n'), ('nothing in it', b'', [INS, 'a', BS], b''),
        ('no line end', b'b', [INS, 'a', BS, DEL], b''), ('written', b'\n', [INS, 'a', BS, WRITE, '\r'], b'\n')):
    edit('file with one empty line, ' + name, before, keys, after)

for name, args, want in (
        ('negative number', '-5', b'-4'), ('number', '12', b'13'), ('two', '3 -4', b'4,-4'),
        ('begins with a digit', '3 12abc', b'4,12abc'), ('only a minus', '3 -', b'4,-'),
        ('a minus and a word', '3 -x', b'4,-x')):
    source = ('g(x, y) { insert(itoa(x + 1)); if (y != 0) { insert(","); insert(y); } }\n')
    macro('domacro with arguments, ' + name, source + 't() { domacro("g %s"); }' % args,
          A, [], want + A)
    macro('Alt-P with arguments, ' + name, source + 't() { }', A,
          [alt('p'), 'g %s\r' % args], want + A)

macro('string for a number of a C function',
      't() { sleep("1"); insert(itoa(isalpha("a") != 0)); insert(itoa(isdigit("a") != 0)); '
      'insert(chr(toupper("b"))); add_hook("0", "h"); delete_hook("0"); insert("."); }\n'
      'h() { nosuch(); }', A, [], b'10B.' + A)

for name, body, want in (
        ('-1', 'goline(3); insert(itoa(setcol(-1))); insert("|");', b'one\ntwo\n1|three\n'),
        ('0', 'goline(3); insert(itoa(setcol(0)));', b'one\ntwo\n1three\n'),
        ('left of the line', 'goline(3); goeol(); setcol(currcol() - 10); insert("|");',
         b'one\ntwo\n|three\n'),
        ('-1 without free space', 'change_option("fs", 0); goline(3); goeol(); '
         'setcol(-1); insert("|");', b'one\ntwo\n|three\n'),
        ('-1 in a line with a tab', 'insert("\\t"); setcol(-1); insert("|");',
         b'|\tone\ntwo\nthree\n'),
        ('-1 and a block', 'setcol(-1); mark(); right(); right(); block_command(\'d\');',
         b'\ntwo\nthree\n'),
        ('-1 and a column block', 'right(); colmark(); down(); setcol(-1); '
         'ungetc(\'d\'); column_command(\'d\');', b'e\no\nthree\n'),
        ('far right', 'insert(itoa(setcol(1100000000)));',
         b'one' + b' ' * 999996 + b'1000000\ntwo\nthree\n')):
    macro('setcol, ' + name, 't() { %s }' % body, b'one\ntwo\nthree\n', [], want)

# The window shows f while the macro works in g, which has no window
OTHER = ('t() { int c, h; c = currbuf(); h = create_buffer("g"); setcurrbuf(h); '
         'insert("1\\n2\\n3"); %s }')
for name, body, want in (
        ('home', 'home(); insert("H"); s = currline(); setcurrbuf(c); insert(s);', b'H1' + A),
        ('bottom', 'gobof(); bottom(); insert("H"); s = currline(); setcurrbuf(c); insert(s);',
         b'H3' + A),
        ('home, then a line deleted', 'setcurrbuf(c); goline(3); setcurrbuf(h); home(); '
         'insert("H"); delline(); s = currline(); n = lastlinenum(); setcurrbuf(c); gobof(); '
         'insert(s); insert(itoa(n));', b'22' + A),
        ('open_window', 'open_window(""); insert("H"); s = currline(); '
         'n = currlinenum(); show_buffer(c); insert(s); insert(itoa(n));', b'H33' + A),
        ('open_vertical', 'open_vertical(""); insert("H"); s = currline(); '
         'n = currlinenum(); show_buffer(c); insert(s); insert(itoa(n));', b'H33' + A)):
    macro('buffer without a window, ' + name,
          'string s; int n;\n' + OTHER % (body + ' delete_buffer(h);'), A, [], want)

for name, body in (
        ('delline', 'setcount(3); gobof(); delline(); setcount(1); '),
        ('deleting a block', 'gobof(); mark(); goeof(); goeol(); block_command(\'d\'); '),
        ('nextscreen', 'for (i = 0; i < 90; i++) insert("x\\n"); gobof(); '
         'nextscreen(); nextscreen(); '),
        ('prevscreen', 'for (i = 0; i < 90; i++) insert("x\\n"); prevscreen(); '),
        ('cut and paste', 'gobof(); setcount(3); cut(); setcount(1); paste(); '),
        ('a new last line', 'insert("\\nx"); ')):
    for then, code, want in (
            ('home', 'home(); insert("Z");', b'Z' + A),
            ('bottom', 'bottom(); insert("Z");', A.replace(b'five', b'Zfive')),
            ('open_window', 'open_window(""); insert("Z"); remove_window(get_window_id());',
             b'Z' + A),
            ('delete_buffer', 'delete_buffer(h); h = 0; home(); insert("Z");', b'Z' + A)):
        macro('window of another buffer, %s, %s' % (name, then), 'int i;\n' + OTHER %
              ('%s setcurrbuf(c); %s if (h) delete_buffer(h);' % (body, code)), A, [], want)


for name, body, want in (
        ('a bookmark set later', 'goline(4); save_position(); goline(2); bookmark("a"); '
         'restore_position(); insert("4"); goline("a"); insert("2");',
         b'one\n2two\nthree\n4four\nfive\n'),
        ('all bookmarks set', 'for (i = 0; i < 26; i++) { goline(i % 5 + 1); '
         'bookmark(chr(\'a\' + i)); } goline(4); save_position(); goline(1); '
         'restore_position(); insert("4"); goline("z"); insert("z");',
         b'zone\ntwo\nthree\n4four\nfive\n'),
        ('nested, with a line deleted', 'goline(2); save_position(); goline(4); '
         'save_position(); goline(2); delline(); save_position(); goline(1); '
         'restore_position(); insert("3"); restore_position(); insert("4"); '
         'restore_position(); insert("x");', b'one\n3three\n4xfour\nfive\n'),
        ('a line deleted and back', 'goline(4); save_position(); delline(); goline(1); '
         'command(136); goline(1); restore_position(); insert("4");',
         b'one\ntwo\nthree\n4four\nfive\n')):
    macro('save_position, ' + name, 'int i;\nt() { %s }' % body, A, [], want)
macro('save_position is not a bookmark',
      't() { goline(4); save_position(); goline(1); goline("a"); insert("1"); }',
      A, [], b'1' + A)

def sample_files(name, macros, text, keys, files, want):
    """As sample(), with other files, of which some are compared at the end"""
    @test('macro sample %s, %s' % (macros, name))
    def _(d):
        for n, s in dict(files, f=text).items():
            open(d + '/' + n, 'wb').write(s)
        m = Me(['-l' + ROOT + '/build/macros/' + macros, 'f'], d)
        equal(m.keys(*keys).save(), 0)
        equal({n: open(d + '/' + n, 'rb').read() for n in want}, want)


ABV = {'l.ABV': b'fo the foo\nba a bar\nzz last\n'}
for name, macros, text, keys, want in (
        ('keeps the blank', 'ABBREV', b'\n', ['l\r', '\r', INS, 'fo', ' ', 'ba', ' ', 'q', ' '],
         {'f': b'the foo a bar q \n'}),
        ('no file', 'ABBREV', b'two words here\n', ['\r', INS, 'two', ' '],
         {'f': b'two two words here\n'}),
        ('Alt-I without a file', 'ABBREV', b'q\n', ['\r', alt('i'), '\r', INS, 'x'],
         {'f': b'xq\n'}),
        ('Alt-I asks for the file', 'ABBREV', b'q\n',
         ['\r', alt('i'), 'n\r', '\r', 'ab\r', 'xyz\r', INS, 'ab', ' ', alt('p'), 'write_abbrev\r'],
         {'f': b'xyz q\n', 'n.ABV': b'ab xyz\n'}),
        ('writes nothing without a file', 'ABBREV', b'q\n',
         ['\r', INS, 'x', alt('p'), 'write_abbrev\r', '\r'], {'f': b'xq\n'}),
        ('keeps the blank', 'ABBREV2', b'fo word\n',
         [alt('a'), 'l\r', '\r', RIGHT, RIGHT, alt('e'), INS, '!'], {'f': b'the foo! word\n'}),
        ('nothing before the cursor', 'ABBREV2', b'zz\nfo\n',
         [alt('a'), 'l\r', '\r', DOWN, alt('e'), INS, '!'], {'f': b'zz\n!fo\n'}),
        ('deletes the first', 'ABBREV2', b'q\n',
         [alt('a'), 'l\r', '\r', alt('p'), 'delete_abbrev\r', 'fo\r', '\r',
          alt('p'), 'write_abbrev\r', 'y', INS, 'X'],
         {'f': b'Xq\n', 'l.ABV': b'ba a bar\nzz last\n'}),
        ('does not write', 'ABBREV2', b'q\n',
         [alt('a'), 'l\r', '\r', alt('p'), 'write_abbrev\r', 'n', INS, 'X'],
         dict(ABV, f=b'Xq\n'))):
    sample_files(name, macros, text, keys, ABV, want)

for color in '', ' COLOR 7':
    MNU = {'menubar.mnu': ('a comment\nMENUBAR main%s\n{\n  File\n  MENU\n  {\n    Top ->gobof\n'
                           '    Last ->goeof\n  }\n  Bottom ->goeof\n  Help\n  MENU\n  {\n'
                           '    Line ->insline\n  }\n  Plain\n}\n' % color).encode()}
    for name, keys, want in (
            ('Enter on an item without a submenu', [RIGHT, ENTER], b'one\ntwoX\n'),
            ('Esc on an item without a submenu', [RIGHT, '\x1b'], b'Xone\ntwo\n'),
            ('an item without a function', [RIGHT, RIGHT, RIGHT, ENTER], b'Xone\ntwo\n'),
            ('an item of a submenu', [DOWN, ENTER], b'one\ntwoX\n'),
            ('used twice', [RIGHT, ENTER, '\x02', ENTER], b'Xone\ntwo\n')):
        sample_files(name + color, 'MENUBAR', b'one\ntwo\n', ['\x02'] + keys + [INS, 'X'],
                     MNU, dict(MNU, f=want))

for name, args in ('-uc', ['-uc110000000']), ('-ul', ['-ul2147483647']):
    edit('a very large %s' % name, A, [DELLINE, UNDO, INS, 'X'], b'X' + A, args=args)
macro('change_option with a very large uc',
      't() { int b; change_option("uc", 110000000); b = create_buffer("g"); insert("1"); '
      'delete_buffer(b); insert("2"); }', A, [], b'12' + A)

macro('comments behind a define',
      '#define X 5 /* abc\nmore */\n#define Y /* a */ 6 /* b\n c */ + 1\n'
      '#define S "/* no */" /* yes */\n#define T "\\"/*" /* it\'s */\n#define Q \'"\' /* q\n */\n'
      '#define D 8/2\n#define N /* nothing\n */\n'
      't() { N insert(itoa(X)); insert(itoa(Y)); insert(S); insert(T); insert(chr(Q)); '
      'insert(itoa(D)); }', A, [], b'57/* no */"/*"4' + A)
compiler('line numbers behind a comment in a define', '#define X 5 /* a\nb */\nt()\n{\n  X = ;\n}\n',
         'T(5) : syntax error ', 1)
compiler('unfinished comment in a define', '#define X 5 /* a\nt() { }\n',
         'the comment which starts in T(1) has no end', 1)

# A line end in the new text splits the line. The numbers of lines and the
# undo must agree with that.
NL = b'one\ntoo\n\tx o\nfour'
for name, pre, call, want, line, last in (
        ('all', 'gobof();', 'fsubst("o", "a\\nb", 0)',
         b'|a\nbne\nta\nba\nb\n\tx a\nb\nfa\nbur\n', 1, 9),
        ('backwards', 'goeof();', 'rsubst("o", "a\\nb", 0)',
         b'a\nbne\nta\nba\nb\n\tx a\nb\nfa\nb|ur\n', 9, 9),
        ('backwards from the middle', 'goline(2);  goeol();', 'rsubst("o", "a\\nb", 0)',
         b'a\nbne\nta\n|ba\nb\n\tx o\nfour\n', 4, 7),
        ('from the second line', 'goline(2);', 'fsubst("o", "\\n", 0)',
         b'one\n|t\n\n\n\tx \n\nf\nur\n', 2, 8),
        ('the starts', 'gobof();', 'fsubst("^", "-\\n", 0)',
         b'|-\none\n-\ntoo\n-\n\tx o\n-\nfour\n', 1, 8),
        ('the ends', 'gobof();', 'fsubst("$", "\\n-", 0)',
         b'|one\n-\ntoo\n-\n\tx o\n-\nfour\n-\n', 1, 8),
        ('with a tab', 'gobof();', 'fsubst("x o", "a\\n\\tb\\n\\tc", 0)',
         b'|one\ntoo\n\ta\n\tb\n\tc\nfour\n', 1, 6)):
    src = ('t() { string s; %s %s; s = sprintf("%%d %%d", currlinenum(), lastlinenum()); '
           'insert("|"); goeof(); goeol(); insert(s); }' % (pre, call))
    macro('replaces by line ends, ' + name, src, NL + b'\n', [],
          want[:-1] + b'%d %d\n' % (line, last))
    macro('replaces by line ends, %s, undo' % name, 't() { %s %s; }' % (pre, call),
          NL + b'\n', [UNDO] * 20 + [INS, CTRL_PGUP, HOME, 'Q'], b'Q' + NL + b'\n')
macro('replaces by line ends in a buffer without a window',
      'string s; int n;\n' + OTHER % 'gobof(); fsubst("2", "a\\\\nb", 0); goeof(); '
      's = currline(); n = lastlinenum(); setcurrbuf(c); insert(s); insert(itoa(n)); '
      'delete_buffer(h);', A, [], b'34' + A)
for name, answers, want in (
        ('yes', 'yyyyy', b'a\nbne\nta\nba\nb\n\tx a\nb\nfa\nbur\n'),
        ('no', 'nynyn', b'one\nta\nbo\n\tx a\nb\nfour\n'),
        ('quit', 'yyq', b'a\nbne\nta\nbo\n\tx o\nfour\n'),
        ('global', 'yg', b'a\nbne\nta\nba\nb\n\tx a\nb\nfa\nbur\n')):
    edit('replaces by line ends if asked, ' + name, NL + b'\n',
         [SUBST, 'o\r', 'a\\n', 'b\r', 'y'] + list(answers), want)
    edit('replaces by line ends if asked, %s, undo' % name, NL + b'\n',
         [SUBST, 'o\r', 'a\\n', 'b\r', 'y'] + list(answers) + [UNDO, INS, CTRL_PGUP, HOME, 'Q'],
         b'Q' + NL + b'\n')

# A buffer without a window has a column of its own, which is 1 at first
for name, file in ('an old file', 'T'), ('a new file', 'g'):
    macro('column of a buffer without a window, ' + name,
          'string s; int b, c, i, j;\n'
          't() { c = currbuf(); setcol(4); b = create_buffer("%s"); setcurrbuf(b); i = currcol(); '
          'insert("HEAD\\n"); up(); s = currline(); setcol(3); setcurrbuf(c); j = currcol(); '
          'insert("|"); setcurrbuf(b); i = i * 10 + currcol(); setcurrbuf(c); delete_buffer(b); '
          'gobof(); insert(s); insert(itoa(i)); insert(itoa(j)); }' % file,
          A, [], b'HEAD134one|\n' + A[4:])


@test('ADDHEAD of the manual with the cursor in column 4')
def _(d):
    src = open(ROOT + '/DOC/manual.tex').read().split('%!macro ADDHEAD\n')[1]
    open(d + '/T', 'w').write(src.split('\\begin{code}\n')[1].split('\\end{code}')[0])
    open(d + '/f', 'wb').write(A)
    open(d + '/a.c', 'wb').write(b'int main;\n')
    subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                   capture_output=True, timeout=10)
    m = Me(['-lT', 'f'], d).keys(RIGHT, RIGHT, RIGHT, alt('j'), '*.c\r', '/* head */\r', ' ')
    equal(m.keys(EXIT).end(), 0)
    equal(open(d + '/a.c', 'rb').read(), b'/* head */\nint main;\n')
    equal(open(d + '/f', 'rb').read(), A)


# A macro may put the current line above or below the window, which is only
# corrected when the window is drawn again
L60 = b''.join(b'%d\n' % i for i in range(1, 61))
AT = 'insert(sprintf("<%d>", currlinenum())); '
for name, body, text, keys, want in (
        ('insline and home', 'insline(); home(); ' + AT, A, [], b'<1>\n' + A),
        ('insline and home further down', 'goline(40); home(); n = currlinenum(); insline(); home(); '
         'if (currlinenum() == n) ' + AT + 'delline(); ', L60, [], L60),
        ('insline, home and nextscreen', 'insline(); home(); nextscreen(); ' + AT, A, [],
         b'\none\ntwo\nthree\nfour\n<6>five\n'),
        ('insline, home and goline', 'insline(); home(); goline("+1"); ' + AT, A, [],
         b'\n<2>' + A),
        ('insline, home, delline and undo', 'insline(); home(); delline(); ', A,
         [UNDO, INS, 'X'], b'X\n' + A),
        ('many lines and bottom', 'bottom(); n = currlinenum(); insert("a\\nb\\nc\\n"); '
         'bottom(); if (currlinenum() == n + 3) { gobof(); insert("Q"); }', L60, [],
         b'Q' + L60.replace(b'\n29\n', b'\na\nb\nc\n29\n'))):
    macro('home and bottom, ' + name, 'int n;\nt() { %s}' % body, text, keys, want)


# What can match nothing must not hide the matches behind it
for pat, text, new, want in (
        ('x*', 'abxxcxx', 'L', 'LabLcL'), ('x*', 'abxxcxx', 'LONG', 'LONGabLONGcLONG'),
        ('b*', 'aaabaaab', '12345', '12345aaa12345aaa12345'),
        ('{ab}*', 'cabcabab', '<&>', '<>c<ab>c<abab>'), ('x*', 'xxabxx', 'LONG', 'LONGabLONG'),
        ('x*', 'xxabxx', 'a\\\\nb', 'a\nbaba\nb')):
    macro('fsubst of what can match nothing, %s in %s by %d' % (pat, text, len(new)),
          't() { fsubst("%s", "%s", 0); }' % (pat, new), text.encode() + b'\n', [],
          want.encode() + b'\n')
for answers, want in (('yyy', b'LONGabLONGcLONG\n'), ('nnyy', b'abLONGcLONG\n'), ('yg', b'LONGabLONGcLONG\n'),
                      ('ynny', b'LONGabxxcLONG\n')):
    edit('replaces what can match nothing if asked, ' + answers, b'abxxcxx\n',
         [SUBST, 'x*\r', 'LONG\r', 'y'] + list(answers), want)


# init() runs before there is a window
def init_macro(name, body, keys=('X',), want=b'X' + A[1:], message='', args=['-lT', 'f']):
    def f(d):
        open(d + '/f', 'wb').write(A)
        open(d + '/T', 'w').write('int b, n;\ng() { n = 7; }\ninit() { %s }\n' % body)
        subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=10)
        m = Me(args, d)
        equal(message in m.text(), True)
        equal(m.keys(*keys).save(), 0)
        equal(open(d + '/f', 'rb').read(), want)
    TESTS.append(('init without a window, ' + name, f))


NEEDS = 'The macro needs a file'
init_macro('domacro of a loaded function', 'domacro("g"); if (n == 7) assign_key("delline", "F11");',
           ['\x1b[23~', 'X'], b'Xwo\n' + A[8:])
init_macro('the file is current already', 'setcurrbuf(create_buffer("f"));')
init_macro('another buffer is current', 'setcurrbuf(create_buffer("g"));')
init_macro('no file is named', 'setcurrbuf(create_buffer("g"));', ['f\r', 'X'], args=['-lT'])
init_macro('a buffer is deleted', 'b = create_buffer("g"); setcurrbuf(b); delete_buffer(b);')
init_macro('a buffer is read', 'setcurrbuf(create_buffer("f")); goline(2); down(); right(); up(); '
           'gobol(); goeol(); left(); if (currline() == "two" && currcol() == 3 && fsearch("iv") == 2 '
           '&& currlinenum() == 5 && rsearch("ne") == 2 && !is_eof()) assign_key("delline", "F11");',
           ['\x1b[23~', 'X'], b'Xwo\n' + A[8:])
init_macro('down without a buffer', 'down();', [' ', 'X'], message=NEEDS)
init_macro('show_buffer', 'show_buffer(create_buffer("f")); goline(2); delline();', ['X'],
           b'one\nXhree\n' + A[14:])
for cmd in ('delline()', 'home()', 'bottom()', 'nextscreen()', 'copy(); paste()', 'backspace()',
            'mark()', 'undo()', 'insert("a\\nb")', 'open_window("")', 'close_window()',
            'nextwindow()', 'bookmark("a")'):
    for file in 'f', 'g':
        init_macro('%s in %s' % (cmd, file), 'setcurrbuf(create_buffer("%s")); %s;' % (file, cmd),
                   [' ', 'X'], message=NEEDS)
for cmd in 'home', 'delline', 'nextwindow', 'show_binding':
    init_macro('-l' + cmd, '', [' ', 'X'], message=NEEDS, args=['-l' + cmd, 'f'])


# The idle hook must not change the text while a replacement waits for an answer
for name, hook in ('deletes a line', 'delline();'), ('deletes the buffer', 'delete_buffer(currbuf());'):
    macro('idle hook during the question of fsubst, ' + name,
          'int n, on;\nt() { create_buffer("g"); n = 0; add_hook(31, "h"); fsubst("e", "E", 1); '
          'delete_hook(31); }\nh() { if (n++ == 1) { %s } }' % hook,
          A, ['y', 'y', 'n', 'q'], b'onE\ntwo\nthrEe\nfour\nfive\n')
macro('idle hook after the question of fsubst',
      'int n;\nt() { add_hook(31, "h"); fsubst("e", "E", 1); }\n'
      'h() { if (n++ == 0) insert("H"); }', A, ['y', 'q'], b'onE\ntwo\nthrHee\nfour\nfive\n')


# prevword must use the delimiters which the macro has set
for name, body, text, want in (
        ('a letter', 'set_word_delimiter("n", 1); setcol(3);', b'one', b'|one'),
        ('a digit', 'set_word_delimiter("5", 1); goeol();', b'a5b55c', b'|a5|b55|c'),
        ('_ in a word', 'set_word_delimiter("_", 0); goeol();', b'a_b c__d _e', b'|a_b |c__d |_e'),
        ('as always', 'goeol();', b'a_b  c, d', b'|a_|b  |c, |d')):
    macro('prevword, ' + name, 'int n;\nt() { %s n = 0; while (prevword() && n++ < 20) '
          '{ insert("|"); left(); } reset_word_delimiter(); }' % body, text + b'\n', [], want + b'\n')


# The option "in" stays as a macro has set it; command(210) is only for the macro
for name, src, keys, want in (
        ('change_option', 't() { change_option("in", 1); }', 'X', b'Xone'),
        ('options', 't() { options("in 1", ""); }', 'X', b'Xone'),
        ('command(210)', 't() { command(210); }', 'X', b'Xne'),
        ('off again', 't() { change_option("in", 1); change_option("in", 0); }', 'X', b'Xne'),
        ('in a called macro', 't() { g(); }\ng() { change_option("in", 1); }', 'X', b'Xone'),
        ('before a called macro', 't() { change_option("in", 1); g(); }\ng() { command(210); }', 'X', b'Xone'),
        ('command(210) in a called macro', 't() { g(); fast_insert("Q"); }\ng() { command(210); }', 'X', b'QXe'),
        ('then command(210)', 't() { change_option("in", 1); command(210); }', 'X', b'Xone'),
        ('command(210) then a called macro', 't() { command(210); g(); fast_insert("Q"); }\ng() { }', 'X', b'QXne'),
        ('then an error', 't() { change_option("in", 1); g(1 / 0); }\ng(n) int n; { }', ' X', b'Xone')):
    macro('option in, ' + name, src, A, list(keys), want + A[3:])
init_macro('option in', 'change_option("in", 1);', ['X'], b'X' + A)


# The names of a struct and its member share a buffer of 1024 characters
for a, b, ok in (600, 600, 0), (1023, 1, 0), (1022, 1, 0), (1021, 2, 0), (1021, 1, 1), (511, 511, 1), (1, 1021, 1):
    source = 'struct %s {\n  int %s;\n};\nt()\n{\n  %s.%s = 1;\n}\n' % (('s' * a, 'm' * b) * 2)
    if ok:
        compiler('struct and member name, %d and %d' % (a, b), source, 'The compiled macro is in file T.exm', 0)
    else:
        compiler('struct and member name, %d and %d' % (a, b), source, 'T(6) : the name is too long', 1)
compiler('name of 1024 characters', 't()\n{\n  int %s;\n}\n' % ('k' * 1024), 'T(3) : the name is too long', 1)


# What is replaced by nothing must not hide the match directly behind it, but
# '^' is only the beginning which the line had before. n is the number of undos:
# deletions at the same place share one.
for call, text, want, n in (
        ('fsubst("x", "", 0)', 'xxabxx', 'ab', 2), ('fsubst("x", "", 0)', 'xxx\nq', '\nq', 1),
        ('fsubst("ab", "", 0)', 'aabbabab', 'ab', 2), ('fsubst("^x", "", 0)', 'xxx', 'xx', 1),
        ('fsubst("^x|a", "", 0)', 'xaxa', 'x', 2), ('fsubst("x$", "", 0)', 'xxx', 'xx', 1),
        ('rsubst("x", "", 0)', 'xxabxx', 'ab', 4)):
    go = 'goeol(); ' if call[0] == 'r' else ''
    macro('deletes %s in %s' % (call, text), 't() { %s%s; }' % (go, call),
          text.encode() + b'\n', [], want.encode() + b'\n')
    macro('deletes %s in %s, undo' % (call, text), 't() { %s%s; }' % (go, call),
          text.encode() + b'\n', [UNDO] * n + [INS, HOME, 'Q'], b'Q' + text.encode() + b'\n')
for pat, answers, want in (('x', 'yyyy', b'ab\n'), ('x', 'ynyn', b'xabx\n'), ('^x', 'y', b'xabxx\n'), ('x', 'yg', b'ab\n')):
    edit('deletes %s if asked, %s' % (pat, answers), b'xxabxx\n',
         [SUBST, pat + '\r', '\r', 'y'] + list(answers), want)


# 2147483648 is only a number with a minus of its own
for expr in 'l - 2147483648', 'a[1] - 2147483648', '(l) - 2147483648', '5 - 2147483648', 'l++ - 2147483648':
    compiler('subtracts 2147483648, ' + expr, 'long l;\nint a[2];\nt()\n{\n  l = %s;\n}\n' % expr,
             'T(5) : the number 2147483648 is too large', 1)
macro('-2147483648 in expressions',
      'long l;\ng(n) int n; { return n; }\nt() { l = 5; if (l > -2147483648 && l * -2147483648 < 0) insert("a"); '
      'l = l - -2147483648; insert(sprintf("%ld ", l)); insert(itoa(g(-2147483648))); '
      'switch (l) { case 1: return -2147483648; } }', A, [], b'a2147483653 -2147483648' + A)
for name, code in ('no quote', "'a ;"), ('nothing', "'' ;"), ('two', "'ab';"), ('line end', "'a\n;"):
    compiler('character constant, ' + name, 't()\n{\n  int c; c = %s\n}\n' % code,
             "T(3) : missing ' behind a character", 1)
macro('character constants', "t() { insert(sprintf(\"%d %d %d %d %d\", 'a', ''', '\\'', '\\0', '\\065')); }", A, [],
      b'97 39 39 0 65' + A)
for text in 'a\\0b', '\\000 ', '\\0\\0':
    compiler('null character in a string, ' + text, 't()\n{\n  insert("%s");\n}\n' % text,
             'T(3) : there is text behind a \\0 in the string', 1)
macro('codes in a string', 't() { insert("\\065\\0066\\\\0"); insert("c\\0"); }', A, [], b'AB\\0c' + A)


for d in 'endif', 'else', 'ifdef X', 'pragma', 'Define A 1':
    compiler('unknown directive, ' + d, '\n#%s\nt()\n{\n}\n' % d,
             'T(2) : unknown directive #' + d.split()[0], 1)


for name, call in ('a function', '" g 5"'), ('tabs', '"\\t \\tg 5"'), ('a command', '"  goline 3"'), ('nothing', '"  "'):
    macro('domacro with blanks in front, ' + name,
          't() { domacro(%s); insert("|"); }\ng(n) int n; { insert(itoa(n)); }' % call, A, [],
          {'a command': b'one\ntwo\n|three\nfour\nfive\n', 'nothing': b'|' + A}.get(name, b'5|' + A))


# A hook may set the repeat count while a character is inserted
for name, hook in ('setcount(1)', 'setcount(1);'), ('setcount(7)', 'setcount(7);'), ('delword', 'setcount(0); delword();'):
    for keys, want in (['X'], b'X'), (['\x1b', '3', 'X', 'Y'], b'XXXY'):
        macro('hook for event 0 with %s, %d keys' % (name, len(keys)),
              'h() { %s }\nt() { add_hook(0, "h"); }' % hook, A, [INS] + keys, want + A)


# Ctrl-\ at the question of a replacement; later searches must have no limit
macro('interrupted rsubst, then a search',
      'int n;\nt() { if (n++ == 0) { bottom(); goeol(); rsubst("n+", "N", 1); } '
      'else { goline(1); gobol(); insert(itoa(fsearch("z+"))); } }',
      b'abcdefghijklmnopqrstuvwxyzz\nabn cdn\n', ['y', '\x1c', 'y', '\x1b[23~'],
      b'abcdefghijklmnopqrstuvwxy26zz\nabn cdN\n')


# A long which held a string or an address is a long again with the next number
for name, src, want in (
        ('a string', 't() { long l; l = "5"; l = 3; l = l * 2000000000; insert(sprintf("%ld", l)); }', b'6000000000'),
        ('an address', 'int i;\nt() { long l; l = &i; l = 3; l = l * 2000000000; insert(sprintf("%ld", l)); }', b'6000000000'),
        ('a string, unsigned', 't() { unsigned long l; l = "5"; l = 3; l = l * 2000000000; insert(sprintf("%ld", l)); }',
         b'6000000000'),
        ('a string, parameter', 't() { g(1000000000); g("a"); g(1000000000); }\n'
         'g(x) long x; { if (x == "a") return; insert(sprintf("%ld ", x * 3)); }', b'3000000000 3000000000 '),
        ('a string, but it is an int', 't() { int i; i = "5"; i = 3; i = i * 2000000000; insert(sprintf("%d", i)); }',
         b'1705032704')):
    macro('long which held ' + name, src, A, [], want + A)


# Only the option "ta" replaces the tab stops of set_tabs
for name, opts, col in ('ai', '"ai 1"', b'6'), ('ta', '"ta 4"', b'6'), ('TA', '"TA 3"', b'5'), ('ta and ai', '"ta 3", "ai 1"', b'5'):
    macro('options keeps the tab stops, ' + name,
          't() { set_tabs("5 9"); options(%s, ""); insert("\\tx"); insert(currcol()); }' % opts,
          b'\n', [WRITE, 'g\r'], b'\tx' + col + b'\n')
edit('options menu keeps the tab stops', b'\n', [INS, alt('t'), 'y', '5 9\r', alt('o'), 'rt 0\r', '\r', '\t', 'x'], b'    x\n')


# A position stays on the stack while another buffer is current
macro('restore_position in another buffer',
      'int c;\nt() { goline(3); save_position(); c = currbuf(); setcurrbuf(create_buffer("g")); restore_position(); '
      'setcurrbuf(c); goline(1); restore_position(); insert("|"); goline(1); restore_position(); insert("^"); }',
      A, [], b'^one\ntwo\n|three\nfour\nfive\n')
macro('clear_positions in another buffer',
      'int c;\nt() { goline(3); save_position(); c = currbuf(); setcurrbuf(create_buffer("g")); clear_positions(); '
      'setcurrbuf(c); goline(1); restore_position(); insert("|"); }', A, [], b'|' + A)
macro('restore_position after its buffer was deleted',
      'int b, c;\nt() { goline(3); save_position(); c = currbuf(); setcurrbuf(b = create_buffer("g")); save_position(); '
      'setcurrbuf(c); delete_buffer(b); goline(1); restore_position(); restore_position(); insert("|"); }',
      A, [], b'one\ntwo\n|three\nfour\nfive\n')


for n, want in ('3000000000', b'3000000000'), ('-3000000000', b'-3000000000'), ('2147483647', b'2147483647'), \
               ('-2147483648', b'-2147483648'), ('2147483648', b'2147483648'):
    macro('domacro with the number ' + n,
          'g(x) long x; { insert(sprintf("%%ld", x)); }\nt() { domacro("g %s"); }' % n, A, [], want + A)


for typ in 'int', 'long', 'string':
    macro('address in an array, ' + typ, 'int x;\nt() { %s p[2]; insert("a"); p[1] = &x; insert("b"); }' % typ,
          A, [' '], b'a' + A, "An array can't hold an address")
macro('address in a variable', 'int x;\nt() { int p; p = &x; insert(p == &x); }', A, [], b'1' + A)


macro('ltrim', 't() { insert(ltrim("  a b ")); insert(ltrim(" \\t")); insert(ltrim("c")); '
      'insert(ltrim(strcat(repstr(" ", 300), "0123456789"))); }', A, [], b'a b c0123456789' + A)


OK = 'The compiled macro is in file T.exm'
for name, line in (
        ('comment directly behind', '#include "x.h"/* text */'), ('comment', '#include "x.h" /* text */'),
        ('<> and a comment', '#include <x.h>/* text */'), ('nothing between', '#include"x.h"'),
        ('comment before', '#include /* text */ "x.h"'), ('no quotes', '#include x.h'),
        ('no quotes and a comment', '#include x.h /* text */'),
        ('blank in the name', '#include "x y.h"'), ('blank in the name, <>', '#include <x y.h>'),
        ('> in the name', '#include "x>y.h"')):
    files = {n: 'int n;\n' for n in ('x.h', 'x y.h', 'x>y.h')}
    compiler('include, ' + name, line + '\nt()\n{\n  n = 1;\n}\n', OK, 0, files)
    compiler('include, %s, line number' % name, line + '\nt()\n{\n  goto 1;\n}\n'.replace('1', '+'),
             'T(4) : goto needs the name of a label', 1, files)
    compiler('include, %s, line number in the file' % name, line + '\nt() { }\n',
             '%s(2) : unknown directive #x' % ('x>y.h' if '>y' in line else 'x y.h' if 'x y' in line else 'x.h'),
             1, {n: 'int n;\n#x\n' for n in files})
compiler('include, the line goes on', '#include "x.h" int m;\nt() { n = m; goto +; }\n',
         'T(2) : goto needs the name of a label', 1, {'x.h': 'int n;'})
compiler('include, no closing quote', '\n#include "x.h\n', 'T(2) : the name behind #include has no closing quote', 1)
for line in '#include', '#include ""', '#include <>', '#include /* a */':
    compiler('include without a name, ' + line, '\n%s\n"x.h"\n' % line, 'T(2) : there is no name behind #include', 1)


for line in '#define', '#define   ', '#define /* a */', '#define + 5', '#define "a" 5':
    compiler('define without a name, ' + line, '\n%s\nFOO 5\n' % line, 'T(2) : there is no name behind #define', 1)
macro('define with a comment before the name', '#define /* a */ FOO 5\n#define/**/BAR 6\nt() { insert(itoa(FOO + BAR)); }',
      A, [], b'11' + A)


for name, source in (
        ('call', 't()\n{\n  g(,1); }\n'), ('built-in function', 't()\n{\n  setcol(,1); }\n'),
        ('command', 't()\n{\n  fsubst(, "a", 0); }\n'), ('call in a call', 't()\n{\n  g(1, g(,1)); }\n'),
        ('parameter', '\n\ng(,a) { }\n')):
    compiler('nothing before a comma, ' + name, source, 'T(3) : there is nothing in front of the first comma', 1)
macro('calls with and without arguments',
      'int n;\nz() { return 4; }\ng(a, b) { return a * 10 + b; }\nt() { insert(itoa(g(z(), g(z(), z())))); }', A, [], b'84' + A)


# The manual says which commands set the repeat count back to 1
for cmd, n in ('command(210);', 1), ('delword();', 1), ('play_macro();', 1), ('right(); left(); fsearch("zz");', 2):
    keys = [CAPTURE, RIGHT, CAPTURE, ' ', '\x1b[23~']
    macro('repeat count after ' + cmd, 'int n;\nt() { if (n++ == 0) return; setcount(2); %s gobof(); gobol(); delline(); }' % cmd,
          b'a b\n1\n2\n3\n4\n', keys, b'a b\n1\n2\n3\n4\n'[2 + 2 * n:])


# Ctrl-\ at the question after a replacement which has a line end in it
for name, start, call, text, want in (
        ('fsubst', '', 'fsubst("e", "a\\nb", 1);', b'xexex\nq\n', b'3 2 xa\nbxex\nq\n'),
        ('fsubst, two line ends', '', 'fsubst("e", "\\n\\n", 1);', b'xexex\nq\n', b'4 3 x\n\nxex\nq\n'),
        ('fsubst, last line', 'goline(2);', 'fsubst("e", "a\\nb", 1);', b'q\nxexex\n', b'3 3 q\nxa\nbxex\n'),
        ('rsubst', 'bottom(); goeol();', 'rsubst("e", "a\\nb", 1);', b'q\nxexex\n', b'3 2 q\nxexa\nbx\n')):
    src = ('int n;\nt() { if (n++ == 0) { %s %s } else { int c; c = currlinenum(); gobof(); gobol(); '
           'insert(sprintf("%%d %%d ", lastlinenum(), c)); } }' % (start, call)).replace('int c; ', '').replace('int n;', 'int n, c;')
    macro('interrupted, line end put in by ' + name, src, text, ['y', '\x1c', 'y', '\x1b[23~'], want)
    macro('interrupted, line end put in by %s, undo' % name, 't() { %s %s }' % (start, call), text,
          ['y', '\x1c', 'y', UNDO, UNDO, alt('g'), '1\r', INS, 'Q'], b'Q' + text)
macro('interrupted, line end put in, with a hook',
      'h() { gobof(); delline(); }\nt() { add_hook(3, "h"); fsubst("e", "a\\nb", 1); }', b'xexex\nq\n',
      ['y', '\x1c', 'y'], b'bxex\nq\n')


# A '*' behind a group or a short name is for all of it
search_strings('repeated group which is remembered', (
    ('xxc', '\\(ab\\)*c', 2), ('xababc', '\\(ab\\)*c', 1), ('xababc', '\\(ab\\)+c', 1), ('xc', '\\(ab\\)+c', -1),
    ('xaabaabc', '\\(\\(a\\)*b\\)*c', 1),
    ('xababab', 'x\\(ab\\)*\\1$', 0), ('ababa', '\\(ab\\)+b', -1),
    ('xy', 'x:l*y', 0), ('xfoobary', 'x:l*y', 0), ('x12y', 'x:i*y', 0), ('xfoo1y', 'x{:c:d}*:l+y', 0)))
macro('replacing a repeated group which is remembered',
      't() { fsubst("^\\\\(  \\\\)*-", "[\\\\1]", 0); }', b'-a\n  -b\n    -c\n', [], b'[]a\n[  ]b\n[  ]c\n')


# A repeat count on a key with a recording is for all of it
for name, keys, n, text, want in (
        ('moving down', ['X', HOME, DOWN], '3', A, b'Xne\nXwo\nXhree\nXour\nfive\n'),
        ('deleting', [DELLINE, DOWN], '2', b'1\n2\n3\n4\n5\n6\n7\n8\n', b'2\n4\n6\n7\n8\n'),
        ('with a count in it', ['\x1b', '2x'], '3', A, b'x' * 8 + b'\ntwo\nthree\nfour\nfive\n'),
        ('0', ['X', HOME, DOWN], '0', A, b'Xne\n' + A[4:])):
    edit('count on a recorded key, ' + name, text,
         [CAPTURE, *keys, CAPTURE, ' ', '\x1b[1;2S', '\x14', '\x1b', '\x1b', n + '\x14'], want)


# File names and path names
for pat, text, want in (
        (':p', b'see /usr/bin/foo, a.c and ../x/y.h:3\n', b'<see> </usr/bin/foo>, <a.c> <and> <../x/y.h>:<3>\n'),
        (':p', b'a//b/ /\n', b'<a//b>/ /\n'),
        ('x{:p|:i} ', b'x/a/b y\n', b'<x/a/b >y\n'),
        (':f', b'see file a.c\tnow\n', b'<see> <file> <a.c>\t<now>\n')):
    macro('pattern, file names, %s in %r' % (pat, text), 't() { fsubst("%s", "<&>", 0); }' % pat, text, [], want)


# '{' begins a group if there is a '}' for it, whether case is ignored or not
for pat, text, col in (
        ('{foo}', b'a {foo} foo\n', 4), ('foo {', b'a foo {\n', 3), ('if (x) {', b'  if (x) {\n', 3),
        ('{ {b}c', b'bc { bc\n', 4), ('{a|b', b'x b\n', 3), ('{a{}b}c', b'ab a{}bc\n', 4), ('f() {}', b'f() f() {}\n', 5),
        ('\\{b}', b'a b {b}\n', 5), ('{[}]b}c', b'bc }bc\n', 4), ('{', b'a}{\n', 3), ('x{+', b'x x{{\n', 3)):
    for case in 0, 1:
        macro('pattern, braces, %s, ignore_case(%d)' % (pat, case),
              't() { int n; ignore_case(%d); n = fsearch("%s"); insert(sprintf("%%d %%d ", n, search_string("%s", "%s"))); }'
              % (case, pat.replace('\\', '\\\\'), text.decode()[:-1], pat.replace('\\', '\\\\')),
              text, [], text[:col-1] + b'%d %d ' % (col, col-1) + text[col-1:])


macro('an address is true',
      """int x, p;
f(q) int q; { if (q) insert("a"); }
t() { x = 0; p = &x; if (p) insert("b"); else insert("BAD"); insert(itoa(!p)); insert(itoa(p && 1)); insert(itoa(0 || p));
  while (p) { insert("d"); p = 0; } if (p) insert("BAD"); f(&x); }""", A, [], b'b011da' + A)


# Backwards a match at the cursor counts, whether it is plain text or a pattern
for pat in 'three', 'thre[e]':
    for line, col, want in ((3, 1, '1 3 1'), (3, 3, '1 3 1'), (3, 6, '1 3 1'), (3, 60, '1 3 1'), (4, 1, '1 3 1'), (2, 4, '0 2 4')):
        macro('rsearch at the cursor, %s from %d %d' % (pat, line, col),
              't() { int n; goline(%d); setcol(%d); n = rsearch("%s"); n = sprintf("%%d %%d %%d ", n, currlinenum(), currcol()); '
              'gobof(); insert(n); }' % (line, col, pat), A, [], want.encode() + b' ' + A)
for pat, col, text, want in (
        ('three', 2, A, A.replace(b'three', b'Y')), ('thre[e]', 2, A, A.replace(b'three', b'Y')),
        ('ab', 1, b'x\ny\nab ab\n', b'x\ny\nY ab\n'), ('ab', 4, b'x\ny\nab ab\n', b'x\ny\nY Y\n'),
        ('aa', 9, b'x\ny\naaaaa\n', b'x\ny\naYY\n')):
    macro('rsubst at the cursor, %s from %d in %r' % (pat, col, text),
          't() { goline(3); setcol(%d); rsubst("%s", "Y", 0); }' % (col, pat), text, [], want)
macro('rsubst, new text with the old in it', 't() { goeof(); goeol(); rsubst("ab", "abab", 0); }',
      b'abab\n', [], b'abababab\n')
macro('rsearch of a line end at the cursor',
      't() { goline(3); goeol(); rsearch("$"); insert("1"); goline(2); goeol(); left(); rsearch("$"); insert("2"); '
      'goline(5); setcol(60); rsearch("$"); insert("3"); }', A, [], b'one2\ntwo\nthree1\nfour\nfive3\n')
macro('rsubst, plain text refused', 't() { goeof(); goeol(); rsubst("aa", "b", 1); }', b'aaaa\n', ['n', 'y'], b'baa\n')


# Groups may be longer than 255 bytes
SETS = '[a-c][a-c][a-c][a-c]'
search_strings('large groups', (
    ('1 foo bar', '{:l:b:l}', 2), ('1 foo', '{:l|:l|:l}', 2), ('+ab cd 1', '{:l :l :i}', 1),
    ('xx7', '{:l:b:l|:l:l:l|x:i}', 1), ('xabcabcabcay', 'x{' + SETS * 5 + '|' + SETS + '}*y', -1),
    ('xabcaabcay', 'x{' + SETS * 5 + '|' + SETS + '}*y', 0), ('xabcay', 'x{' + SETS + '|' + SETS * 5 + '}+y', 0),
    ('ab ab cd ab', '{\\(:l\\) :l:b:l \\1}', 0), ('x' + 'abca' * 8 + 'y', 'x\\(' + SETS * 4 + '\\)+y', 0),
    ('abc', '{' * 5 + SETS * 40 + '|abc' + '}' * 5, 0), ('abc', '{' + ':l' * 70 + '|abc}', 0), ('abc', '{' + ':l' * 100 + '|abc}', -1)))


macro('key codes which no key has',
      """t() { int n; n = assign_key("t", 300); insert(itoa(n)); insert(get_key_assignment(300)); insert(get_key_assignment(453));
  insert(get_key_assignment(-59)); insert(get_key_assignment(0)); insert(get_key_assignment(44)); }""",
      A, [','], b'0self_insert,' + A[1:])


macro('index of nothing', 't() { insert(itoa(index("", ""))); insert(itoa(index("ab", ""))); insert(itoa(index("", "a"))); insert(itoa(index("ab", "b"))); }',
      A, [], b'1102' + A)

# A pattern may begin with a line end
for call, line, col in (
        ('fsearch("\\\\nthree")', 2, 4), ('fsearch("\\\\n")', 1, 4), ('fsearch("o*\\\\nthree")', 2, 3),
        ('fsearch("x*\\\\nfour")', 3, 6), ('fsearch("\\\\nthree\\\\nf")', 2, 4),
        ('goeof(); rsearch("\\\\nthree")', 2, 4), ('goeof(); rsearch("\\\\n")', 4, 5),
        ('fsearch("\\\\nsix")', 1, 1)):
    macro('search of a line end first, ' + call,
          't() { string s; %s; s = sprintf("%%d %%d ", currlinenum(), currcol()); gobof(); insert(s); }' % call,
          A, [], b'%d %d ' % (line, col) + A)
edit('key search of a line end first', A, [SEARCH, '\\nthree\r', 'X'], A.replace(b'two', b'twoX'))
macro('replacing leaves a line end alone', 't() { fsubst("\\\\nthree", "X", 0); goeof(); goeol(); rsubst("\\\\nthree", "X", 0); gobof(); insert("Q"); }', A, [], b'Q' + A)


# There must always be a buffer which is not a pick buffer
for name, body, want in (
        ('the last file', 'setcurrbuf(-1); insert(itoa(delete_buffer(b))); insert(itoa(delete_buffer(-1))); ', b'Q' + A),
        ('the last file, pick buffer shown', 'show_buffer(-1); n = delete_buffer(b); n = n * 10 + delete_buffer(-1); '
         'setcurrbuf(b); insert(itoa(n)); ', b'Q1' + A),
        ('the last file, only the pick buffer shown', 'n = get_window_id(); show_buffer(-1); remove_window(n); n = delete_buffer(b); '
         'n = n * 10 + delete_buffer(-1); setcurrbuf(b); insert(itoa(n)); ', b'Q1' + A),
        ('one of two files', 'c = create_buffer("g"); setcurrbuf(-1); n = delete_buffer(c); n = n * 10 + delete_buffer(b); '
         'setcurrbuf(b); insert(itoa(n)); ', b'Q10' + A)):
    macro('delete buffer while a pick buffer is current, ' + name,
          'int b, c, n;\nt() { b = currbuf(); ' + body + 'setcurrbuf(b); gobof(); insert("Q"); }', A, [], want)

# The \c may be in a later line than the beginning of the match
for call, line, col in (
        ('fsearch("two\\\\nth\\\\cree")', 3, 3), ('fsearch("two\\\\nthre\\\\ce")', 3, 5), ('fsearch("two\\\\n\\\\cthree")', 3, 1),
        ('fsearch("\\\\n\\\\cthree")', 3, 1), ('fsearch("o\\\\nthree\\\\nfo\\\\cu")', 4, 3), ('fsearch("t\\\\cwo\\\\nthree")', 2, 2),
        ('fsearch("{two\\\\nt\\\\chx|t\\\\cw}")', 2, 2), ('fsearch("\\\\ctwo")', 2, 1), ('fsearch("th\\\\cree")', 3, 3),
        ('goeof(); rsearch("two\\\\nth\\\\cree")', 3, 3), ('goeof(); rsearch("e\\\\n\\\\cfour")', 4, 1)):
    macro('search with \\c in the pattern, ' + call,
          't() { string s; %s; s = sprintf("%%d %%d ", currlinenum(), currcol()); gobof(); insert(s); }' % call,
          A, [], b'%d %d ' % (line, col) + A)
edit('key search with \\c in the next line', A, [SEARCH, 'two\\nth\\cree\r', 'X'], A.replace(b'three', b'thXee'))
edit('key search with \\c, far down', A * 40 + b'six\nseven\n', [SEARCH, 'six\\nse\\cven\r', 'X'],
     A * 40 + b'six\nseXen\n')

# A real line end in a pattern is the same as \n
for name, body, want in (
        ('fsearch', 'n = fsearch("two\\nthree"); n = n * 10 + currlinenum();', b'12'),
        ('rsearch', 'goeof(); n = rsearch("two\\nthree"); n = n * 10 + currlinenum();', b'12'),
        ('alone', 'n = fsearch("\\n"); n = n * 10 + currlinenum();', b'41'),
        ('not there', 'n = fsearch("two\\nfour"); n = n * 10 + currlinenum();', b'1'),
        ('fsubst', 'n = fsubst("two\\nthree", "x", 0);', b'0')):
    macro('line end in a pattern, ' + name, 't() { int n; %s gobof(); insert(itoa(n)); }' % body, A, [], want + A)

# Without free space the cursor goes from the end of a line to the next one
FS0 = 't() { int n; string s; change_option("fs", 0); %s s = sprintf("%%d %%d %%d ", n, currlinenum(), currcol()); gobof(); insert(s); }'
for name, body, want in (
        ('at the end of a line', 'goeol(); n = right();', b'1 2 1 '),
        ('in a line', 'setcol(3); n = right();', b'1 1 4 '),
        ('at the end of the text', 'goeof(); goeol(); n = right();', b'0 5 5 '),
        ('to the end of the text', 'while (right() && n < 500) n++;', b'23 5 5 '),
        ('on an empty line', 'goeol(); insert("\\n\\n"); up(); n = right();', b'1 3 1 ')):
    macro('right without free space ' + name, FS0 % body, A, [], want + (A if 'empty' not in name else b'one\n\n\n' + A[4:]))
macro('right with free space', 't() { goeol(); right(); right(); insert("X"); }', A, [], b'one  X' + A[3:])
for name, keys, want in (
        ('right key', [END, RIGHT, 'X'], b'one\nXwo' + A[7:]), ('typing', [END, 'abc', DOWN, 'X'], b'oneabc\ntwoX' + A[7:]),
        ('a tab', [END, '\t', 'a'], b'one\ta' + A[3:]), ('typing over', [END, INS, 'a', 'b'], b'oneab' + A[3:]),
        ('typing in a line', [INS, 'a', 'b'], b'abone' + A[3:])):
    macro('without free space, ' + name, 't() { change_option("fs", 0); }', A, keys, want)

# What was typed must not hide the marker. If it did, redrawing the screen would send it again.
def marker_test(name, keys):
    @test('marker stays on the screen, ' + name)
    def _(d):
        open(d + '/f', 'wb').write(A)
        m = Me(['f'], d).keys(DOWN, DOWN, RIGHT, RIGHT, RIGHT, MARK)
        equal('\u2591' in m.text(), True)
        m.keys(HOME, *keys)
        m.out = b''
        m.keys(alt('r'))
        equal('\u2591' in m.text(), False)
        m.p.kill()
        m.p.wait()


for name, keys in (('typing', ['x']), ('typing over', [INS, 'x', 'y']), ('a tab', ['\t']), ('deleting', [DEL]),
                   ('deleting backwards', ['x', BS]), ('deleting to the end', ['\x0b']), ('a new line', [ENTER]),
                   ('a new line behind', [RIGHT, RIGHT, ENTER, 'x']), ('undo', ['x', UNDO])):
    marker_test(name, keys)

# Another window with the same file shows a change at once. If it did not, redrawing the screen would send the text.
def same_file_test(name, split, keys, macro='', words='one two three four five QQ'):
    @test('two windows on one file, ' + name)
    def _(d):
        open(d + '/f', 'wb').write(A)
        open(d + '/T', 'w').write('t() { %s }\ninit() { assign_key("t", "F11"); }\n' % macro)
        subprocess.run([MACCOMP, 'T'], cwd=d, stdin=subprocess.DEVNULL, capture_output=True, timeout=10)
        m = Me(['-lT', 'f'], d).keys(*split)
        m.keys(*keys)
        m.out = b''
        m.keys(alt('r'))
        equal([w for w in words.split() if w in m.text()], [])
        m.p.kill()
        m.p.wait()


for how, split in ('above', [alt('2'), '\r']), ('beside', [alt('4'), '\r']), ('in the old one', [alt('2'), '\r', '\x0e']):
    for name, keys, body in (
            ('typing', ['QQ'], ''), ('a line deleted', [DELLINE], ''), ('lines deleted', [DOWN, DELLINE, DELLINE], ''),
            ('a new line', [DOWN, ENTER], ''), ('a line above the first', [INSLINE, 'QQ'], ''), ('undo', [DELLINE, UNDO], ''),
            ('put', [DELLINE, DOWN, alt('u')], ''), ('a macro', ['\x1b[23~'], 'insert("QQ\\n"); goline(4); delline();'),
            ('a macro in a hidden buffer', ['\x1b[23~'], 'int b, c; b = currbuf(); c = create_buffer("g"); setcurrbuf(c); '
             'insert("x"); setcurrbuf(b); insert("QQ");')):
        same_file_test('%s, %s' % (name, how), split, keys, body)


@test('two windows on one file, typing is sent to both')
def _(d):
    open(d + '/f', 'wb').write(A)
    m = Me(['f'], d).keys(alt('2'), '\r')
    m.out = b''
    m.keys('Q')
    equal(m.text().count('Q'), 2)
    m.keys(DOWN, DELLINE, '\x0e', 'Z', EXIT)
    equal(m.save(), 0)
    equal(open(d + '/f', 'rb').read(), b'Zne\nthree\nfour\nfive\n')



def main():
    words = sys.argv[1:]
    todo = [t for t in TESTS if all(w in t[0] for w in words)]

    def go(t):
        with tempfile.TemporaryDirectory(prefix='metest') as d:
            try:
                t[1](d)
            except Exception as e:
                return '%s: %s' % (type(e).__name__, e)
    failed = 0
    with ThreadPoolExecutor(6) as pool:
        for t, r in zip(todo, pool.map(go, todo)):
            if r:
                failed += 1
                print('FAIL %s\n    %s' % (t[0], r))
    print('%d of %d tests passed' % (len(todo) - failed, len(todo)))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
