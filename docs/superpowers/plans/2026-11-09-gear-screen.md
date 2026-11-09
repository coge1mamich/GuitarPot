# Per-skin settings and gear screen — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Every skin keeps its own pickup and wiring settings, edited from a gear-button overlay; the Adv tab goes away.

**Architecture:** The 33 APVTS parameters stay as the working copy of the selected skin. A new `SkinSettings` object (owned by the processor) keeps one ValueTree node per skin and holds the invariant "node of the active skin == live parameters": parameter changes are mirrored into the active node, and a change of the `guitar` parameter loads the new skin's node into the live parameters. The node set is saved in the plugin state next to the A/B snapshots. The gear overlay is a new editor child component.

**Tech Stack:** C++17, JUCE 8.0.4 (APVTS, ValueTree, AsyncUpdater), Catch2 (ctest), the `potlab_snapshot` tool for visual checks.

**Spec:** `docs/superpowers/specs/2026-11-09-gear-screen-design.md` (sections 2–4 and 6; section 5, presets, is sub-project 2 and is not built here). Mockup: `docs/mockups/gear-screen.png`.

## Global Constraints

- Parameter count stays 33; `kAllParamIds` and `kAbParamIds` do not change (no new automatable parameters).
- Per-skin items (19 parameter ids): the nine `kPickupParamIds` entries, plus `volPotValue`, `volPotTaper`, `tonePotValue`, `tonePotTaper`, `tone1CapValue`, `tone1CapType`, `tbOn`, `tbType`, `tbCap`, `tbRes`.
- Global (never swapped by a skin change): `volume`, `tone`, `volumeUp`, `toneUp`, `position`, `cableLen`, `cableBypass`, `pickupMode`, `toneSwitch`, `inputZ`, `tone1CapDev`, `inGain`, `outGain`.
- Skin order is `gui::SkinId` order = `circuit::kGuitars` order (5 skins); the selected skin is the `guitar` parameter.
- Factory wiring for every skin starts at the parameter defaults (`volPotValue` 0, `volPotTaper` 0, `tonePotValue` 0, `tonePotTaper` 0, `tone1CapValue` 2, `tone1CapType` 0, `tbOn` 0, `tbType` 0, `tbCap` 1e-9, `tbRes` 150000).
- All state mutation happens on the message thread; the audio thread only reads parameters.
- Existing tests must keep passing unchanged except where a task says it replaces one (`switchGuitarPickups`).
- UI strings: sentence case, no terminal punctuation on labels (CDS-style content rules do not apply to the plugin; follow the existing plugin captions, e.g. "Tone cap", "Treble bleed").
- Commit only when the user approves (standing rule for this repo); the commit steps below are written for the executor to run once approved.

## Review Focus

1. A host automates `volPotValue` (or another automatable wiring parameter) and the skin changes immediately after: the automated value must not leak into the new skin's node. Pinned in Task 1.
2. Stepping through skins several times in a row without a pause: no skin's node is overwritten by another skin's values. Pinned in Task 1.
3. A saved state with a missing skin node, a garbage value, or an out-of-range `guitar`: loads without crashing, values clamped, missing skins take factory values. Pinned in Task 2.
4. An A/B switch after a skin change restores the slot's wiring values into the *active* skin (the slots store wiring too). Pinned in Task 1 as documented behaviour.
5. "Reset all guitars" must leave global parameters (knobs, cable, input Z, bypasses) alone, and "Reset this guitar" must leave other skins alone. Pinned in Task 1.

---

## File structure

