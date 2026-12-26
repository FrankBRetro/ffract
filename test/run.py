import glob, os, re, shutil, struct, subprocess, sys, tempfile, unittest

SPASM, PRG = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
NAME = os.path.basename(PRG)
WORK = tempfile.mkdtemp(prefix='gem')
EMU = os.path.join(WORK, 'emu68')


class App(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp(dir=WORK)
        os.mkdir(os.path.join(self.d, 'CLIPBRD'))
        shutil.copy(PRG, os.path.join(self.d, NAME))

    def put(self, n, s):
        p = os.path.join(self.d, n)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'wb') as f:
            f.write(s if isinstance(s, bytes) else s.replace('\n', '\r\n').encode('latin-1'))

    def get(self, n, how='latin-1'):
        with open(os.path.join(self.d, n), 'rb') as f:
            s = f.read()
        return s.decode(how).replace('\r\n', '\n') if how else s

    def there(self, n):
        return os.path.exists(os.path.join(self.d, n))

    def run_(self, script, *args, multi=True, limit=9000, **env):
        self.put('../s', script)
        e = dict(os.environ, EMU_LONG='1', **{k: str(v) for k, v in env.items()})
        if multi:
            e.update(EMU_MULTI='1', EMU_MINT='1')
        r = subprocess.run([EMU, '-max', str(limit), '-gem', '../s', NAME, *args], cwd=self.d, env=e, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
        out = r.stdout.decode('latin-1')
        for p in glob.glob(os.path.join(self.d, '*.ppm')):
            if os.environ.get('SHOTS'):
                shutil.copy(p, os.path.join(os.environ['SHOTS'], self._testMethodName + '-' + os.path.basename(p)))
            with open(p, 'rb') as f:
                self.shot = f.read()
            os.remove(p)
        self.assertEqual(r.returncode, 0, out)
        self.assertNotIn('left open', out)
        return out

    MODES = {}, {'EMU_MONO': 1}, {'EMU_FONT': '8x8'}, {'EMU_FONT': '10x20'}


def picture(b):                                 # an .IMG file: width, height, and the number of each dot
    h = struct.unpack('>8H', b[:16])
    planes, wide, i, out = h[2], (h[6] + 7) // 8, h[1] * 2, []
    for y in range(h[7]):
        line = b''
        while len(line) < wide * planes:
            c = b[i]
            i += 1
            if c == 128:
                line += b[i + 1:i + 1 + b[i]]
                i += 1 + b[i]
            elif c == 0:
                raise ValueError('a pattern')
            else:
                line += (b'\xff' if c & 128 else b'\0') * (c & 127)
        out.append([sum((line[p * wide + (x >> 3)] >> (7 - (x & 7)) & 1) << p for p in range(planes)) for x in range(h[6])])
    return h[6], h[7], out


def steps(x, y, most, jx=None, jy=None):
    z, c = (0j, complex(x, y)) if jx is None else (complex(x, y), complex(jx, jy))
    for n in range(most):
        if abs(z) >= 2:
            return n
        z = z * z + c
    return most


class Tests(App):
    def rexx(self, *pairs, **env):              # commands with their answers
        s = ''
        for p in pairs:
            c, want = p if isinstance(p, tuple) else (p, None)
            if c[0] == '>':
                s += c[1:] + '\n'
                continue
            rc = 0
            if c[0] == '!':
                rc, c = 10, c[1:]
            s += 'rexx %d %s\n' % (rc, c) + ('result %s\n' % want if want is not None else '')
        return self.run_(s + 'rexx 0 QUIT\n', EMU_REXX=1, limit=90000, **env)

    def right(self, name, view, most, off=0.03, **more):  # nearly all dots are what they should be
        w, h, dots = picture(self.get(name, None))
        x0, y0, wide = view
        s, bad, n = wide / w, 0, 0
        for j in range(0, h, 5):
            for i in range(0, w, 5):
                k = steps(x0 + (i - w // 2) * s, y0 - (j - h // 2) * s, most, **more)
                bad += dots[j][i] != (1 if k == most else 2 + k * 6 % 228)
                n += 1
        self.assertLess(bad / n, off, name)

    def test_engines(self):
        cpu = {'EMU_CPU': '68030,fpu'}
        self.rexx('STEPS 50', 'VIEW -0.7 0.1 3', 'WAIT', ('ENGINE', '=16 bits'), 'PICTURE C:\\A.IMG', 'ENGINE 32', 'WAIT', ('ENGINE', '=32 bits'), 'PICTURE C:\\B.IMG', '!ENGINE 68882', 'VIEW -0.745 0.11 0.01', 'STEPS 120', 'WAIT', 'PICTURE C:\\C.IMG')
        self.right('A.IMG', (-0.7, 0.1, 3), 50)
        self.right('B.IMG', (-0.7, 0.1, 3), 50)
        self.right('C.IMG', (-0.745, 0.11, 0.01), 120)
        self.rexx('STEPS 50', 'ENGINE 68882', 'VIEW -0.7 0.1 3', 'WAIT', ('ENGINE', '=68882'), 'PICTURE C:\\D.IMG', 'ENGINE BEST', 'STEPS 2500', 'VIEW -0.7436438870371587 0.1318259042053119 0.000000005', 'WAIT', ('ENGINE', '=68882'), 'PICTURE C:\\E.IMG', **cpu)
        self.right('D.IMG', (-0.7, 0.1, 3), 50)
        self.assertGreater(len({c for l in picture(self.get('E.IMG', None))[2] for c in l}), 8)

    def test_kinds(self):
        self.rexx('STEPS 60', 'JULIA -0.8 0.156', 'VIEW 0 0 3', 'WAIT', 'PICTURE C:\\J.IMG', 'KIND SHIP', 'WAIT', '>shot s.ppm', 'KIND TRICORN', 'WAIT', '>shot t.ppm', ('KIND', '=Tricorn'), 'BACK', ('KIND', '=Burning ship'), '!KIND FERN', '!JULIA 3')
        self.right('J.IMG', (0, 0, 3), 60, 0.06, jx=-0.8, jy=0.156)

    def test_look(self):
        for env in (*self.MODES, {'EMU_COLOURS': 256}, {'EMU_LOW': 1, 'EMU_PENS': 1}):
            self.rexx('WAIT', '>shot a.ppm', '>key ^E', '>expect Works with', '>shot b.ppm', '>key Undo', **env)

    def test_places(self):
        self.rexx('VIEW -0.5 0.25 0.125', 'STEPS 77', 'COLOURS FIRE', 'SAVE C:\\P.FFR', 'HOME', 'OPEN C:\\P.FFR', ('VIEW', '=-0.5 0.25 0.125'), 'BACK', '!OPEN C:\\NO.FFR', '!COLOURS PINK', 'ZOOM 2', '!VIEW 1 2')
        self.assertIn('steps 77\n', self.get('P.FFR'))

    def test_mouse(self):                       # a box, a double click, and the Julia set of a point
        self.rexx('WAIT', '>drag 100 100 180 160', 'WAIT', '>shot a.ppm', '>click 100 150 2', 'WAIT', 'BACK', 'BACK', 'WAIT', '>menu Kind|Julia of a point', '>expect click on a point', '>click 120 180', 'WAIT', ('KIND', '=Julia'), '>key Up', '>key +', 'WAIT')

    def test_colours_come_back(self):           # the pens are as they were when the program ends
        out = self.rexx('WAIT', EMU_PENS=1)
        c = re.findall(r'COLOUR (\d+) = (\d+ \d+ \d+)', out)
        self.assertEqual({int(a) for a, b in c}, set(range(2, 8)) | set(range(10, 16)))
        self.assertEqual(dict(c)['2'], '1000 0 0')

    def test_true_colour(self):                 # 16 and 32 bits for a dot, though the VDI has 256 pens: the picture has the screen's planes, and is there
        for depth in 16, 32:
            with self.subTest(depth=depth):
                self.run_('idle 300\nshot a.ppm\nkey ^Q\n', limit=90000, EMU_DEPTH=depth, EMU_COLOURS=256)
                self.assertGreater(len({self.shot[i:i + 3] for i in range(15 + 640 * 3 * 100, 15 + 640 * 3 * 300, 3)}), 12)

    def test_stop(self):
        self.rexx('ENGINE 32', 'STEPS 20000', 'STOP', '>expect stopped', 'STEPS 0', 'WAIT', ('STATE', '=100'))

    def test_copy(self):
        self.run_('idle 300\nkey ^C\nidle\nkey ^Q\n', multi=False, limit=90000)
        self.assertEqual(self.get('CLIPBRD/SCRAP.IMG', None)[16:22], b'XIMG\0\0')


if __name__ == '__main__':
    subprocess.run(['cc', '-O2', '-w', '-o', EMU, *glob.glob(SPASM + '/tests/emu/*.c'), '-lm'], check=True)
    names = [a if '.' in a else 'Tests.' + a for a in sys.argv[3:]]
    del sys.argv[1:]
    try:
        r = unittest.TextTestRunner(verbosity=1).run(unittest.defaultTestLoader.loadTestsFromNames(names or ['Tests'], sys.modules['__main__']))
    finally:
        shutil.rmtree(WORK, True)
    sys.exit(not r.wasSuccessful())
