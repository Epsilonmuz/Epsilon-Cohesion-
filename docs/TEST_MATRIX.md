# Test matrix and evidence

Rule (handoff §07): no claim without logs. Every row names the test, what it proves, and where the evidence lives. "CI" rows count only once the workflow run is linked in the PR or in HANDOFF.md.

## Local run: 2026-11-30 (Claude's Linux workspace)

`host=Linux 6.18 x86_64 · g++ 13.3.0 · cmake 3.28.3 · JUCE 9.0.6@654bdbc`. Full logs are in `docs/evidence/2026-11-30-local/`.

| Suite | Result | Notes |
|---|---|---|
| `core.meters` (Release) | 38 checks, 0 failures | |
| `core.tap_waveform_queue` (Release) | 25 checks, 0 failures | includes a 2M-item two-thread queue stress test |
| `core.ideal_summer` (Release) | 12 checks, 0 failures | |
| `plugin.processor` (Release, Xvfb) | 30 checks, 0 failures | |
| core suites under ASan+UBSan | 3/3 pass, no reports | |
| core suites under TSan | 3/3 pass, no reports | |
| `plugin.processor` under ASan+UBSan (RelWithDebInfo, Xvfb) | 30 checks, 0 failures, no sanitizer or leak reports | timings in this log are sanitizer-inflated and not performance data |
| Projucer 9.0.6 `--resave EpsilonCohesion.jucer` | OK: Xcode, VS2022 and Linux Makefile generated; 10/10 Xcode configs `GCC_OPTIMIZATION_LEVEL = 3` | |
| pluginval | **not run locally**: the workspace tool policy blocked executing the downloaded binary. Runs in CI (Linux s8, macOS s5 + `auval`, Windows s5). | |

## Measurement vectors (handoff §06, Issue #1)

| Requirement | Test | Measured (local) | Tolerance |
|---|---|---|---|
| −20 dBFS-peak sine → −23.0103 dBFS RMS (peak-normalized) | `meters` 44.1/48/96/192 kHz; `plugin` end-to-end | −23.0103 at all rates; via plugin −23.0102999 | ±0.0005 dB |
| Full-scale sine → −3.0103 dBFS RMS | `meters` (997 Hz, mixed blocks 1–1024) | −3.0113 (non-integer periods in 300 ms) | ±0.01 dB |
| RMS of noise = direct double computation | `meters` | identical to 1e‑9 dB | 1e‑9 |
| Identical stereo → correlation +1 | `meters`, `plugin` | 1.000000000 | 1e‑9 |
| Inverted → −1 | `meters`, `plugin` | −1.000000000 | 1e‑9 |
| Quadrature (integer periods) → 0 | `meters` | −1.4e‑14 | 1e‑6 |
| Silence / below −90 dBFS → **undefined** | `meters`, `plugin` | status `silent` | exact |
| One channel silent → undefined, mono fold-down −3.01 dB | `meters` | −3.01030 dB | 1e‑3 |
| Mono fold-down (L+R)/2: identical 0 dB, inverted −∞ | `meters` | 0 / −∞ | exact |
| Partial correlation = Σlr/√(ΣllΣrr) on noise | `meters` | 0.602519396 vs reference | 1e‑9 |
| Sample peak max hold exact; overs only for \|x\| > 1 | `meters` (1.0 → no over, −1.25 → over) | exact | exact |
| Peak release 20 dB / 1.7 s | `meters` | −11.7647 dB after 1.000 s | 1e‑9 |
| Huge transient (1e26) leaves no residue | `meters` (regression for D-012) | −23.0103 after it exits the window | ±0.0005 |

## Real-time and transparency gates

| Gate | Test | Measured (local) |
|---|---|---|
| Monitor bit-identical (float) | `plugin`: 6 rates × 6 block sizes, input with NaN, ±Inf, −0.0, denormal, 3.5, noise up to ±1.4; editor closed and open | identical (memcmp) |
| Monitor bit-identical (double) | same, `AudioBuffer<double>` | identical (memcmp) |
| Zero latency / tail | `plugin` | 0 samples / 0 s |
| No allocation in `processBlock` | `plugin`: global `operator new` hook armed around every callback | 0 allocations; **control test** confirms the hook detects an allocation |
| Block-size independence | `tap_waveform_queue`: blocks 1, 17, 64, 511, 1024, mixed | frames byte-identical |
| NaN/Inf/denormal robustness | `tap_waveform_queue`, `plugin` | counted, excluded, statistics finite |
| Queue overflow is reported, not hidden | `tap_waveform_queue` | overflow count exact; waveform gap flags |
| Audio-thread cost | `plugin` (20 s stereo, block 256, consumer attached) | **0.025 %** of real time @48 kHz, **0.101 %** @192 kHz (~5 ns/sample-frame). The Intel i9 figure comes from the CI `macos-15-intel` log. |
| Full editor paint (software renderer) | `plugin` | 2.7 ms @1×, 5.6 ms @2× (budget 33 ms @30 FPS). Linux software renderer; macOS numbers come from CI. |
| Waveform span = selection | `plugin` | 4.000 s for 4 s (within one column) |

