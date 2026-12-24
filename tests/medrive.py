"""Drives the ME editor through a pseudo-terminal, for the tests."""
import fcntl, os, pty, re, select, signal, struct, subprocess, sys, termios, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# xterm sequences of the keys, named after what they do in ME by default
F = {1: '\x1bOP', 2: '\x1bOQ', 3: '\x1bOR', 4: '\x1bOS', 5: '\x1b[15~',
     6: '\x1b[17~', 7: '\x1b[18~', 8: '\x1b[19~', 9: '\x1b[20~',
     10: '\x1b[21~'}
DELLINE, INSLINE, PLAY, CAPTURE = F[1], F[2], F[3], F[4]
SEARCH, SUBST, MARK, CUT, PASTE, WRITE = F[5], F[6], F[7], F[8], F[9], F[10]
UP, DOWN, RIGHT, LEFT = '\x1bOA', '\x1bOB', '\x1bOC', '\x1bOD'
HOME, END, PGUP, PGDN = '\x1bOH', '\x1bOF', '\x1b[5~', '\x1b[6~'
INS, DEL = '\x1b[2~', '\x1b[3~'
CTRL_PGUP, CTRL_PGDN = '\x1b[5;5~', '\x1b[6;5~'
UNDO, EXIT, ENTER, BS = '\x1f', '\x04', '\r', '\x7f'


def alt(c):
    return '\x1b' + c


class Me:
    """One run of the editor. Each item of keys() is sent once ME is idle."""

    def __init__(self, args, cwd, env=None, rows=30, cols=100, me=None):
        self.out = b''
        e = {k: v for k, v in os.environ.items()
             if k not in ('ME', 'MEPATH', 'MEMACROS', 'MEFLAGS')}
        e.update(TERM='xterm-256color', ME=ROOT,
                 LC_ALL='en_US.UTF-8' if sys.platform == 'darwin' else 'C.UTF-8')
        e.update(env or {})
        self.master, slave = pty.openpty()
        fcntl.ioctl(slave, termios.TIOCSWINSZ,
                    struct.pack('HHHH', rows, cols, 0, 0))
        me = me or os.environ.get('ME_BINARY') or ROOT + '/build/me'
        self.p = subprocess.Popen([os.path.abspath(me)] + args, cwd=cwd, env=e,
                                  stdin=slave, stdout=slave, stderr=slave,
                                  start_new_session=True,
                                  preexec_fn=lambda: fcntl.ioctl(
                                      0, termios.TIOCSCTTY, 0))
        os.close(slave)
        self.wait_idle(0.3)

    def wait_idle(self, quiet=0.12, limit=15):
        """Reads the output until there has been none for a while."""
        end = time.time() + limit
        while time.time() < end:
            r, _, _ = select.select([self.master], [], [], quiet)
            if not r:
                return
            try:
                data = os.read(self.master, 65536)
            except OSError:
                return
            if not data:
                return
            self.out += data
        raise AssertionError('ME does not come to rest')

    def keys(self, *items):
        for k in items:
            if self.p.poll() is not None:
                raise AssertionError('ME has ended early, rc=%s\n%s' %
                                     (self.p.returncode, self.text()[-600:]))
            os.write(self.master, k if isinstance(k, bytes) else k.encode())
            self.wait_idle()
        return self

    def text(self):
        s = self.out.decode('utf-8', 'replace')
        return re.sub(r'\x1b(\[[0-9;?]*[a-zA-Z]|[()].|[=>])', ' ', s)

    def end(self, limit=10):
        """Waits until the editor ends, and returns its exit status."""
        end = time.time() + limit
        while self.p.poll() is None and time.time() < end:
            self.wait_idle(0.05)
        if self.p.poll() is None:
            self.p.send_signal(signal.SIGKILL)
            self.p.wait()
            raise AssertionError('ME did not end\n' + self.text()[-600:])
        os.close(self.master)
        return self.p.returncode

    def save(self):
        """Exits and saves the file."""
        return self.keys(EXIT, 'y').end()
