import struct, sys

def read(fn):
    with open(fn, 'rb') as f:
        n = struct.unpack('I', f.read(4))[0]
        return struct.unpack('%df' % n, f.read(4 * n))

cpu = read('/tmp/cpu_vm_t0.bin')
gpu = read('/tmp/gpu_vm_t0.bin')
print('n cpu=%d gpu=%d' % (len(cpu), len(gpu)))
d = [abs(a - b) for a, b in zip(cpu, gpu)]
print('max_delta=%.6f mV  mean=%.6f mV' % (max(d), sum(d) / len(d)))
nz = [(i, cpu[i], gpu[i]) for i in range(len(d)) if d[i] > 1e-6]
print('n_diff(>1e-6)=', len(nz))
if nz:
    i, a, b = nz[0]
    print('first diff idx=%d cpu=%.6f gpu=%.6f' % (i, a, b))
