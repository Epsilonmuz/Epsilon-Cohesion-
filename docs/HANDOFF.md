# Handoff board

Shared protocol (handoff §07): each task records owner, branch, acceptance criteria, dependencies and evidence. Agents never edit the same file at the same time. Commit hashes and PR links pass through this file, PR descriptions and Issue #1; no direct agent messaging is assumed.

## Ownership boundaries

| Area | Owner | Other agent |
|---|---|---|
| `core/include/cohesion/**` implementation, `plugin/**`, `tests/**` code, CMake, `.jucer`, CI, packaging, UI/graphics | **Claude** | ChatGPT reviews diffs, proposes vectors and math |
| `docs/RESEARCH.md` research sections, math specs, circuit references, test vectors and their provenance, perceptual methodology | **ChatGPT** | Claude implements and reports results |
| `tests/vectors/**`, `spice/**` reference data (M1b/M2) | **ChatGPT** supplies files and provenance | Claude wires them into CTest |
| `docs/DECISIONS.md` | Claude records; ChatGPT reviews *proposed* items; owner decides *needs owner* items | |
| Artistic decisions, hardware listening and D-BOX lab tests, licensing, distribution | **Owner (Edison)** | |

## Tasks

### T-001 · M1a transparent monitor, core meters and basic UI: **merged (PR #2)**; UI redesign in PR #6
- Owner: Claude · Branch: `claude/m1-transparent-monitor` · PR: opened from this branch against `main`
- Acceptance criteria (handoff §06/§07, Issue #1):
  - [x] Monitor bit-identical: float and double, 44.1/48/88.2/96/176.4/192 kHz, blocks 1/17/64/511/1024/4096, input with NaN, ±Inf, −0.0, denormals and > 0 dBFS
  - [x] Zero latency and zero tail reported to the host
  - [x] No heap allocation in `processBlock`, editor open and closed (guard has a passing control test)
  - [x] RMS: −20 dBFS-peak sine reads −23.0103 dBFS ±0.0005 at 44.1–192 kHz
  - [x] Correlation: identical +1, inverted −1, silence undefined, one-sided undefined, mono bus flagged; mono fold-down (L+R)/2
  - [x] Sample peak exact max hold; overs counted only above 0 dBFS
  - [x] Waveform ring: exact min/max per column, ordered wrap, dropped frames flagged as gaps
  - [x] Ideal inverting summer reference (Issue #1): gain, superposition, cancellation, permutation invariance, calibration
  - [x] CI green on macOS Intel, macOS ARM, Windows, Linux ASan/UBSan, Linux TSan; pluginval (Linux s8, macOS s5 + auval, Windows s5): runs 46478483800, 46481412556
  - [x] Projucer `.jucer` → Xcode Debug build green in CI (run 46496965076)
  - [ ] Owner opens the build in FL Studio (local validation is still required, handoff §06)
- Dependencies: none
- Evidence: `docs/TEST_MATRIX.md` and CI artifacts `evidence-*`

### T-002 · M1b standard loudness meters: **next**
- Owner: Claude (implementation) + ChatGPT (vectors, review) · Branch: `claude/m1b-loudness`
- Scope: BS.1770-5 K-weighting at every supported rate, momentary 400 ms, short-term 3 s, gated integrated LUFS, true peak (≥4× oversampled, compliant interpolation filter), EBU Tech 3342 LRA, configurable RMS, calibrated VU ballistics, crest factor. Units dBFS / dBTP / LUFS / LU stay visually distinct.
- Acceptance: EBU Tech 3341 / 3342 test set within published tolerances at 44.1 and 48 kHz (plus the other rates where vectors exist); ITU BS.2217 compliance material where available.
- **Dependency on ChatGPT:** the vector list with provenance and licence (see RESEARCH.md Q-1).

### T-003 · M2 circuit library and SPICE fixtures: **blocked on research**
- Owner: Claude (implementation) + ChatGPT (models, SPICE references)
- Scope (Issue #1 order): RC/RL companion models against analytic step and AC responses → finite-gain op-amp with dominant pole, bounded slew and rails → summing network loading → BJT/diode with a bounded Newton solver and safe fallback → VCA → transformer (only with documented B-H, winding R/L and load data).
- Acceptance: SPICE comparison (DC bias, AC sweep, impulse, stepped amplitude, clipping recovery, two-tone IMD, harmonics, loading, tolerance), with parameter provenance documented. Every model is labelled *experimental* and *not a replica*.

### T-004 … M3–M6: see handoff §07. Created when T-002/T-003 land.

## Log
- 2026-11-30 · Claude · Merged `main@19bef71` (owner's README presentation + `docs/index.html`) into the branch. PR CI had stopped because of the README conflict. `main`'s README text is kept verbatim with M1a status appended below it; `docs/index.html` is untouched and published at the Pages root, with the web lab at `/lab/`. **Owner:** two browser pages now exist; decide whether to keep both or merge them.
- 2026-11-30 · Claude · CI green on all platforms; Projucer header paths were per-exporter, now per-configuration (found by the Xcode CI job).
- 2026-11-30 · Claude · M0 audit + M1a implementation on `claude/m1-transparent-monitor`. Local Linux evidence recorded in TEST_MATRIX.md. pluginval was not run locally (tool policy in Claude's workspace blocked executing the downloaded binary); it runs in CI.
