import hashlib, os, random, struct, sys, zlib
random.seed(1); out = sys.stdout.buffer
def put(raw, level, strat=zlib.Z_DEFAULT_STRATEGY):
    c = zlib.compressobj(level, zlib.DEFLATED, -15, 9, strat); p = c.compress(raw) + c.flush()
    out.write(struct.pack('<II', len(p), len(raw)) + hashlib.sha256(raw).digest() + p)
texts = [b'', b'a', b'ab' * 5000, os.urandom(100000), bytes(300000), b' '.join(random.choice([b'KISS', b'psycho', b'circus', b'nightmare']) for _ in range(40000)),
         bytes(random.randrange(4) for _ in range(70000)), bytes(range(256)) * 300] + [bytes(random.randrange(256) for _ in range(n)) for n in (55, 56, 63, 64, 65, 119, 120)]
texts += [open(f, 'rb').read() for f in sys.argv[1:]]
for t in texts:
    for l in (0, 1, 6, 9): put(t, l)
    put(t, 9, zlib.Z_FIXED); put(t, 9, zlib.Z_HUFFMAN_ONLY)
