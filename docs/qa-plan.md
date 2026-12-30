# QA infrastructure for ps2nr

**29 December 2026 · [Roadmap](../ROADMAP.md) · [Game feature audit](game-feature-audit.md)**

The first goal is to answer three questions about a proposed change: did the game receive the same input, did it produce the expected result, and did the change improve performance under comparable conditions?

This plan draws on the separate `ps2-qa` workspace. Filenames below identify candidate tools for maintainers. They are not dependencies of a public checkout. Review origins and licenses before importing any code. Keep the runtime independent of the test kit.

**Evidence at [3246d46](https://github.com/PipeKnight/ps2nr/tree/3246d462f69e1b67b0327c152953b7fc02d27c4d).** A local run passed 69 Python unit tests across 14 analysis modules. Synthetic rows using the public frame and picture headers also joined successfully. A separate four-player check exposed a parser limitation. These checks cover analysis tools only. The C++ fixtures, game results and hardware experiments below still need validation against ps2nr.

## Continuous integration

GitHub's machines run everything that needs no game. That is free for a public repository, covers three systems and leaves private machines to what only they can do: real games, real graphics cards and speed.

| Step | What it adds | State |
|---|---|---|
| 1. Windows x64 | Build with the players' own tools, all disc-free tests, a window, Direct3D 12 through WARP, cards and files (rename, locked file, full disk, a path like `José Ł Ж`), Windows PowerShell 5.1 | The build with the players' tools and the disc-free tests are in `ci.yml`. The window, WARP, the difficult file cases and paths are open. |
| 2. Exported SDKs | Build and test each SDK instead of only exporting it: a few family representatives on each push, all 22 every night. Share the compiler cache. | In `ci.yml`, on Linux |
| 3. Faults early | In place: AddressSanitizer and UBSan; the tests at every vector level (Linux with AVX2, Windows with SSE4.1, the sanitizers with SSE2). Compiler warnings fail the tests jobs, except for unused names. Next: ThreadSanitizer for the queue, sound and card threads. Short fuzz runs for the readers of saves, cards, key files, recordings and disc images. | In part in `ci.yml` |
| 4. Pictures without a graphics card | Made-up scenes on lavapipe, WARP and Metal against recorded sums, virtual controllers, a stand-in for the sound device | The tests of group `card` are in `ci.yml`, with lavapipe. WARP, Metal and the rest are open. |
| 5. New game | The [acceptance test](new-game.md) with a made-up game on three systems | Step 1, and three made-up programs built with `port.sh` on all three systems |
| 6. Coverage | A report of what no test reaches. No percentage as a goal, but no new shared part without a test. | Open |

- **Every test is in [`tests/suite.txt`](../tests/suite.txt)** with its group, arguments and time limit. `python3 tests/suite.py --build build/ci` builds and runs those of a push, `--check` fails when a test is missing from the list. Only an exit code of 0 counts as passed. A line with `@may-skip` may end with 77 and a reason; the end of the run names every skipped test with it. Tests that need a graphics adapter (group `card`) run on Linux with lavapipe, which draws on the processor: that proves the arithmetic, not a real card's driver or speed. Its limits end at 4x, so the cases with 6x and 8x are skipped there and need a real card. Picture tests that only some games have run in the jobs of their SDKs. Those of the player's window (group `host`) are listed but do not run in CI yet.
- **Before a push,** run only the quick checks for what changed. Documents need no compiler. Everything long runs on GitHub afterwards, and nobody waits for it. A run of 20 to 30 minutes is fine.
- **Superseded runs** of a test branch or pull request are cancelled. Runs of `main` never are, so each commit there has its own result.
- **Speed** on these machines supports only coarse warnings. They have few cores and change between runs. Counted instructions are steadier than times.
- **Floating-point results** can differ slightly between systems. Compare recorded sums per system.
- **Macs** are scarce. Their job contains what differs on a Mac.
- **A flaky test** is repaired. Repeating it until it is green hides the fault.
- Actions are pinned by commit and run with the least permissions. No disc, game data or generated game code goes there.

**Known gaps.** Run-ahead works on Windows and x86-64 Linux only. On a Mac `runtime/src/snapshot_pages.cpp` cannot follow changed memory pages, so saving the checkpoint fails and `tests/run_ahead.py` and `tests/run_ahead_elf.py` do not run there. The first machine-code tier for the EE is limited to the same two systems. BusyBox's site refuses GitHub's machines, so the Windows jobs skip the tests that need it, by name.

## 1. Milestone 0 — Comparable runs

### Offline checks available now

Run these commands from the repository root with Python 3.10 or later. They read local evidence and print one JSON object. The examples use disposable test files. Keep recordings, paths, cards and logs private.

```sh
python3 -m tools.qa check-determinism control.inputs candidate.inputs
python3 -m tools.qa check-card initial.ps2 expected.ps2 trial.ps2
python3 -m tools.qa benchmark frames.csv 302 901 --window 60
python3 -m tools.qa check-cache frames.csv runner.log --max-interpreted 0
python3 -B -m unittest discover -s tests/synthetic -p 'test_qa*.py' -v
```

Exit **0** means the requested check matched, a manifest was recorded or the interval was measured. **1** means a checkpoint, final card or warm-cache expectation differed. **2** means the evidence is inconclusive, including different inputs or settings. A matching timeline alone cannot establish equal state contents, hardware, driver settings or performance.

* `check-determinism` reads completed `ps2-inputs 1` recordings. It requires the initial two or four pads, a checkpoint every 15 fields and the end marker. Missing pressure bytes default to 255. The report names the first changed port and fields and independently identifies the first different checkpoint. Paths and controller values stay private. A missing `pace` line means the original off setting. The final partial interval after the last checkpoint has no guest digest.
* `check-card` requires three independent files. Use a short run with an empty backup directory. If `trial.ps2` changed, `trial.backups/` must contain one separate `.ps2` copy of the initial bytes. This check compares file contents; it cannot detect writes later undone without a backup.
* `benchmark` validates the complete whitespace-separated `PS2_FRAME_LOG`, including the optional `card_ms` column. It reports nearest-rank p95/p99, median, slowest consecutive window and separate means over the requested inclusive interval. Device verification remains `untested`.
* `check-cache` requires one VIF1 activity summary. A warm pass also requires a positive `vu-live` load, no newly compiled programs and an interpreter count within budget. The first affected field and peak refer to measured intervals. The VIF total includes the unmeasured first field. A build message describes the run as a whole; it has no field ID.

On Linux, build `ps2snapshottest` and run `python3 -B tests/run_ahead.py build/ci/ps2snapshottest` (adjust the build path as needed). The synthetic guest records twice with two ports, then twice with a multitap. For each configuration it replays at prediction depths one and two, checks four guest digests and compares frame 45 states byte for byte. The four-player case reads pressure packets through SIO2, releases both face buttons, disconnects and reconnects player four and verifies that the reader detects a one-byte player-three pressure change. Physical device mapping and feedback need separate tests.

The same script runs `ps2snapshottest disk-pads` with `PS2_MULTITAP=0` and `1`. It saves a disk-format state in memory, consumes the changed host input, reloads the old state and polls every slot through SIO2 without sending another host event. Expect zero stale packets. A separate transient restore must retain the guest stick position until another input event arrives.

### Fixed-scale window replays

Use the WebGPU renderer. Start with one completed recording containing a fixed RTC, explicit card mode and at least one checkpoint. Preserve the original inputs, state and card. Use a fresh private directory per run. Copy the recording there as `run.inputs`. For a state start, pass the same state to the runner and `manifest`. For `card file` or `card state`, run on a **disposable copy** with `--memcard trial.ps2` and pass the untouched initial image to `manifest --card`. Omit unused arguments. Prepare the caches separately before measuring.

Example for a power-on recording with `card none`, a 59.94 Hz display and an already prepared cache. Set the variables to your local files and experiment labels. Run from the repository root with absolute paths for the runner, disc and settings. Keep the runner's command line and environment identical except for the run ID and the option under test.

```sh
mkdir -p "$work/a1"
cp "$recording" "$work/a1/run.inputs"
(
  cd "$work/a1" || exit 1
  PS2_QA_RUN=1 PS2_FRAME_LOG=frames.csv PS2_SCALE=1 PS2_AUTO_SCALE=0 \
    PS2_KEYS="$settings" "$exe" --window --disc "$disc" \
    --replay run.inputs >runner.log 2>&1
)
python3 -B -m tools.qa manifest "$work/a1" --exe "$exe" --disc "$disc" \
  --sdk "$sdk_zip" --profile "$profile_diff" --settings "$settings" \
  --edition "$edition" --machine "$machine" --power "$power" --driver "$driver" \
  --refresh-millihz 59940 --seed 0 --phase driving --cache warm --first 302 --last 900
```

Check the runner's exit status before creating the manifest. `PS2_QA_RUN` is a positive, strictly increasing experiment number. It joins the host log and frame file; omit it for the original frame format. The replay reader tags the bytes it consumed. The first field establishes the clock, so the first measured field is start + 2. End the measurement at or before the last verified checkpoint. `--phase` accepts `startup`, `menu`, `driving` or `gameplay`. The seed identifies the scenario; it does not set the game's random generator.

`qa-run.json` v1 is private and created once. It stores SHA-256 digests of the supplied files, labels, launch arguments and options, plus observed conditions and evidence hashes. The operator supplies the pre-run files, driver version, edition, machine, power state, refresh and run order. The offline tool cannot certify which binary or card was launched or detect changes to those sources before hashing. Keep immutable copies and verify their provenance. The tool re-reads the three evidence files when comparing, checks their hashes and reconstructs the observed fields. It rejects missing checkpoints, mixed submission modes, inactive scale or presentation requests, display changes, incomplete frame logs and unexpected warm compilation. The GPU mode is sampled on submission: 0 synchronous, 1 worker including writes, 2 worker with writes on the drawing thread. The display dispatch count measures work submitted, not distinct pictures.

For a scale test run A at 1× and B at 2×, in order **A1 B1 B2 A2 A3 B3** with IDs 1–6. Keep automatic scale off. Each side must reproduce its own timeline, guest cycles and conditions. Use one phase and one inclusive field range for all trials.

```sh
python3 -B -m tools.qa compare --change scale --window 60 \
  --control "$work/a1" "$work/a2" "$work/a3" \
  --candidate "$work/b1" "$work/b2" "$work/b3"
```

* `repeat` requires identical conditions. `build` requires a different executable digest and permits corresponding SDK and profile changes. `presentation` compares WebGPU with `PS2_SDL_RENDERER=1` on the same backend. A second change, including a different submission mode, invalidates the comparison.
* Only warm runs with VU1 activity, a positive cache load, no measured interpretation, confirmed display refresh and ordinary timing instrumentation qualify. `--cache cold` archives a preparation run. Capture, trace and unrecognized `PS2_` switches exclude a run from timing. An unknown refresh (common on virtual displays) also excludes it.
* The JSON report gives medians across runs, the median of paired candidate-minus-control differences in milliseconds and sample variances in ms². It reports median, nearest-rank p95/p99 and the worst rolling mean separately. A measured difference carries no automatic pass threshold. Keep local evidence for `check-determinism`, `check-card` and further investigation.

### SDK baseline

```sh
python3 -B scripts/check_profiles.py --control cc7c6f1 --output build/sdk-inventory.json
```

Create the output directory first. Use a fresh output filename and a checkout with both commits. The script exports each current profile twice in separate temporary directories and verifies equal SHA-256 digests, achievement identity, license, IPU notice and revision marker. The optional control adds one reference export per game. The JSON inventory stores the profile hash, archive hashes and each normalized file's mode and SHA-256. It lists added, removed and changed paths separately from the revision marker. CI checks the current revision without a control. This is a source comparison; compilation, player-facing behavior, dependencies and edition coverage require separate checks.

### Remaining work

1. Automate collection of the pre-launch hashes and host conditions. Extend the fixed-scale checks to additional backends and cached workloads with no VU1 activity once those have independent coverage evidence.
2. Compare raw picture hashes, chip audio, sample counts, card operations and presentation sequence numbers separately. Verify real scenes before drawing performance conclusions.
3. Join picture and field records to explain timing changes. Record the first difference and preserve the original evidence.

| Candidate tools | Work to carry forward | Required check |
|---|---|---|
| `compare_inputs.py`, `check_race_capture.py`, `check_race_samples.py` | Extend [replay](../scripts/replay.py) with pad, checkpoint and disposable-card comparisons. The QA reader accepts only `p1` and `p2`; [the runtime](../runtime/src/quick_keys.inc) accepts `p1` through `p4`. | Accept old two-port recordings and four independent ports. Change one pressure byte on player 3, then one checkpoint. Identify each separately. Reject truncated files, reused player cards and incorrect first-write backups. |
| `cache_coverage.py` | Report loaded and newly compiled VU programs, interpreted calls, affected fields and peaks. A populated cache can still fall back to interpretation. | A known warm run with injected compilation or an interpreter burst must flag the affected interval. Distinguish legitimate fallback from missing evidence. The VIF total includes the first unmeasured field. |
| `compare_switch.py`, `compare_presentation.py`, `compare_gpu_runs.py`, `compare_dumps.py` | Check options, backend, image cadence and scene identity before comparing timings and pixels. | Reject a changed second option, a missing activation marker, a different adapter or missing image. Report dispatch counts separately from elapsed GPU time. |
| `measure_frames.py`, `frame_waits.py`, `frame_budget.py`, `check_runner_pauses.py` | Extend [hitch analysis](../scripts/hitches.py) with `PS2_FRAME_LOG`, `PS2_HITCH_PICTURES` and `PS2_WAIT_STATS`. Report p95/p99, worst sustained windows, audio queue, stretching, lost samples and separate window, sound, GIF, acquire, submit and present waits. | Keep nearby picture IDs and report unmatched rows. Distinguish startup, menu and race intervals. Never sum overlapping waits into a GPU duration. |
| `stall_trace.hpp`, `stall_review.py`, `pacing_report.py`, `guest_report.py` | Prototype bounded in-memory recording of completed spans on each thread. Flush after measurement, count overflows and mark incomplete spans. | Compare tracing on/off and confirm submission mode. A worker can start before the slow field. [The GPU submission path](../runtime/src/gs/gpu/gpu.cpp) disables asynchronous submission under hitch logging. |
| `review_playback.py` | Generate an allowlisted summary of menu resumes, code activation, underruns and audio tempo. | Reject mixed sessions. Inject paths, names and arbitrary log text and verify that none appear in the report. Correlation with a menu or compiler event is a lead to investigate. |

## 2. Milestones 1 to 4 — Regressions without game data

Run small synthetic cases against the relevant exported SDK. Parameterize the revision and fixture location. Replace hard-coded server paths, old archive lookups and source-text slicing with explicit interfaces where practical. Keep public CI independent of private checkouts.

| Area and candidate fixtures | Pass condition |
|---|---|
| Card writer · `check_card_writer.py` | Block a write for 500 emulated frames while another save arrives. Preserve snapshot order, retry after failure, flush on exit and deliver successful callbacks once on the owning thread. Also test real filesystem replacement separately. |
| Legacy states · `check_toca_save.cpp`, `check_short_vu.cpp`, `check_echo.cpp` | Read synthetic TOCA 3 v10–12 records, short v11 VU records from TOCA 2 and Auto Modellista, and historical audio sections. Verify section boundaries, pending envelopes, buffered block flags, subsequent output and a current-format round trip. Reject truncated records. |
| Audio · `check_audio_shutdown.cpp`, `check_engine_mix.cpp`, `check_audio_timing.py`, `test_audio_cadence.cpp`, `test_audio_stall.cpp` | Simulate a device still opening during shutdown. For generated ADPCM, verify channel routing, fades, rollback, reset and absence of speculative output. Test steady 25 ms production, a single long stall, pause and recovery. Measure tempo even when underruns are zero. |
| Controllers · `check_bomberman_pads.py`, `check_gamepad_race.py` | Verify four-port replay and post-load refresh with a fake SIO2 sink. Then test virtual SDL swaps, pressure, disconnect, reconnect and two cold starts through the guest protocol. Record physical force feedback separately. |
| GPU and VU · `check_wrc_tiles.cpp`, `check_index.py`, `check_depth_copy.py`, `check_late_depth.cpp`, `check_toca_efu.py` | Compare WRC tile lists and both road matcher traversals, vary staging capacity, preserve whole pixels, and defer only eligible depth reads. Verify ESUM, WAITP and MFP results and issue timing with synthetic programs. |
| Setup · `check_fxc.py`, `check_toca_entry.py`, `check_public_profiles.py` | Verify active FXC scales and Auto fallback without a GPU. Accept a known tutorial layout once, reject near matches and leave existing entries intact. Generate checks from current profiles instead of retaining historical pins. |

Check prior work first. `check_vu_masks.py` already matches [tests/vu0_rounding.py](../tests/vu0_rounding.py). FXC and TOCA entry checks also exist in an unpublished candidate. Review those changes individually against the current exporter.

For Android, compare the local QA tools with Rally Evolved's existing Android tests before extracting common code. Start with `check_wrc_mobile.py` and its synthetic code windows. Keep these tests separate from the TOCA device checks in the [game audit](game-feature-audit.md). A passing decoder test cannot establish sustained speed, input quality or device compatibility.

## 3. Milestone 2 — GPU Guard

**Separate when to change scale from how to move the image.** A better estimator cannot eliminate a synchronous transfer stall. A faster transfer can still arrive too late to protect audio.

1. **Replay policy decisions.** Adapt `scale_trial.py` and `scale_response.py` to compare recorded intervals with [AutoScale](../host/auto_scale.hpp). Include 50 Hz, 60 Hz and fractional rates; the old analyzer accepts only integer 50/60. Test isolated stalls, sustained overload, CPU-only delay, alternating pressure, pauses and stable recovery. The existing controller disables itself after a downward request. Measure the proposed re-entry delay and failed upgrades separately.
2. **Prototype one transfer.** Keep the same switch field for both runs. Compare `set_scale()`'s download, idle wait and restore with a 2× → 1× resolve and device copy on Intel Direct3D 12. Verify resource lifetime, palette preservation, decoded texture invalidation, previous-field reset and outstanding depth reads. Keep the normal path for unsupported devices and modes. Preserve working resources if preparation fails.
3. **Prove correctness before timing.** Force the transition on a known field in a diagnostic build. Compare all 4 MiB of guest VRAM immediately and subsequent pictures at fixed intervals. Test a scene without a natural switch too. Remove forced switches, readbacks and screenshots for timing. Log actual scale, transfer path, p99, worst interval, peak memory, audio losses and time stretching.
4. **Gate by device.** Repeat on the same adapter first. Extend to additional drivers and APIs only after equivalent output and repeatable gains. Require an opt-out, allocation failure test and a stable fallback. Keep the user's requested ceiling unchanged.

**Historical reference, 16 December 2026.** On Intel UHD 770, a WRC SDL comparison with the old estimator measured one switch frame at 291.77 ms through the CPU and 74.55 ms with a device copy. A dry audio event still preceded the switch. Across separate forced-transfer checks, seven memory snapshots and 71 paired images matched byte for byte. These observations motivate the trial; they provide no speed guarantee for current ps2nr or other hardware.

Keep a small synthetic trace for this failure mode. At 50 Hz, feed 24 intervals of 20 ms followed by five of 120 ms. The local analyzer's `current` rule requests a drop at interval 27, while its older `existing` rule waits until 29. Compare against the compiled controller and vary a single interval around each boundary. Wall time alone cannot identify the bottleneck.

## 4. Milestones 5 to 7 — Visual regressions

Use `scan_colour_transients.cpp`, `picture_cadence.py` and `compare_dumps.py` to identify suspect pictures. Record the field, picture ID, affected region, reference and first divergent draw when available. Run temporal checks on consecutive pictures. Explicitly identify sparse captures so a skipped sample cannot masquerade as a flash.

1. **Generic cases:** detect an injected one-picture color burst, a black frame, duplicate pictures and a missing overlay. Include a moving sign, legitimate fade, static menu and camera cut. The three-picture color detector searches nearby pixels for motion; blackouts and missing content require separate checks.
2. **WRC:** compare road seams, lane markings, thin posts, wheel and projected shadow regions, headlights and house flashes. Use `check_wrc_ultra.py` as a scenario reference. Earlier seam experiments improved a marking while disturbing the shadow under the car. Require both regions to pass.
3. **Tokyo Xtreme Racer:** adapt `check_txr3_lighting.py` to identify Takebashi flashes using actual presentation IDs. Move its fixed sample dimensions and bounds into the scenario. Check Drift 2 foliage reversals, rail intrusions and mirror visibility separately.
4. **TOCA and Auto Modellista:** retain Clio paint highlights, dashboard strokes, reflections, HUD alignment and race-camera framing. Compare intentional enhancements with reviewed regions and tolerances. Require exact output for unchanged deterministic paths.
5. **High refresh:** count distinct pictures separately from presents. Pair repeated-image analysis with simulation ticks, input latency, audio drift and race-state comparisons before enabling interpolation.

## 5. Delivery and evidence

Organize the proposed `tools/qa/` package by responsibility: `performance/`, `graphics/`, `audio/`, `input/`, `replay/` and `compatibility/`. Keep shared readers in one place. Group tests by purpose under `tests/regression/`, `tests/synthetic/` and `tests/fault_injection/`. Reuse existing test targets when they already cover a case.

1. **First review:** add offline readers, synthetic inputs and negative tests under the proposed `tools/qa/` and `tests/` directories. Corrupt one input, checkpoint, frame row, cache record and backup independently. Each must fail for the expected reason. The report must distinguish a regression, an invalid comparison and an untested device.
2. **Second review:** integrate the synthetic C++ cases into disc-free CI. Verify that disabled fast paths and unsupported profiles select safe fallbacks. Keep game-specific assumptions in fixtures. Adapt the tests to current sources before trusting results.
3. **Third review:** run private WRC, TOCA and TXR comparisons, then decide on the transfer optimization. Archive anonymized methodology and negative findings under the proposed `docs/research/` directory. Keep raw logs, traces, input recordings, captures, state, cards, disc data, credentials and deployment scripts out of public artifacts.
4. **Interface:** extend the [offline checks](#offline-checks-available-now) with run manifests, `compare` and `detect-artifacts`. Keep a distinct status for insufficient evidence.

Retain the reasons earlier experiments stayed inconclusive. WRC traces showed that an emulation stall could correspond to a presentation several pictures earlier. A swap-mode change alone did not resolve long submission stalls. TXR queue saturation was intermittent. A short Sega Rally upload-cache comparison changed direction when run order changed. Repeat under matched load before changing defaults.
