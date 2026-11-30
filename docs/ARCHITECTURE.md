# Architecture

## Principles

1. **Two layers.** `core/` is JUCE-free, header-only C++17 DSP and analysis code, unit-tested on its own and reusable by the standalone mixer, offline tools and the browser lab. `plugin/` is the JUCE shell: host I/O, UI, state.
2. **The audio thread only reads, reduces and pushes.** No allocation, locks, logging, rendering or FFT on the callback. Tests enforce this with a global `operator new` hook. Heavy analysis (FFT, auditory bands, masking) runs on a worker thread from M4.
3. **Measurements are pure functions of the sample stream.** Time comes from sample counts, never from the wall clock, so readings are deterministic, testable, and independent of host block size and UI frame rate.
4. **Monitor never touches the buffer.** Bit-identical output for float and double, zero latency. Processing modes (M3) live in separate stages with their own reported latency and an aligned dry path.
5. **Every value on screen has provenance.** Views paint only from immutable snapshots of measured data. Simulated circuit state (M2+) is always labelled as simulation.

## Data flow (M1)

```
host buffer ──read only──▶ AnalysisTap (audio thread, O(1)/sample)
                                │  Frame = 64-sample sufficient statistics
                                ▼
                       SpscQueue<Frame> (preallocated, drop + count on overflow)
                                │
                                ▼  message thread, 60 Hz tick
                       AnalysisModel ── FrameWindow ─▶ RMS, correlation, mono fold-down
                                     ── PeakMeter   ─▶ sample peak, max hold, overs, NaN/Inf
                                     ── WaveformRing ─▶ exact min/max columns, gap flags
                                │
                                ▼  immutable Snapshot
                       Views (waveform 30 FPS / meters 30 FPS on alternate ticks)
```

## Planned full signal flow (handoff §03), by milestone

```
stem trim ─▶ [channel circuit] ─▶ summing network ─▶ bus amp ─▶ [transformer] ─▶ glue ─▶ [corrective EQ] ─▶ output trim
   M5           M2/M3                M2 ref / M3          M2/M3        M2/M3            M3        M3                M3
input tap (M1) ─────────────────────────────────────────────────────────────────────────────────────────▶ output tap (M3)
```

## Directory tree

`*` = present in this PR. Other entries are reserved names for later milestones and are created only when they hold real content.

```
Epsilon-Cohesion-/
├─ CMakeLists.txt *                 root build (core, tests, plugin; sanitizer options)
├─ EpsilonCohesion.jucer *          Projucer project (all configs -O3)
├─ core/include/cohesion/ *         JUCE-free, header-only
│  ├─ Units.h *                     dBFS / dBu / calibration conventions
│  ├─ SpscQueue.h *                 bounded lock-free FIFO with overflow count
│  ├─ AnalysisTap.h *               audio-thread reducer → Frames
│  ├─ Meters.h *                    FrameWindow, RMS, correlation, PeakMeter
│  ├─ WaveformRing.h *              exact min/max decimation history
│  ├─ circuit/
│  │  ├─ IdealInvertingSummer.h *   ideal reference (Issue #1), not in the audio path
│  │  ├─ Components / Mna / Wdf     M2: R, C, L, op-amp, BJT/diode, VCA, transformer
│  ├─ loudness/                     M1b: BS.1770-5 K-weighting, gating, true peak, LRA
│  ├─ glue/                         M3
│  └─ perceptual/                   M4
├─ plugin/ *
│  ├─ CMakeLists.txt *
│  └─ Source/ *  PluginProcessor, PluginEditor, AnalysisModel, ui/{Theme,Views}
├─ tests/ *
│  ├─ support/ *  Check.h (evidence-printing harness), Signals.h (deterministic signals)
│  ├─ core/ *     meters, tap/waveform/queue, ideal summer
│  ├─ plugin/ *   processor integration, allocation guard, editor snapshots
│  └─ vectors/    M1b+: ITU/EBU loudness vectors, SPICE fixtures (provenance-tracked)
├─ spice/         M2: ngspice netlists + reference waveforms
├─ web-lab/ *     browser lab: JS port of M1 meters, labelled synthetic signals or user files, self-test
├─ scripts/ *     packaging, .jucer optimisation check
├─ docs/ *        AUDIT, ARCHITECTURE, DECISIONS, HANDOFF, RESEARCH, TEST_MATRIX, LICENSES
└─ .github/workflows/ci.yml *
```

## Threading contract

| Thread | May | Must not |
|---|---|---|
| Audio | read the host buffer, update tap state, `SpscQueue::push`, atomics | allocate, lock, log, touch UI, write the host buffer (Monitor) |
| Message | own `AnalysisModel`, allocate in `prepare`/rate change, paint | read audio-thread state except through the queue and atomics |
| Worker (M4) | FFT and perceptual analysis on copied blocks | block the audio thread |

Producer resets use a request flag plus a generation counter. The audio thread performs the reset and the consumer discards everything from before it.
