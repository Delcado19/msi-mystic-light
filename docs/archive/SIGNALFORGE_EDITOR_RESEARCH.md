# SignalForge editor reference

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

Reviewed 2026-10-23 at commit `dddf36ddf1a220cc1379df7a165c2ae8fb8ceb8a` (https://github.com/flowerpot-byte/SignalForge,
Electron/Canvas, GPL-3.0-or-later plus its ADDITIONAL-TERMS file). Read only; nothing installed, run or copied.

Concepts taken over and since built in our Qt editor: a large preview with a right inspector for layers and selection
properties; separate Layout and Effects views; one renderer and clock for preview and output; preview playback separate
from hardware output; per-layer masks with soft brushes and gradients (Photoshop conventions, owner requirement).

Any future code reuse needs its own license review; the generated-effect runtime exception does not cover editor code.