## Ideal summer reference (Issue #1)

| Property | Measured |
|---|---|
| Gain −Rf/Ri, polarity restoration | exact |
| Superposition, 32 inputs, 1000 random trials | max error 2.8e‑14 V |
| Cancellation +x / −x | exactly 0 |
| Permutation invariance, 64 inputs over 12 decades, 2000 shuffles | relative spread **0** (naive summation control: 1.1e‑15) |
| −18 dBFS RMS → 1.22765 Vrms, peak 1.73616 V | matches V = 0.7746·10^(dBu/20), √2 peak |

## Test signals used for screenshots

`docs/images/editor_m1.png` is a render of the real editor fed by a **deterministic test signal**, not music: 55 Hz bass (R = −0.6·L, deliberately anti-correlated), a decaying 220 Hz tone, white-noise bursts once per second, and one +0.5 dBFS sample on L. Every value in the image is measured by the plugin from that signal.

## UI redesign (Answer Bar), local run 2026-11-30

| Check | Result |
|---|---|
| `core.answers`: crest of sine | 3.01030 dB (closed form 3.0103) |
| `core.answers`: crest of uniform noise | 4.782 dB (closed form 4.771, finite sample) |
| `core.answers`: phase-lane columns, identical / inverted | exactly +1 / −1 (1e‑9); silence undefined |
| `core.answers`: stereo-field points = actual samples at every 16th position | exact (NaN → 0) |
| `core.answers`: verdict thresholds (clipping exact at 1.0, mono, width) | pass |
| `plugin.processor` after redesign | 35 checks, 0 failures; still bit-identical, 0 callback allocations |
| Full editor paint, 1180×780 | 5.5 ms @1×, 8.6 ms @2× (Linux software renderer) |

## CI evidence

| Run | Commit | Linux Release + pluginval s8 | Linux ASan+UBSan | Linux TSan | macOS Intel (i7-8700B) | macOS ARM | Windows | Projucer → Xcode |
|---|---|---|---|---|---|---|---|---|
| 46496965076 | `906dbd1` (main) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ Debug build of the generated Xcode project; bundle uploaded |
| 46481412556 | `33c6f41` | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ❌ header paths (fixed next commit) |
| 46478483800 | `09e8467` | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | not run (no hosted runner) |
| 46477298997 | `8d16e6c` | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ❌ i386 architecture (fixed `09e8467`) |
| 46473723254 | `595d692` | ✅ | ✅ | ✅ | ✅ | cancelled (queue) | ❌ setvbuf fast-fail (fixed `8d16e6c`) | cancelled |

macOS Intel (`macos-15-intel`, i7-8700B, Apple clang 17, Xcode 16.4): universal x86_64 + arm64 binary; pluginval s5 SUCCESS; `auval` AU VALIDATION SUCCEEDED; audio thread 0.206 % of real time @48 kHz; full editor paint 3.9 ms @1×, 9.4 ms @2×. Measured values on macOS and Windows match Linux exactly.

**Projucer header paths (found by CI).** The `.jucer` set `headerPath` on the exporter, but Projucer reads it per build configuration, so `cohesion/*.h` was not found. It is now on every configuration. Verified locally: Projucer 9.0.6 resave → generated Linux Makefile, Debug: `PluginProcessor.cpp`, `PluginEditor.cpp` and `Views.cpp` compile. The final link was not completed locally because the container lacks the ALSA dev package.

## Pending (needs CI run or owner)

- [x] Projucer → Xcode Debug build green in CI (run 46496965076 on main)
- [ ] FL Studio local validation (owner): insert on Master, null test against an inverted copy, meters move, no CPU spikes
- [ ] Eight-hour stress test (M3 gate, when processing exists)
