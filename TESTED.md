# Verification — 0.1.0

Test date: 2026-12-08. Machine: Threadripper 1950X, 128 GB RAM, Windows 10, 3ds Max 2023 (normal GUI instance, one at a time).
The real scans are a customer's files. They were read only and are not distributed. Their names and images are not included.

## Inside 3ds Max 2023

Each file was imported once with `importFile ... using:FastSTL` (script: `tests/test_in_max.ms`).
Time runs from the call to its return, which includes building the mesh and the first viewport redraw.

| File | Triangles | Vertices before → after | Dropped (collapsed) | Read + weld | Build mesh | Total |
|---|---|---|---|---|---|---|
| Synthetic surface | 999,698 | 2,999,094 → 501,264 | 0 | 4.03 s | 0.05 s | 5.2 s |
| Real scan A | 12,069,074 | 36,207,222 → 6,262,959 | 28 | 10.28 s | 0.35 s | 14.2 s |
| Real scan B | 19,998,412 | 59,995,236 → 10,100,890 | 0 | 14.59 s | 0.55 s | 18.4 s |

- The imported objects are Editable Mesh with the vertex and face counts above. A viewport capture of each import was checked by eye.
- Max process peak working set during the session: 3.6 GB.
- **Cancel:** a UI timer requested cancel 3 s into importing scan B. The import returned *cancelled* at 3.46 s and the scene held 0 objects.
  The timer could fire during the import, so Max kept processing window messages and did not freeze.

## Outside Max (`build\stl_bench.exe`, same reader and weld code)

| File | Triangles | Read + weld | `--verify` | `--orient` flipped neighbour pairs |
|---|---|---|---|---|
| Synthetic surface | 999,698 | 0.93 s | PASS | 0 |
| Synthetic surface | 9,999,392 | 6.66 s | PASS | (not run) |
| Real scan A | 12,069,074 | 9.98 s | PASS | 0 |
| Real scan B | 19,998,412 | 12.67 s | PASS | 0 |

`--verify` builds the vertex list a second way: it sorts every corner and counts distinct ones. It then checks that the counts match, and that every kept triangle points at exactly the coordinates stored in the file, in file order.

ASCII STL: a 199,712-triangle mesh written as both binary and ASCII gave identical counts: 599,136 → 100,489 vertices, 199,712 triangles.

## Not covered

- Max 2024 / 2025 / 2026. This build targets Max 2023 only.
- No side-by-side timing against the built-in STL importer with Weld on.
- STL files over 4 G triangles, malformed headers beyond a truncated triangle count, and colour attributes. The 2-byte attribute field is ignored.
- Interactive use of the File → Import dialog was not automated. The import was called from MAXScript with the FastSTL class, which is the same plug-in entry point.
- Viewport performance after import is Max's own and is not changed by this plug-in.
