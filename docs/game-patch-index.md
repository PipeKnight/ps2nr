# Game patch index

**29 December 2026 · [Feature audit](game-feature-audit.md) · [Repository codes and pinned revisions](game-feature-audit.md#source-revisions)**

Use this index to find the original patch before implementing a feature. Each row represents one distinct Git blob. Its link opens a pinned copy in the first game listed. The remaining games contain identical bytes, sometimes under a different filename. The short names omit ordering prefixes. Search for a feature, a game code or a blob ID. Auto Modellista maintains its changes directly in source.

The table covers all 2,294 `.patch` files at the 22 audited revisions. The 564 rows include four files outside `patches/`: `TT`'s pause-consumer test and `RE`'s three Android experiments. The index records presence in Git. Consult the build manifest, patch order and runtime settings before drawing conclusions about a package.

To repeat the count, run `git ls-tree -r <commit>` in each game, retain paths ending in `.patch` and group the entries by full blob ID. For the family comparison, restrict each game to `patches/` and intersect the sets of blob IDs. For support files, intersect pairs of path and blob ID under `scripts/`, `tools/`, `tests/` and `android/`. Recheck every changed and newly added path, including scripts outside those directories.

## Common to all 21 patch sets

| Patch | Example · blob | Games |
|---|---|---|
| audio-drain | [`92cc5415fb9d`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzz-audio-drain.patch) | All 21 |
| audio-stall | [`336cb206a23a`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-audio-stall.patch) | All 21 |
| audio-start | [`b2327f63de18`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-audio-start.patch) | All 21 |
| audio-tempo | [`5aafc85ff8ef`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-audio-tempo.patch) | All 21 |
| audio-video-start | [`efa7d6ef89f8`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-audio-video-start.patch) | All 21 |
| batch-base-sprites | [`c577ff4c26c9`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-batch-base-sprites.patch) | All 21 |
| bus-state | [`d797906cc73e`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzz-bus-state.patch) | All 21 |
| capture-rgb | [`e4d8961ea761`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-capture-rgb.patch) | All 21 |
| display-queue | [`cc14549ed8ac`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zz-display-queue.patch) | All 21 |
| exact-gs-reads | [`cc4027fbdd95`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-exact-gs-reads.patch) | All 21 |
| fifo-copy | [`3d967233bd3b`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzz-fifo-copy.patch) | All 21 |
| frame-timer | [`49442afa4c34`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-frame-timer.patch) | All 21 |
| gs-upload-cache-overlap | [`e4401d17be1d`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-v0.0.5-gs-upload-cache-overlap.patch) | All 21 |
| log-exit | [`ac331617d495`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-log-exit.patch) | All 21 |
| pad-pressure | [`91b1a49bf242`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-pad-pressure.patch) | All 21 |
| picture-filters | [`350c1786b2ff`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-picture-filters.patch) | All 21 |
| present-times | [`0a6d3121d5c5`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzz-present-times.patch) | All 21 |
| queue-memory | [`1b73358b67de`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-queue-memory.patch) | All 21 |
| quick-menu-audio | [`a6174208d8d4`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-quick-menu-audio.patch) | All 21 |
| racing-triggers | [`88eb902f6986`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-racing-triggers.patch) | All 21 |
| sdl-auto-scale | [`b9ef058afa95`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-sdl-auto-scale.patch) | All 21 |
| sound-headroom | [`85af8dc0ed09`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-sound-headroom.patch) | All 21 |
| startup-draw | [`9effcbc30358`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-startup-draw.patch) | All 21 |
| vector-and-fields | [`4d057db2857a`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzz-vector-and-fields.patch) | All 21 |
| vif-linear | [`30ff0d023e47`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzz-vif-linear.patch) | All 21 |
| vu0-returns | [`26e01940d14d`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzz-vu0-returns.patch) | All 21 |
| vu1-setup-drain | [`5275b92881c2`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-vu1-setup-drain.patch) | All 21 |
| wheel2-feedback | [`d16b08a5c813`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-wheel2-feedback.patch) | All 21 |
| window-cadence | [`0175906aa023`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-window-cadence.patch) | All 21 |

## Shared by 2 to 20 games

| Patch | Example · blob | Games |
|---|---|---|
| achievements | [`d4ffd297bb9b`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/ps2-native-recomp-z-zzzzzz-achievements.patch) | BK W3 W4 RE |
| alarm-cancel | [`2b993bbc6204`](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/alarm-cancel.patch) | ID K2 RR RU FF |
| any-folder | [`fddcd66e7ebe`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/any-folder.patch) | BG BK EN ID K2 C1 RU FF WM W3 W4 |
| audio-jitter | [`3421b2fabe6c`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/audio-jitter.patch) | W3 W4 |
| audio-jitter | [`599b2990ac0b`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/audio-jitter.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| audio-pace | [`2b526e4c69f5`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-audio-pace.patch) | SR X3 D2 |
| audio-pace | [`c52f93c515d7`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-audio-pace.patch) | RR T2 D1 XZ RE |
| audio-resume | [`21fd57745e3b`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/audio-resume.patch) | W3 W4 |
| audio-resume | [`330919dcb55d`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/audio-resume.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| auto-scale | [`8828ab86f46d`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-auto-scale.patch) | BG BK EN ID K2 RR C1 RU FF X3 D1 D2 XZ TT WM |
| auto-scale | [`919d70833268`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-auto-scale.patch) | SR T2 T3 |
| auto-scale | [`a7a7c550d41f`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-auto-scale.patch) | W3 W4 RE |
| axis | [`a1af6819f02d`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-zzzzzzzzzzz-axis.patch) | T2 T3 |
| axis | [`a3bf1357f5ce`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-zzzzzzzzzzz-axis.patch) | W3 W4 RE |
| axis | [`c6d1a2c69e84`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/blob/dae199b71fbe5b1b42bb15dddafd29adc92f6908/patches/ps2-native-recomp-z-zzzzzzzzzzz-axis.patch) | D1 XZ |
| build-simd | [`e23bef3ec958`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/build-simd.patch) | BG BK EN ID K2 C1 RU WM W3 W4 RE |
| card-snapshot | [`46f9314c5968`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zz-card-snapshot.patch) | SR X3 D1 D2 XZ RE |
| card-write | [`69d8c3251cb0`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-card-write.patch) | RR SR X3 D1 D2 XZ TT RE |
| card-write | [`7c0ab3c24f29`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-card-write.patch) | BG BK EN ID K2 C1 RU FF T2 T3 WM W3 W4 |
| clear-motion | [`5a518a5ba8be`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/clear-motion.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| clear-motion | [`ead16ce6d931`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/clear-motion.patch) | W3 W4 |
| complete-downloads | [`32532e25c352`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzzzzzz-1-complete-downloads.patch) | SR X3 D1 D2 XZ |
| decode-index | [`4f7660ea4edc`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/decode-index.patch) | BG BK EN ID K2 RU FF WM |
| decode-index | [`b4cbe749ea3e`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/decode-index.patch) | W3 W4 RE |
| display / txr-display | [`24ebb6dac9d1`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-txr-display.patch) | BG BK EN ID K2 RR C1 RU SR FF T2 T3 X3 D1 D2 XZ TT WM |
| draw-shortcuts | [`5ad06315e41e`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/draw-shortcuts.patch) | W3 W4 RE |
| driving-keys | [`1e47d6809eb9`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/blob/dae199b71fbe5b1b42bb15dddafd29adc92f6908/patches/ps2-native-recomp-zzzz-3-driving-keys.patch) | D1 D2 |
| driving-keys | [`4127fcdaba18`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-zzzz-3-driving-keys.patch) | X3 XZ |
| dvd-chd-setup | [`31d50c3aa859`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-v0.0.5-dvd-chd-setup.patch) | T2 T3 |
| ee-critical-section | [`6123f5858623`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ee-critical-section.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| ee-critical-section | [`6a433c200025`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ee-critical-section.patch) | W3 W4 |
| ee-dynamic-delay-slot | [`6b48bd6d3ea3`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ee-dynamic-delay-slot.patch) | BG BK EN ID K2 RU WM W3 W4 |
| ee-interactive | [`1da24c73926d`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-ee-interactive.patch) | W3 W4 RE |
| exact-lines | [`5dd46929f744`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/exact-lines.patch) | BG BK EN K2 C1 RU |
| field-lines | [`50e40bc68511`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/field-lines.patch) | BG EN K2 WM |
| field-motion | [`e7882e342c8c`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/field-motion.patch) | BG EN K2 WM |
| field-motion-both | [`d5566944b980`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/field-motion-both.patch) | BG K2 WM |
| field-motion-text | [`c11b8285f201`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/field-motion-text.patch) | BG K2 WM |
| fifo-overlap | [`b68b4a2da837`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-zz-fifo-overlap.patch) | T2 T3 |
| final-present | [`5c5749265cb8`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/final-present.patch) | W3 W4 |
| final-present | [`7d1845c83b84`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/final-present.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| first-present | [`2026b984e824`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/first-present.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| first-present | [`d5bce46cb238`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/first-present.patch) | W3 W4 RE |
| focus-input | [`f2af134c4f93`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/focus-input.patch) | W3 W4 |
| full-screen-guard | [`70c223cef968`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/blob/dae199b71fbe5b1b42bb15dddafd29adc92f6908/patches/ps2-native-recomp-zzz-1-full-screen-guard.patch) | D1 XZ |
| fullscreen-guard | [`42168ef59f96`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/fullscreen-guard.patch) | W3 W4 |
| fullscreen-guard | [`5eb981531a3c`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/fullscreen-guard.patch) | EN ID K2 C1 RU FF TT |
| game-format | [`88037bd53b45`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/game-format.patch) | W3 W4 |
| gamepad-buttons | [`a8a2670e2140`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzz-gamepad-buttons.patch) | RR SR T2 T3 W3 W4 RE |
| gamepad-buttons | [`e75e65fef83a`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzz-gamepad-buttons.patch) | BG BK EN ID K2 C1 RU FF X3 D1 D2 XZ TT WM |
| gif-path3 | [`2ee5bf3fea42`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-gif-path3.patch) | BG BK EN ID K2 RU WM W3 W4 RE |
| gs-clut-history | [`e2be32279b3e`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-gs-clut-history.patch) | BG BK EN ID K2 RU WM W3 W4 RE |
| gs-clut-prefix | [`8cf64bcb74c7`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-gs-clut-prefix.patch) | BG BK EN ID RU WM W3 W4 RE |
| gs-decode-locality | [`90140ae2be4c`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-gs-decode-locality.patch) | W3 W4 RE |
| gs-field-snapshot | [`625c49f84610`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-gs-field-snapshot.patch) | W3 W4 RE |
| gs-native32 | [`3f9b9b712e0c`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-gs-native32.patch) | W3 W4 RE |
| headless-exit | [`f6ea3f86bec8`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-headless-exit.patch) | BG BK EN ID K2 RU WM W3 W4 RE |
| held-textures | [`696ac2bd7866`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/held-textures.patch) | W3 W4 RE |
| held-textures | [`6bb1b8d897e9`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/held-textures.patch) | BG BK EN ID K2 C1 RU FF WM |
| host-uploads | [`3d2dd3ae0767`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/host-uploads.patch) | BG BK EN ID K2 C1 RU FF TT WM W3 W4 |
| host-uploads | [`4745d6d5608e`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/blob/dae199b71fbe5b1b42bb15dddafd29adc92f6908/patches/ps2-native-recomp-zzzzzzz-1-host-uploads.patch) | D1 D2 XZ |
| hud-samples | [`aee066af7ac3`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzz-hud-samples.patch) | RR SR T2 T3 X3 D1 D2 XZ W3 W4 RE |
| intel-dx12-draw | [`a31c3987141b`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-intel-dx12-draw.patch) | W3 W4 RE |
| iop-loader-stack | [`1dd52b763d48`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-iop-loader-stack.patch) | BG BK EN ID K2 RU WM W3 W4 RE |
| iop-module-names | [`52eb5df7f8c3`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-iop-module-names.patch) | W3 W4 RE |
| iop-start-args | [`fe80489461dc`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/iop-start-args.patch) | BG BK EN ID RU W3 W4 |
| iop-thread-start | [`f52733f80980`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-iop-thread-start.patch) | BG BK EN ID RU WM W3 W4 RE |
| late-depth | [`92d7ae01d639`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/late-depth.patch) | EN RU |
| late-depth-places | [`3cba08d9f99a`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/late-depth-places.patch) | EN RU |
| live-camera-header | [`74ca541dfe22`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzz-live-camera-header.patch) | RR SR T2 T3 |
| live-sse41 | [`7b2f408fc91d`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/live-sse41.patch) | BG BK EN ID K2 C1 RU FF WM |
| live-sse41 | [`bad0a37369e4`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/live-sse41.patch) | W3 W4 RE |
| load-pads | [`c8d43126b7bb`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/load-pads.patch) | W3 W4 |
| load-pads | [`ea1b35e25a7e`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/load-pads.patch) | BG EN ID K2 C1 RU FF WM |
| menu-scale | [`2b3c20f0acd8`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/menu-scale.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| menu-scale | [`8fcff3dd2bb9`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/menu-scale.patch) | W3 W4 |
| mipmap-warmup | [`0ca71c618613`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzz-mipmap-warmup.patch) | RR T2 T3 D1 D2 XZ W3 W4 RE |
| mipmap-warmup | [`f92f2251616a`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzz-mipmap-warmup.patch) | BG BK EN ID K2 C1 RU FF X3 TT WM |
| native-spans | [`7be5c04bcd05`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-native-spans.patch) | T2 T3 |
| native-triangles | [`c6435d1b4f8a`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-native-triangles.patch) | T2 T3 |
| no-sdl-picture | [`07cac950038a`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/blob/dae199b71fbe5b1b42bb15dddafd29adc92f6908/patches/ps2-native-recomp-zzz-5-no-sdl-picture.patch) | D1 XZ |
| no-sdl-picture | [`605b607654d3`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/no-sdl-picture.patch) | W3 W4 RE |
| no-sdl-picture | [`e8604ad73e3e`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/no-sdl-picture.patch) | BG BK EN ID K2 C1 RU FF WM |
| no-software-card | [`854b007e57da`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/no-software-card.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| no-software-card | [`c113113f7ba3`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/no-software-card.patch) | W3 W4 |
| no-software-card | [`fc2664888bef`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzz-6-no-software-card.patch) | SR T2 T3 X3 D1 D2 XZ |
| old-compiler-last | [`3a187828fa6c`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/old-compiler-last.patch) | FF W3 W4 |
| pad-layout | [`3c92af0f2743`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/pad-layout.patch) | BG WM |
| pad-layout | [`5434f0e269e2`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/pad-layout.patch) | C1 RU |
| pad-layout | [`54b2213e4e52`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/pad-layout.patch) | W3 W4 |
| pad-layout | [`76ebe68ec395`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/pad-layout.patch) | BK EN ID K2 |
| pad-layout | [`dec32de2d637`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/blob/dae199b71fbe5b1b42bb15dddafd29adc92f6908/patches/ps2-native-recomp-zzz-2-pad-layout.patch) | D1 XZ |
| pad-list | [`37ee9588baa7`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzz-4-pad-list.patch) | T2 T3 |
| pad-list | [`7271f84b75ff`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-zzz-4-pad-list.patch) | X3 D1 D2 XZ |
| pad-list | [`bc601b00425b`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/pad-list.patch) | BG BK EN K2 C1 RU FF WM W3 W4 RE |
| pad-menu-test / wheel2-menu-test | [`c723f0d253a8`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-pad-menu-test.patch) | BG BK EN ID K2 C1 RU FF X3 D1 D2 XZ TT WM |
| pad-pedal-range | [`08a0e56a42a1`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/pad-pedal-range.patch) | BG EN ID K2 WM |
| pad-ports | [`3753bf4d467f`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/pad-ports.patch) | W3 W4 |
| pad-ports | [`9cd82682db93`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/pad-ports.patch) | C1 FF |
| pad-ports | [`b43140404f9c`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/blob/dae199b71fbe5b1b42bb15dddafd29adc92f6908/patches/ps2-native-recomp-zzz-3-pad-ports.patch) | D1 XZ |
| pad-shoulders | [`17f4e93be630`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-pad-shoulders.patch) | W3 W4 |
| pad-shoulders | [`9ff3c77b6e59`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-pad-shoulders.patch) | BG BK EN ID K2 C1 RU FF X3 D1 D2 XZ TT WM |
| parallel-draw | [`013f51ca7077`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-parallel-draw.patch) | W3 W4 RE |
| plain-textures | [`593292d84ab9`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-plain-textures.patch) | T2 T3 |
| present-trace | [`d3ae33078688`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/present-trace.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| presentation-audio | [`1c0f0c531771`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzz-presentation-audio.patch) | BG BK EN ID K2 C1 RU FF X3 D2 TT WM |
| presentation-audio | [`8b55902d7582`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-zzzzzzzzzz-presentation-audio.patch) | W3 W4 |
| programs-later | [`f91cee901c2b`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/programs-later.patch) | W3 W4 |
| queue-start | [`5336f65cdd67`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-queue-start.patch) | W3 W4 RE |
| queue-start | [`cc8230707a71`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-queue-start.patch) | BG BK EN ID K2 RR C1 RU SR FF T2 T3 X3 D1 D2 XZ TT WM |
| quick-audio | [`070c99bb8399`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/quick-audio.patch) | W3 W4 |
| quick-audio | [`1c45c886412b`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/quick-audio.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| quick-load-version-notice | [`5e9955c709dc`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/quick-load-version-notice.patch) | W3 W4 |
| quick-load-version-notice | [`f0704e9046fa`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/quick-load-version-notice.patch) | BG BK EN ID K2 C1 FF WM |
| racing-key-card | [`7981ec2a352b`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-racing-key-card.patch) | BG BK EN ID K2 RR C1 RU SR FF X3 D1 D2 XZ TT WM W3 W4 RE |
| racing-key-card | [`84c1c335a184`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-racing-key-card.patch) | T2 T3 |
| readback-limit | [`2a0e4a2e4ddd`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-readback-limit.patch) | W3 W4 RE |
| readback-limit | [`4aa88d0fe1ca`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-readback-limit.patch) | BG BK EN ID K2 RR C1 RU SR FF T2 T3 X3 D1 D2 XZ TT WM |
| reduce-aa | [`4d09ef183c17`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzz-reduce-aa.patch) | RR SR T2 T3 X3 D1 D2 XZ RE |
| render-extent | [`20d05083d9e2`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-render-extent.patch) | W3 W4 RE |
| render-extent | [`2b12ade35ab2`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-render-extent.patch) | SR T2 T3 |
| render-extent | [`b8bacca4823b`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-render-extent.patch) | BG BK EN ID K2 C1 RU FF X3 D1 D2 XZ TT WM |
| riding-input | [`fde1346b220a`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/riding-input.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| riding-keys | [`3a8903316ed7`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/riding-keys.patch) | W3 W4 |
| road-filter | [`a3b8bda095e6`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-zzzzzzzzz-road-filter.patch) | W3 W4 RE |
| road-filter-off | [`ddcb6d665f28`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/road-filter-off.patch) | W3 W4 RE |
| road-joins-index | [`dea2a1d3e42e`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/road-joins-index.patch) | W3 W4 RE |
| runtime-progress | [`8d821af19ce0`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzzzzzz-3-runtime-progress.patch) | SR X3 D1 D2 XZ |
| sample-spans | [`3260e45700e2`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-sample-spans.patch) | SR T2 T3 |
| sample-spans | [`9b0387fb230a`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-sample-spans.patch) | W3 W4 RE |
| sample-spans | [`d0c6e0cfd942`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-sample-spans.patch) | BG BK EN ID K2 RR C1 RU FF X3 D1 D2 XZ TT WM |
| scale-cache | [`b7c6dcb42a36`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzz-scale-cache.patch) | BG BK EN ID K2 RR C1 RU SR FF T2 X3 D1 D2 XZ TT WM W3 W4 RE |
| sdl-copy-ring | [`379b3c5e3d9b`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/sdl-copy-ring.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| sdl-copy-ring | [`738c3029aded`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/sdl-copy-ring.patch) | W3 W4 RE |
| sdl-present | [`f3200e4149b5`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-sdl-present.patch) | T2 T3 |
| sdl-submit | [`4ee7ef8f77fb`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzzzzzzzz-sdl-submit.patch) | SR T2 T3 X3 D1 D2 XZ W3 W4 RE |
| sdl-submit | [`bd9662e4e3dd`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzz-sdl-submit.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| sdl-timing | [`6b5246b2bbf3`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzz-sdl-timing.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| sdl-timing | [`a8f7d4123807`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzzzzzz-sdl-timing.patch) | SR T2 T3 X3 D1 D2 XZ W3 W4 RE |
| setup-pixels | [`8e5543491520`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/setup-pixels.patch) | W3 W4 RE |
| setup-progress | [`f81a1eee2756`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzzzzzz-2-setup-progress.patch) | SR X3 D1 D2 XZ |
| shadow-mask-filter | [`8aec69445214`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-shadow-mask-filter.patch) | W3 W4 RE |
| shadow-receiver-depth | [`e3884a780695`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-shadow-receiver-depth.patch) | W3 W4 RE |
| silent-clock | [`6c9a4b8a1c3d`](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/silent-clock.patch) | ID RU FF TT W3 W4 |
| silent-clock | [`cd9c3e3441f0`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzzzzzz-5-silent-clock.patch) | SR X3 D1 D2 XZ |
| silent-clock | [`da4500868731`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/silent-clock.patch) | BG EN K2 WM |
| slow-seconds | [`51bbff4a61b7`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/slow-seconds.patch) | BG BK K2 C1 FF WM W3 W4 RE |
| slow-seconds | [`7b57fb965561`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/slow-seconds.patch) | EN RU |
| slow-seconds | [`7bf3028fb3a6`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzz-2-slow-seconds.patch) | SR T2 T3 X3 D1 D2 XZ |
| sound-driver | [`79d362a68498`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzzzzzz-4-sound-driver.patch) | SR X3 D1 D2 XZ |
| sound-driver | [`cdaaedd62959`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/sound-driver.patch) | BG EN ID K2 C1 RU FF TT WM W3 W4 |
| spu2-reverb-state | [`c9e021b32a61`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/spu2-reverb-state.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| spu2-reverb-state | [`da2259cd23cb`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/spu2-reverb-state.patch) | W3 W4 |
| start-hint | [`7ce030dd3d9c`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/start-hint.patch) | W3 W4 |
| start-hint | [`b8566b21ace0`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/start-hint.patch) | C1 SR FF T2 T3 X3 D1 D2 XZ |
| startup-arena | [`97ae09a199f6`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-startup-arena.patch) | W3 W4 RE |
| startup-arena | [`9fc06b12cc1e`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-startup-arena.patch) | BG BK EN ID K2 RR C1 RU SR FF T2 T3 X3 D1 D2 XZ TT WM |
| state-version-message | [`161ca2ca94a6`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/state-version-message.patch) | BG BK ID K2 C1 FF WM |
| state-version-message | [`fddecee5aabc`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/state-version-message.patch) | W3 W4 |
| stereo-bus | [`17292d24669f`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzz-stereo-bus.patch) | BG BK EN ID K2 RR C1 RU SR FF T2 X3 D1 D2 XZ TT WM W3 W4 RE |
| strip-blocks | [`09acb0a9ddae`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/strip-blocks.patch) | W3 W4 RE |
| sustained-load | [`2bd6bd195325`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-sustained-load.patch) | W3 W4 RE |
| sustained-load | [`5b41a6f565e5`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-sustained-load.patch) | RR SR T2 T3 |
| sustained-load | [`605945c365dd`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-sustained-load.patch) | BG BK EN ID K2 C1 RU FF X3 D1 D2 XZ TT WM |
| test-driver | [`2c7350e04381`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/test-driver.patch) | BG EN K2 WM |
| test-driver | [`427765392356`](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/test-driver.patch) | ID C1 RU W3 W4 |
| test-skip-draw | [`31b468501307`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/test-skip-draw.patch) | BG BK EN ID K2 C1 RU FF WM |
| test-skip-draw | [`63428a1576be`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/test-skip-draw.patch) | W3 W4 |
| texel-rounding | [`6899d543c1b2`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/texel-rounding.patch) | W3 W4 |
| texel-rounding | [`d332fc89fd2e`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/texel-rounding.patch) | BG BK EN ID K2 C1 RU WM |
| toca-auto-scale | [`223a5a3e2271`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-toca-auto-scale.patch) | T2 T3 |
| track-runtime | [`9bedcd99608a`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-track-runtime.patch) | W3 W4 RE |
| txr-compiler-path | [`956c896f937a`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-txr-compiler-path.patch) | BG BK EN ID K2 C1 RU FF X3 D1 D2 XZ TT WM |
| txr-window-drain | [`cbfaac8bb616`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-txr-window-drain.patch) | X3 D1 D2 XZ |
| ultra | [`f085a5dc82b1`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-zzzzzzzzzzz-ultra.patch) | BG BK EN ID K2 C1 RU FF X3 TT WM |
| upstream-decode-rows | [`0b3f7e63d663`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/upstream-decode-rows.patch) | BK EN ID RU FF |
| upstream-defer-copies | [`7d5b60730c24`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-defer-copies.patch) | W3 W4 RE |
| upstream-defer-copies | [`a1f438bc6db3`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-defer-copies.patch) | BG BK EN ID C1 RU FF |
| upstream-packed-triplets | [`a50073a8c1f2`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-packed-triplets.patch) | BG BK EN ID C1 RU FF WM |
| upstream-packed-triplets | [`d643bc482970`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-packed-triplets.patch) | W3 W4 RE |
| upstream-shape-append | [`c5684b230ad3`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-shape-append.patch) | W3 W4 RE |
| upstream-shape-append | [`d2ca3f40a230`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-shape-append.patch) | BG BK EN ID C1 RU FF WM |
| upstream-tile-spans | [`2c6ba92107e4`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-tile-spans.patch) | BG BK EN ID C1 RU FF WM |
| upstream-tile-spans | [`78939c7e35a7`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-tile-spans.patch) | W3 W4 RE |
| upstream-timer-wait | [`318f32081808`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-timer-wait.patch) | W3 W4 RE |
| upstream-timer-wait | [`dcadbb099eb2`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-timer-wait.patch) | BG BK EN ID RU FF |
| upstream-vif-lost-stream | [`434e818b426b`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-vif-lost-stream.patch) | W3 W4 RE |
| upstream-vif-lost-stream | [`72d1f9b62ca5`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-vif-lost-stream.patch) | BG EN RU FF |
| upstream-vu-divide-flags | [`3f669c7f7383`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-vu-divide-flags.patch) | W3 W4 RE |
| upstream-vu-divide-flags | [`67b764826ab4`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-vu-divide-flags.patch) | BG EN FF |
| upstream-vu0-four-lanes | [`3cb6e9f19bab`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-vu0-four-lanes.patch) | W3 W4 RE |
| upstream-vu0-four-lanes | [`b34410a149cf`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/upstream-vu0-four-lanes.patch) | EN FF |
| upstream-vu0-known-flushed | [`0b3b7dc18d7b`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-vu0-known-flushed.patch) | BG BK EN ID RU FF |
| upstream-vu0-known-flushed | [`e0c45a4873c9`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-vu0-known-flushed.patch) | W3 W4 RE |
| upstream-vu0-poll-loops | [`4b60cf1a2682`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/upstream-vu0-poll-loops.patch) | EN FF |
| upstream-vu0-poll-loops | [`abf40aa1520c`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-vu0-poll-loops.patch) | W3 W4 RE |
| upstream-vu1-divide-inline | [`5e08d5463b13`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-vu1-divide-inline.patch) | BG C1 |
| upstream-vu1-divide-inline | [`d741ff7d587c`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-vu1-divide-inline.patch) | W3 W4 RE |
| upstream-vu1-divide-inline | [`e882d6d185f6`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/upstream-vu1-divide-inline.patch) | EN FF |
| upstream-vu1-jump-flags | [`056e57554db8`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/upstream-vu1-jump-flags.patch) | EN FF |
| upstream-vu1-jump-flags | [`de254db9ce8b`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-vu1-jump-flags.patch) | W3 W4 RE |
| upstream-vu1-round-to-zero | [`0bb585441467`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-vu1-round-to-zero.patch) | W3 W4 RE |
| upstream-vu1-round-to-zero | [`5ed0e9924494`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/upstream-vu1-round-to-zero.patch) | EN FF |
| upstream-vu1-round-to-zero | [`f7e6c45d171e`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-vu1-round-to-zero.patch) | BG C1 |
| upstream-vu1-step-limit | [`27db07b9b9e7`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/upstream-vu1-step-limit.patch) | W3 W4 RE |
| upstream-vu1-step-limit | [`6ecc56486a00`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/upstream-vu1-step-limit.patch) | EN FF |
| upstream-vu1-xgkick-delay | [`6f9e41204b35`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/upstream-vu1-xgkick-delay.patch) | EN FF |
| vif-in-place | [`1449b676fb44`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vif-in-place.patch) | BG BK EN ID K2 C1 RU FF WM |
| vif-in-place | [`5effa8449369`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/vif-in-place.patch) | W3 W4 RE |
| virtual-rumble | [`bd4925cbaf16`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/virtual-rumble.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| virtual-rumble | [`d8f158c92de3`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/virtual-rumble.patch) | W3 W4 |
| virtual-trigger-range | [`55037f5fff93`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-virtual-trigger-range.patch) | BG BK EN ID K2 C1 RU FF X3 D1 D2 XZ TT WM |
| virtual-trigger-range | [`f9618f4b064d`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-virtual-trigger-range.patch) | W3 W4 |
| vram-scale | [`91e20650d308`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-vram-scale.patch) | SR T2 T3 |
| vram-scale | [`c0d9c068797e`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-vram-scale.patch) | W3 W4 RE |
| vram-scale | [`ef9cd5b5ca70`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-z-vram-scale.patch) | BG BK EN ID K2 RR C1 RU FF X3 D1 D2 XZ TT WM |
| vu-indirect | [`293c4ec5abcc`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu-indirect.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| vu-indirect | [`7cef3f97404c`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/vu-indirect.patch) | W3 W4 RE |
| vu-kick-store | [`add70f5ce342`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu-kick-store.patch) | BG C1 WM |
| vu-kick-store | [`bec9e746100d`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/vu-kick-store.patch) | W3 W4 RE |
| vu-program-order | [`6c60e6010218`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/vu-program-order.patch) | W3 W4 RE |
| vu-progress | [`482b4828e948`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu-progress.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| vu-progress | [`62f6ea0f4a34`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/vu-progress.patch) | W3 W4 |
| vu-xgkick-delay | [`e3000a6218be`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/vu-xgkick-delay.patch) | BK ID K2 RU |
| vu0-exit | [`5bb040acbe66`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzz-vu0-exit.patch) | RR SR T2 X3 D1 D2 XZ |
| vu0-fixed-jumps | [`38b0af3937fb`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu0-fixed-jumps.patch) | BG RU |
| vu0-image | [`ed5b54bd5152`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu0-image.patch) | BG RU |
| vu0-sums | [`00b8793556bf`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu0-sums.patch) | BG RU |
| vu0-sums | [`6730a9511662`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zz-vu0-sums.patch) | RR SR T2 T3 X3 D1 D2 XZ |
| vu1-add-immediate-guard | [`0aea7f4f904e`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu1-add-immediate-guard.patch) | BG C1 |
| vu1-add-immediate-guard | [`6aa43f215a0c`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/vu1-add-immediate-guard.patch) | W3 W4 RE |
| vu1-exact-madd | [`2ed482e747cb`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/vu1-exact-madd.patch) | W3 W4 RE |
| vu1-prepare-programs | [`54aec1f930af`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu1-prepare-programs.patch) | BG EN ID K2 RR C1 RU FF |
| vu1-processor-cleanup | [`ec3592670e84`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu1-processor-cleanup.patch) | BG C1 |
| vu1-processor-cleanup | [`ef2944e4f1ec`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/vu1-processor-cleanup.patch) | EN FF |
| wheel | [`3d33d76ec7a2`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-wheel.patch) | W3 W4 RE |
| wheel | [`bd2bae763e2a`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-wheel.patch) | BG BK EN ID K2 RR C1 RU SR FF T2 T3 X3 D1 D2 XZ TT WM |
| wheel3-status | [`fdd3999c4a8b`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-wheel3-status.patch) | W3 W4 RE |
| wide-game-format | [`ea2e3202f655`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/wide-game-format.patch) | W3 W4 RE |
| window-drain | [`0efe650c26f6`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/window-drain.patch) | BG BK EN ID K2 C1 RU FF TT WM |
| window-drain | [`43c4e3ddac4b`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/window-drain.patch) | W3 W4 |
| windows-setup | [`4610c109ef19`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-v0.0.5-windows-setup.patch) | W3 W4 RE |
| windows-setup | [`edde03899622`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/ps2-native-recomp-v0.0.5-windows-setup.patch) | BG BK EN ID K2 RR C1 RU SR FF T2 X3 D1 D2 XZ TT WM |
| windows-zip-times | [`f1335e8b01ce`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-windows-zip-times.patch) | W3 W4 RE |
| wrc-cache-only | [`0b846abf7693`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-wrc-cache-only.patch) | W3 W4 RE |
| wrc-decoded-filter | [`d98e3dd04bd4`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-wrc-decoded-filter.patch) | W3 W4 RE |
| wrc-driving-labels | [`bf8e35913c59`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-zzzzzzzz-wrc-driving-labels.patch) | W3 W4 RE |
| wrc-native-raster | [`b4794ab20bd0`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-wrc-native-raster.patch) | W3 W4 RE |
| wrc-sprite-decode | [`e1489bdc90f4`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-wrc-sprite-decode.patch) | W3 W4 RE |
| wrc-tile-bounds | [`0c55eca6437b`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-wrc-tile-bounds.patch) | W3 W4 RE |
| wrc-wide-camera | [`2a3fd489cb7e`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-z-wrc-wide-camera.patch) | W3 W4 RE |
| wrc-word-order | [`2c62199709fe`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/ps2-native-recomp-wrc-word-order.patch) | W3 W4 RE |

## One game only

| Patch | Example · blob | Games |
|---|---|---|
| a1-ring | [`8ec341b505e3`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-a1-ring.patch) | T3 |
| achievements | [`00ced2b6cc01`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-z-zzzzzz-achievements.patch) | X3 |
| achievements | [`078a21e184a9`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzz-achievements.patch) | SR |
| achievements | [`0fc0d1d924fb`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzz-achievements.patch) | RR |
| achievements | [`6eb0ea2ebfb2`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-zzzzzz-achievements.patch) | T2 |
| achievements | [`9745075fa082`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzz-achievements.patch) | T3 |
| achievements | [`b84686ea6d3f`](https://github.com/PipeKnight/tokyo-xtreme-racer-zero/blob/1218a223fa8a6e20170b1fdbc7dfd55179eacaab/patches/ps2-native-recomp-z-zzzzzz-achievements.patch) | XZ |
| achievements | [`c55297da9ad9`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/blob/dae199b71fbe5b1b42bb15dddafd29adc92f6908/patches/ps2-native-recomp-z-zzzzzz-achievements.patch) | D1 |
| achievements | [`c5cbdb7dab12`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzz-achievements.patch) | D2 |
| achievements-bracket-path | [`767f1729f063`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/achievements-bracket-path.patch) | BK |
| amd-spans | [`ed6bfd3d5944`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/amd-spans.patch) | RU |
| arcade-overlap | [`40be20d165dd`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzzzzzzzzz-arcade-overlap.patch) | SR |
| arcade-pacing | [`c3bd3a1da2dc`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzzzz-arcade-pacing.patch) | SR |
| audio-pace | [`c6232855fd78`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-audio-pace.patch) | T3 |
| axis | [`3a49feb263a2`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzzzzzzz-axis.patch) | SR |
| axis | [`945079ab7a39`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzz-axis.patch) | RR |
| axis | [`b4cf4e6229c0`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzzzzzzz-axis.patch) | D2 |
| canopy | [`02170cda2068`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzz-canopy.patch) | D2 |
| canopy | [`ba7fd37df160`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzzzzzzzz-canopy.patch) | D2 |
| canopy-transition | [`83e21a8692f6`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-canopy-transition.patch) | D2 |
| capture-timing | [`79e8be3d8f32`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/patches/capture-timing.patch) | TT |
| card-snapshot | [`9fc25d883ac4`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-card-snapshot.patch) | RR |
| clear-motion | [`35768b903b30`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-z-zzzzzzzz-clear-motion.patch) | X3 |
| code-window-lookup | [`7a2359ffb02c`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-31-code-window-lookup.patch) | RE |
| complete-downloads | [`1bdd4cceda9d`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzzzzzzz-2-complete-downloads.patch) | T2 |
| complete-downloads | [`5fc2a9e7e08a`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-52-complete-downloads.patch) | RE |
| complete-downloads | [`7c7819922e81`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzzzzzzz-2-complete-downloads.patch) | T3 |
| decode-index | [`2250e6826c51`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/decode-index.patch) | C1 |
| depth-fifo | [`e8e0dd2b849a`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-depth-fifo.patch) | SR |
| depth-present | [`7e4ad93df776`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzz-depth-present.patch) | SR |
| depth-probe | [`84fa50dc7bd1`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zz-depth-probe.patch) | T2 |
| depth-probe | [`df4b230a2ce3`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zz-depth-probe.patch) | SR |
| depth-probe | [`f42f791201af`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zz-depth-probe.patch) | T3 |
| disc-reader-only | [`bcad5eba8937`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-disc-reader-only.patch) | T3 |
| disc-type | [`6366a6830331`](https://github.com/PipeKnight/wangan-midnight/blob/7b5a70871154f4a7003bcf9a5a742fcca0ac24fa/patches/disc-type.patch) | WM |
| draw-shortcuts | [`45944bd62810`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/draw-shortcuts.patch) | C1 |
| draw-shortcuts | [`5e12b4c04f37`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/draw-shortcuts.patch) | RU |
| draw-shortcuts | [`b7194fc3b973`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/draw-shortcuts.patch) | K2 |
| draw-shortcuts | [`e2eeb2515798`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/draw-shortcuts.patch) | FF |
| drawing-uploads | [`376e1d872346`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/drawing-uploads.patch) | RU |
| driving-keys | [`07ee1bb7cf8b`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzzz-3-driving-keys.patch) | T2 |
| driving-keys | [`0ea6360c2c0b`](https://github.com/PipeKnight/wangan-midnight/blob/7b5a70871154f4a7003bcf9a5a742fcca0ac24fa/patches/driving-keys.patch) | WM |
| driving-keys | [`144fdd1e17a7`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/driving-keys.patch) | BK |
| driving-keys | [`181f7260d4e7`](https://github.com/PipeKnight/wrc-4/blob/47d404eda5358b8b93a5fa88ae02ffc601e2ce36/patches/driving-keys.patch) | W4 |
| driving-keys | [`1864f131b6fb`](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/driving-keys.patch) | ID |
| driving-keys | [`19b372d51387`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/driving-keys.patch) | RU |
| driving-keys | [`65a769fdabf7`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/driving-keys.patch) | C1 |
| driving-keys | [`76a74c3a408c`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/driving-keys.patch) | BG |
| driving-keys | [`78074a9e45ad`](https://github.com/PipeKnight/wrc-3/blob/ee3719431c84981342e796dbe56f9642faba69ac/patches/driving-keys.patch) | W3 |
| driving-keys | [`82967b98d625`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzz-3-driving-keys.patch) | SR |
| driving-keys | [`9656c9f6d966`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/driving-keys.patch) | K2 |
| driving-keys | [`b973b20464a7`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/driving-keys.patch) | FF |
| driving-keys | [`cc25b1ad5d8b`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-45-driving-keys.patch) | RE |
| driving-keys | [`d7219a1e69d6`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/driving-keys.patch) | EN |
| driving-keys | [`eb16709244a1`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzz-driving-keys.patch) | RR |
| driving-keys | [`f4b1061ca078`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzzz-3-driving-keys.patch) | T3 |
| dtm-converted-model | [`f90d05e8dafd`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-converted-model.patch) | T3 |
| dtm-db5-cameras | [`3dcea3a58c28`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-db5-cameras.patch) | T3 |
| dtm-db5-dials | [`415ae90cb5e6`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-db5-dials.patch) | T3 |
| dtm-db5-shadow | [`07f5d5262cd5`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-db5-shadow.patch) | T3 |
| dtm-evo-speed | [`44fd81325296`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-evo-speed.patch) | T3 |
| dtm-free-race | [`72021f079c7b`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-free-race.patch) | T3 |
| dtm-mesh-limits | [`76d7fe7fb4c6`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-mesh-limits.patch) | T3 |
| dtm-mod | [`e12c4ce93a29`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-mod.patch) | T3 |
| dtm-variant | [`9d328bb2ccdd`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-variant.patch) | T3 |
| dtm-variant-cockpit | [`f993dc3b48a4`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-variant-cockpit.patch) | T3 |
| dtm-variant-sound | [`346e7375abda`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-variant-sound.patch) | T3 |
| dtm-variant-type | [`02f38b8f34fc`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dtm-variant-type.patch) | T3 |
| dvd-chd | [`041fe7e1278f`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-v0.0.5-dvd-chd.patch) | T2 |
| dvd-chd | [`8a5332e1e44d`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dvd-chd.patch) | T3 |
| dvd-folder | [`caa2f16b3ad0`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-dvd-folder.patch) | T3 |
| dxc-cache | [`723771821e26`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/dxc-cache.patch) | FF |
| ee-last-bits | [`22e883b970e6`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/patches/ee-last-bits.patch) | TT |
| engine-blend | [`2502016d2d89`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzz-engine-blend.patch) | T3 |
| engine-recovery | [`5cedb3b3dcb1`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-engine-recovery.patch) | T3 |
| fast-opening | [`590582974cf5`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-43-fast-opening.patch) | RE |
| fifo-overlap | [`b95038943599`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zz-fifo-overlap.patch) | SR |
| fifth-track-slot | [`bb8002e9c37c`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-fifth-track-slot.patch) | T3 |
| finish-entry | [`cc5f0c9718a4`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-finish-entry.patch) | T3 |
| fourth-track-slot | [`1b439391f235`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-fourth-track-slot.patch) | T3 |
| frame-log-card-time | [`390e9037835b`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/frame-log-card-time.patch) | FF |
| full-screen-guard | [`5bcaf0570818`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-zzz-1-full-screen-guard.patch) | D2 |
| full-screen-guard | [`6559bcc3c0f1`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzz-1-full-screen-guard.patch) | SR |
| full-screen-guard | [`8160ae44ae10`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzz-1-full-screen-guard.patch) | T2 |
| full-screen-guard | [`881bbd0f2aa5`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzz-1-full-screen-guard.patch) | T3 |
| full-screen-guard | [`b9893253e95d`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-zzz-1-full-screen-guard.patch) | X3 |
| full-screen-guard | [`be5a9a7f8a09`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-37-full-screen-guard.patch) | RE |
| fullscreen-guard | [`bb56cd7d3f43`](https://github.com/PipeKnight/wangan-midnight/blob/7b5a70871154f4a7003bcf9a5a742fcca0ac24fa/patches/fullscreen-guard.patch) | WM |
| fullscreen-guard | [`bee14a1a32f9`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/fullscreen-guard.patch) | BG |
| fullscreen-guard | [`c933c48e39c4`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/fullscreen-guard.patch) | BK |
| game-format | [`2bee8618e570`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-35-game-format.patch) | RE |
| gif-timing | [`e43cb5463087`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzzzzzzz-gif-timing.patch) | SR |
| gpu-line-rounding | [`7a657224b928`](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/gpu-line-rounding.patch) | ID |
| gpu-timestamp-period | [`5967437190cb`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/patches/gpu-timestamp-period.patch) | TT |
| helper-wait | [`0b4385b79f69`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/helper-wait.patch) | RU |
| host-uploads | [`38cece3819dd`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzzzzzz-1-host-uploads.patch) | T2 |
| host-uploads | [`967876743ebd`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-29-host-uploads.patch) | RE |
| host-uploads | [`9841ad304417`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzzzzzz-1-host-uploads.patch) | T3 |
| host-uploads | [`ae47fc6af001`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-zzzzzzz-1-host-uploads.patch) | X3 |
| host-uploads | [`cb32c7839b0e`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzzzzz-host-uploads.patch) | RR |
| ilink-interrupt | [`b6d7ecacbd73`](https://github.com/PipeKnight/wangan-midnight/blob/7b5a70871154f4a7003bcf9a5a742fcca0ac24fa/patches/ilink-interrupt.patch) | WM |
| imported-track-detail | [`8689e4b267cd`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-imported-track-detail.patch) | T3 |
| indexed-feedback | [`a32f88491527`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-indexed-feedback.patch) | T2 |
| inline-depth | [`2b6a25ddd41d`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzz-inline-depth.patch) | SR |
| intel-state-upload | [`5db4360eb775`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/patches/intel-state-upload.patch) | TT |
| leaf-coverage | [`91987285f4e5`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzz-leaf-coverage.patch) | D2 |
| leaf-grid | [`670b14eeccb1`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzz-leaf-grid.patch) | D2 |
| leaf-opacity | [`79da2087f3ad`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-leaf-opacity.patch) | D2 |
| leaf-quadrature | [`19eedb5624b0`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-leaf-quadrature.patch) | D2 |
| left-stick | [`0b0c2f446e3f`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/left-stick.patch) | EN |
| light-receiver-depth | [`a3119cbb12eb`](https://github.com/PipeKnight/wrc-4/blob/47d404eda5358b8b93a5fa88ae02ffc601e2ce36/patches/light-receiver-depth.patch) | W4 |
| light-receiver-depth | [`b969d6085b7a`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-33-light-receiver-depth.patch) | RE |
| linux-clock-lead | [`4c46bed922a2`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/patches/linux-clock-lead.patch) | TT |
| live-pitch | [`2d88df293df0`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-live-pitch.patch) | T3 |
| load-pads | [`367fa6b99885`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/load-pads.patch) | BK |
| masked-unpack | [`c3c62a30e99c`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/masked-unpack.patch) | RU |
| menu-hold | [`3e71ffea74e6`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/patches/menu-hold.patch) | TT |
| mipmap-warmup | [`fdc982b6730b`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-zzzzzzz-mipmap-warmup.patch) | SR |
| multitap | [`b6bf7acb73ab`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/multitap.patch) | BK |
| multitap-menu | [`1383e17c7b87`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/multitap-menu.patch) | BK |
| no-picture-copy | [`7de04931136c`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/no-picture-copy.patch) | FF |
| no-sdl-picture | [`1b29aa5646fe`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzz-5-no-sdl-picture.patch) | SR |
| no-sdl-picture | [`241b295dd26c`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzz-5-no-sdl-picture.patch) | T2 |
| no-sdl-picture | [`5dd476925bfe`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-zzz-5-no-sdl-picture.patch) | X3 |
| no-sdl-picture | [`a483ce38e629`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzz-5-no-sdl-picture.patch) | T3 |
| no-sdl-picture | [`cb0cda79003c`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-zzz-5-no-sdl-picture.patch) | D2 |
| no-software-card | [`7710c6b438e4`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-46-no-software-card.patch) | RE |
| no-software-card | [`8129b7a0844f`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzz-no-software-card.patch) | RR |
| old-compiler-last | [`6084a5162f35`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-50-old-compiler-last.patch) | RE |
| option-list | [`20d877b2b3ba`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-option-list.patch) | RR |
| pad-layout | [`16461ec00ed7`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-pad-layout.patch) | RR |
| pad-layout | [`16b649b813e4`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzz-2-pad-layout.patch) | T2 |
| pad-layout | [`3b4ab856a18f`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-38-pad-layout.patch) | RE |
| pad-layout | [`7eadf15cf9ee`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzz-2-pad-layout.patch) | T3 |
| pad-layout | [`8ac0bc29cbbe`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/pad-layout.patch) | FF |
| pad-layout | [`a8c605cab463`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-zzz-2-pad-layout.patch) | D2 |
| pad-layout | [`b8554c55a3b6`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-zzz-2-pad-layout.patch) | X3 |
| pad-layout | [`d6e038a6f6d5`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzz-2-pad-layout.patch) | SR |
| pad-layout-multitap | [`2781d1598385`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/pad-layout-multitap.patch) | BK |
| pad-list | [`2501687e21d4`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzz-4-pad-list.patch) | SR |
| pad-list | [`cee48bb80472`](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/pad-list.patch) | ID |
| pad-list | [`fce7d05f496d`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzz-pad-list.patch) | RR |
| pad-pedal-range | [`498827adb419`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/pad-pedal-range.patch) | BK |
| pad-pedal-stick | [`3d6d772dedd1`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/pad-pedal-stick.patch) | BG |
| pad-ports | [`04af62cb3168`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-39-pad-ports.patch) | RE |
| pad-ports | [`23c3f77eb3db`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/pad-ports.patch) | K2 |
| pad-ports | [`34ff378b1bfc`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/pad-ports.patch) | RU |
| pad-ports | [`4a9e3ebedae7`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzz-3-pad-ports.patch) | T2 |
| pad-ports | [`6d481f71a72c`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzz-3-pad-ports.patch) | SR |
| pad-ports | [`813afcd5acdb`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/pad-ports.patch) | EN |
| pad-ports | [`a23c0fa8e4e6`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-zzz-3-pad-ports.patch) | D2 |
| pad-ports | [`a4d2e13c7231`](https://github.com/PipeKnight/wangan-midnight/blob/7b5a70871154f4a7003bcf9a5a742fcca0ac24fa/patches/pad-ports.patch) | WM |
| pad-ports | [`ac6e1bd614e7`](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/pad-ports.patch) | ID |
| pad-ports | [`b61ddf253e1a`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/pad-ports.patch) | BG |
| pad-ports | [`c06e8f371d36`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzz-pad-ports.patch) | RR |
| pad-ports | [`daa79c55dceb`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-zzz-3-pad-ports.patch) | X3 |
| pad-ports | [`fccbb9aaa2ea`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzz-3-pad-ports.patch) | T3 |
| pad-ports-multitap | [`2ef93f61e88a`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/pad-ports-multitap.patch) | BK |
| pad-test | [`95260d0ea268`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-pad-test.patch) | T3 |
| page-shifts | [`cae4da05e06c`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/page-shifts.patch) | RU |
| paint-lighting | [`0580435e4d9e`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzz-paint-lighting.patch) | T3 |
| pause-consumer | [`701b1f93b9f6`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/tests/pause-consumer.patch) | TT |
| picture-skip | [`b5adec04bdd4`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/picture-skip.patch) | FF |
| programs-later | [`90170219a00b`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-49-programs-later.patch) | RE |
| programs-later | [`9ad3ab6656be`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/programs-later.patch) | FF |
| queue-depth | [`f79b05e86999`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzzzzz-queue-depth.patch) | SR |
| queue-uploads | [`89431e34e6dc`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzzzzzz-queue-uploads.patch) | SR |
| race-recovery | [`4b5f78d8bed8`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzz-race-recovery.patch) | T3 |
| rate-after-load | [`edca088a6bd9`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/rate-after-load.patch) | K2 |
| regional-disc | [`dae095da82fc`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-v0.0.5-regional-disc.patch) | T2 |
| render-extent | [`fbd82ab4c462`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-render-extent.patch) | RR |
| renderer | [`3c64c2a1e6ca`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/android/interactive/renderer.patch) | RE |
| replay-camera-lookup | [`f4e8b7ceaba2`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-replay-camera-lookup.patch) | T3 |
| restore-native | [`d86345168c26`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-restore-native.patch) | T2 |
| resume-input | [`8058924a8eab`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/patches/resume-input.patch) | TT |
| road-america | [`c1279053e057`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-road-america.patch) | T3 |
| road-america-rain | [`d3cdc991317b`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-road-america-rain.patch) | T3 |
| rolling-engine | [`c180399fa6d6`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzz-rolling-engine.patch) | T3 |
| runtime-progress | [`0348ae27ab60`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzzzzzzz-4-runtime-progress.patch) | T2 |
| runtime-progress | [`769d92b8868a`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzzzzzzz-4-runtime-progress.patch) | T3 |
| scale-cache | [`cd3ad96d11ed`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzz-scale-cache.patch) | T3 |
| scaled-depth | [`b4a4b102b353`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-zzz-scaled-depth.patch) | SR |
| sdl-submit | [`7df7a54ae597`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzz-sdl-submit.patch) | RR |
| sdl-timing | [`75234152f5d4`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzz-sdl-timing.patch) | RR |
| settings-camera | [`7d9945296fcc`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-settings-camera.patch) | RR |
| setup-complete-downloads | [`e8bc91cf59db`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzzzzzz-setup-complete-downloads.patch) | RR |
| setup-pixels | [`0a5d9310d1f1`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/setup-pixels.patch) | C1 |
| setup-pixels | [`67d4d5846c7f`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/setup-pixels.patch) | FF |
| setup-pixels | [`a30d9fd8d80a`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/setup-pixels.patch) | RU |
| setup-pixels | [`f6900360ec04`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/setup-pixels.patch) | K2 |
| setup-progress | [`166b9644df4f`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzzzzzz-setup-progress.patch) | RR |
| setup-progress | [`2aa353fe63b6`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-53-setup-progress.patch) | RE |
| setup-progress | [`f9ba02f272c5`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzzzzzzz-3-setup-progress.patch) | T3 |
| setup-progress | [`fd71fb9fa0c5`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzzzzzzz-3-setup-progress.patch) | T2 |
| silent-clock | [`04390d684cd7`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzzzzzzz-6-silent-clock.patch) | T3 |
| silent-clock | [`567ecf189c99`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-55-silent-clock.patch) | RE |
| silent-clock | [`791c3281a160`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/silent-clock.patch) | C1 |
| silent-clock | [`7d38d2d83ae7`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzzzzzzz-6-silent-clock.patch) | T2 |
| silent-clock | [`d24b94cf2de1`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/silent-clock.patch) | BK |
| slow-seconds | [`b8aee490d76a`](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/slow-seconds.patch) | ID |
| slow-seconds | [`f105f9418c1e`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzzz-slow-seconds.patch) | RR |
| soft-paint | [`3e5e7df58593`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzz-soft-paint.patch) | T3 |
| sound-device-back | [`19fa278025a5`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/sound-device-back.patch) | K2 |
| sound-device-back | [`b3ded1811e11`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzzzzzzz-sound-device-back.patch) | RR |
| sound-driver | [`26ab89fd207a`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-zzzzzzzz-5-sound-driver.patch) | T2 |
| sound-driver | [`55e766150521`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzzzzzzz-sound-driver.patch) | RR |
| sound-driver | [`6be7e2508731`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/sound-driver.patch) | BK |
| sound-driver | [`7e8c5e6da458`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzzzzzzz-5-sound-driver.patch) | T3 |
| sound-driver | [`e678e6af93df`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-54-sound-driver.patch) | RE |
| sound-silent-clock | [`508ac3ad6890`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzzzzzzz-sound-silent-clock.patch) | RR |
| spu2-checkpoint-blocks | [`20e02713ccad`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-spu2-checkpoint-blocks.patch) | T3 |
| spu2-envelope-timing | [`7aa5d170a18b`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-spu2-envelope-timing.patch) | T3 |
| spu2-envx-preview | [`943b236ed091`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-spu2-envx-preview.patch) | T3 |
| spu2-start-level | [`14fe1f793df3`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/patches/spu2-start-level.patch) | TT |
| spu2-start-level | [`2a122d915c1a`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzzzzzz-spu2-start-level.patch) | RR |
| start-hint | [`0551bbe7fe43`](https://github.com/PipeKnight/initial-d-special-stage/blob/7733ea518cd1a46ff6d786cdcefe0e766a37b871/patches/start-hint.patch) | ID |
| start-hint | [`249babeb5d1a`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/start-hint.patch) | K2 |
| start-hint | [`38bc4906fb5a`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/start-hint.patch) | BG |
| start-hint | [`7767eea7da20`](https://github.com/PipeKnight/tourist-trophy/blob/e08cb284e4ae16e57a4f9f96414d65741f079e40/patches/start-hint.patch) | TT |
| start-hint | [`7b7a16a6c463`](https://github.com/PipeKnight/wangan-midnight/blob/7b5a70871154f4a7003bcf9a5a742fcca0ac24fa/patches/start-hint.patch) | WM |
| start-hint | [`810db09dd8fb`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-47-start-hint.patch) | RE |
| start-hint | [`a83a9b81d2c6`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/start-hint.patch) | BK |
| start-hint | [`af4d27d8abef`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/start-hint.patch) | EN |
| start-hint | [`bd38d8aeb705`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-zzzzzzzz-start-hint.patch) | RR |
| start-hint | [`c0cf87010c8f`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/start-hint.patch) | RU |
| state-version-message | [`754334919317`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/state-version-message.patch) | RU |
| state-version-message | [`a9c424b0fff9`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/state-version-message.patch) | EN |
| stereo-bus | [`c945ae192e9a`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzz-stereo-bus.patch) | T3 |
| strip-blocks | [`4f975fff49cb`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/strip-blocks.patch) | K2 |
| strip-blocks | [`e3b940d88130`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/strip-blocks.patch) | RU |
| strip-blocks | [`edf0b355d3a8`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/strip-blocks.patch) | C1 |
| strip-blocks | [`f9e3e3295de8`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/strip-blocks.patch) | FF |
| strip-endpoints | [`abf74f02119d`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-z-zzzzzzzzzzzz-strip-endpoints.patch) | X3 |
| strip-fallback | [`c7bd44d7926f`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzz-strip-fallback.patch) | X3 |
| strip-lighting | [`0f3569ef78d7`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-z-zzzzzzzzz-strip-lighting.patch) | X3 |
| test-driver | [`33983a243417`](https://github.com/PipeKnight/bomberman-kart/blob/80c1ded219f0e13192352446cbb5204ecc5d5def/patches/test-driver.patch) | BK |
| test-driver-pad2 | [`16ca83bfe154`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/test-driver-pad2.patch) | RU |
| texture-path | [`0539a167229a`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-texture-path.patch) | T2 |
| texture-path | [`de9c07937376`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-texture-path.patch) | T3 |
| textures-ordinary-memory | [`ba24c96d0bc5`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-51-textures-ordinary-memory.patch) | RE |
| thread-data-16 | [`db959c918d5e`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/thread-data-16.patch) | RU |
| toca-intro-ee-entry | [`00719a056bd4`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-toca-intro-ee-entry.patch) | T3 |
| toca-reflections | [`0102e299d170`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-toca-reflections.patch) | T3 |
| track-select-maps | [`c483ccc45f9b`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-track-select-maps.patch) | T3 |
| txr3-camera | [`381b814b6205`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-txr3-camera.patch) | X3 |
| txrd2-foliage | [`56dc4dce6b36`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-txrd2-foliage.patch) | D2 |
| txrd2-rails | [`9e2eda0166a8`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-txrd2-rails.patch) | D2 |
| txrz-hud | [`98e268db7c5c`](https://github.com/PipeKnight/tokyo-xtreme-racer-zero/blob/1218a223fa8a6e20170b1fdbc7dfd55179eacaab/patches/ps2-native-recomp-txrz-hud.patch) | XZ |
| upstream-packed-triplets | [`5326509b3e72`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/upstream-packed-triplets.patch) | K2 |
| upstream-shape-append | [`815181590bc8`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/upstream-shape-append.patch) | K2 |
| upstream-tile-spans | [`fe3f4f22009d`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/upstream-tile-spans.patch) | K2 |
| upstream-vu1-divide-inline | [`f0cdd6e66230`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/upstream-vu1-divide-inline.patch) | K2 |
| upstream-vu1-jump-flags | [`8828986f1f48`](https://github.com/PipeKnight/racing-battle-c1-grand-prix/blob/f8fbe9203e4c364b4fbdef11ec116a0d46f5b878/patches/upstream-vu1-jump-flags.patch) | C1 |
| upstream-vu1-jump-flags | [`92b60d6b8fa4`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/upstream-vu1-jump-flags.patch) | K2 |
| upstream-vu1-jump-flags | [`bfc252e3408d`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/upstream-vu1-jump-flags.patch) | BG |
| upstream-vu1-round-to-zero | [`764918c9f450`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/upstream-vu1-round-to-zero.patch) | K2 |
| vector-2 | [`b956399ac3ec`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/android/interactive/vector-2.patch) | RE |
| vector-3 | [`db6d7377a12f`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/android/interactive/vector-3.patch) | RE |
| virtual-rumble | [`da15a6738d64`](https://github.com/PipeKnight/wrc-rally-evolved/blob/7dc0e96379d98fa3b3f478260d4dc76d780c8a37/patches/speed-42-virtual-rumble.patch) | RE |
| voice-trace | [`f4b24f3eb31f`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-zzzzzzzzzzzzz-voice-trace.patch) | T3 |
| vu0-exit | [`d0e0d4bfdab9`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-zzzzzz-vu0-exit.patch) | T3 |
| vu0-fast-calls | [`8fb3a82b8734`](https://github.com/PipeKnight/battle-gear-3/blob/c19c4aad0b673c4aba5a391586702d5cdd981938/patches/vu0-fast-calls.patch) | BG |
| vu0-fast-calls | [`fedd988e2bb6`](https://github.com/PipeKnight/rumble-racing/blob/4ac40b5ce9248a493ee14b18f0d1c94829da6d91/patches/vu0-fast-calls.patch) | RU |
| vu1-add-immediate-guard | [`57cb1cd6d56b`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/vu1-add-immediate-guard.patch) | EN |
| vu1-add-immediate-guard | [`c2db1d19699b`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/vu1-add-immediate-guard.patch) | K2 |
| vu1-add-immediate-guard | [`cd5c74b52bf4`](https://github.com/PipeKnight/the-fast-and-the-furious/blob/beeebd7e2437b05455839f6ae5c1a3c85e090aaf/patches/vu1-add-immediate-guard.patch) | FF |
| vu1-processor-cleanup | [`8560f8685252`](https://github.com/PipeKnight/kaido-battle-2/blob/d4ee7dc16dc927037aa0ad5d7deaa2827ce5ea17/patches/vu1-processor-cleanup.patch) | K2 |
| vulkan-first | [`ae7cd73612d2`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-vulkan-first.patch) | SR |
| warm-four | [`ef43e3634592`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz-warm-four.patch) | T2 |
| warm-surface | [`b49b5e1fbfb4`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-zzzzzzzz-warm-surface.patch) | D2 |
| wheel-steering-curve | [`19350f3cccc7`](https://github.com/PipeKnight/enthusia-professional-racing/blob/e4afed1ab198785312d06361b6cc11db08ed8730/patches/wheel-steering-curve.patch) | EN |
| wheel3-toca | [`74d32da51299`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-wheel3-toca.patch) | T3 |
| wheel3-toca | [`9f6180a669e4`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-wheel3-toca.patch) | T2 |
| wide-camera | [`1e7e7bdc1996`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift-2/blob/de8e519da0b3dc06cb5649c52a9d4fd9e4f7bd88/patches/ps2-native-recomp-z-wide-camera.patch) | D2 |
| wide-camera | [`7058b96c4d0f`](https://github.com/PipeKnight/toca-race-driver-2/blob/bf01d01e7472b65a0d425bbc7887bc73a4820f91/patches/ps2-native-recomp-z-wide-camera.patch) | T2 |
| wide-camera | [`8a9b6aa7bbbd`](https://github.com/PipeKnight/tokyo-xtreme-racer-drift/blob/dae199b71fbe5b1b42bb15dddafd29adc92f6908/patches/ps2-native-recomp-z-wide-camera.patch) | D1 |
| wide-camera | [`9a06449a49de`](https://github.com/PipeKnight/sega-rally-2006/blob/113e8b6b65f9c9d0f1ee575acd3b472de3406c06/patches/ps2-native-recomp-z-wide-camera.patch) | SR |
| wide-camera | [`a62757c70fc3`](https://github.com/PipeKnight/tokyo-xtreme-racer-3/blob/5c12600a7ee4a9016b086691834bc44d173e6a53/patches/ps2-native-recomp-z-wide-camera.patch) | X3 |
| wide-camera | [`d98af9a58046`](https://github.com/PipeKnight/r-racing-evolution/blob/190d2cee5e0a6c7295ff6cad76c9d546ea43133d/patches/ps2-native-recomp-z-wide-camera.patch) | RR |
| wide-camera | [`dd7ed60c0a6c`](https://github.com/PipeKnight/tokyo-xtreme-racer-zero/blob/1218a223fa8a6e20170b1fdbc7dfd55179eacaab/patches/ps2-native-recomp-z-wide-camera.patch) | XZ |
| wide-camera | [`e07fa69f0236`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-z-wide-camera.patch) | T3 |
| windows-build-paths | [`222314659290`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-windows-build-paths.patch) | T3 |
| windows-portable | [`a40836b8f96d`](https://github.com/PipeKnight/toca-race-driver-3/blob/bc2a1ea037240f1c57b13235ad71c66ad064e196/patches/ps2-native-recomp-v0.0.5-windows-portable.patch) | T3 |