| File | Responsibility |
|---|---|
| `plugin/SkinSettings.h/.cpp` (new) | Per-skin data, factory table, sync, reset, (de)serialisation |
| `plugin/PluginProcessor.h/.cpp` | owns `SkinSettings skinSettings`; state save/restore |
| `plugin/Parameters.h/.cpp` | drop `switchGuitarPickups`; `pickupPresetValue` stays (factory source) |
| `plugin/PluginEditor.h/.cpp` | skin step calls `skinSettings.sync()`; gear button; hosts `GearOverlay`; Adv/tab column removed |
| `plugin/gui/GearOverlay.h/.cpp` (new) | overlay frame: tab column, header with skin arrows, ✕, placeholder tabs |
| `plugin/gui/GearSettingsPage.h/.cpp` (new) | the Settings tab: pickup grid, wiring, global, reset buttons |
| `plugin/gui/SiParse.h` (new) | `parseSi` moved out of `SettingsTabs.cpp` so both pages share it |
| `plugin/gui/SettingsTabs.h/.cpp` | Main page only; Adv page, tab buttons, edited dot removed |
| `tools/snapshot/*.cpp` | `--gear` option; uses `skinSettings` instead of `resetPickupParams` |
| `tests/plugin/test_skin_settings.cpp` (new), `test_guitars.cpp` | tests |
| `tests/CMakeLists.txt`, `CMakeLists.txt` | register new sources |
| `docs/TESTING-CHECKLIST.md` | manual checks for this feature |

---

### Task 1: `SkinSettings` core

**Files:**
- Create: `plugin/SkinSettings.h`, `plugin/SkinSettings.cpp`, `tests/plugin/test_skin_settings.cpp`
- Modify: `plugin/PluginProcessor.h` (member `SkinSettings skinSettings { apvts };` declared after `ab`), `CMakeLists.txt` (add the two sources to the `GuitarPot` target, next to `plugin/ABState.cpp`), `tests/CMakeLists.txt` (add `plugin/test_skin_settings.cpp` to `potlab_plugin_tests`)

**Interfaces:**
- Produces (in `namespace potlab`, `plugin/SkinSettings.h`):
  - `inline constexpr std::size_t kNumSkinParams = 19; extern const std::array<const char*, kNumSkinParams> kSkinParamIds;` (the nine pickup ids in `kPickupParamIds` order, then the ten wiring ids in the order listed in Global Constraints)
  - `float skinFactoryValue(int skin, const char* id);` plain value; pickups from `pickupPresetValue`, wiring from the factory wiring table; `skin` clamped with `guitarIndex`
  - `class SkinSettings` (private bases `juce::AudioProcessorValueTreeState::Listener`, `juce::AsyncUpdater`) with: `explicit SkinSettings(juce::AudioProcessorValueTreeState&)`, `void sync()`, `int activeSkin() const`, `float stored(int skin, const char* id) const`, `bool isEdited(int skin, const char* id) const`, `bool anyEdited(int skin) const`, `void resetSkin(int skin)`, `void resetAll()`
- Consumes: `kPickupParamIds`, `pickupPresetValue`, `guitarIndex`, `setPlainValue` (ABState.h), `ids::*`.

Behaviour to implement (decisions the signatures do not carry):
- Nodes: one `juce::ValueTree` child per skin with one property per skin id holding the plain value; created with factory values in the constructor; `active_` starts as the current `guitar` value and `sync()` is not needed before first use.
- `sync()` (message thread): read `guitar`; if it differs from `active_`, first copy the live values into node `active_`, then set `active_` to the new skin and write that node's values into the live parameters with `setPlainValue`; if it equals `active_`, copy live values into node `active_`.
- The listener is registered on the 19 ids and on `guitar`; `parameterChanged` only calls `triggerAsyncUpdate()` (it can run on the audio thread); `handleAsyncUpdate()` calls `sync()`.
- `isEdited` compares `stored` with `skinFactoryValue` using the same relative tolerance as `pickupEdited` (2e-3 of the factory value, exact for 0).
- `resetSkin(skin)` writes factory values into that node and, if it is the active skin, into the live parameters; `resetAll()` does so for all five skins. Neither touches a global parameter.

