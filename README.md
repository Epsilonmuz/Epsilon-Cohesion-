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
