"""Write a scan-like binary STL: a wavy, noisy height field, every triangle with its own 3 corners
(shared corners repeat with identical floats, as scanner software writes them).
    python gen_stl.py <out.stl> <approx_triangles> [seed]
"""
import sys
import numpy as np

out, want = sys.argv[1], int(float(sys.argv[2]))
seed = int(sys.argv[3]) if len(sys.argv) > 3 else 7
rng = np.random.default_rng(seed)
n = int(np.sqrt(want / 2)) + 1                     # n x n vertices -> 2*(n-1)^2 triangles
u = np.linspace(-1.0, 1.0, n, dtype=np.float64)
X, Y = np.meshgrid(u, u, indexing="ij")
Z = 0.15 * np.sin(3.1 * X) * np.cos(2.3 * Y) + 0.05 * np.sin(11.0 * X + 4.0 * Y)
Z += rng.normal(0.0, 0.002, Z.shape)               # scanner-like surface noise
P = (np.stack([X, Y, Z], -1) * 1000.0).astype(np.float32)   # millimetres, like a car part

a = P[:-1, :-1].reshape(-1, 3); b = P[1:, :-1].reshape(-1, 3)
c = P[1:, 1:].reshape(-1, 3);   d = P[:-1, 1:].reshape(-1, 3)
t1 = np.stack([a, b, c], 1); t2 = np.stack([a, c, d], 1)
tris = np.concatenate([t1, t2], 0)                # (T, 3, 3) float32
nrm = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-20)

rec = np.zeros(len(tris), dtype=[("n", "<f4", 3), ("v", "<f4", 9), ("a", "<u2")])
rec["n"] = nrm.astype(np.float32)
rec["v"] = tris.reshape(-1, 9)
with open(out, "wb") as f:
    f.write(b"FastSTL synthetic scan-like surface".ljust(80, b" "))
    f.write(np.uint32(len(tris)).tobytes())
    rec.tofile(f)
print(f"{out}: {len(tris):,} triangles, {n*n:,} unique vertices expected")
