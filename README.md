# EPSILON · Cohesion

Component-level analog summing, intelligent glue and a real-time audio observatory. **Status: M1a. Transparent Monitor only.**

![Epsilon Cohesion M1 editor, rendered from measured test-signal audio](docs/images/editor_m1.png)
<sub>The real editor, rendered by the headless test suite from a deterministic test signal (described in [TEST_MATRIX](docs/TEST_MATRIX.md#test-signals-used-for-screenshots)). Every trace and number is measured by the plugin.</sub>

## What works today (M1a)

- **Monitor mode:** audio passes through **bit-identical** (float and double), with **zero latency**. Tested at 44.1–192 kHz, block sizes 1–4096, with NaN, Inf, denormal and over-full-scale input.
- **Transparent meters:**
  - sample peak with exact max hold and over count;
  - RMS (peak-normalized dBFS, selectable 50 ms–3 s window);
  - stereo correlation (reported as *undefined* on silence, never a fake 0);
  - mono fold-down (L+R)/2 and side share.
- **Waveform history:** exact per-pixel min/max, analysis gaps flagged, freeze.
- **Real-time safety:** no allocation or locks in the audio callback (enforced by tests). The callback costs about 0.03 % of real time at 48 kHz.

## Not implemented yet (and not claimed)

Analog summing and circuit models (M2–M3), glue (M3), BS.1770 loudness, true peak and LRA (M1b), perceptual and masking diagnostics (M4), standalone multichannel mixer (M5). The `circuit/IdealInvertingSummer.h` reference is **experimental**, used only by tests, and not in the audio path. Nothing here is a model or replica of any commercial hardware.

## Install (no build)

Download the latest CI artifacts from the **Actions** tab:
- **macOS:** `Epsilon-Cohesion-macOS-universal` → run the `.pkg` (installs the VST3, AU and Standalone).
- **Windows:** `Epsilon-Cohesion-Windows-x64` → run `install-windows.ps1`.
- **Projucer:** `Epsilon-Cohesion-Projucer` → unzip and double-click `EpsilonCohesion.jucer` (JUCE 9.0.6 and pre-generated `Builds/` included).

Builds are unsigned until M6; see `INSTALL.txt` in each artifact.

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