- [ ] **Step 1: Write the failing tests** in `tests/plugin/test_skin_settings.cpp` (each builds a `potlab::PotLabProcessor p;` inside a `juce::ScopedJuceInitialiser_GUI` scope, sets values with `potlab::setPlainValue`, and calls `p.skinSettings.sync()` where a change must be seen):
  - `"an edit survives switching away and back"`: on skin 0 set `puFrontR` to 9000 and `volPotValue` to 1, `sync()`; select skin 1 (`ids::guitar`), `sync()`; assert `puFrontR` live equals `pickupPresetValue(1, 0, 1)` and `volPotValue` live is 0; select skin 0, `sync()`; assert `puFrontR` is 9000 and `volPotValue` is 1.
  - `"an edit to one skin does not change another"`: edit `tbRes` on skin 2; `stored(0, ids::tbRes)` and `stored(4, ids::tbRes)` still equal `skinFactoryValue(…, ids::tbRes)`.
  - `"stepping through skins quickly keeps every node"` (Review Focus 2): edit `puRearL` on skin 0, then for skins 1,2,3,4,0 set `guitar` and `sync()` each time; afterwards `stored(k, ids::puRearL)` equals the factory value for k=1..4 and 9.5 (the edited value) for k=0.
  - `"a wiring value set just before a skin change stays with the old skin"` (Review Focus 1): set `volPotValue` to 2 and, with no `sync()` in between, set `guitar` to 3; call `sync()`; `stored(0, ids::volPotValue)` is 2 and the live `volPotValue` is 0.
  - `"global parameters are never swapped"`: set `cableLen` 7.0, `inputZ` 2e6, `tone1CapDev` 0.5 (normalised range −1..1), switch skin; all three unchanged.
  - `"reset this guitar leaves other skins and globals alone"` and `"reset all guitars restores every skin"` (Review Focus 5): edit skins 0 and 1, set `cableLen` 7; `resetSkin(0)` → skin 0 factory, skin 1 still edited, `cableLen` 7; `resetAll()` → both factory, `anyEdited(k)` false for all k, `cableLen` still 7.
  - `"an A/B switch writes the slot's wiring into the active skin"` (Review Focus 4): store `volPotValue` 1 in slot A, switch to B, set 0, switch back to A, `sync()`; `stored(activeSkin(), ids::volPotValue)` is 1.
  - `"isEdited tracks the factory value"`: false at start; true after editing `puMiddleCp`; false again after setting it back.
- [ ] **Step 2: Run to verify failure**

Run: `cd ~/Downloads/pot-lab && cmake --build build -j8 2>&1 | grep -E "error" | head -3`
Expected: compile error (`SkinSettings.h` not found).

- [ ] **Step 3: Implement** `plugin/SkinSettings.h/.cpp` as described above, register the sources, add the member to `PluginProcessor.h`.
- [ ] **Step 4: Run tests**

Run: `cd ~/Downloads/pot-lab/build && cmake .. >/dev/null && cmake --build . -j8 2>&1 | grep -E " error" ; ctest -R "skin|edit|reset|global|A/B" 2>&1 | tail -5`
Expected: the new cases PASS; then `ctest 2>&1 | grep "tests passed"` shows 100%.
- [ ] **Step 5: Commit** — `git add plugin/SkinSettings.* plugin/PluginProcessor.h CMakeLists.txt tests && git commit -m "SkinSettings: per-skin pickup and wiring values behind the live parameters"`

---

### Task 2: State persistence and editor hook-up

