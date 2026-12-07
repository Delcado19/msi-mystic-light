# Effect backlog

Our own implementations of effect ideas (reference: 144 SignalRGB effect pages, reviewed 2026-10-28). No upstream
JavaScript or assets are imported; parity with every SignalRGB option is not a goal. Rule: a new source must add
behavior that existing sources, motion and compositing cannot produce; color or shape variants and presets do not count.

## Done

Gradient Pinwheel, Spiral, Visor, Sine Wave, DNA, Pixel Fill, Voronoi, Fireplace, Fireworks, Radar, Multizone (template),
Plasma, Ripples, Lava Lamp, Checkerboard, Kaleidoscope, Particle Burst, Lightning, Starfield (with Spiral), Chase,
particle glow, "Limit source to its frame". Aurora: loads, no longer offered for new layers.

Tests: `nativePatterns` and the picture tests (absolute-time rendering, freeze/reverse, save/load, schema rejection).
Physical LED output is not part of them.

## Open

| Item | Status |
|---|---|
| Soft Ambience (screen capture) | not started |
| Audio-reactive effects (Hydrogen and similar) | not started |
| Hot and Cold (sensor data) | not started |
| Fireworks New Year scene extras; Radar contact blips; free launch rate | not started |
| Pixel Fill fade-out/restart delay; DNA rung spacing | not started |
| Effect vanishing when Rotation is changed (owner report, Sine Wave/DNA) | not reproduced; no project snapshot |
