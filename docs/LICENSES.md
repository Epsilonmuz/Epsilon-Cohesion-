# Dependency and licence review (M0)

Not legal advice. The owner decides the licensing model (DECISIONS D-002).

| Dependency | Version | Use | Licence | Notes |
|---|---|---|---|---|
| JUCE modules | 9.0.6 (tag, commit 654bdbc) | plugin shell, UI, VST3/AU/Standalone wrappers | **AGPL-3.0-only OR JUCE 9 commercial licence** | A closed-source paid release requires the commercial JUCE licence (see the JUCE 9 EULA for tiers). AGPLv3 requires releasing the full source under AGPLv3. **Owner decision.** |
| VST3 SDK (bundled in JUCE) | 3.8.0 | VST3 format | MIT (per `JUCE.spdx.json`) | Steinberg trademark and logo usage rules apply separately. |
| zlib, libpng, jpeglib, HarfBuzz, SheenBidi (bundled in JUCE) | per `JUCE.spdx.json` | JUCE internals | Zlib, libpng-2.0, IJG, MIT-Modern-Variant, Apache-2.0 | Attribution notices are needed in the manual/about box (M6). |
| FLAC, libogg, libvorbis (bundled in JUCE) | 1.5.0 / 1.3.6 / 1.3.7 | audio file import (M5 standalone) | BSD-3-Clause | Attribution. |
| pluginval | v1.0.4 binary, CI only | validation | GPL-3.0 (tool, not distributed with the product) | Not linked into the product. |
| ngspice | M2, offline only | SPICE reference | BSD-3-Clause (verify at adoption) | Offline tool; not linked. |
| Op-amp macro-models (NE5532, OPA1656) | M2 | SPICE reference | **TI model licence; verify redistribution** | Do not commit models until their terms are confirmed (RESEARCH Q-5). |
| EBU / ITU test material | M1b | loudness vectors | **verify redistribution** | RESEARCH Q-1. |
| Epsilon Cohesion source (`core/`, `plugin/`, `tests/`) | this repo | | **unlicensed until D-002** | All rights reserved by default. |

No other third-party code is included. `core/` and `tests/` use only the C++ standard library.
