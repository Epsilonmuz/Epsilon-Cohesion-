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

## Pending (needs CI run or owner)

- [ ] macOS Intel / ARM build, tests, pluginval s5, auval
- [ ] Windows build, tests, pluginval s5
- [ ] Linux pluginval s8 (ASan+UBSan plugin suite and TSan core already pass locally; CI repeats them)
- [ ] Projucer → Xcode Debug build in CI
- [ ] FL Studio local validation (owner): insert on Master, confirm no level change (null test against a bypassed copy), meters move, no CPU spikes
- [ ] Eight-hour stress test (M3 gate, when processing exists)
