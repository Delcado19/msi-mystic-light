# One library file per hardware: implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: use superpowers:executing-plans to implement this plan task by task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The component folder holds one file per real product. A placement's own LED arrangement lives in the project file, not as an extra library file.

**Architecture:** The in-memory model stays as it is: a per-placement variant is still a definition in `state.components`, referenced by `placement.componentId`. Only persistence changes:
- Variants are written into the project's `components` array, never into the library folder.
- Variants carry an optional `baseId` that names the product they derive from.
- The service already receives the used definitions as `componentDefinitions` in the playback bundle (`ServiceRuntime::loadBundle`), and project loading already reads embedded `components` for schema ≥ 25 (`LightingDocument::load`). Neither path needs a new format.

**Tech Stack:** C++20, Qt 6.8, QtTest. Build with `build\r36-build.cmd`. Single test: `.superpowers/bt.ps1 test_editor <slot>…`. Suite: `build\r36-ctest.cmd` (23 tests).

**Spec:** owner decisions of 2026-11-28 (chat, recorded in memory `pending-owner-decisions-2026-11-28`):
- One file per hardware in `Documents\Lighting Studio\Components`.
- Each placement may have its own arrangement. Editing one fan never changes an identical one.
- That arrangement is stored in the project.
- Unused copies are deleted.

## Global Constraints

- Code, comments, docs and commits are in English. Commits carry no AI attribution lines.
- Never delete a library file without the owner's confirmation in the UI. Placement copies may still be referenced by other projects.
- Projects saved by R49 must still open. A project saved by this build must open in R49 (older readers ignore unknown definition keys; verified in Task 1).
- The 256 cap stays per document (`definitionLimitReached`).
- Update `docs/LIGHTING_EDITOR.md` and `CONTINUE.md` in the task that changes the behaviour.

## Review Focus

1. **Two placements of one product, one of them edited.** The other must keep the library arrangement after save, reload and service playback.
2. **An edit made back to the original arrangement.** The placement points to the product again, and no variant is left behind.
3. **R49 projects that reference `instance.*`/`restored.*` files in the library.** They must load unchanged and save the copy into the project. The library file stays until the owner removes it.
4. **A project without a library folder.** Embedded definitions already go into the file. That must stay byte-compatible.
5. **A library folder with hundreds of files.** Actions must not slow down noticeably (Task 4 measures this).

---

### Task 1: Variants persist in the project, not the library

**Files:**
- Modify: `src/editor/LightingDocument.cpp`. Touches `save()` (~875–915), `applyComponentVariant()` (~388–425) and `setComponentGeometry()` (~324–358).
- Test: `tests/editor/test_editor.cpp`

- [ ] **Step 1: Write the failing test `placementArrangementStaysInProject`.**
  - Setup: a document with a library folder and two placements of one library or built-in product. Edit the arrangement of placement A (`setComponentGeometry`).
  - Asserts:
    - The library folder's file list is unchanged.
    - Placement B still references the product.
    - The saved project's `components` array holds exactly A's variant.
    - Reloading restores A's positions and B's library positions.
    - `save(…, &playbackDefinitions)` carries the variant.
- [ ] **Step 2: Run it. Expected: FAIL.** The library gains a variant file.
- [ ] **Step 3: Implement.**
  - A definition is a placement variant when it has a `baseId` or its ID starts with `instance.` or `restored.`.
  - `applyComponentVariant` and `setComponentGeometry` keep variants in `state.components` only (the existing `!lock` branch) and never call `writeLibrary` for them.
  - `save()` appends used variants to the project's `components` array, even when a library exists. Only non-variant custom definitions go to the library, as before.
- [ ] **Step 4: Run it and `projectsFromEarlierBuildsOpen` (Task 3). Expected: PASS.** Then run the suite. Expected: 23/23.
- [ ] **Step 5: Check compatibility by hand.** Open a project saved by this build in the R49 runtime folder (`build\r36\Release` of commit 3401beb) through a test that loads it with that commit's `LightingDocument`. If that is not practical, record a ruling in the ledger.
- [ ] **Step 6: Commit** `feat(editor): keep placement arrangements in the project file`.

### Task 2: Variants know their product; an unchanged arrangement points back

**Files:**
- Modify: `src/components/ComponentCatalog.h/.cpp` (optional `QString baseId`, read and written in `fromJson`/`toJson`, at most 200 chars).
- Modify: `src/editor/LightingDocument.cpp` (`reconcileDefinition` callers).
- Test: `tests/editor/test_editor.cpp`