**Files:**
- Modify: `plugin/SkinSettings.h/.cpp` (add serialisation), `plugin/PluginProcessor.cpp` (`getStateInformation`, `setStateInformation`), `plugin/PluginEditor.h/.cpp` (processor reference; skin step), `plugin/Parameters.h/.cpp` (remove `switchGuitarPickups`), `tools/snapshot/Main.cpp` (the snapshot tool's source file under `tools/snapshot/`), `tests/plugin/test_guitars.cpp`, `tests/plugin/test_skin_settings.cpp`

**Interfaces:**
- Consumes: Task 1's `SkinSettings`.
- Produces: `juce::ValueTree SkinSettings::toValueTree() const` (type `"skinSettings"`, children `"skin"` with property `id` and one property per skin parameter id); `void SkinSettings::fromValueTree(const juce::ValueTree&)`; the state XML carries one `skinSettings` child.

Behaviour:
- `getStateInformation`: call `skinSettings.sync()`, then replace the `skinSettings` child of the copied state with `toValueTree()` (same pattern as `"AB"`).
- `fromValueTree` (called from `setStateInformation` after `apvts.replaceState` and `ab.fromValueTree`): every skin node starts from factory values; for each `skin` child with an `id` in 0..4, each property that names a skin parameter is clamped to that parameter's range (`getParameter(id)->getNormalisableRange()`) and stored; then `active_` becomes the restored `guitar` value (clamped with `guitarIndex`) and the node of the active skin is overwritten with the live (restored) parameter values, so a state without `skinSettings` keeps what the user had. Missing, empty or malformed input is never an error. Remove the `skinSettings` child from `apvts.state` after reading, as the editor expects only parameters there.
- `PotLabEditor`: add a `PotLabProcessor& processor_` member; in the skin step handler replace `switchGuitarPickups(apvts_, old, n)` with `processor_.skinSettings.sync()` right after `guitarWatch_.setValueAsCompleteGesture(...)`.
- Remove `switchGuitarPickups` and its declaration; the snapshot tool replaces `potlab::resetPickupParams(processor.apvts, skin)` with `processor.skinSettings.sync()` (it already sets `guitar` first).

- [ ] **Step 1: Write the failing tests** (add to `test_skin_settings.cpp`):
  - `"state round trip keeps every skin's values"`: edit `puFrontL` on skin 0 and `tbCap` on skin 3, `getStateInformation` into a `juce::MemoryBlock`, load it into a second processor with `setStateInformation`; the second processor's `stored(0, ids::puFrontL)` and `stored(3, ids::tbCap)` equal the edited values and all others are factory.
  - `"an old session without skinSettings loads"` (Review Focus 3): build the XML of a processor whose `guitar` is 2 with `puRearR` edited, remove its `skinSettings` child, load it; skin 2 keeps the edit, skins 0, 1, 3, 4 are factory.
  - `"garbage in the saved state is clamped or ignored"` (Review Focus 3): a `skinSettings` child with a `skin` of `id` 9 (ignored), a `skin` whose `puFrontL` is 99 (stored as 10, the range maximum) and one with a non-numeric `tbCap` (factory value); loading does not throw and `guitar` out of range (value 7) is clamped by `guitarIndex`.
  - In `test_guitars.cpp`: delete the `switchGuitarPickups` test case at line ~169 and replace it with `"switching guitars keeps each guitar's pickups"` (edit skin 1's `puFrontR`, switch to skin 2 and back with `sync()` calls, edit survives).
- [ ] **Step 2: Run to verify failure** — `cmake --build build -j8 2>&1 | grep -E " error" | head -3` → compile errors for `toValueTree` / removed function use.
- [ ] **Step 3: Implement** as described.
- [ ] **Step 4: Run all tests** — `cd build && cmake --build . -j8 2>&1 | grep -E " error"; ctest 2>&1 | grep "tests passed"` → `100% tests passed`.
- [ ] **Step 5: Verify the snapshot tool still renders** — `build/tools/snapshot/potlab_snapshot --scale 1 --skin 1 /tmp/p2_strat.png` then open the PNG: Strat pickups appear unchanged (Adv tab `--tab 1` still shows Strat values: Front L 2.2 H).
- [ ] **Step 6: Commit** — `git add -A plugin tests tools && git commit -m "Save and restore per-skin settings; skin steps sync them"`

---

### Task 3: `GearSettingsPage` (the Settings tab)

**Files:**
- Create: `plugin/gui/SiParse.h`, `plugin/gui/GearSettingsPage.h/.cpp`
- Modify: `plugin/gui/SettingsTabs.cpp` (use `SiParse.h`; behaviour unchanged), `CMakeLists.txt` (add `GearSettingsPage.cpp`), `tools/snapshot/Main.cpp` (`--gear` flag: after building the editor, show the gear overlay — wired up in Task 4; in this task `--gear` constructs a bare `GearSettingsPage` of size 860×400 on the skin's look and feel and renders that)

**Interfaces:**
- Produces: `inline double potlab::gui::parseSi(const juce::String& text, double defaultScale)` in `plugin/gui/SiParse.h` (moved verbatim from `SettingsTabs.cpp`); `class potlab::gui::GearSettingsPage : public juce::Component, private juce::Timer` with `explicit GearSettingsPage(PotLabProcessor&)`; it reads/writes only through `processor.apvts` and `processor.skinSettings`.
- Consumes: `SkinSettings` (`isEdited`, `anyEdited`, `resetSkin`, `resetAll`, `activeSkin`, `skinFactoryValue`), `parseSi`, `PotLabLookAndFeel` colours (`theme::accent`, `theme::dim`).

Layout and behaviour (from the spec's section 4 and the mockup):
- Two columns inside the page. Left: header "Pickups" over a 3×3 grid (rows Front / Middle / Rear, columns L (H), R (kΩ), Cp (pF)); the Middle row is hidden when the active guitar's layout has only two pickups (`circuit::Layout::twoPickupTones`, `twoPickupOneTone`); below it a "Global" header with "Input Z" (`inputZ`) and "Tone cap dev." (`tone1CapDev`) slider rows. Right: "Wiring" header with rows: Volume pot (`volPotValue` choice) + Taper (`volPotTaper`), Tone pot + Taper, Tone cap (`tone1CapValue`) + Type (`tone1CapType`), Treble bleed (`tbOn` toggle), Method (`tbType`), TB cap (`tbCap`), TB resistor (`tbRes`); the Method / TB cap / TB resistor rows are disabled while `tbOn` is 0.
- Each pickup cell is a `juce::Slider` (`LinearBar`) attached to its parameter with `juce::SliderParameterAttachment`, with text formatting as in the old Adv rows (L: `2 decimals + " H"`, R and Cp through the existing unit conventions: bare typed numbers are kΩ and pF via `parseSi(s, 1e3)` / `parseSi(s, 1e-12)`). Double-click resets to `skinFactoryValue(activeSkin, id)` (update `setDoubleClickReturnValue` whenever the active skin changes).
- Every edited value (per `isEdited(activeSkin, id)`) is drawn in `theme::accent`, unedited in the normal ink; the 15 Hz `timerCallback` re-checks and repaints, and re-targets double-click values when `activeSkin()` changed.
- Bottom right: two buttons "Reset this guitar" and "Reset all guitars". Each opens `juce::AlertWindow::showOkCancelBox` (message-thread, async via `juce::ModalCallbackFunction`) and on OK calls `resetSkin(activeSkin())` / `resetAll()`.
- Caption under the buttons: "Amber = differs from the factory value. Double-click a value to reset it."

- [ ] **Step 1: Move `parseSi`** to `SiParse.h`; build; `ctest` still 100%.
- [ ] **Step 2: Implement `GearSettingsPage`** per the layout above; add `--gear` to the snapshot tool as described.
- [ ] **Step 3: Verify visually** — `build/tools/snapshot/potlab_snapshot --scale 1.5 --gear --skin 0 /tmp/g0.png` and `--skin 1` (Strat: Middle row visible) and `--skin 2` (Tele: Middle row hidden): expected the layout of `docs/mockups/gear-screen.png` minus the overlay frame; with `--set puFrontR=9000` the Front R cell is in the accent colour.
- [ ] **Step 4: Run `ctest`** → 100% (the reset logic itself is pinned by Task 1's tests).
- [ ] **Step 5: Commit** — `git add -A plugin tools CMakeLists.txt && git commit -m "Gear settings page: pickup grid, wiring, global, resets"`

---

### Task 4: Gear overlay, gear button, remove the Adv tab

**Files:**
- Create: `plugin/gui/GearOverlay.h/.cpp`
- Modify: `plugin/PluginEditor.h/.cpp` (gear button, overlay child, `kTabsRegion` back to full width), `plugin/gui/SettingsTabs.h/.cpp` (Main page only), `tools/snapshot/Main.cpp` (`--gear` now shows the real overlay), `CMakeLists.txt`, `tests/plugin/*.cpp` if any references `kAdvTab` / `setSettingsTab` (search first)

**Interfaces:**
- Produces: `class potlab::gui::GearOverlay : public juce::Component` — `GearOverlay(PotLabProcessor&, std::function<void()> onClose)`; fills the whole editor; contains the left tab column (Settings, Release notes, Updates, About), a header with the skin arrows (`<` skin name `>`) and ✕, and the content area (`GearSettingsPage` for Settings; a centred "Coming soon" label for the other three); `PotLabEditor::setGearVisible(bool)` and `bool PotLabEditor::isGearVisible() const` (the snapshot tool uses them).
- Consumes: Task 3's `GearSettingsPage`; the skin-step logic (`guitarWatch_`) — the overlay's arrows call the same step handler the main screen's `SkinSwitcher::onStep` uses (extract it into `PotLabEditor::stepSkin(int delta)`, which also calls `processor_.skinSettings.sync()`).

Behaviour:
- Gear button: a 22×22 icon button drawn as a gear with `juce::Path`, at base coordinates (780, 14) — the free area above the Volume knob in the right-hand column; pressing it opens the overlay; ✕ closes it. The overlay swallows mouse clicks (the main controls underneath do not react).
- `SettingsTabs` loses: the second page, the tab buttons, `paintOverChildren` dot, `kAdvTab`, `setActiveTab`, `kTabWidth`; its page fills the panel. `PotLabEditor::setSettingsTab` is deleted. `kTabsRegion` keeps its current value `{ 256, 14, 352, 148 }`; `SettingsTabs` no longer reserves a strip for tabs, so its page uses the full region.
- The preset-switch row (Gretsch) and other Main rows keep working unchanged.

- [ ] **Step 1: Search for references** — `grep -rn "kAdvTab\|setSettingsTab\|setActiveTab\|kTabWidth\|pickupsEdited_" plugin tests tools` and list what must change.
- [ ] **Step 2: Implement** `GearOverlay`, `stepSkin`, the gear button, then strip `SettingsTabs` down to the Main page.
- [ ] **Step 3: Build and run tests** — `cmake --build build -j8 2>&1 | grep -E " error"; (cd build && ctest 2>&1 | grep "tests passed")` → 100%.
- [ ] **Step 4: Verify visually** — `potlab_snapshot --scale 1.5 --skin 0 /tmp/m0.png` (Main panel with no vertical tabs, a gear button visible), `--gear --skin 0 /tmp/o0.png`, `--gear --skin 4 /tmp/o4.png` (Gretsch), and `--gear --skin 2` (Tele, no middle row): overlay matches the mockup; all five skins' main screens look as before apart from the missing tab column and the gear button.
- [ ] **Step 5: Commit** — `git add -A plugin tools tests CMakeLists.txt && git commit -m "Gear overlay replaces the Adv tab"`

---

### Task 5: Release checks and docs

**Files:**
- Modify: `docs/TESTING-CHECKLIST.md`

- [ ] **Step 1: Add manual checks** to `docs/TESTING-CHECKLIST.md`: edit Strat pickup values, switch to LP Special and back (edits kept); save and reopen a DAW session (all five skins' edits kept); open a session saved by the previous version (live values kept for the selected skin, other skins factory); "Reset this guitar" / "Reset all guitars" show a confirmation; the gear button opens and closes the overlay and the main screen is inert while it is open; a wiring parameter automated from the host follows the skin change as expected.
- [ ] **Step 2: Run the whole suite and the AU validation** — `cd ~/Downloads/pot-lab/build && ctest 2>&1 | grep "tests passed"` → 100%; `auval -v aufx GtPt Syko 2>&1 | tail -3` → `AU VALIDATION SUCCEEDED.` (after installing the freshly built AU the way `docs/BUILDING.md` describes).
- [ ] **Step 3: Commit** — `git add docs && git commit -m "Testing checklist: per-skin settings and gear overlay"`
