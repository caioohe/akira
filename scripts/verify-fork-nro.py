import pathlib, struct, subprocess, sys
p = pathlib.Path(sys.argv[1]); data = p.read_bytes()
assert data[16:20] == b'NRO0', 'Invalid NRO'
base = struct.unpack_from('<I', data, 24)[0]
assert data[base:base+4] == b'ASET'
n, ns, r, rs = struct.unpack_from('<4Q', data, base+24)
assert n+ns <= len(data)-base and r+rs <= len(data)-base
sha = subprocess.check_output(['git','rev-parse','--short=7','HEAD']).strip()
assert b'+'+sha in data[:base], 'Wrong revision'
assert b'sdmc:/switch/akira/lsfg/Lossless.dll' in data[:base], 'LSFG missing'
assert b'HOME: physical edge' in data[:base], 'HOME reader missing'
print('Verified', p, sha.decode())
