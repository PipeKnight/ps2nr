# Texture Replacement

Texture pack support follows PCSX2 naming and hashing conventions (XXH3-64 texture and CLUT hashes, format bits, and region/dump flags) so existing PCSX2 HD texture packs can be loaded in-game with a live F1 toggle and no rebuild required.

## Modules

| File | Purpose |
| --- |
| `runtime/src/gs/gpu/pcsx2tex.hpp` / `.cpp` | Pack discovery, PCSX2 naming/hashing, DDS/BC1/BC2/BC3/BC7/PNG decoders, validation, and per-frame decode budgeting |
| `runtime/src/gs/gpu/bc7.hpp` | Self-contained BC7 (`DXGI_FORMAT_BC7_UNORM` / BPTC) 4x4 block decoder per the Khronos Data Format Specification |
| `runtime/src/gs/gpu/xxh3.hpp` | Self-contained XXH3-64 hash implementation (Yann Collet's xxHash algorithm) |
| `runtime/src/gs/gpu/override_arena.hpp` | Free-list VRAM override arena for resident pack replacements (up to 512 MiB cap, coalescing free ranges, eviction tracking) |
| `runtime/src/gs/gpu/gpu.cpp`, `gs.wgsl` | WebGPU GS renderer (`PS2_GPU_HW=0`): pack loading, override binding, and live toggle |
| `runtime/src/gs/gpu/pack_png.hpp` | The PNG reader behind a small interface of its own |
| `host/quickmenu.{hpp,cpp}`, `host/window.cpp` | Live F1 quick menu **Texture pack** toggle row (`Command::tex_pack`) |
| `runtime/include/ps2/video.hpp`, `runtime/src/system.cpp` | Shared atomic state (`set_tex_pack_loaded`, `tex_pack_loaded`, `set_tex_pack_on`, `tex_pack_on`) |

## Using Texture Packs

### Via the Windows Launcher (`app/app.ps1`)

- **Add a game:** Use card **3: HD texture pack (optional)** -> **Choose pack...** to open the dedicated **HD texture pack** screen.
- **Built games:** Click **Customize...** on the game tile (next to **Make one file** and **Play**) -> **Texture Replacements** -> **Choose pack...**.
- On the **HD texture pack** screen:
  - **Choose folder...** validates the folder with `Scan-TexturePack` and shows the ready replacement count.
  - **Clear** removes the selected pack.
  - **Open folder** opens the pack folder in Explorer.
  - **Done** persists `tex_pack` to `games/<name>/app.json`, syncs `PS2_TEX_PACK` into `games/<name>/switches.txt`, and updates the game tile with the **HD textures** pill.
- Texture pack changes take effect immediately on the next launch without rebuilding the game.

### Via `switches.txt` / Environment

```text
PS2_TEX_PACK=C:\path\to\replacements
```

In-game, press **F1** to open the quick menu and toggle **Texture pack: `< on | off >` this run** live.

## Supported Formats & Contracts

- **Formats:** DDS and PNG. When a texture is there as both, the DDS file is used.
- **Broken or hostile files:** a file whose size in the header does not fit its contents is skipped before any memory is taken for it; the game's own texture stays.
- **DDS:** Uncompressed RGBA8/BGRA8 and block-compressed BC1, BC2, BC3, and BC7 (`DXGI_FORMAT_BC7_UNORM`).
- **PNG:** Self-contained zlib/inflate decoder with strict chunk and bounds validation. 8 bits a channel, not interlaced: RGBA, RGB, palette, grey, grey with alpha; up to 8192 x 8192 and 64 MB a file. Others (16-bit, 1 to 4 bits, interlaced) are skipped with a line in the log. DDS (BC7) loads faster and takes a quarter of the memory.
- **Alpha:** Pack alpha is used as it is in the file, as PCSX2 does: `0x80` is opaque. Files without alpha get the values they have in PCSX2 (BC1 and most RGB DDS files `0xFF`, PNG `0x80`, also where an RGB file names a transparent colour). Everything above `0x80` is then taken as `0x80`, because the exact blending formula would count `0xFF` twice.
- **Sizes:** 1, 2, 4 or 8 times the original; other sizes are skipped with a line in the log.
- **Decode budget:** Pack decode work is capped per frame so large packs do not stall frame pacing.
- **Override residency:** `override_arena.hpp` keeps decoded replacements resident in a free-list arena instead of resetting the entire arena on eviction.

## Tests

- **C++ unit tests (CMake `EXCLUDE_FROM_ALL`):**
  - `ps2pcsx2textest` (`tests/pcsx2tex.cpp`): naming grammar, DDS/BC/PNG codecs, bounds checks, and alpha.
  - `ps2overridearenatest` (`tests/override_arena.cpp`): free-list arena allocation, coalescing, and eviction.
- **Launcher test:**
  - `tests/app-tex-pack.ps1`: PowerShell launcher texture-pack helper and validation checks.
