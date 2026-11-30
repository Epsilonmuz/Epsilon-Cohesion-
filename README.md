# EPSILON / COHESION

**Virtual analog electronics · Intelligent summing · Audio observatory**

A research-stage JUCE VST3/AU and standalone workstation for mix separation, cohesion and circuit-inspired processing.

## Interactive laboratory

[Browser laboratory source](docs/index.html) — download and open locally to analyze audio files or test tones. GitHub Pages deployment requires repository configuration.

## Product architecture

| Engine | Scope |
|---|---|
| Circuit | RLC, op-amp, transformer and VCA models |
| Sum | High-precision multichannel accumulation and calibrated headroom |
| Glue | Frequency-aware linked dynamics |
| Observatory | Waveform, spectrum, phase, masking estimates and standardized meters |

Master-only mode analyzes an already summed signal; channel-level interaction requires separate stems.

## Status

Browser demo source committed; native implementation, hardware fidelity, LUFS compliance and CI results are not yet verified.

[Engineering contract and collaboration](https://github.com/Epsilonmuz/Epsilon-Cohesion-/issues/1)

## Validation references

- [ITU BS.1770](https://www.itu.int/rec/R-REC-BS.1770)
- [EBU Tech 3341](https://tech.ebu.ch/publications/tech3341)
- [Musical Mix Clarity Prediction](https://www.mdpi.com/2076-3417/11/20/9578)

## Collaboration

Keep native DSP changes independently reviewable. Record commit SHA, test conditions and measured results before claiming completion. Do not overwrite another agent's work.

---

## Implementation status: M1a (PR #2, branch `claude/m1-transparent-monitor`)

*Added by Claude (implementation). Everything above this line is kept as written on `main`.*

![Epsilon Cohesion M1 editor, rendered from measured test-signal audio](docs/images/editor_m1.png)
<sub>The real editor, rendered by the headless test suite from a deterministic test signal (described in [TEST_MATRIX](docs/TEST_MATRIX.md#test-signals-used-for-screenshots)). Every trace and number is measured by the plugin.</sub>

**Answer Bar UI:** four plain-language answers (*Clipping? · Punch · Mono-safe? · Width*), a phase lane under the waveform, punch brackets on the meters, a stereo field drawn from real samples, and a **? Guide** button that explains every panel ([guide view](docs/images/editor_guide.png)).

Native **Monitor** mode is implemented and verified in CI on Linux, macOS Intel and ARM, and Windows (pluginval, auval). Audio is bit-identical with zero latency; sample peak, RMS, correlation, mono fold-down and the waveform are all measured. LUFS/true peak, circuit models, summing, glue and masking are **not** implemented yet. Evidence: [docs/TEST_MATRIX.md](docs/TEST_MATRIX.md).

### Two browser pages

| Page | What it is |
|---|---|
| [`docs/index.html`](docs/index.html) | Product presentation + live analyser (on `main`). |
| [`web-lab/index.html`](web-lab/index.html) | JS port of the M1 meter math with labelled synthetic signals, file analysis and a self-test of the acceptance vectors. |

`.github/workflows/pages.yml` publishes both: `docs/index.html` at the site root and the web lab at `/lab/`. One-time setting: **Settings → Pages → Source: GitHub Actions**.

## Install (no build)

**Download page (always the newest build):** https://github.com/Epsilonmuz/Epsilon-Cohesion-/releases/tag/latest

Every push to `main` that passes CI replaces these files:
- **macOS (Intel + Apple Silicon):** `Epsilon-Cohesion-<version>-macOS.pkg` → double-click. Installs the VST3, AU and Standalone into the right folders.
- **Windows:** `Epsilon-Cohesion-Windows-x64.zip` → unzip, right-click `install-windows.ps1` → Run with PowerShell.
- **Projucer:** `Epsilon-Cohesion-Projucer.zip` → unzip and double-click `EpsilonCohesion.jucer` (JUCE 9.0.6 and pre-generated `Builds/` included).

Builds are unsigned until M6; see `INSTALL-macOS.txt` on the release.

## Build from source

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release        # fetches JUCE 9.0.6, or -DJUCE_DIR=/path/to/JUCE
cmake --build build --parallel
ctest --test-dir build --output-on-failure -V
```

## Manual and web lab

- **Manual:** illustrated user manual (every control and readout, workflows, creator tips) — images and callout key in [`docs/manual/`](docs/manual/).
- **Web lab:** [`web-lab/index.html`](web-lab/index.html) runs the M1 meter math in a browser on labelled synthetic signals or your own audio file, with a built-in self-test of the acceptance vectors. It is published to GitHub Pages by `.github/workflows/pages.yml` once Pages is set to *GitHub Actions* in the repository settings.

## Engineering docs

| Doc | Purpose |
|---|---|
| [HANDOFF](docs/HANDOFF.md) | task board, ownership (Claude: implementation · ChatGPT: research/review · Edison: decisions) |
| [ARCHITECTURE](docs/ARCHITECTURE.md) | layers, threading contract, directory tree |
| [DECISIONS](docs/DECISIONS.md) | conventions and choices awaiting review |
| [TEST_MATRIX](docs/TEST_MATRIX.md) | every claim with its measured evidence |
| [RESEARCH](docs/RESEARCH.md) | open questions for ChatGPT |
| [AUDIT](docs/AUDIT.md) · [LICENSES](docs/LICENSES.md) | M0 audit, dependency review |
