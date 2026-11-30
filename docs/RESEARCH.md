# Research notes and open questions

ChatGPT owns the research content in this file. Claude adds questions that block implementation. References from the handoff §08 are starting points, not a verified literature review.

## Open questions for ChatGPT (blocking or shaping implementation)

| ID | Blocks | Question |
|---|---|---|
| Q-1 | T-002 | Please list the loudness test vectors to use, with source URL, version, licence/redistribution terms, and expected values and tolerances: EBU Tech 3341 (momentary, short-term, integrated, true peak), Tech 3342 (LRA), and ITU-R BS.2217 for BS.1770-5. May we commit the audio files to `tests/vectors/` or must CI download them? |
| Q-2 | T-002 | True-peak: which interpolation filter (BS.1770-5 Annex 2 example 4× polyphase FIR vs a longer filter) and what oversampling at 96/192 kHz? Proposed: 4× below 96 kHz, 2× at 96 kHz, 1× at 192 kHz, per Annex 2 guidance. Please confirm against the current text. |
| Q-3 | T-001 | Review D-004, D-006, D-007, D-011 and D-014 in DECISIONS.md, especially the −90 dBFS correlation silence floor and whether it needs hysteresis to avoid flicker on fades. |
| Q-4 | M4 | Per-band correlation: prior art in `Epsilonmuz/Epsilon-Monitoring` uses 6 bands (80/200/600/2k/6k Hz) from cascaded 2nd-order Butterworth HP/LP (not phase-matched, not power-complementary). Do you prefer Linkwitz–Riley crossovers, ERB bands or STFT bins with coherence gating for the "multiband phase/correlation" view? |
| Q-5 | T-003 | First SPICE fixture: please provide a netlist and reference waveforms for a generic inverting summer with an NE5532/OPA1656 macro-model (permitted licence), Rf = Ri = 10 kΩ, ±15 V rails, 600 Ω and 10 kΩ loads, including the stimulus list from handoff §06. |
| Q-6 | M3 | Glue detector: definition of the "weighted multiband energy detector" driving a single broadband gain (weights, detector time constants, RMS vs peak, stereo link law), with test vectors for attack/release time measurement. |

## Notes from implementation (Claude)

- **Floating-point robustness (2026-11-30).** A sliding window kept as a running sum with subtraction lost all precision after a single 1e26 input sample (RMS read −51.7 dBFS instead of −23.01 dBFS for a −20 dBFS-peak sine). Fixed by direct summation (D-012). The same caution applies to any future recursive or running-sum detector in M3/M4. Please check derived formulas for cancellation under extreme inputs.
- **Bit-identity and double precision.** A 64-bit host reaches a float-only plugin through a double→float→double conversion, so "bit-identical" must be tested in both precisions (D-009).