**Interfaces:**
- Produces: `ComponentDefinition::baseId` (empty for products).

- [ ] **Step 1: Write the failing test `variantPointsBackWhenUnchanged`.**
  - Edit placement A's arrangement: the new variant has `baseId == <product id>`.
  - Set the positions back to the product's: `placement.componentId == <product id>` and no variant remains in `state.components`.
  - Round trip: `fromJson(toJson())` keeps `baseId`.
- [ ] **Step 2: Run. Expected: FAIL** (no `baseId`).
- [ ] **Step 3: Implement.**
  - A variant's `baseId` is the product's ID, or the edited variant's own `baseId`.
  - After an edit, compare the variant with its base, ignoring `id`, `name` and `baseId`. If they are equal, re-point the placement and drop the variant.
- [ ] **Step 4: Run. Expected: PASS.** Then the suite, 23/23.
- [ ] **Step 5: Commit** `feat(components): placement variants name their product`.

### Task 3: Projects from earlier builds; cleaning up old copies

**Files:**
- Modify: `src/editor/LightingDocument.cpp` (load: adopt library-held variants into the document).
- Modify: `src/editor/ComponentEditorPage.cpp` (an action "Remove placement copies…").
- Test: `tests/editor/test_editor.cpp`

- [ ] **Step 1: Write the failing test `projectsFromEarlierBuildsOpen`.**
  - Setup: an R49-style project whose placement references `instance.x` held as a library file.
  - After load, the placement keeps its arrangement and the document is dirty.
  - After save, the project embeds `instance.x` with a `baseId`, found by matching manufacturer, LED count and mapping against built-ins and the library. If several match, the first in ID order. If none match, `baseId` stays empty.
  - The library file still exists.
- [ ] **Step 2: Write the failing test `placementCopiesCanBeRemoved`.**
  - The action lists the library's `instance.*`/`restored.*` files.
  - Confirming deletes them. Cancelling deletes nothing.
- [ ] **Step 3: Run both. Expected: FAIL.**
- [ ] **Step 4: Implement.**
  - On load, a placement referencing a library variant takes a copy into `state.components`, gets a `baseId` by the rule above, and marks the document dirty.
  - The action is a button in the Component Editor library bar. It shows the list and a count, and the confirmation names the files. It deletes through `removeCustomComponent`.
- [ ] **Step 5: Run. Expected: PASS.** Then the suite.
- [ ] **Step 6: Commit** `feat(editor): adopt library-held placement copies into projects`.

### Task 4: Measure, then cache the library folder

**Files:**
- Modify: `src/editor/LightingDocument.cpp` (`readLibrary`, ~59; about 15 callers).
- Test: `tests/editor/test_editor.cpp`

- [ ] **Step 1: Write a measurement test `libraryReadCost`.** Use 212 built-ins and 500 generated library files. Time `customComponents()` ×20 and opening `HardwarePicker` ×5, and print the timings with `qInfo`. The test asserts nothing; it is for the record.
- [ ] **Step 2: Run it and note the numbers in the ledger.**
- [ ] **Step 3 (only if one `customComponents()` takes more than 20 ms).**
  - Cache `readLibrary` per folder. Invalidate the cache on the document's own writes and through `QFileSystemWatcher` on the folder.
  - Test `libraryCacheSeesExternalChanges`: write a file from outside, then within `QTRY_VERIFY` the catalog contains it.
- [ ] **Step 4 (ruling).** A lazily loaded built-in index is built only if startup with 212 built-ins exceeds 300 ms. Otherwise record it in the ledger and `CONTINUE.md` as deferred, with the measured number.
- [ ] **Step 5: Run the suite. Commit** `perf(editor): cache the component folder` (if Step 3 ran).

### Task 5: Docs and the owner's folder

- [ ] Update `docs/LIGHTING_EDITOR.md`: placement arrangements are stored in the project; the clean-up action; the measured numbers.
- [ ] Add a `CONTINUE.md` entry.
- [ ] Commit `docs: placement arrangements live in the project`.
- [ ] After the owner installs the build, the owner opens the project, saves it and runs "Remove placement copies…". The two ADATA files and the Razer copy are then removed after confirmation. They are `instance.*`/`restored.*`, so the action lists them.
