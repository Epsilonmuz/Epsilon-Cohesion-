#!/usr/bin/env python3
"""Fail if any Projucer configuration is unoptimised (DECISIONS D-010).

Xcode "Build and Run" uses the Debug configuration; an -O0 plugin stutters on a
2019 Intel MacBook Pro, so every configuration must request optimisation="3".
"""
import sys
import xml.etree.ElementTree as ET

path = sys.argv[1] if len(sys.argv) > 1 else "EpsilonCohesion.jucer"
root = ET.parse(path).getroot()
bad = []
for exporter in root.find("EXPORTFORMATS"):
    for cfg in exporter.iter("CONFIGURATION"):
        if cfg.get("optimisation") != "3":
            bad.append(f"{exporter.tag}/{cfg.get('name')}: optimisation={cfg.get('optimisation')!r}")
for line in bad:
    print("UNOPTIMISED", line)
print(f"{path}: {'FAIL' if bad else 'OK'} ({len(bad)} unoptimised configurations)")
sys.exit(1 if bad else 0)
