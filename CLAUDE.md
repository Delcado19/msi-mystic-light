## Platform-specific code (owner rule 2026-12-07)

Linux support is planned (CONTINUE.md, planned item E). Keep Windows from becoming one block Linux cannot be added to:

- New operating-system-specific code goes into its own file behind an interface (one interface per concern: service
  host, bus access such as SMBus/USB, device and power events, vendor-suite conflict checks). CMake picks the platform
  file; shared files never gain new `#ifdef Q_OS_WIN` blocks.
- Driver logic stays platform-neutral: a driver says what to send; the transport below it (PawnIO, WinUSB, later
  i2c-dev/libusb) decides how.
- When you touch an existing `#ifdef Q_OS_WIN` site, move it behind such an interface if the change is small; otherwise
  leave it and say so. Do not rewrite untouched hardware paths just for this (they need hardware tests again).

## graphify

This project has a knowledge graph at graphify-out/ with god nodes, community structure, and cross-file relationships. It is generated locally and not committed (gitignored); create or refresh it with `graphify update .`.

Rules:
- For codebase questions, first run `graphify query "<question>"` when graphify-out/graph.json exists. Use `graphify path "<A>" "<B>"` for relationships and `graphify explain "<concept>"` for focused concepts. These return a scoped subgraph, usually much smaller than GRAPH_REPORT.md or raw grep output.
- If graphify-out/wiki/index.md exists, use it for broad navigation instead of raw source browsing.
- Read graphify-out/GRAPH_REPORT.md only for broad architecture review or when query/path/explain do not surface enough context.
- After modifying code, run `graphify update .` to keep the graph current (AST-only, no API cost).
- `graphify update` re-reads code only. Nodes from Markdown files stay as of the last full (LLM) run, so check doc answers
  against the files themselves.
