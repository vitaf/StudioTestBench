import struct

def rd(fn):
    f = open(fn, 'rb')
    n = struct.unpack('I', f.read(4))[0]
    rec = []
    for _ in range(n):
        vm, = struct.unpack('f', f.read(4))
        r1, = struct.unpack('i', f.read(4))
        st, = struct.unpack('B', f.read(1))
        nid, = struct.unpack('I', f.read(4))
        rec.append((vm, r1, st, nid))
    return rec

cpu = rd('/tmp/cpu_vm1.bin')
gpu = rd('/tmp/gpu_vm1.bin')
d = [abs(a[0] - b[0]) for a, b in zip(cpu, gpu)]
print('V_m max_delta=%.6f' % max(d))
nz = [(i, cpu[i], gpu[i]) for i in range(len(d)) if d[i] > 1e-6]
print('n_diff=', len(nz))
for i, c, g in nz[:10]:
    print('idx=%d dV=%.6f  cpu(vm=%.4f r1=%d st=%d nid=%d)  gpu(vm=%.4f r1=%d st=%d nid=%d)' %
          (i, d[i], c[0], c[1], c[2], c[3], g[0], g[1], g[2], g[3]))
