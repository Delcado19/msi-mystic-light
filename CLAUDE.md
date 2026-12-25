## Platform-specific code (owner rule 2026-12-07)

Linux support is experimental and growing (CONTINUE.md, planned item E). Keep Windows from becoming one block Linux cannot be added to:

- New operating-system-specific code goes into its own file behind an interface (one interface per concern: service
  host, bus access such as SMBus/USB, device and power events, vendor-suite conflict checks). CMake picks the platform
  file; shared files never gain new `#ifdef Q_OS_WIN` blocks.
- Driver logic stays platform-neutral: a driver says what to send; the transport below it (PawnIO, WinUSB, i2c-dev, later
  libusb) decides how.
- When you touch an existing `#ifdef Q_OS_WIN` site, move it behind such an interface if the change is small; otherwise
  leave it and say so. Do not rewrite untouched hardware paths just for this (they need hardware tests again).

## graphify

This project has a knowledge graph at graphify-out/ with god nodes, community structure, and cross-file relationships. It is generated locally and not committed (gitignored); create or refresh it with `graphify update .`.

Rules:
- For codebase questions, first run `graphify query "<question>"` when graphify-out/graph.json exists. Use `graphify path "<A>" "<B>"` for relationships and `graphify explain "<concept>"` for focused concepts. These return a scoped subgraph, usually much smaller than GRAPH_REPORT.md or raw grep output.
- If graphify-out/wiki/index.md exists, use it for broad navigation instead of raw source browsing.
- Read graphify-out/GRAPH_REPORT.md only for broad architecture review or when query/path/explain do not surface enough context.
- After modifying code, run `graphify update .` to keep the graph current (AST-only, no API cost).
- The graph is code only (owner 2026-12-07, `.graphifyignore`): no Markdown, data or archive. Never run a full LLM
  `/graphify` pass that adds docs back. For project state read `CONTINUE.md` and `docs/` directly.

## Documentation (owner rule 2026-12-07)

- Current truth: `CONTINUE.md`, `README.md`, `docs/*.md`. Finished research goes to `docs/archive/` with the
  "Archived research" marker and is never a source of current state.
- A commit that changes a device's test status, a module, a profile's driver or user-visible behavior updates
  CONTINUE.md and the affected doc in the same commit. Wrong statements are deleted, not left with a correction note.
- Device test status lives only in `hardwareStatus` of each `profiles/**/*.json`; after editing it run
  `python scripts/hardware_status.py` (writes the README/CONTINUE tables). Never edit those tables by hand.
- `.remember/` and agent memory notes are logs and rules, never project state; do not record status there.
- `python -m unittest discover -s tests/docs -p "test_*.py"` must pass (also in CI): links, README doc index,
  archive markers, module table vs `modules/*/module.json`.
