# FastSTL 0.1.0 — fast STL import for 3ds Max 2023

An STL importer for 3D-scan sized files (millions to tens of millions of triangles) that welds vertices in seconds, shows a progress bar and can be cancelled.
It sits next to the built-in STL importer: pick **FastSTL (\*.STL)** in **File → Import**. Autodesk's files are not replaced or modified.

| Test file | Triangles | Vertices before → after weld | Time in Max 2023 |
|---|---|---|---|
| Real 3D scan | 12,069,074 | 36,207,222 → 6,262,959 | 14.2 s |
| Real 3D scan | 19,998,412 | 59,995,236 → 10,100,890 | 18.4 s |

Time is from the import call until the first viewport redraw. Details and method: [TESTED.md](TESTED.md).

## Install

Download `FastSTL_0.1.0_Max2023.zip` from [Releases](../../releases), close Max, unzip, double-click `install.cmd`.
It copies `FastSTL.bundle` to `%APPDATA%\Autodesk\ApplicationPlugins\`. No administrator rights needed.
Start Max 2023 → **File → Import** → file type **FastSTL (\*.STL)**.

**Remove:** delete `%APPDATA%\Autodesk\ApplicationPlugins\FastSTL.bundle`.

## What it does

- Reads binary and ASCII STL through a memory-mapped file.
- Welds corners whose x, y, z are bit-for-bit equal (−0 counts as 0), in one pass with a hash table. Time grows in step with the triangle count. A method that compares every vertex with every other would grow with its square.
  Scanner software writes shared corners with identical floats, so exact matching recovers the real topology. In the tests, 60 M corners collapsed to 10.1 M vertices, about half the triangle count, as expected for a closed mesh.
- Triangles that collapse during the weld (two corners on the same vertex) are dropped and counted.
- Creates one **Editable Mesh** in world coordinates, units as stored in the file. All edges are visible and all faces use smoothing group 1.
- Progress bar with **Cancel**. Cancelling leaves nothing in the scene.
- The status bar shows triangles, vertices before → after, dropped triangles and seconds.

## Not included (yet)

- Weld with a distance tolerance (only exact matches).
- An options dialog, unit conversion or auto-smooth angle.
- Builds for other Max versions. Plug-ins are version-specific and this release is built and tested for **Max 2023 only**.
- Normal fixing. A scan whose faces point inward imports inward, as in the file.

## Build from source

Needs the 3ds Max 2023 SDK (default folder) and Visual Studio 2019 Build Tools with the v142 toolset (MSVC 14.29), as the SDK specifies.

```
build.cmd plugin      -> build\FastSTL.dli
install.cmd           -> installs the build into %APPDATA%\Autodesk\ApplicationPlugins\FastSTL.bundle
package.cmd 0.1.0     -> dist\FastSTL_0.1.0_Max2023.zip
build.cmd bench       -> build\stl_bench.exe  (runs the same reader and weld outside Max)
```

`build\stl_bench.exe file.stl --verify` repeats the weld a second, independent way (sorting every corner). It then checks every kept triangle against the file's coordinates. `--orient` reports flipped neighbouring triangles and open edges.
`tools\gen_stl.py out.stl 10e6` writes a scan-like test surface, and `tests\test_in_max.ms` runs the in-Max check (see the file header).

## Source and license

MIT license. The repository contains source code only, plus the release zip on the Releases page. It includes no Autodesk binaries, SDK files, scans or customer data.
This is an independent tool, not an Autodesk product or certified plug-in. Autodesk and 3ds Max are trademarks of Autodesk, Inc.

## 中文說明

FastSTL 是給 3ds Max 2023 用的 STL 匯入外掛，處理掃描檔這種動輒上百萬到上千萬面的檔案。

**安裝**
1. 從 Releases 下載 zip。
2. 關掉 Max，解壓縮。
3. 雙擊 `install.cmd`。
4. 開 Max 2023，**File → Import** 的檔案類型選 **FastSTL (\*.STL)**。

**移除**：刪掉 `%APPDATA%\Autodesk\ApplicationPlugins\FastSTL.bundle`。Max 原本的 STL 匯入不受影響。

**做法**：合點用雜湊表一次掃完，座標完全相同的點才合併。時間跟面數成正比，不會因為面數變多而暴增。匯入時有進度條，可以取消，取消後場景不留東西。

**實測**：在 Max 2023 裡，1,207 萬面的真實掃描檔 14.2 秒，2,000 萬面 18.4 秒，合點結果另外用排序法逐點驗證過。

**目前限制**：
- 只有 Max 2023 版。
- 沒有容差合點，也沒有選項視窗。
- 不修法線。檔案本身裡外反，匯入後就是反的。
