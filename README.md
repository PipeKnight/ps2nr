<p align="center"><img src="assets/logo.svg" width="180" alt="ps2nr logo: a red low-poly crab"></p>

# ps2nr

## PipeKnight's PS2 recompilation backend

Credit to exoteric33 for main project,
Samir Nuri for ps2-web-recomp and the contributors credited below. The game SDK uses ps2nr's own
renderers. It excludes the optional PCSX2 renderer, the reference SPU2
test and the notice-removal script from the supplied snapshot. The
[PCSX2 Dev Team's graphics sources](https://github.com/PCSX2/pcsx2/tree/fd9d310ccbb6b8b62c976da8886a3c8fd3a10ff3/pcsx2/GS)
and [SPU2 sources](https://github.com/PCSX2/pcsx2/tree/cf68d5193/pcsx2/SPU2)
in earlier snapshots are GPL-3.0-or-later and are outside this project's
MIT license. The optional renderer described in the historical notes is
unavailable in this build. The texture reader follows PCSX2's format
conventions. The SPU2 interpolation weights are numerical data; the
table generator is credited to Near, nocash and Ryphecha. The original documentation below describes the
imported project; its compatibility claims and support channels belong to that project.

Use Git to update this checkout. This build disables online app updates and report
delivery and restores executable permissions on the shell scripts. Keep game discs,
translations generated from them, saves and credentials outside version control.

The [offline QA commands](docs/qa-plan.md#offline-checks-available-now) check
two- and four-player recordings, first-write backups, field timing and VU1
cache use. They implement the checks developed in PipeKnight's local `ps2-qa`
workspace against this runtime's formats. `scripts/check_profiles.py` verifies
reproducible SDK exports and can compare their files across revisions.
For fixed-scale window replays, [run manifests and paired comparisons](docs/qa-plan.md#fixed-scale-window-replays)
check the active rendering path, replay and warm cache before reporting timing differences.

The desktop racing support comes from PipeKnight's local Tourist Trophy and R: Racing
Evolution patch sets (MIT). It adapts the pressure and wheel paths to four controller
slots and the new USB controller, adds virtual device checks, and carries over audio,
presentation, shader cache, input recording, achievements and VU compilation changes.
The [Sega Rally 2006](https://github.com/PipeKnight/sega-rally-2006/tree/main/patches)
and [R: Racing Evolution](https://github.com/PipeKnight/r-racing-evolution/tree/main/patches)
load and audio pacing patches (PipeKnight, MIT) now use the shared scale monitor.
The profiles retain their 32 or 40 ms stall thresholds at full speed.
The WebGPU painter adapts PipeKnight's Sega Rally 2006 `axis` and `scale-cache`
patches (MIT) to the Auto Modellista resource checks described below. It checks
the device limits for 6× and 8× and keeps compiled programs between changes.
On Direct3D 12 with the fallback FXC compiler, fixed scales skip optional warmup unless
`PS2_PREWARM_ULTRA=1` is requested. Auto still prepares its native fallback.
Standard prewarming defaults to windowed runs on other compilers. `PS2_PREWARM_STANDARD=0`
disables it, and `PS2_PREWARM_ULTRA=1` also prepares 6× and 8× if supported.
Auto Modellista retains its own graphics menu and 1× to 4× range.
In widescreen mode the renderer counts projected triangles in strips
so it can distinguish a race from the menus and place the HUD at the
screen edges. The 4:3 mode keeps the batched strip path.

The X11 fullscreen fallback, Linux Vulkan upload fallback and their tests
come from [PipeKnight's Auto Modellista](https://github.com/PipeKnight/auto-modellista/tree/6f457e847bf885d81f4d1b8d592c4041587e3b7c)
(MIT). The profile applies them to the shared renderer and keeps fullscreen
changes in the game's graphics preferences.
R: Racing Evolution, Sega Rally, TOCA and the four Tokyo Xtreme Racer
profiles adapt the optional perspective and mip filters from
[Sega Rally 2006](https://github.com/PipeKnight/sega-rally-2006/tree/df5abff43e6f67b0d55dbf1457d08ccf92811c73/patches).
They retain fixed-point mip weights and expand texture read bounds when
filtering. These profiles also use Sega Rally's `sdl-submit` diagnostics
to time the SDL handoff independently of GPU submission.
The [Tokyo Xtreme Racer 3 ultra patch](https://github.com/PipeKnight/tokyo-xtreme-racer-3/tree/1ddaab75a6ce5de20c1c0ea46ad6466208b03c2b/patches)
provides a 6× Direct3D 12 shader for 32-bit colour with 16-bit depth.
It retains ps2nr's depth addressing and checks the tile worker's final list format.
[Drift 2's canopy patches](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/tree/a33884417b2716455b8121f056b972d1be83166e/patches)
use a 4×4 sample grid with integer channel sums on fogged foliage.
Both series are by PipeKnight (MIT).
The TOCA 2 and 3 profiles adapt PipeKnight's MIT `axis` patches from the
game projects linked below. The 6× scene shader checks both individual
triangles and batched strips, and uses the regular shader if the tile
worker changes the list format or the optional pipeline fails.
WRC: Rally Evolved also adapts the `gs-native32`, `wrc-native-raster` and
`axis` patches credited below. Its 32-bit and triangle programs specialize
the shared shader to preserve deferred depth writes and road filtering.
WRC 3 and WRC 4 share the road and triangle paths with Rally Evolved.
Only WRC 4 and Rally Evolved apply the headlamp depth tolerance. All three
adapt `wrc-sprite-decode` and `wrc-tile-bounds` to the current tile worker.
All three games' `z-ee-interactive` mode uses the asynchronous dispatcher
when the cache has supplied native code. Initial preparation can still
compile missing code.
The [Bomberman Kart](https://github.com/PipeKnight/bomberman-kart/tree/92ffb2b72ef9521f2b5808522227a03e6cb409c8/patches)
profile adapts PipeKnight's MIT `multitap` and `multitap-menu` patches for
four-player input replay, startup after a disk load and the F1 menu.
It refreshes SIO2 after reading keys.ini and keeps ps2nr's state layout.
The [Tourist Trophy](https://github.com/PipeKnight/tourist-trophy/tree/5458df5aea04fa9312e35c1e5cb7e55e823f163b/patches)
profile uses PipeKnight's MIT `linux-clock-lead`, `first-present`,
`present-trace` and `capture-timing` changes. It limits queued audio on
the Linux CPU renderer and times ps2nr's frame capture and both WebGPU
presentation paths against the same startup clock as SDL.
The eleven games using `tools/desktop.py` and Tourist Trophy can also
read the layout used by PipeKnight's MIT `spu2-reverb-state` patches.
The loader checks the SIO2 and SPU2 boundaries and starts the current
reverb filter with empty history. Bomberman Kart also recognises its
older four-player format with one multitap. New saves use ps2nr's format.
The [Rumble Racing](https://github.com/PipeKnight/rumble-racing/tree/914d1c3db3679a1a41c38cfa3b1ce2236f2656dd/patches)
profile adapts PipeKnight's MIT `masked-unpack`, `pad-ports`, `sample-spans`
and `amd-spans` patches. The sample coverage code writes ps2nr's packed tile
offset, strip mask and run length for each covered row.
For SLUS-20174 the profile charges 20 cycles per IOP kernel library call
by default so the sound driver receives its startup handshake in time.
`PS2_IOP_HLE_CYCLES=0` restores the original timing for comparison.
The Sega Rally 2006 and TOCA profiles adapt PipeKnight's MIT `depth-probe`
patches to the four pending download slots. The scheduling hint follows each
request, including small depth reads that span more than one page.
[Sega Rally 2006](https://github.com/PipeKnight/sega-rally-2006/blob/a8b8947071e6274d21e3b44262ad2451cccf2901/patches/ps2-native-recomp-zzz-scaled-depth.patch)
also uses PipeKnight's MIT scaled-depth change at 1× and 2× on NVIDIA
and integrated Intel Vulkan on Windows, with a separate hint per read.
Its [deferred presentation](https://github.com/PipeKnight/sega-rally-2006/blob/c05dfefeee22e42b853e792bb9926580d521c728/patches/ps2-native-recomp-zzzz-depth-present.patch)
uses ps2nr's separate copy encoder and tracks completed depth probes per slot.

The desktop profiles reuse the staged card writer from Wangan Midnight and
the four-port assignment from Rumble Racing, keeping title-specific pedal
controls. PipeKnight's [WRC 3 controller database lookup](https://github.com/PipeKnight/wrc-3/tree/3f708074d9d0696a70dc9bef9fcf5ae048f06dc4/patches)
is used only for pads unknown to SDL. The games supply the database and
its licence. [Enthusia](https://github.com/PipeKnight/enthusia-professional-racing/tree/ceb74e70010ab7f31301e0da08a2e23eb950195d/patches)
adds its stick curve to the F1 menu. [Rally Evolved](https://github.com/PipeKnight/wrc-rally-evolved/tree/7ce326fc0e5cd678444b5f0d8d1eeace121bdf0d/patches)
uses the WRC 3 aspect detector and its own X11 full-screen guard.
WRC 3 and WRC 4 reuse the MIT `test-skip-draw` patch from those games for
software cache preparation. The sparse drawing switch leaves normal play
and GPU rendering unchanged.
The [TOCA Race Driver 3](https://github.com/PipeKnight/toca-race-driver-3/tree/75c8a5c5ee3d904b5ecff38d53df4014cd5f8222/patches)
profile adapts the MIT engine-blend, rolling-engine, live-pitch,
engine-recovery, voice-trace, stereo-bus and bus-state changes to the two
SPU2 mixers. Its optional live engine
signal follows both master volumes and stays out of guest RAM and reverb.
Re-keying both source loops clears the previous pitch history.
The same game's `toca-reflections` fix uses ps2nr's VU1 issue clock to
delay reads of the P register in the affected reflection program.
Its `spu2-envx-preview` and `spu2-checkpoint-blocks` patches define the
older TOCA checkpoint layouts. The profile restores their pending envelope
reads and buffered block flags while writing the current ps2nr format.
TOCA 2 also recognises the two-pad v12 Android checkpoints and the shorter
VU record in v11. Auto Modellista can read the older v11 records with an
echo pair per core. Its v14 saves include both reverb filters and buffered
ADPCM flags for continuous audio after F8.
The [Enthusia](https://github.com/PipeKnight/enthusia-professional-racing/tree/6ca3947ef70260f8176d7ac9350ec1212b4b110f/patches)
and [Rumble Racing](https://github.com/PipeKnight/rumble-racing/tree/ddc28c29db9a3bc116f8d812a8e44a82cceef5ca/patches)
projects are the source of the MIT `late-depth` changes, WRC (2001) of
`late-sun` and Racing Battle: C1 Grand Prix of `late-count`. They are part of the
engine now and wait for a game to name its addresses, as described in
[late depth values](docs/late-depth.md). `PS2_LATE_DEPTH=0` keeps the
synchronous read.
R: Racing Evolution, Kaido Battle 2 and The Fast and the Furious also
use the controller list. R: Racing Evolution keeps port swaps in game;
the settings window explains where to change them.
[Kaido Battle 2](https://github.com/PipeKnight/kaido-battle-2/tree/555f7a63cc5a47afda21cca72e040f7764cac6e9/patches)
adapts PipeKnight's MIT strip-blocks, draw-shortcuts and setup-pixels
changes to ps2nr's packed triplets, shared depth pages and per-level
texture checks. `PS2_STRIP_BLOCKS=0` disables the eight-triangle setup.
The game's archived tile, shape and triplet patches credit ripsnort.
Racing Battle, Rumble Racing, The Fast and the Furious, WRC 3 and WRC 4
share this path. The [WRC 3 strip patch](https://github.com/PipeKnight/wrc-3/blob/3f708074d9d0696a70dc9bef9fcf5ae048f06dc4/patches/strip-blocks.patch)
supplies PipeKnight's widescreen instrument check for WRC 3 and 4 and
the Enthusia project's `ps2striporder` test, extended here to 6× and 8×.
All three WRC profiles adapt PipeKnight's MIT `road-joins-index`,
`gs-decode-locality` and `track-runtime` changes from that revision.
Road links use the first shape of each setup. On integrated Intel GPUs,
8×8 texture decoding keeps partial rows linear and preserves road mipmaps.
The repeated-entry switch applies to synchronous EE translation; asynchronous
translation keeps ps2nr's interpreter fallback and cache lookup.
Ten profiles use PipeKnight's MIT [Bomberman Kart texel rounding](https://github.com/PipeKnight/bomberman-kart/tree/eb7936a58a5f138a9920ecc7acd9544d76924137/patches)
for fixed UV coordinates, after the hardware shader's subpixel adjustment.
Six also adapt `exact-lines.patch` and its `ps2linetest`, preserving the
current zero-length line check.
Battle Gear 3 and Rumble Racing adapt PipeKnight's MIT
[VU0 fast calls](https://github.com/PipeKnight/battle-gear-3/blob/b2c84c3b43759978150663c79f860cd8129f4a7e/patches/vu0-fast-calls.patch).
The generator checks entry registers and subroutine keys before skipping a
rollback copy. It counts incoming edges to keep the step limit on loops
and their successors, and retains ps2nr's vector arithmetic and VU1 guards.
The profiles with the updated controller ports adapt PipeKnight's
[Wangan Midnight GPU fallback](https://github.com/PipeKnight/wangan-midnight/blob/8f391f60a6dc7c1e1140879f29a3fb4c18e47be3/patches/no-software-card.patch)
to the hardware-only probe and multiline notifications. Enthusia and
[Kaido](https://github.com/PipeKnight/kaido-battle-2/tree/b028623253a9da9f4d26b8b9c32acb8ef17f74ed/patches)
log graphics waits during slow seconds. [Wangan Midnight](https://github.com/PipeKnight/wangan-midnight/tree/b0cf188b2efd5aaed039ba75601552f397515204/patches)
also logs these waits and adapts its driving keys and startup hint to
ps2nr's controller mappings and notifications. Wangan Midnight uses the same borderless X11 fallback and window geometry
test as WRC Rally Evolved, matching PipeKnight's MIT
[fullscreen patch](https://github.com/PipeKnight/wangan-midnight/blob/60b8bfeabba92331b7d6ba0f4b6f3e523c9ee713/patches/fullscreen-guard.patch).
The fallback and its test are part of the engine now, so every game has them.
[Initial D's launcher](https://github.com/PipeKnight/initial-d-special-stage/blob/5f1fe0ee00640c57deba2ae617a0f25c9f2bf42e/tools/desktop.py)
uses the WRC dispatch fallback for programs with incomplete entry lists.
On hosts using synchronous EE compilation, a repeated miss can switch that
entry to the interpreter when `PS2_EE_LIVE_REPEATED_INTERPRET=1`.

All profiles share the SDL startup and frame clock from
[Battle Gear 3](https://github.com/PipeKnight/battle-gear-3/tree/d1ca7e5ca21008a1d7cb78accc81037d7b1b486d/patches)
(`sound-driver.patch` and `silent-clock.patch`, MIT). A missing sound driver
leaves video and controllers available. The clock uses ps2nr's PAL and
fractional NTSC field periods. Both TOCA games and Tokyo Xtreme Racer 3
also use Rally Evolved's interrupted download recovery. The TOCA games
validate the job count before compiling the CHD reader.
The nine setup profiles serialize library installation with an operating
system file lock so overlapping downloads cannot create nested folders.
The [Kaido Racer 1.0.2 profile](https://github.com/PipeKnight/kaido-battle-2/commit/2620eb3a87a3e7ecac0a520474c33b6d2867a9ce)
uses the common ps2nr generator 34 without the extra immediate operand
guard. The game withdrew the five vector patches pending race tests and
the sound recovery worker after a shutdown crash. Silent startup remains
available through the common SDL code.

These profiles adapt the following MIT patches from PipeKnight's game
repositories. The original patches and author credits remain in each game.

* [Kaido Racer](https://github.com/PipeKnight/kaido-battle-2/tree/2620eb3a87a3e7ecac0a520474c33b6d2867a9ce/patches) restores the saved video rate.
* [Initial D](https://github.com/PipeKnight/initial-d-special-stage/tree/12b8220b234bf6d083060922e9e4c42a35e27f3c/patches), [Racing Battle](https://github.com/PipeKnight/racing-battle-c1-grand-prix/tree/5c66b80bc4994f4f6e309b04859648ca4113e399/patches),
  [Enthusia](https://github.com/PipeKnight/enthusia-professional-racing/tree/651a90af2e8303be15af8e66076d0e2e26c6f036/patches), Kaido Racer and
  [Battle Gear 3](https://github.com/PipeKnight/battle-gear-3/tree/d1ca7e5ca21008a1d7cb78accc81037d7b1b486d/patches) prepare VU1 programs through the live
  compiler. Racing Battle adds the immediate operand guard to ps2nr's
  generator, retaining its rounding, division and jump handling. Its patch
  notes credit exoteric33 and ripsnort. Initial D keeps the common generator
  after withdrawing its five vector patches. Racing Battle keeps stream
  diagnostics without the withdrawn VIF shortcut.
  Battle Gear uses the
  R: Racing alignment rule for VU0 sums with ps2nr's sticky overflow flags.
* [Tourist Trophy](https://github.com/PipeKnight/tourist-trophy/tree/9b699e4acefbe6deb9cc0db178023010581a45fd/patches) uses the rewritten EE arithmetic
  and SPU2 envelope patches from 1.0.0. Its profile keeps ps2nr's FCR31,
  MADD and RSQRT rules. [R: Racing Evolution](https://github.com/PipeKnight/r-racing-evolution/tree/837a1f5a3eb3b9054d3f43443dbb38201496c0ea/patches) shares the
  envelope timing with its own mixer level. R: Racing, Kaido and Initial D
  remove cancelled IOP alarms, following João Alano's finding.
* [Sega Rally 2006](https://github.com/PipeKnight/sega-rally-2006/tree/dc2a3d904095cd90e714b6c81014462c83e17bb0/patches), [Tokyo Xtreme Racer Drift](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/tree/c514c65f5ceb2e09f472a1f7b9b68c528bc4c728/patches),
  [Tokyo Xtreme Racer Zero](https://github.com/PipeKnight/tokyo-xtreme-racer-zero/tree/c4cf9f422ef5a7b5fa10a84064df620b40a3ce46/patches), R: Racing, Tourist Trophy and
  [WRC Rally Evolved](https://github.com/PipeKnight/wrc-rally-evolved/tree/e34ac733df77fa8414f0d805353137a5b030a75f/patches) switch away from slow GPU uploads.
  [Rumble Racing](https://github.com/PipeKnight/rumble-racing/tree/20896cf64ddd287384d4f8b158d50b3e485b0bd3/patches) also adapts the helper wait to the Windows
  message loop and aligns thread data to 16 bytes.
* [Tokyo Xtreme Racer Drift 2](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/tree/00cdacfdec9dd2c594cabfc0deec04176f79dc6f/patches) stages library downloads
  before installation, reuses verified archives and reports setup progress.
  [Tokyo Xtreme Racer Zero](https://github.com/PipeKnight/tokyo-xtreme-racer-zero/tree/dc41131142bc6fb345fbc992781506a2d8cbf1af/patches)
  and [Tokyo Xtreme Racer 3](https://github.com/PipeKnight/tokyo-xtreme-racer-3/tree/8541bdef9be8818cea0751325da65be35e1f054e/patches)
  use those same download, translator and Ninja progress steps. Racer 3
  also adapts PipeKnight's MIT upload fallback to the ps2nr GPU and CMake files.
  Rally Evolved uses the same installation checks and reports progress
  for its translator, runtime and two game builds separately. Both keep
  ps2nr's path handling, compiler configuration checks and slow upload fallback.
  R: Racing, Sega Rally, Drift and Zero also adapt Rally Evolved's
  `speed-52-complete-downloads.patch`. All six check for the library and
  both wgpu headers even when the translators are already built. They
  validate `PS2_JOBS` before building any tools.
* Rally Evolved, [WRC 3](https://github.com/PipeKnight/wrc-3/tree/9e4b40f12f07453ed0b1462dfe1e80f5f615cb3c/patches), [WRC 4](https://github.com/PipeKnight/wrc-4/tree/0d6151ac8759ccf93935517625297de340e46bf3/patches) and
  [The Fast and the Furious](https://github.com/PipeKnight/the-fast-and-the-furious/tree/1ee0df67ae4b2b6f744157cb17003a80f737a5c3/patches) defer extra graphics programs
  until the first pictures. The worker stops before device shutdown.
  The Fast and the Furious caches DXC results and tries Vulkan before
  falling back to FXC, unless the player explicitly selects a backend.
  Its [alarm patch](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/alarm-cancel.patch)
  by PipeKnight (MIT), based on João Alano's fix in gt4-staticrecomp
  (`3254ddb`), removes cancelled IOP alarms immediately. The profile adapts
  the CMake target to ps2nr and keeps the test of 10,000 cancellations.
* Rumble Racing also uses the community controller database, alarm
  cancellation, VU0 sums with sticky overflow and VU1 preparation above.
  R: Racing adds setup progress and adapts PipeKnight's SDL recovery
  (after João Alano's device-loss report) to named devices and microphone
  capture. It waits for the worker on normal return. On immediate process
  exit it leaves SDL running if the device is still opening after a second.
  The shutdown test holds a simulated open until the timeout and waits
  for the worker to finish using the simulated device before teardown.
* [Sega Rally 2006](https://github.com/PipeKnight/sega-rally-2006/tree/5552d371bb725f1830f0509708bc5f8077344608/patches)
  uses PipeKnight's MIT setup progress patches shared with Drift 2.
  The scripts retain ps2nr's runtime target selection, library checks,
  installation locks and job limits.
* [Tokyo Xtreme Racer Drift](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/tree/4308752916600416cfb159222711dcb6512c29dd/patches)
  uses the same PipeKnight MIT setup patches as Sega Rally 2006 and Drift 2.
  The SDK check simulates successful and failed Ninja builds with progress on and off.

The Wangan profile adapts
PipeKnight's [disc type patch](https://github.com/PipeKnight/wangan-midnight/blob/c242b92b17934cf198d92e3faae83198b54d4d9f/patches/disc-type.patch)
to both the IOP import and the EE drive service. Both report a PS2 CD for
`PS2_DISC_TYPE=cd` and a DVD otherwise. The `ps2cdvdreadytest` and
`ps2cdvdstreamstattest` targets check these responses without a disc.
The WRC profiles adapt the
[driving keys and camera tests](https://github.com/PipeKnight/wrc-3/tree/99dc0ded489b85e86b4c5f63f0896c301542ea81/patches)
to ps2nr's controller bindings. The [WRC 3](https://github.com/PipeKnight/wrc-3/tree/8f9b89cc64e25880049fd7b22a2b50d60d7a93ef/patches)
and [WRC 4](https://github.com/PipeKnight/wrc-4/tree/0ae046b530e9b896e84c5c99fd3b5da9125e09c3/patches)
profiles integrate the five-second menu hint with the existing notices
and count graphics waits in both readback paths for slow-frame reports.
[Rally Evolved](https://github.com/PipeKnight/wrc-rally-evolved/tree/9307eef66e942890799772ef6ad9cd7314ac6db6/patches)
also offers fast opening in F1. Its [startup hint](https://github.com/PipeKnight/wrc-rally-evolved/blob/19a9c44c4ad2b26c45b398b6218b7f9dd8708bbf/patches/speed-47-start-hint.patch)
waits for other notifications to clear. Its [slow-second diagnostics](https://github.com/PipeKnight/wrc-rally-evolved/blob/ce39d912059c295c86a48fdb419844f84181920b/patches/speed-48-slow-seconds.patch)
count waits for both direct and queued readbacks. [Rumble Racing](https://github.com/PipeKnight/rumble-racing/tree/757c28b771464f8ba0ca944518ba1e05cb8e130a/patches)
uses its two-view timing patch with separate copies for each 32-bit depth
read and explicit fences on renderer and save-state changes. Its
[driving keys, startup hint and wait diagnostics](https://github.com/PipeKnight/rumble-racing/tree/c038d42069111b4dce844200371cad0d288ea141/patches)
retain right-stick acceleration and braking, left-stick control in the air
and gamepad mappings. Wait times include both deferred depth views.

The shared host adapts PipeKnight's MIT [Battle Gear 3 patches](https://github.com/PipeKnight/battle-gear-3/tree/d1ca7e5ca21008a1d7cb78accc81037d7b1b486d/patches)
`sound-driver.patch` and `silent-clock.patch` (Samir Nuri and exoteric33
credits in [LICENSE](LICENSE)). Video and controllers can start without
an audio driver. The fallback clock uses the host's deadline wait and
PAL or fractional NTSC field period. Configure with `-DPS2_REQUIRE_SDL2=ON`
to build `ps2startsdltest` and `ps2frameclocktest` without game code.

IOP alarm cancellation follows João Alano's finding in
`moesuito/gt4-staticrecomp` (3254ddb) and PipeKnight's MIT
[Initial D regression case](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/alarm-cancel.patch).
The shared runtime also drops inactive entries when reading older saves.
`ps2thbasetest` exercises both cancellation calls, duplicate alarms, rearming
and the size of the saved IOP library section.

The disk state loader adapts PipeKnight's MIT
[Kaido Battle 2 rate fix](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/rate-after-load.patch).
It follows the saved CRT mode unless the current run forces PAL or NTSC,
retains the saved rate before the first mode switch and scales the remaining
time to the next V-blank. `ps2stateratetest` checks the restored rate and
deadline. Run-ahead rollback keeps the exact in-process timing.

The shared loader also uses PipeKnight's MIT
[WRC 3 pad refresh](https://github.com/PipeKnight/ps2nr/blob/12de47d4b3db227b66566616b9ac628f04951cfb/profiles/wrc-3.diff#L5621-L5634).
It sends the current buttons, sticks and pressure on the first input poll after a
disk load. Replays supply their recorded inputs. Bomberman Kart keeps its
120-field allowance for detecting saved players at startup.

The [Auto Modellista 1.0.0 startup changes](https://github.com/PipeKnight/auto-modellista/tree/f5b7586e1efdff8149e8b1ea570eb02559d2ede1)
use ps2nr's multiline notices and hardware-only probe. The five-second
F1 hint waits for the twelve-second software-rendering warning to clear.
The same MIT source supplies the Select + L3 shortcut, mixer gain and
audio headroom controls. The gain applies to host output only, leaving
the guest audio buffers and the original 0 dB mix unchanged.
Auto Modellista's controller test adapts PipeKnight's MIT
[Tokyo Xtreme Racer 3 menu test](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/c615b21645566dc2364e22a8d4dbf31ab3232d6d/patches/ps2-native-recomp-wheel2-menu-test.patch).
It exits enhanced settings with Start and checks that Square reaches the game.
The [Sega Rally first-page depth probe](https://github.com/PipeKnight/sega-rally-2006/blob/f7ad338bc4dad85b668fc80528b19fd57abfe87c/patches/ps2-native-recomp-zzzzzzz-queue-depth.patch)
uses the four pending slots and falls back to an immediate copy when
all slots are busy. Both TOCA titles and all four Tokyo Xtreme Racer
profiles use the same deferred VU0 flag writes as R: Racing Evolution.
These MIT adaptations retain the original Samir Nuri and exoteric33
credits. PipeKnight's [R: Racing Evolution arithmetic tests](https://github.com/PipeKnight/r-racing-evolution/blob/9eea9504d1ea6ca94eaa27b71bf6183737e65078/scripts/check_vu0_add.py)
identified a VU0 overflow when the host rounds towards zero. The shared
vector helpers now check the largest finite host result with the scalar
PS2 arithmetic and keep exact cancellation positive. `tests/vu0_rounding.py`
checks generated register writes and flags under all four rounding modes.
R: Racing Evolution, Sega Rally 2006 and Tokyo Xtreme Racer 3 also use
PipeKnight's [VU0 exit flags](https://github.com/PipeKnight/r-racing-evolution/blob/4be5bcbcb8307f5df1836187c4ca6fd9477885da/patches/ps2-native-recomp-zzzzzz-vu0-exit.patch).
The profiles preserve ps2nr's VU1 pipeline handoff and memory mask and
use a separate generator version for the changed VU0 code.
The optional RetroAchievements integration pins rcheevos at
`1376722fa59c223a7e7e79edc978e1c5fb6f74aa` (see `host/rcheevos-LICENSE.txt`).
Set `RECOMP_NO_RA=1` to configure offline without that optional library.
The exporter uses the RetroAchievements IDs and title checks from PipeKnight's
MIT game patches, including [TOCA 2](https://github.com/PipeKnight/toca-race-driver-2/tree/main/patches)
and [Tokyo Xtreme Racer Drift](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/tree/main/patches).
Games without a confirmed ID require an exact normalized PS2 title match.
The standalone backend accepts no achievement set without a game profile.

`python scripts/export_backend.py GAME FULL_COMMIT OUTPUT.zip` exports a reproducible,
title-specific SDK using committed files only. The game projects pin its SHA-256.
Profiles are adapted from the MIT patches in PipeKnight's local game projects named
by their file stems. Auto Modellista includes the US garage hooks adapted by PipeKnight
from [Cyberbonzo's Ally](https://github.com/Cyberbonzo/auto-modellista-ally)
(`3cc031d35821cab71db39c08e11c13099311262a`, MIT; `ally/LICENSE` in the export).
The scripted SDL mouse input for package tests is adapted from PipeKnight's
[Auto Modellista window code](https://github.com/PipeKnight/auto-modellista/blob/2c29d34931f52605d38cbb47d10c241000fad5ba/host/window.cpp) (MIT).
The same [MIT game revision](https://github.com/PipeKnight/auto-modellista/tree/2c29d34931f52605d38cbb47d10c241000fad5ba)
supplies the aspect and HUD logic, graphics preferences, menus and display tests.
The profile adapts the game's WebGPU error scopes and resource swaps to ps2nr's
renderer, retains full-frame readbacks and combines the game's WGSL versions
of AMD FidelityFX CAS, Timothy Lottes' CRT filter and Hyllian-style scanlines
with ps2nr's overscan, deinterlacing and queued presentation.
The common depth readback follows the same game's `trip_read` fix. It reads
whole pixels in batches that fit the current staging buffer and checks how
many bytes the most recent transfer saved.
These changes build on pharmerdan's [Auto Modellista Enhanced](https://github.com/pharmerdan/auto-modellista-enhanced/tree/ba7dc0cb6ce9d21982b2049fb6dd9813745047a4)
and the projection locations documented by nemesis2000.
The IOP thread tests and `TH_SELF` start checks adapt PipeKnight's MIT
[thread-start patch](https://github.com/PipeKnight/battle-gear-3/blob/84b43be5e4bf677e71e9b386605089e5dab7b0aa/patches/ps2-native-recomp-iop-thread-start.patch).
The runtime keeps the snapshot's argument copying and wait-list cleanup.
The Tourist Trophy profile adapts PipeKnight's MIT
[menu-hold and resume-input patches](https://github.com/PipeKnight/tourist-trophy/tree/95a38f44a0962db23276abb5c60ed80097e8c699/patches)
to the current controller menu and uses the common disk-load refresh so that
temporary run-ahead restores leave the input latch alone.
Battle Gear 3 and Rumble Racing use PipeKnight's MIT
[VU0 shared exit patch](https://github.com/PipeKnight/battle-gear-3/blob/84b43be5e4bf677e71e9b386605089e5dab7b0aa/patches/vu0-fixed-jumps.patch).
The profiles give the generator a distinct cache version and run the shared
exit tests alongside the snapshot's live compilation tests.
The [WRC 3](https://github.com/PipeKnight/wrc-3/tree/e001a2ce6a/patches)
and [WRC 4](https://github.com/PipeKnight/wrc-4/tree/184b8fae48/patches)
profiles adapt PipeKnight's camera and aspect ratio patches to both display paths.
The [WRC: Rally Evolved patches](https://github.com/PipeKnight/wrc-rally-evolved/tree/9e0cdcfbad77edbf3ea6833d6d0be8d58c467d8b/patches)
by PipeKnight (MIT) supply the road filtering, strip joins, projected shadows
and headlamp depth checks. The profile keeps ps2nr's fixed-point mip weights,
partial texture decodes, framebuffer reads and deferred depth writes. The
`ps2wrcroadtest` target checks synthetic strips and headlamp passes on the GPU.
The staged card writer and controller detection come from the MIT patch sets for
[Wangan Midnight](https://github.com/PipeKnight/wangan-midnight/tree/b556c27071/patches)
and [The Fast and the Furious](https://github.com/PipeKnight/the-fast-and-the-furious/tree/d6bab3e3b1/patches).
Wheel pressure calibration leaves digital button presses at full pressure.
The `pad_buttons` line in `keys.ini` comes from the gamepad button patch of the released
games (MIT, PipeKnight), for example
[Tourist Trophy](https://github.com/PipeKnight/tourist-trophy/tree/main/patches).
The engine reads it as today's `pad_` lines.
The Steering wheel page of F1 comes from the
[Enthusia Professional Racing wheel page patch](https://github.com/PipeKnight/enthusia-professional-racing/blob/2987c60/patches/wheel-page.patch)
(MIT, PipeKnight). Here every game has it, with the names of the console's buttons or a table of its own actions.
That it always finds a way on, whatever the wheel is like, comes from
[its later patch](https://github.com/PipeKnight/enthusia-professional-racing/blob/8f50f2c/patches/wheel-page-ways.patch)
(MIT, PipeKnight), and that the steering counts from the middle of its axis from
[a third one](https://github.com/PipeKnight/enthusia-professional-racing/blob/d873c79/patches/wheel-centre.patch) (MIT, PipeKnight),
with its later repair.
The page "Sticks and triggers" of F1 comes from the
[Enthusia Professional Racing analog feel patch](https://github.com/PipeKnight/enthusia-professional-racing/blob/2987c60/patches/analog-feel.patch)
(MIT, PipeKnight). The triggers can be set in every game, the left stick where a game's own curve is known.
That Auto takes no notice of pictures during which vector programs are still being compiled comes from
[TOCA Race Driver 3](https://github.com/PipeKnight/toca-race-driver-3) (61414bf; MIT, PipeKnight).
The picture format in F1 comes from
[WRC II Extreme](https://github.com/PipeKnight/wrc-2-extreme) (MIT, PipeKnight): 4:3, 16:9 or, in a game with a camera adapter
(`runtime/include/ps2/wide_game.hpp`), the wide camera, which shows more and stretches nothing. It is `picture_format = 4:3`, `16:9` or
`wide` in `keys.ini`. An older `widescreen` line still counts. `PS2_PICTURE_FORMAT` with the same words counts for one run and locks the
line in F1. With `PS2_PICTURE_FORMAT_KEEP=1` it is the player's choice from now on.
The start window for Windows (`scripts/StartWindow.cs`) comes from my ports of WRC: Rally Evolved,
[WRC II Extreme](https://github.com/PipeKnight/wrc-2-extreme), [Kaido Battle 2](https://github.com/PipeKnight/kaido-battle-2) and
[Rumble Racing](https://github.com/PipeKnight/rumble-racing) (MIT, PipeKnight). New here: it reads and writes the same `keys.ini` as F1,
and the list of its settings is made from the engine's source. The choice of the folder (`scripts/GameFolder.cs`) comes from
WRC II Extreme and Kaido Battle 2 too, and the quick look into the disc image (`scripts/DiscImage.cs`) from the start programs of twelve of my ports.
The start program that uses them (`scripts/StartProgram.cs`) is the common form of those in WRC 3, WRC II Extreme, Rumble Racing,
Enthusia Professional Racing and Kaido Battle 2 (MIT, PipeKnight), and `scripts/portable.ps1 -ForGame` has what the packages of these
games changed in the tool installer.
The choice of 50 or 60 pictures a second comes from the
[Bomberman Kart rate choice patch](https://github.com/PipeKnight/bomberman-kart/blob/main/patches/rate-choice.patch)
(MIT, PipeKnight). A European game can have it when its clocks can follow another pace. Its port gives the program
`--rates FILE`, where each line names a word that holds a time: address, value at 50 and value at 60, all hexadecimal.
F1 then has the line "Pictures a second", which counts from the next start on (`hz = 50` or `60` in `keys.ini`; `PS2_HZ` wins).
The video mode stays the game's own, so the picture keeps all its lines. A quick save made at one rate goes on at the other.
The mix headroom on the F1 Sound page (`mix_headroom_db = 0`, `3`, `6`, `9` or `12` in `keys.ini`)
comes from the released games' sound headroom patch as well (MIT, PipeKnight) and from the
Auto Modellista profile. It turns the whole mix down before it is cut to 16 bits, so loud
moments keep their shape. The console's own numbers and 0 dB stay as they are.
Launchers that set `PS2_EE_LIVE_DRAIN=1` for first-run preparation can set
`PS2_EE_LIVE_DRAIN_SECONDS` from 1 to 3600 (default 60) to finish compiling
unpacked code before the preparation process exits. `PS2_VU_LIVE_DRAIN=1` does
the same for vector programs, with `PS2_VU_LIVE_DRAIN_SECONDS` (default 1800).
Both are the seconds without a single finished file, not the time in all, so a
slow computer gets as long as it needs. Time asleep does not count.

Clone `https://github.com/PipeKnight/ps2nr.git` beside the game repository or set
`PIPEKNIGHT_PS2_SOURCE` to the checkout. The game selects its own commit and profile.
Profiles under evaluation do not imply that a game has switched its release builds.

## Original snapshot documentation

Turns a PS2 game disc you own into a native Windows or Linux program by static recompilation: the code of the PS2's
main processor is translated to C++ and compiled, and the rest of the console is emulated. 95 games work as far as they
have been tested, 35 of them out of the box, with no game-specific code in the runtime. God of War II has been played from start to
end. **This project is at an early stage** and still changes a lot.

**How it works, from the disc to the picture: [read the explanation](#how-it-works).**

Questions or a game to report? [Join the Discord](https://discord.gg/FmfGys9a6c).

Built on [ps2-web-recomp](https://github.com/snuri00/ps2-web-recomp) by Samir Nuri (MIT).

**35 games ran out of the box, with no game-specific code in the runtime:** God of War, Gran Turismo 4, Tekken 4, The King of Fighters XI, God Hand, Ecco the
Dolphin: Defender of the Future, The Super Dimension Fortress Macross, Armored Trooper VOTOMS, Ben 10: Alien Force, Samurai
Western, Thunder Force VI, Raiden III, Heavenly Guardian, Shin Megami Tensei: Nocturne, Persona 4, Tales of the Abyss, Digimon World Data Squad, Football Kingdom, College Basketball 2K5, Castlevania: Lament of Innocence, Auto Modellista, Viewtiful Joe, Hudson Selection Vol. 4: Takahashi Meijin no Boukenjima, Robot Alchemic Drive, Altered Beast, Mister Moskeeto, Twisted Metal: Head-On, Quake III Revolution, Sonic Heroes, Return to Castle Wolfenstein: Operation Resurrection, SpongeBob SquarePants: Battle for Bikini Bottom, Tony Hawk's Pro Skater 3, Peter Jackson's King Kong, No One Lives Forever and Red Faction. *Out of the box* means nobody changed anything for these games: the
tool recompiled the disc as it is, and the game played (as far as it has been played, see [*What runs*](#what-runs)). Gran Turismo 4 needs one small build step that
unpacks its program; the runtime has no code for it.

**The goal is a universal tool:** any PS2 game, recompiled the same way, with no work for each game. When a game doesn't run
yet, the fix goes into the tool, so it helps every game.

**Don't expect every game to work on the first try.** Only about a hundred games have been tried so far, and each game uses the
console a little differently, so many still stop at a black screen, crash, or play with missing sound or wrong pictures.
When a game doesn't work, please send me a report (see [*Playtesters wanted*](#playtesters-wanted)): every report shows
me what to fix next, and one fix often helps several games at once.

Want to help? The [pinned issue](https://github.com/exoteric33/ps2nr/issues/178) lists tasks anyone can pick up, speed work included.

## What it does

- **Turns your disc into a PC game:** in the app, choose the disc image, press *Build*, then *Play*. You get a program of
  its own with a desktop shortcut. The app downloads its own build tools, so nothing has to be installed.
- **Windows and Linux**, drawing through Direct3D 12 or Vulkan.
- **Keyboard and mouse or a game controller**, with a quick menu (F1) and keys you can change.
- **Saving:** quick saves (F5 and F8) and the game's own memory card saves.
- **A clearer picture:** sharper text and HUD, smoother edges, picture styles to switch between (F2), and twice the
  resolution on a strong graphics card.
- **Widescreen and other patches** from PCSX2's community, picked in the app.
- **Smooth sound** when a game runs below full speed: it is stretched instead of chopped.
- **Nothing left out:** game code the first build did not see is translated while you play and kept for the next start.
- **One file to take along:** *Make one file* packs your built game and its disc into one file for another PC.

## How far it is

Still early: the project went public on 28 October 2026. God of War II has been played from start to end. 80
other games play as far as testers got, among them God of War, Gran Turismo 4, Resident Evil 4, Silent Hill 2,
Shadow of the Colossus and Tekken 4 (the full list is in [*What runs*](#what-runs)). Most PS2 games have not been tried
yet, and some still stop at a black screen or crash. 54 of the 55 programs of a free PS2 test suite print exactly what a
real console prints. Since v0.1.0 there is a new, much faster way to draw the picture: see [*Two ways to draw*](#two-ways-to-draw).

## Why recompile instead of emulate

An emulator works like a whole PS2 inside your PC: while you play, it reads the game's code piece by piece and works out
what each piece means. This project does the biggest part of that work once, before you play: it translates the code of
the PS2's main processor into C++ and compiles it into a normal program. That gives you:

- **A real PC program for each game**, with its own shortcut, instead of an emulator with a game loaded into it.
- **No translating while you play:** the main processor's code is already translated, so the PC does not have to work
  it out piece by piece. That part is fast, but it is only a small part of the work (see below).
- **A game whose code can be changed:** fixes and improvements can go right into the game itself, not only around it.
  That is what opens the door to the ideas below.

### Two ways to draw

*From the original project's notes. This renderer is not part of ps2nr.* **New in v0.1.0: a much faster renderer.** PCSX2's graphics code is now built in, and the game's main code is still recompiled. The God of War fights I tested run more than twice as fast as before on my Intel laptop, and more than four times as fast at 4x resolution on an RTX 3070 Ti. It's new and off by default, so tell me if something looks wrong.

Under the hood, the rest of the console (graphics chip, vector units, sound, disc, controller, memory card) is rebuilt
in a runtime. My own renderer draws with WebGPU (wgpu-native, on Vulkan or Direct3D 12). [How that works](#the-graphics-chip).

## Ideas for later

Not promises, just where this can go:

- **More in the quick menu (F1):** resolution, picture look and 16:9.
- **60 fps** for games that run at 30, where the game allows it, and **mods** that change the game's code directly.
- **Faster than PCSX2** in every game, so more games reach full speed on built-in laptop graphics.
- **The Steam Deck and other handhelds:** Linux already works; it needs testing there.
- **More games:** every report shows me what to fix next.

## Offline runtime inspection

Developers can request exact screenshot frames and opt-in EE RAM window captures for repeatable offline recompilation
work. See [`docs/aot-window-capture.md`](docs/aot-window-capture.md). Capturing RAM does not itself prove that a
translated cache is complete or correct; the offline build and cache validation must establish that.

## What runs

Tried with real discs (mine are mostly US releases), as far as each was played; known problems are named in the row:

| Game | How far | Tested by |
|---|---|---|
| God of War II | **played from start to end**, with a game controller; keyboard and mouse work too, and so do quick saves and the game's own save | petarsti |
| God of War | plays well, not played through yet: from power-on through the menus and the opening film into the first fight on the ship, also in 16:9 | me |
| Gran Turismo 4 | plays well, not played through yet: from power-on through the film and the menus, and a whole race played | me |
| Resident Evil 4 | plays well, not played through yet: the menus, the opening, Leon in the forest | me |
| Silent Hill 2 | plays well, not played through yet: the opening at the rest stop and about 20 minutes of play from there but works fine| me |
| Shadow of the Colossus | plays well, not played through yet: played like 30 minutes that went very well | me |
| Grand Theft Auto III | plays well, not played through yet: from power-on through the first mission, and the game's own save and load work, also in 16:9 | Chewing_Character, me |
| Grand Theft Auto: Vice City | plays, not played through yet: from power-on through the opening film, the first streets and the first mission ("An Old Friend") | me |
| The Super Dimension Fortress Macross | plays well, not played through yet: menus and gameplay at about 60 fps (Windows 11, a laptop with Intel graphics, a game controller; [#3](https://github.com/exoteric33/ps2nr/issues/3)) | omegakatana92 |
| The King of Fighters XI | plays well, not played through yet: works perfectly | TsimpleD (Reddit) |
| God Hand | plays well, not played through yet: as far as the casino hub, no problems so far | theraineydaze (Reddit) |
| Tekken 4 | plays well, not played through yet: fights in Story Battle at 60 fps, only a short stutter when a fight starts (Windows 11, a Radeon RX 6800 XT, keyboard and mouse; [#8](https://github.com/exoteric33/ps2nr/issues/8)) | DevCrashDay |
| Tekken 5 | plays well, not played through yet: first a black screen, reported and tested by DevCrashDay and UserGit-2021 ([#6](https://github.com/exoteric33/ps2nr/issues/6)); after the fix I played a fight on Linux; a tester later played every mode for over 30 minutes at 60 fps, but the bonus games Tekken 3 (Arcade History) and Tekken: Devil Within close the program | DevCrashDay, UserGit-2021, me, Bugra06 |
| Armored Trooper VOTOMS (Japan) | plays well, not played through yet: the tutorial and the first mission at about 60 fps, and saves work; it slowed down once, the first time a new part loaded (Windows 11, a laptop with Intel graphics, a game controller; [#5](https://github.com/exoteric33/ps2nr/issues/5)) | omegakatana92 |
| Ben 10: Alien Force | plays well, not played through yet: works very well, no problems so far | Travani |
| Samurai Western (Europe) | plays well, not played through yet: from the opening film into the game at 49 to 60 fps, with short slowdowns while new parts appear; the US disc gets there too but slows down more (Windows 11, a laptop with Intel graphics, a game controller; [#19](https://github.com/exoteric33/ps2nr/issues/19)) | omegakatana92 |
| Thunder Force VI (Japan) | plays well, not played through yet: to the second boss, smooth (Windows 11, a laptop with AMD graphics, a game controller; [#21](https://github.com/exoteric33/ps2nr/issues/21)) | Pacioso |
| Raiden III | plays well, not played through yet: to the second stage, smooth (Windows 11, a laptop with AMD graphics, a game controller; [#25](https://github.com/exoteric33/ps2nr/issues/25)) | Pacioso |
| Heavenly Guardian (USA) | plays well, not played through yet: to the first boss, smooth (Windows 11, a laptop with AMD graphics, a game controller; [#28](https://github.com/exoteric33/ps2nr/issues/28)) | Pacioso |
| Ecco the Dolphin: Defender of the Future (USA) | plays well, not played through yet: the first level, smooth (Windows 11, a laptop with AMD graphics, a game controller; [#30](https://github.com/exoteric33/ps2nr/issues/30)) | Pacioso |
| Shin Megami Tensei: Nocturne (USA) | plays well, not played through yet: through the opening films to the subway, where you take control, at 60 fps (Windows 11, an RTX 3080, keyboard and mouse and a game controller; [#54](https://github.com/exoteric33/ps2nr/issues/54)) | dguillot-gh |
| Persona 4 (USA) | plays well, not played through yet: booted right in and played until you get home and take control, with a small hitch now and then (Windows 11, an RTX 3080, a game controller; [#52](https://github.com/exoteric33/ps2nr/issues/52)) | dguillot-gh |
| Crash of the Titans (USA) | plays well, not played through yet: about 6 minutes from power-on; gameplay, a cutscene and saving work, the cutscene at 60 fps with good sound | me |
| Devil May Cry | plays well, not played through yet: from power-on through New Game and the opening scenes into Mission 1, about 50 fps; fights, saving and later missions not tried ([#16](https://github.com/exoteric33/ps2nr/issues/16)) | me |
| Zone of the Enders (USA) | plays well, not played through yet: from power-on through the film and the menus into the first battle ([#24](https://github.com/exoteric33/ps2nr/issues/24)) | Pacioso, me |
| Robotech: Battlecry | plays, not played through yet: from power-on through the memory card save into the first mission; a tester saw sound stutter and frame drops when characters speak, which I could not reproduce ([#1](https://github.com/exoteric33/ps2nr/issues/1), [#7](https://github.com/exoteric33/ps2nr/issues/7)) | omegakatana92, me |
| Gundam vs. Zeta Gundam | plays, not played through yet: menus at full speed, a fight at 45 to 55 fps, a short pause the first time a new part loads ([#2](https://github.com/exoteric33/ps2nr/issues/2)) | omegakatana92, me |
| Kidou Senshi Gundam: Ichinen Sensou (Japan) | plays, not played through yet: from power-on through the logos, the opening film and the title into the first mission; it needs a memory card in slot 1 ([#61](https://github.com/exoteric33/ps2nr/issues/61)) | omegakatana92, me |
| Tales of the Abyss (USA) | plays, not played through yet: the opening films, the title and exploration at about 30 fps like the PS2, menus at 60 fps; battles not tried; at 2x resolution a dashed line shows along the bottom of the picture (SteamOS on a ROG Ally X, a DualShock 3; [#59](https://github.com/exoteric33/ps2nr/issues/59)) | Kush Peshin |
| Final Fantasy X International (Japan) | plays well, not played through yet: a tester is a third of the way in (Djose Temple) with few problems; on this project's code from power-on through the opening film into Zanarkand (Windows 11, an RTX 4070 Ti Super, an Xbox controller) | LazyPeasant, me |
| Digimon World Data Squad | plays, not played through yet: the opening film, menus, gameplay and a battle look and sound right; about 80 % of full speed on a very weak PC (Windows, Intel N100, 4 GB, 1x resolution, an Xbox 360 controller; Vulkan is as fast as Direct3D 12 there) | mizushucku |
| Football Kingdom | plays, not played through yet: no crashes; the crowd sometimes goes black for a moment and the free kick aiming arrow is half as wide as it should be | a tester, by mail |
| College Basketball 2K5 | plays, not played through yet: no glitches except one small sound stutter | a tester, by mail |
| Metal Gear Solid 3: Snake Eater (USA) | plays, not played through yet: from power-on through the title, New Game and the opening film, with sound, into the first scene you control in the jungle (played on my development build; the public code was run as far as the cargo hold). The first time you reach a new part the game freezes while its code is translated, from a few seconds to almost a minute; it does not freeze there again | me |
| Castlevania: Lament of Innocence (USA) | plays well, not played through yet: exploring the castle and fights at about 60 fps, and saves from a PCSX2 memory card load; some banding in the textures, less with soft texture filtering (SteamOS on a ROG Ally X; [#60](https://github.com/exoteric33/ps2nr/issues/60)) | Kush Peshin |
| Auto Modellista (USA) | plays well, not played through yet: the start, the film, the menus and an arcade race, smooth even with many cars | Bugra06 |
| Viewtiful Joe (Europe) | runs, not played through yet: the start, the film and the menus | Bugra06 |
| Hudson Selection Vol. 4: Takahashi Meijin no Boukenjima (Japan) | plays well, not played through yet: no bugs found | Bugra06 |
| Robot Alchemic Drive | runs, not played through yet: "works fine" | a tester on Reddit |
| Altered Beast (Europe) | runs, not played through yet: past the first enemy wave, smooth, slower around fire and smoke ([#68](https://github.com/exoteric33/ps2nr/issues/68)) | XOCX404 |
| Mister Moskeeto (USA) | plays well, not played through yet: through the fourth level at full speed with a game controller; a blurry rectangle in the films before the levels ([#76](https://github.com/exoteric33/ps2nr/issues/76)) | m3tabolic |
| Twisted Metal: Head-On (USA) | plays well, not played through yet: through the Cousin Eddy boss fight and levels of Lost at full speed with a game controller; one fire effect is wrong, small marks in films now and then ([#77](https://github.com/exoteric33/ps2nr/issues/77)) | m3tabolic |
| Quake III Revolution (USA) | plays well, not played through yet: many matches on four maps at full speed; textures look right since the mipmap update; the sky flickers and the first loading picture shows only its left half ([#78](https://github.com/exoteric33/ps2nr/issues/78)) | m3tabolic |
| Prince of Persia: Warrior Within (USA) | runs, not played through yet: through the opening on the ship to the first mini-boss at 60 fps (with a 60 fps patch); the sound stutters and lags while playing, the films are fine | Bugra06 |
| Sonic Heroes (Europe) | runs, not played through yet: halfway through Seaside Hill at 60 fps; short stutters and freezes now and then, and a rattling sound in the Team Sonic film | Bugra06 |
| Return to Castle Wolfenstein: Operation Resurrection (USA) | runs, not played through yet: into the first mission, smooth; many graphics bugs ([#79](https://github.com/exoteric33/ps2nr/issues/79)) | YaroslavValerySablin |
| Urban Reign (Europe) | plays well, not played through yet: menus, versus and team fights with knockouts, pause and saves, all five languages, at 4x and full speed in 480p (Windows 11, an RTX 4080 SUPER, a game controller); two bugs of the game itself need a patch file ([#62](https://github.com/exoteric33/ps2nr/pull/62)) | RatchetCinemaESP |
| Torrente 3: The Protector (Europe) | runs, not played through yet: the first part of the first level at 50 to 60 fps at twice the resolution, saves work; the first intro film plays at only 2 to 5 fps (tested with widescreen and NTSC patches) ([#85](https://github.com/exoteric33/ps2nr/issues/85)) | MrBinOff |
| SpongeBob SquarePants: Battle for Bikini Bottom (USA) | plays well, not played through yet: two hours at full speed (50 to 60 fps) with a game controller, through most of Downtown Bikini Bottom with the King Jellyfish boss beaten; no problems found ([#88](https://github.com/exoteric33/ps2nr/issues/88)) | m3tabolic |
| Cold Winter (USA) | runs, not played through yet: to the second level with a game controller; some visual bugs ([#55](https://github.com/exoteric33/ps2nr/issues/55)) | Rello00 |
| Tony Hawk's Pro Skater 3 (USA) | plays well: all levels played at full speed (60 fps) with a game controller; no problems found ([#92](https://github.com/exoteric33/ps2nr/issues/92)) | m3tabolic |
| Peter Jackson's King Kong (USA) | plays well: all levels and the dinosaur fights, about three hours, mostly at 60 fps with a game controller; the opening boat scene runs slow with stretched sound, and small horizontal lines show up ([#93](https://github.com/exoteric33/ps2nr/issues/93)) | m3tabolic |
| No One Lives Forever (USA) | plays well, not played through yet: to scene 7 at 60 fps with occasional dips, with a game controller; no problems found ([#94](https://github.com/exoteric33/ps2nr/issues/94)) | m3tabolic |
| Champions of Norrath (USA) | plays, not played through yet: a tester got to just before the end of Act 1 with no crashes; the surface runs well, but the underground parts and places with many torches and fire effects slow down a lot ([#57](https://github.com/exoteric33/ps2nr/issues/57), [#137](https://github.com/exoteric33/ps2nr/issues/137)) | davidsdullea, YurieKevin |
| Red Faction (USA) | plays well, not played through yet: about 3 hours (a third of the game) at full speed (about 30 fps) with a game controller; no problems found ([#107](https://github.com/exoteric33/ps2nr/issues/107)) | m3tabolic |
| Half-Life (USA) | runs, not played through yet: menus and maps at full speed; the missing sound in the maps is fixed since the update of 2026-11-14 ([#105](https://github.com/exoteric33/ps2nr/issues/105)) | ChuckBurry200 |
| Wacky Races: Starring Dastardly & Muttley (Europe) | plays well: played from start to end at full speed with a game controller, and at 60 Hz the picture fits the window without being cropped; at 50 Hz the picture shakes, so 60 Hz is the way to play it (Linux, a Radeon RX 6900 XT; [#129](https://github.com/exoteric33/ps2nr/issues/129)) | Roblox90864 |
| Resident Evil Code: Veronica X (USA) | plays well: **played from start to end** at 60 fps with a game controller, rated 4.8 of 5 by the tester; in two blur effects (the military trap room with the golden lugers, the underwater passage after the submarine) the bottom half of the screen stays frozen, which PCSX2 shows right; thin lines around text and in the inventory at 2x and above, which PCSX2 shows too ([#135](https://github.com/exoteric33/ps2nr/issues/135)) | ultra-magic-peta |
| Mortal Kombat: Deception (USA) | plays well, not played through yet: the Konquest story mode with Shujinko at 60 fps, no problems found (Windows 10, an RTX 5050, keyboard and mouse; [#138](https://github.com/exoteric33/ps2nr/issues/138)) | udiorusfm-tech |
| Mortal Kombat: Armageddon (USA) | plays well, not played through yet: fights, Konquest and Motor Kombat, "runs perfectly fine" ([#26](https://github.com/exoteric33/ps2nr/issues/26)) | nahshongraham97 |
| Syphon Filter: Logan's Shadow (USA) | plays well, not played through yet: into gameplay, pretty smooth; the first start stays black for a few minutes while the game's code is translated (Windows 10, an RTX 4070 Ti Super, a game controller; [#147](https://github.com/exoteric33/ps2nr/issues/147)) | 2r1zt-byte |
| Steambot Chronicles (USA) | plays well, not played through yet: to the Hayabusa Plateau in 16:9 with no visual or game-breaking bugs, about 60 fps at 2x resolution; at 3x it slows to 20 to 30 fps, and some new areas slow down for a few seconds (Windows 11, an RTX 3050 laptop, keyboard and mouse and a game controller; [#148](https://github.com/exoteric33/ps2nr/issues/148)) | GoofyLackin69 |
| Silent Hill 4: The Room (Japan) | plays, not played through yet: the opening, the main menu and into the apartment at full speed (about 30 fps, like the PS2); a section of wall in the apartment shows through, a new memory card brings up a "no card, start anyway?" question (the left choice goes on), and the sound can drop out for a moment while new game code is translated (Windows 11, an Intel Arc A750; [#230](https://github.com/exoteric33/ps2nr/issues/230)) | AlexXT |
| The Fast and the Furious (USA) | plays well, not played through yet: "runs flawlessly" at 55 to 60 fps at 480p, the PS2's own resolution; at 720p 30 to 40 fps, since the graphics card does the drawing and a GTX 970 is near its limit there; a drop to 5 to 10 fps right after loading (Windows 10, a GTX 970, a game controller; [#238](https://github.com/exoteric33/ps2nr/issues/238)). An earlier test on a 2-core laptop with a GeForce 940MX ran at only 10 to 15 fps ([#63](https://github.com/exoteric33/ps2nr/issues/63)) | deltarnr15-sudo, Miyuki-17 |
| Gradius V (USA) | runs, not played through yet: first a black screen, now it works (Windows 11, a laptop with AMD graphics, a game controller; [#29](https://github.com/exoteric33/ps2nr/issues/29)) | Pacioso |
| HSX: HyperSonic.Xtreme (USA) | plays well, not played through yet: the first series of 6 races, held to 30 fps like on a PS2 (checked against a real PS2), and the films at normal speed (Windows 11, an RTX 3070, a game controller; [#44](https://github.com/exoteric33/ps2nr/issues/44)) | m3tabolic |
| Killzone (USA) | plays well, not played through yet: part of every level at full speed (about 30 fps), no bugs or crashes; a new level runs slowly for about its first minute while its graphics code is translated (Windows 11, a game controller; [#112](https://github.com/exoteric33/ps2nr/issues/112)) | m3tabolic |
| Seek and Destroy (Europe) | runs, not played through yet: the title, the tank selection and a short play, smooth; the tank's cannon sound plays since a fix (Windows 11, an RTX 3070, a game controller; [#106](https://github.com/exoteric33/ps2nr/issues/106)) | Upercat |
| Champions of Norrath (Europe) | runs, not played through yet: into the game and playing; the 3D animation in the main menu stands still, and online play does not work (the network adapter is not emulated) (Windows 11, an RTX 2060, a game controller; [#99](https://github.com/exoteric33/ps2nr/issues/99)) | sandroct |
| Medal of Honor: Vanguard (USA) | plays, not played through yet: the first mission and the start of the second with no real problems, about 60 fps, down to about 40 when you are hit; bright lines around the muzzle flash at 4x (not at 1x), fewer since an update, and the 16:9 patch stretches the view when aiming (Windows 11, a Radeon RX 9070 XT, a game controller; [#114](https://github.com/exoteric33/ps2nr/issues/114)) | ryzenpeak |
| Burnout Dominator (USA) | runs, not played through yet: the menus and races; car textures are missing, the screen turns white when braking, and the sound crackles now and then (Linux, a Radeon RX 6800, a game controller; [#126](https://github.com/exoteric33/ps2nr/issues/126)) | HenriHTTP |
| Call of Duty 3 (USA) | plays, not played through yet: the first mission at 60 fps; the letters on the typewriter keys and the graphics in the game look right since the fix of 2026-12-05 (Windows 11, a Radeon RX 9070 XT, a game controller; [#128](https://github.com/exoteric33/ps2nr/issues/128)) | dankensk |
| Grand Theft Auto: San Andreas (USA) | plays, not played through yet: to the third mission at 60 fps; on the first start the logos run at 1 to 5 fps until the game has loaded, and the films stutter (Windows 10, an RTX 5050, keyboard and mouse; [#136](https://github.com/exoteric33/ps2nr/issues/136)) | udiorusfm-tech |
| ATV Offroad Fury 3 (USA) | runs, not played through yet: the menus; loading a map stopped at 30 to 50 % in every mode, and since a fix training and a single event load and play ([#132](https://github.com/exoteric33/ps2nr/issues/132)) | sergiohodarf, me |
| Tom Clancy's Ghost Recon 2 (USA) | runs, not played through yet: the menus, the films and gameplay; gameplay is drawn at 30 fps as in PCSX2; its clock ran too fast until the update of 2026-12-23, not tried again by the tester yet (Windows 10, an RTX 4070 Ti Super; [#141](https://github.com/exoteric33/ps2nr/issues/141)) | 2r1zt-byte |
| Cowboy Bebop: Tsuioku no Serenade (Japan) | runs, not played through yet: first a black screen; since a fix of its sound driver "working flawlessly" (Windows 10, an RTX 4070 Ti Super; [#143](https://github.com/exoteric33/ps2nr/issues/143)) | 2r1zt-byte |
| The Simpsons: Road Rage (USA) | runs, not played through yet: smooth in the menus; in the game the speed dips into the 30s (Windows 11, a laptop with AMD Radeon graphics, keyboard and mouse; [#153](https://github.com/exoteric33/ps2nr/issues/153)) | Sonic200430 |
| Silent Hill 3 (USA) | runs, not played through yet: the first area at 30 fps; dark shapes come off Heather and objects where the shadows should be (Windows 11, an RTX 5070, a game controller; [#154](https://github.com/exoteric33/ps2nr/issues/154)) | cmw9ers |
| 21 Card Games (Europe) | runs, not played through yet: past the intro films into the game, with the controller working since two fixes (Windows, an RTX 3070 Ti, an Xbox Series X controller; [#161](https://github.com/exoteric33/ps2nr/issues/161)) | ripsnortntear |
| Digital Devil Saga (USA) | runs, not played through yet: the title, New Game and the opening film until you take control; the speech was slow at first, fine after *Make it faster*; with a Steam Controller the O button did not work (Windows 11, a Radeon RX 9060 XT; [#164](https://github.com/exoteric33/ps2nr/issues/164)) | malystryx1500 |
| PaRappa the Rapper 2 (Europe) | runs, not played through yet: the title and the stages at 4x and in 16:9, the 3D scenes clean since two fixes; a black box shows in the top left corner (Windows, an RTX 3060; [#196](https://github.com/exoteric33/ps2nr/issues/196)) | Sussybaka1018 |
| Crash Nitro Kart (USA) | runs, not played through yet: first it stopped at the intro film; since a fix the intro and the films in the game play (Windows 11, an RTX 2060; [#199](https://github.com/exoteric33/ps2nr/issues/199)) | paralhama, ripsnortntear |
| Bloody Roar 4 (USA) | **played from start to end**, with a game controller (Windows 11, an i7-3770K and a GTX 750 Ti; [#254](https://github.com/exoteric33/ps2nr/issues/254)) | udha19 |
| Ape Escape 3 (USA) | runs, not played through yet: a new game a third of the way in at a steady 60 fps with a game controller, small glitches in the pause menu (Windows 11, a Ryzen 7 9800X3D and an RTX 5060 Ti; [#248](https://github.com/exoteric33/ps2nr/issues/248)) | BleedWeed |
| 007: Quantum of Solace (USA) | runs, not played through yet: first a black screen; since a fix the first mission played to its end with no problems (Windows 10, an RTX 4070 Ti Super; [#87](https://github.com/exoteric33/ps2nr/issues/87)) | 2r1zt-byte, Rello00 |
| Harry Potter and the Chamber of Secrets (USA) | runs, not played through yet: first it froze after the intro and ran in slow motion; with the fixes a tester runs around in the game at full speed (the game itself shows 30 pictures a second), and at twice the resolution a bit below it (Windows 11, a laptop with Intel Arc graphics, keyboard and mouse; [#247](https://github.com/exoteric33/ps2nr/issues/247)) | Kindrede-Lab |
| Harry Potter and the Prisoner of Azkaban (USA) | runs, not played through yet: first a crash at the opening film; since a fix the game plays, early parts only so far; some textures look too rough and the speed dips now and then (Windows 10, an RTX 4070 Ti Super; [#146](https://github.com/exoteric33/ps2nr/issues/146)) | 2r1zt-byte |
| XGIII: Extreme G Racing (Europe) | runs, not played through yet: first it froze at the main menu; now the menus and a lap of a race, with some slowdown (Windows, a Ryzen 9 5900X and an RTX 3080 Ti) | Treman Buss |
| Primal (USA) | plays well, not played through yet: the first mission area and a fight, smooth at 50+ fps (Windows 11, an Intel Arc Pro B70, keyboard and mouse; [#282](https://github.com/exoteric33/ps2nr/issues/282)) | Deathnetworks |
| NHL Hitz 20-03 (Europe) | plays, not played through yet: menus, team and arena select, two periods with goals and replays, sound fine; the loading screen that hung after an early X on the stadium select screen works since the update of 2026-12-22 (Windows 11, a Radeon RX 7900 XTX; [#283](https://github.com/exoteric33/ps2nr/issues/283)) | Tatarflava |
| ESPN NHL 2K5 (Europe) | plays well, not played through yet: menus, profile and memory card, a quick game of about 8 minutes with goals, penalties, replays and the pause menu at full speed (Windows 11, a Radeon RX 7900 XTX; [#285](https://github.com/exoteric33/ps2nr/issues/285)) | Tatarflava |
| Forbidden Siren (Europe) | plays well, not played through yet: from power-on through the intro and the first stages; memory card saves, films with sound and subtitles, Sightjack and analog movement work; 3x with the 16:9 patch, PAL 50 Hz (Windows 11, a GeForce RTX 5080, a DualSense; [#290](https://github.com/exoteric33/ps2nr/issues/290)) | NictendoPro |
| WRC 4 (Europe) | plays well, not played through yet: races with the right picture at a stable 50 fps; in the first minutes after a build it can drop to about 35 while the game's code is still being translated (Windows 11, a Radeon RX 9070 XT, a game controller; [#127](https://github.com/exoteric33/ps2nr/issues/127)) | dankensk |
| Crash Tag Team Racing (USA) | plays, not played through yet: the first world and some side missions, between 30 and 60 fps; the many slow moments came from new vector programs and are fixed since the update of 2026-12-23, and so is the slow Driving Games menu; not tried again by the tester yet (Windows 11, an RTX 5060 Ti, a game controller; [#310](https://github.com/exoteric33/ps2nr/issues/310)) | BleedWeed |
| NHL Hitz 2002 (USA) | plays, not played through yet: the menus and a match, with the players and the rink drawn right since the update of 2026-12-22; on an M1 MacBook Pro between 10 and 60 fps (macOS, a game controller; [#308](https://github.com/exoteric33/ps2nr/issues/308)) | nbonfire, AsuraSerph |
| Unreal Tournament (USA) | plays well, not played through yet: through the 6th deathmatch map without problems, as fast as on a PS2 (Windows 11, an RTX 3070, a game controller; [#91](https://github.com/exoteric33/ps2nr/issues/91)) | m3tabolic |

Known not to work yet (reported by playtesters, on my list to fix):

| Game | What happens | Reported by |
|---|---|---|
| Ben 10: Alien Force - Vilgax Attacks | first stopped at "Checking memory card"; now the first level plays to its end, then the loading before the second level never ends; an "error reading disc" message shows up while playing, and the sound in films is out of step ([#80](https://github.com/exoteric33/ps2nr/issues/80)) | Travani, spideythewebster |

54 of the 55 programs of the free [ps2autotests](https://github.com/unknownbrackets/ps2autotests) suite print exactly
what the console prints (`python scripts/autotests.py`).

Not checked yet: most games from start to end, and most PS2 games in general.

## Playtesters wanted

I'm looking for people who try this with their own PS2 discs and tell me how it went: which games start, how far they
get, how fast they run, and what looks or sounds wrong. Every report helps, "it just worked" too, and so does every PC I
don't have, from weak laptops to big graphics cards.

1. Build a game you own (see *Get started* below) and play it.
2. When something looks, sounds or behaves wrong, press **F9** right there. It notes the spot, and the game goes on.
3. In the app press **Send a report**, add a note and press *Send*. Or open a
   [playtest report](https://github.com/exoteric33/ps2nr/issues/new?template=playtest.yml): the game,
   your PC, how far you got, what went wrong, and the text of `log.txt` and `info.txt` from the newest folder in
   `reports\`. If you'd rather not use GitHub, write to me at exoteric54@gmail.com.

Please don't attach disc images, save states or other files from the game; if I need more, I'll ask. Questions, ideas
and fixes are welcome too, as issues, pull requests or by e-mail.

## Get started on Windows

**With the app** (nothing to install): on this page press *Code*, then *Download ZIP*. Unpack all of it into a short
folder such as `C:\PS2Native` and double-click `Start.cmd` (Windows asks once whether to run it: press *Run*). Press
*Add a game*, choose the disc image (an `.iso`, or a `.zip` or `.7z` that holds one), press *Build*, then *Play*. The
first build downloads the build tools it needs (about 312 MB, from their official release pages) into that folder;
building a game takes several minutes. *Make desktop shortcut* puts the game on the desktop.

**From the command line** (for developers):

1. Install llvm-mingw (UCRT), CMake, Ninja, Python 3 and Git for Windows. `scripts\bootstrap.ps1` installs them with
   winget. No Visual Studio is needed.
2. In Git Bash: `bash scripts/setup.sh --native-only`
3. `bash scripts/port.sh mygame "/c/Games/My Game.iso" --native-only`
4. Run the line `port.sh` prints at the end, for example
   `build/native-mygame/ps2run.exe games/mygame/disc/BOOT.ELF --disc games/mygame/disc.iso --window --memcard mygame.ps2`

## Get started on Linux

You need git, clang, CMake, Ninja, Python 3, the SDL2 development files and a Vulkan driver. Then
`bash scripts/setup.sh --native-only` and `bash scripts/port.sh mygame "My Game.iso" --native-only`, and run the line it
prints. Checked on CachyOS with an NVIDIA graphics card.

To work on the engine itself on Ubuntu 24.04, `bash scripts/dev_machine.sh` names everything the tools and tests need, and
`--install` installs it. It needs no graphics card.

**macOS:** [n0madic](https://github.com/n0madic) is the macOS maintainer: builds and tests it on an Apple Silicon Mac and looks after Mac issues and pull requests. GitHub also builds every change on macOS.

## Playing

- **F1** opens the quick menu (or hold Select, then Start on a controller): keys, quick save and load, full screen. Keys can be
  changed there or in `keys.ini`.
- Keyboard and mouse: **W A S D** is the left stick, the mouse buttons, **Space**, **E**, **Q**, **F** and **Shift** are the
  game's buttons (the F1 card shows which is which), **Esc** is Start.
- A game controller works too (any controller SDL knows).
- **F5** quick save, **F8** quick load, **F11** full screen, **F2** switches between picture styles.
- **Display settings** in F1: full screen, window size, VSync, less input lag and the pictures a second. A change counts at
  once and is kept in `keys.ini` (`window_size`, `vsync`, `less_lag`, `show_speed`). With VSync off each picture is shown
  without waiting for the screen, so it may tear. *Strict* is for a system that still tears with VSync on: every picture
  waits its turn, with a bit more delay, and on a screen slower than the game the game slows down too. *Less input lag* lets no picture wait to be drawn; it can cost speed on
  slow PCs. Until you choose, everything is as before. `PS2_PRESENT_MODE`, `PS2_PICTURE_QUEUE` (0 to 2 waiting pictures) and
  `PS2_WINDOW_SIZE` win over the menu, which then says so.
- Twice the resolution: set `PS2_SCALE=2` before starting the game (for a strong graphics card).
- When the graphics card is too slow for the resolution, or the picture has more lines than the window, one hint names a
  smaller step to try. It changes nothing, and `resolution_hint = off` in `keys.ini` remembers that it came.
- A game that also slows down on a real console (a heavy scene, or a 60 fps patch from *Choose extras*): `PS2_EE_SPEED=200`
  gives its main processor twice the console's time per frame (100 to 400; 100 is the console). It needs a faster PC and can
  upset games that count on the console's timing.
- Widescreen and other patches: in the app, *Choose extras...* looks up PCSX2's community patches for the game when you
  ask it to. On the command line: `port.sh --pnach FILE --pnach-section "Widescreen 16:9"`.
- Parts of a game that the first build did not see are translated while you play and kept for the next start. The first
  time, they can run slowly for a few seconds.

## Your own disc

Everyone uses a disc image of their own disc. This repo contains no game code or data and never will: no disc images,
extracted files, generated C++, built game programs, screenshots, recordings or saves. The generated C++ and the built
programs are translations of the game's own code and belong to the game's owners: keep them on your own machine and do
not share them. Please do not ask for disc images here. There is no decryption or copy-protection code in this repo
(PS2 discs need none).

## How it works

This explains the idea and what happens to a game, without going through the code. The basic design comes from the original
project, [ps2-web-recomp](https://github.com/snuri00/ps2-web-recomp): a translator plus a runtime, and the graphics chip as
programs on the graphics card. Windows, translating during play and most of the compatibility work came later.

### The idea

A PS2 game is machine code for the console's processors. Here the code of the main processor is translated to C++ once,
before you play, and an ordinary compiler turns it into an ordinary program.

Only the main processor works that way. The game still expects a whole PS2 around it, so the program also carries a
*runtime*: C++ code that behaves like the rest of the console. The translated game writes to the graphics chip, starts
transfers and calls the system as it would on a PS2, and the runtime answers.

```mermaid
flowchart LR
    subgraph once["Once per game: the build"]
        disc["Your disc image"] --> tr["Translator: game code to C++"]
        tr --> cc["C++ compiler"]
        cc --> game["A program of its own"]
        game -.->|"test runs find missed code"| tr
    end
    subgraph play["While you play"]
        ee["Main processor: the translated game"] -->|"3D data"| vu["Vector units"]
        vu -->|"shapes"| gs["Graphics chip: programs on your graphics card"]
        ee <-->|"requests"| iop["Second processor: sound, disc, pads, memory card"]
    end
    game --> play
```

| Part of the PS2 | Its job | Here |
|---|---|---|
| Emotion Engine (EE), the main processor | runs the game | translated to C++ ahead of time |
| Vector units (VU0, VU1) | small processors for 3D maths, running short programs | programs translated ahead of time where they are known, otherwise interpreted (read and run one instruction at a time) |
| Graphics Synthesizer (GS) | draws shapes into its own 4 MiB of memory | compute programs on your graphics card |
| IOP, the second processor | runs driver programs from the game's disc | interpreted |
| SPU2 and IPU | the sound chip and the film decoder | rebuilt in C++ |
| Kernel (the BIOS system services) | threads, interrupts, starting programs | rebuilt in C++; no BIOS image is used |
| Disc, memory card, pads | | the disc image is read directly, the card is a file, the pads are your keyboard, mouse or controller |

### Building a game

1. **Find the program.** A small text file on the disc names the game's main program, and the build extracts it. Patches
   such as widescreen are applied to it now, because a change to the code has to be in the translation. Gran Turismo 4 needs
   one step written just for it: its program is packed on the disc and is unpacked first.
2. **Find the code.** A program file mixes code and data. The translator starts where the program starts and follows every
   jump and call. Then it looks for what that cannot reach: addresses the code builds, jump tables, and places that look like
   the start of a function. A guess only counts if what is there decodes as code up to a return.
3. **Test runs.** Some code is only reached through addresses the game computes while running. So the build runs the game
   without a window for up to 3,600 frames (a minute of game time), pressing Start and Cross on a timer. When the game jumps
   somewhere with no translation, the run stops and notes the address, and the build translates again. This repeats up to 8
   times, until a run finds nothing new. The same runs record the programs the game sends to its vector units.
4. **Compile.** The generated C++ and the runtime become one program. This is the part that takes several minutes.

### How game code becomes C++

The game's memory is cut into blocks of 16 KiB, and each block with code becomes one C++ function that can be entered at any
place the game may jump to.

- **Registers** are a structure in memory, 128 bits each. An instruction such as an addition becomes one line of C++ on that
  structure, and the compiler optimises the rest.
- **Memory.** The PS2's 32 MiB of RAM is one array, so a normal load or store is a plain array access. Any other address
  (a chip's registers, say) takes a slower route that works out what it means.
- **Delay slots.** On this processor the instruction after a branch still runs before the branch happens. The translator
  moves it into the code of the branch.
- **Calls.** A function call in the game is a C++ function call. Afterwards the caller checks that the game came back where
  it expected. If it did not (a thread switch, say), the C++ calls unwind to a central loop that goes on at the right address.
- **Floating point.** The PS2's rules differ from the PC's: no infinity, different rounding. The runtime does that maths with
  integer arithmetic, so the bits come out the same.
- **Time.** Every instruction counts as one cycle. At the end of a loop the code checks whether its slice of time is used up,
  and if so the runtime does whatever is due.

### Code the build did not see

Games load more code from the disc while they run, sometimes different code into the same memory. No build can have seen
all of it. When the game jumps to code that has no translation, it waits while this happens:

1. The program copies that code out of memory and translates it, with the same translator as the build.
2. A real C++ compiler turns the result into a small library. (So a C++ compiler must be on the PC; the app brings its own.)
3. The library is loaded into the running program, and the game goes on.

That wait is the pause you may see the first time you reach a new place. A larger piece of code is built quickly first,
and a better version is built in the background and takes over. Because memory can change, each translated piece keeps a few
of the original instructions and is only used while those still match what is in memory. Everything is kept on disk, so the
same place does not pause again.

### The kernel and the second processor

There is no BIOS. The system services a game calls (threads, semaphores, interrupt handlers, alarms) are rebuilt in C++. A
game thread is a saved set of registers, and one runs at a time, as on the console.

The game does not talk to the sound chip, pads, memory cards or disc itself. It loads driver programs onto the second
processor, the IOP, and sends them requests. Those drivers come from the game's disc and really run, on an interpreter,
talking to rebuilt hardware. What they expect from the IOP's own system (threads, timers, files) is rebuilt in C++, and a few
services such as disc reads and module loading are answered directly.

### The vector units

These two small processors do the 3D maths. VU1 takes the game's 3D data, transforms it and sends finished shapes to the
graphics chip. Games upload the programs for them while running.

The test runs record every program a game uploads, and each one is translated to C++ that uses the PC's SIMD instructions
(one instruction working on several numbers). The console's exact rules for rounding and flags stay in, and how long an
instruction has to wait for an earlier result is worked out at translation time, so nothing has to simulate that while the
game runs. While playing, a program is recognised by a fingerprint of its code. If it is known, the compiled version runs.
If not, the interpreter runs it, and an unknown VU1 program is compiled in the background and switched in.

### The graphics chip

This part is about my own renderer; the other one is PCSX2's (see [*Two ways to draw*](#two-ways-to-draw)).

This is where most of the time goes. The GS keeps pictures and textures in the same 4 MiB of memory, in a scrambled layout of
its own (pixels are not stored row by row), and games rely on that: they draw into memory and then read the same memory as a
texture. So here that memory is one big buffer on your graphics card, in the console's own layout, and all drawing is done by
compute programs, general programs that run on the graphics card:

1. Shapes are collected into batches.
2. The screen is cut into tiles of 8 by 8 pixels, and each tile gets a list of the shapes that touch it, in drawing order.
3. One thread per pixel walks its tile's list in order and does what the chip does for each shape that covers it: texture
   lookup, alpha test, depth test, blending, writing the result.

Each pixel is handled by one thread, so the order stays right without any locking. When a batch reads memory it also writes
(glow and blur effects do this), it reads a copy made first.

The picture you see is read from that memory by another compute program, which works like the console's display circuit, and
is then scaled to your window. The picture styles (F2) only touch that last step. One of them, FSR 1, takes two passes for it: the first
enlarges the picture along its edges, the second sharpens. It is off until you choose it, and F1 then sets how much it sharpens. At twice the resolution each PS2 pixel is
stored as 4 samples, at three times as 9. There is also a version of the same drawing in plain C++, used for checking and when
no graphics API can be opened.

The gain is exactness: the program controls every bit of memory and every step of the arithmetic. The cost is that every pixel
goes through a general-purpose program, with the scrambled address worked out before each read and write. That is the main
reason it is slower than PCSX2's renderer.

**An experimental second way to draw, for contributors.** There is also a path that hands the plain shapes to the graphics card's
own triangle hardware, the way PC games draw, while the compute programs keep everything it cannot do. It is off by default
(`PS2_GPU_HW=1` turns it on) because today it is slower than the compute programs and runs out of memory in some scenes. The top of
`runtime/src/gs/gpu/hwdraw.cpp` explains how it works, what is known to be wrong and the first fix to try. If you want to help the
PS2's graphics run as fast as in PCSX2, this is the place to start.

### Keeping everything in time

On a real PS2 all of this runs side by side. Here everything follows one clock, the main processor's 294.912 MHz, and a list
of what is due next: the next TV picture, a timer, the end of a disc read. The game runs until the next event is due, then the
runtime handles it. The IOP runs at 1/8 of that clock and catches up whenever it needs to, and the sound chip makes 48,000
samples per second of game time.

Your PC runs three main threads, joined by queues:

- **The emulation thread:** the game, the kernel, the IOP and the sound chip.
- **The vector-unit thread:** VU1 and its data.
- **The window thread:** the graphics chip's work, the window, keyboard, mouse and controllers.

The game may run up to two pictures ahead of the drawing. The sound device sets the pace: the game waits when more than about
80 ms of sound is queued. Input is taken once per frame, so the same input gives the same game, however fast your PC is.

### Sound and films

The sound chip has two cores of 24 voices each. A voice decodes compressed samples and applies its volume curve and pitch, and
the cores mix the voices and add reverb. If the game runs slower than real time, the sound would be chopped, so it is played
slower at the same pitch instead, down to a fifth of its speed. At full speed it passes through untouched. Films use the
console's MPEG-2 decoder, which is rebuilt too: the game sends it the stream and gets pictures back.

### Saves and checks

A quick save is the whole machine in one file: memory, registers, all the chips. The game's own saves go to a memory card file,
which is written through a temporary file that is forced to the disk before it takes the old one's place, so it is always a whole
card. Before the card file is replaced, a copy of it goes to `<card>.backups\` (once per run, then at most every 15 minutes; the
newest 10 are kept). The card is checked when the game starts (the error-check bytes of every page): a damaged one is put aside as
`<card>.damaged-<time>.ps2` and the newest good copy takes its place. Only one run at a time can use a card file. A second window waits five seconds for the first one to
close, then says that the game is already running and ends with exit code 3. `PS2_SECOND_START=1` starts it all the same, without a card.

Every window run records the pad and, every 15 frames, a fingerprint of the machine. Playing that recording again without a
window shows whether the game goes exactly the same way, and where it first differs. That, and comparing the whole machine and
the pictures before and after a change, is how a fix is checked against games that already work. The free
[ps2autotests](https://github.com/unknownbrackets/ps2autotests) programs give a second check: 54 of 55 print exactly what a real
console prints. GitHub builds every change on Linux and macOS; Windows I build and test on my own PCs.

### What it stands on

Drawing goes through [wgpu-native](https://github.com/gfx-rs/wgpu-native) (WebGPU), which uses Direct3D 12 or Vulkan, and Metal
on a Mac. The second renderer is the graphics part of [PCSX2](https://github.com/PCSX2/pcsx2). SDL2 gives the window, the input and the sound device. On Windows it is built with llvm-mingw (clang) instead of Visual
Studio, because the code uses clang's vector features and llvm-mingw is a plain zip that the app can download by itself. The app
runs the same build steps as the command line.

### What it does not do

- **Speed.** With my own renderer it is slower than PCSX2 in every scene I measured, mostly because of the graphics chip's programs.
- **Exact timing.** One cycle per instruction, with no caches and no memory delays. Transfers, vector programs and drawing take no
  game time at all. A game that races two processors against each other or measures such things can go wrong.
- **Exact pictures.** The drawing follows the chip's rules as far as they are known and tested, but wrong pictures happen.
- **Faults.** There is no memory protection or fault handling like on the console. A game that depends on it does not work.
- **Patches written into memory while the game runs** have no effect on translated code.
- **Some hardware.** There is nothing yet for the network adapter, USB devices, a multitap, light guns or the camera.
- **Most games** have not been tried. A game is only known to work if somebody played it (see [*What runs*](#what-runs)).

## Credits and license

The recompiler and the runtime started as [ps2-web-recomp](https://github.com/snuri00/ps2-web-recomp) by Samir Nuri,
which also runs on macOS and in the browser; its README explains how the recompiler and the runtime work.

See [LICENSE](LICENSE). The VLC
tables of the MPEG decoder are adapted from Jean-Philip Desjardins's
[Play! Framework](https://github.com/jpd002/Play--Framework/tree/587f278917acc0026bf5fc34b39f995fc26bd015/src/mpeg2).
The game SDK includes the [BSD 2-clause notice](runtime/src/ipu/NOTICE) for these tables.
The idea of showing the whole picture instead of the field (`PS2_FULL_PICTURE`) and the way to recognise it come from the MIT
[Enthusia](https://github.com/PipeKnight/enthusia-professional-racing) port, commit 2987c60. So do the half transparent shapes on every other line and the pictures laid over the last one, commit 0a64ea0.
The rule for the mipmap addresses that the console works out itself comes from
[measurements on a console](https://github.com/PCSX2/pcsx2/discussions/5604) by TellowKrinkle, F0bes and
refractionpcsx2 (findings only, no code).
The picture look FSR 1 is AMD's [FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR/tree/a21ffb8f6c13233ba336352bdff293894c706575)
(Copyright (c) 2021 Advanced Micro Devices, Inc., MIT licence), which I rewrote in WGSL for the picture of a PS2. AMD's own file serves as the
reference of the test, unchanged, in `tests/fsr1`. The licence text is in both.
wgpu-native, SDL2 and the build tools are downloaded from their own release pages, not shipped.
PCSX2's patch files are downloaded to your PC when you ask for them, not shipped.

I wrote much of the code with the help of an AI coding assistant (Claude Code) and checked it with the test suite and my
own discs.

PlayStation and PS2 are trademarks of Sony Interactive Entertainment. All game names are trademarks of their owners. This
project is not affiliated with or endorsed by Sony or any game publisher.

### Native window title

Launchers can set `PS2_WINDOW_TITLE` to a game's display name. For example:

```sh
PS2_WINDOW_TITLE="My Game" ./ps2run game.elf --window
```

The name stays first in the window title, followed by any temporary key/save notice and the runtime's speed statistics.
Leaving the variable unset or empty keeps the default title. The RAM statistic is the process's current resident memory;
on macOS it is read through Mach rather than Linux's `/proc`.

### The whole picture instead of fields

Some games draw a whole picture and then shrink it to half the lines, because a TV of 2001 showed only half of them at a
time. On a screen that shows every line this loses half of the height, at every resolution. With `PS2_FULL_PICTURE=1` the
window shows the picture from before the shrinking. What the game draws over it afterwards, a dashboard or a map, stays
visible. It is off by default; a game's port can switch it on in `switches.txt`.

Two more things are made for a TV and need help here. A shape that a game draws on every other line only, on the other lines in the next picture, looks
half transparent on a TV; the whole picture would show it as stripes, so it is mixed half and half instead. Enthusia's ghost car is one. And a picture
can be laid over the last one with less than full strength, which leaves a trail behind what moves; the whole picture is mixed in the same way.

The engine recognises the step by itself and says so once: `[gs] full picture: the game shrinks ...`. A game that does
not do this looks the same with the setting on. Seen in saved moments of 22 games: Battle Gear 3, Enthusia, Sega Rally 2006,
Tourist Trophy, WRC (2001) and WRC II Extreme shrink their picture this way in play. It needs more graphics memory: 7 MB at 1x,
28 MB at 2x.

### A window without a screen

`PS2_OFFSCREEN_WINDOW=1280x960` presents into a texture of that size instead of a window, with every step that a window has: fields, picture look, menu.
Together with `SDL_VIDEODRIVER=dummy` it needs no screen. `PS2_WINDOW_PICTURES=<folder>` keeps what a player would see as PPM files, numbered in the order
in which they were presented, and `PS2_WINDOW_PICTURES_EVERY=<n>` keeps one in n. Meant for tests and comparisons.

### GPU readback diagnostics

Set `PS2_READBACK_LOG=1` before launching to report CPU-visible waits for GPU memory:

```sh
PS2_READBACK_LOG=1 ./ps2run game.elf --window
```

Synchronous `[readback]` lines show the emulation frame, byte count, `encode/submit`
(command encoding/submission and callback preparation), `map-wait` (mapping request
and wait for its callback), and `copy` (mapped-range access, CPU copy and unmap),
all in milliseconds. Asynchronous lines show the frame, transfer serial, byte
count and the time spent waiting when the transfer is finished; they do not
measure the transfer's full lifetime or its final CPU copy.

These are wall-clock intervals, including driver and GPU queue waits, not GPU
timestamp measurements. The frame identifies when the log is emitted, which may
be ahead of the rendering thread. Only reads with a measured wait/encoding
interval of at least 10 ms are reported: the first 20, then every 100th slow read
across both paths. With the variable unset, no readback timers or lines are added.

### Texture dumping and overrides

Set `PS2_TEX_DUMP=<folder>` (or `PS2_TEX_DUMP=1` for `tex_dump/`) to write each texture the first time it is drawn as `<key>.png` alongside a `textures_index.tsv` manifest:

```sh
PS2_TEX_DUMP=tex_dump ./ps2run game.elf --window
PS2_TEX_OVERRIDES=tex_dump ./ps2run game.elf --window
```

Set `PS2_TEX_OVERRIDES=<folder>` (or `PS2_TEX_OVERRIDE_DIR=<folder>`) to load modified `.png` files from that folder at 1x, 2x, 4x, or 8x resolution. Only files whose size or modification time differs from the `textures_index.tsv` baseline are loaded; set `PS2_TEX_HOT_RELOAD=1` to poll tracked files every 120 frames while the game runs. Screen copies and dynamic text pages are runtime snapshots that should not be edited.


### Driving controls and diagnostics

PipeKnight's MIT changes below supply the driving keys, key-file upgrades,
startup hint and slow-frame diagnostics. The adaptations preserve ps2nr's
controller overrides and account for queued GPU reads. Enthusia uses
the game's driving function to distinguish pedals from menu input.
Sega Rally, TOCA and Tokyo Xtreme Racer also use the WRC fullscreen
guard, controller list and port tracking described above.

- [battle-gear-3](https://github.com/PipeKnight/battle-gear-3/tree/e8b79ce963c8691fb54c4043a0a1602c05d7548c/patches)
- [bomberman-kart](https://github.com/PipeKnight/bomberman-kart/tree/33b159feb3f6f3943c933ee51be60cb8c78c2634/patches)
- [enthusia-professional-racing](https://github.com/PipeKnight/enthusia-professional-racing/tree/489ef472243b90b42325027d3f62d9cd02421275/patches)
- [initial-d-special-stage](https://github.com/PipeKnight/initial-d-special-stage/tree/cb82f93de015ffb99d00bc9ed95bdbb6bbe7a6db/patches)
- [kaido-battle-2](https://github.com/PipeKnight/kaido-battle-2/tree/349330cc23a05031959fde9c7abdc790879a111e/patches)
- [r-racing-evolution](https://github.com/PipeKnight/r-racing-evolution/tree/f96028ca4ecc57485f027baf92698ccb6befae8b/patches)
- [racing-battle-c1-grand-prix](https://github.com/PipeKnight/racing-battle-c1-grand-prix/tree/e0b2f75dbf790a19d0b256f51405d5e35d77c1f0/patches)
- [sega-rally-2006](https://github.com/PipeKnight/sega-rally-2006/tree/f7ad338bc4dad85b668fc80528b19fd57abfe87c/patches)
- [the-fast-and-the-furious](https://github.com/PipeKnight/the-fast-and-the-furious/tree/cfc112ac284dc588fd1706cc5ee6816ebfc098f1/patches)
- [toca-race-driver-2](https://github.com/PipeKnight/toca-race-driver-2/tree/769b503b8e75446a09022f046d5c9ab0bd6345bb/patches)
- [toca-race-driver-3](https://github.com/PipeKnight/toca-race-driver-3/tree/80e5d5bfd2be623f52a8d198ddad70bffca20712/patches)
- [tokyo-xtreme-racer-3](https://github.com/PipeKnight/tokyo-xtreme-racer-3/tree/c615b21645566dc2364e22a8d4dbf31ab3232d6d/patches)
- [tokyo-xtreme-racer-drift](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/tree/1f1b1ed031112e5fb806d16a0d502f7f6c0bfe97/patches)
- [tokyo-xtreme-racer-drift-2](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/tree/f7b7435feb474be7bdd564ea28fc560a0b1a4481/patches)
- [tokyo-xtreme-racer-zero](https://github.com/PipeKnight/tokyo-xtreme-racer-zero/tree/a087738eb977e9615a824e308d4d9a64e9e9ca24/patches)
