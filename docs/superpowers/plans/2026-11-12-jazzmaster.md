# Jazzmaster skin with lead / rhythm circuit Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a sixth guitar and skin, the Jazzmaster, with a lead / rhythm circuit switch (rhythm = neck pickup only, its own pots and cap), edited like the other skins' settings.

**Architecture:** The circuit core is unchanged: rhythm is "position = neck" with other part values, applied in `makeUserParams`. `SkinSettings` gets a seventh stored set (the Jazzmaster's rhythm set); a `circuit` switch parameter (and a skin change) selects the active set. The UI gains a rhythm plate (slide switch and two wheels on the Volume / Tone parameters) where the Gretsch tone switch sits, a main-panel row and a gear-screen selector.

**Tech Stack:** C++20, JUCE 8.0.4, Catch2 via ctest, the snapshot tool (`tools/snapshot`).

**Spec:** `docs/superpowers/specs/2026-11-12-jazzmaster-design.md`

## Global Constraints

- The circuit core (`circuit/*.cpp`, `dsp/`) is not changed; only `circuit/Parts.h` data (guitar entry, pot value) grows.
- New parameter count: 34 (`circuit` is the only new parameter). `circuit` is in `kAllParamIds`, not in `kAbParamIds`.
- Pot choices are `250k, 500k, 1M` today; `50k` is appended as index 3. Saved indices 0..2 keep their meaning.
- Saved ids stay valid: `SkinId::jazzmasterSunburst` = 5 (appended); `skinSettings` child `skin id=6` is the Jazzmaster rhythm set.
- Factory values: Jazzmaster lead = vol pot 1M, tone pot 1M, cap 0.033 µF; rhythm = vol pot 1M, tone pot 50k, cap 0.022 µF; taper A, treble bleed off, cap type Ceramic, bleed values at the parameter defaults. Pickups (front, rear) 3.2 H, 6.8 kΩ, 120 pF. The existing five skins' wiring is unchanged (LP Special / Les Paul / Gretsch 500k and 0.022 µF, Strat / Tele 250k and 0.047 µF).
- Commit only when the user says so. Final reply and every user-visible label in English UI; docs and chat in Japanese as the project does.
- Existing tests keep passing; the three parameter-count checks change from 33 to 34.

## Review Focus

- Rapid switching of skin and circuit (JM lead → JM rhythm → Strat → JM) keeps each stored set and never mixes lead and rhythm wiring.
- A saved `circuit = Rhythm` on a non-Jazzmaster guitar behaves as Lead and does not change that guitar's wiring.
- The 50k choice does not move saved indices of 250k / 500k / 1M.
- A pickup edit made in Rhythm shows in Lead (the pickups are shared) and vice versa.
- Rhythm together with Pot only, pulled-up pots and cable bypass still produces a finite response.

---

### Task 1: Jazzmaster data (guitar, pot value, factory wiring, skin id)

**Files:**
- Modify: `circuit/Parts.h` (`kGuitars` sixth entry, `kJazzmasterGuitar`, `kPotValues`, `kNumGuitars` follows the array)
- Modify: `plugin/Parameters.cpp` (`kPotChoices` + `"50k"`)
- Modify: `plugin/SkinSettings.cpp` (`kFactoryWiring` six rows, rhythm row)
- Modify: `plugin/gui/Theme.h` (`SkinId::jazzmasterSunburst`, a sixth `Skin` entry named "Jazzmaster Sunburst", short name "Jazzmaster", copied from the Strat entry's colours for now)
- Test: `tests/plugin/test_jazzmaster.cpp` (new, add to `tests/CMakeLists.txt`); update `tests/plugin/test_skin_settings.cpp` ("each guitar's factory wiring…")

**Interfaces:**
- Produces: `circuit::kJazzmasterGuitar` (`constexpr int`, = 5); `circuit::kPotValues` is `std::array<double, 4>` `{250e3, 500e3, 1e6, 50e3}`; `circuit::kNumGuitars == 6`; in SkinSettings.cpp a `constexpr std::array<float, 10> kRhythmWiring`, and `wiring(float volPot, float tonePot, float cap)` replacing `wiring(pot, cap)`.

- [ ] **Step 1: Write the failing tests** in `tests/plugin/test_jazzmaster.cpp`, `TEST_CASE("the Jazzmaster is the sixth guitar")`: `kNumGuitars == 6`, `kGuitars[5].name` is `"Jazzmaster"`, layout `twoPickupOneTone`, `pickupPresetValue(5, 0, 0) == Approx(3.2)`, `(5, 2, 1) == Approx(6800)`; `TEST_CASE("pot choices keep their indices and gain 50k")`: the `volPotValue` parameter has 4 choices, choice 0..2 texts are `250k, 500k, 1M`, choice 3 is `50k`, and `kPotValues[3] == 50e3`; `TEST_CASE("Jazzmaster factory wiring")`: `skinFactoryValue(5, ids::volPotValue) == 2`, `tonePotValue == 2`, `tone1CapValue == 3`, `tbOn == 0`. In `test_skin_settings.cpp` change the loop in "each guitar's factory wiring is its own" to six skins with volume pot `{1,0,0,1,1,2}`, tone pot `{1,0,0,1,1,2}`, cap `{4,2,2,4,4,3}`.
- [ ] **Step 2: Run** `cmake --build build -j8 && build/tests/potlab_plugin_tests "[jazzmaster]"` (tag the new cases `[jazzmaster]`). Expected: compile error or FAIL (no sixth guitar).
- [ ] **Step 3: Implement** the data listed above. `kGuitars[5] = { "Jazzmaster", Layout::twoPickupOneTone, {{ {3.2, 6800, 120e-12}, {3.2, 6800, 120e-12}, {3.2, 6800, 120e-12} }} }`. In `SkinSettings.cpp` the Jazzmaster lead row is `wiring(2, 2, 3)`; add `kRhythmWiring = wiring(2, 3, 4)` (used by Task 3). Add the Skin entry to `Theme.h` so `skinFor(5)` is valid (copy the Strat entry, change `name`, `shortName`).
- [ ] **Step 4: Run** the full suite: `cd build && ctest`. Expected: all pass (132 + new cases).
- [ ] **Step 5: Commit** (only if the user has said to commit): `git add circuit/Parts.h plugin tests && git commit -m "Jazzmaster: sixth guitar, 50k pot value, factory wiring"`.

### Task 2: `circuit` parameter and the rhythm position

**Files:**
- Modify: `plugin/Parameters.h` (`ids::circuit`, `kAllParamIds` size 34, `makeUserParams`), `plugin/Parameters.cpp` (`kAllParamIds`, `kCircuitChoices { "Lead", "Rhythm" }`, `choice(ids::circuit, "Circuit", kCircuitChoices, 0)`)
- Test: `tests/plugin/test_jazzmaster.cpp`; update the three `33` checks in `tests/plugin/test_processor.cpp` (lines 197, 211, 212) to 34

**Interfaces:**
- Consumes: `circuit::kJazzmasterGuitar` (Task 1).
- Produces: `ids::circuit` = `"circuit"` (choice, 0 Lead / 1 Rhythm, automatable); `makeUserParams` sets `u.position = 5` when the guitar is the Jazzmaster and `circuit == 1`, else the `position` parameter as before.

- [ ] **Step 1: Write the failing tests**: `TEST_CASE("rhythm selects the neck pickup")` — processor `p`; set guitar to 5, position to 1 (rear): with `circuit` 0, `makeUserParams(getPlain).position == 1`; with `circuit` 1 it is 5. `TEST_CASE("circuit is ignored on other guitars")` — guitar 2 (Tele), `circuit` 1, position 1: position stays 1. `TEST_CASE("rhythm stays finite with every bypass")` — guitar 5, `circuit` 1, `pickupMode` 1 / `volumeUp` / `toneUp` / `cableBypass` in all 16 combinations: build the response via the existing helper the tests in `test_pullup.cpp` use and `CHECK(std::isfinite(...))` for each sampled frequency (mirror that file's helper). Update the `33` checks to `34` (they fail first because the count is still 33 until Step 3).
- [ ] **Step 2: Run** `build/tests/potlab_plugin_tests "[jazzmaster]"`. Expected: FAIL / compile error (`ids::circuit` missing).
- [ ] **Step 3: Implement** `ids::circuit`, the parameter after `toneSwitch`, `kAllParamIds` as `std::array<const char*, 34>` (extern declaration too), and the `makeUserParams` change: `const bool rhythm = i(ids::guitar) == circuit::kJazzmasterGuitar && i(ids::circuit) == 1; u.position = rhythm ? 5 : i(ids::position);`.
- [ ] **Step 4: Run** `cd build && ctest`. Expected: all pass.
- [ ] **Step 5: Commit**: `git commit -m "Jazzmaster: circuit parameter, rhythm uses the neck pickup"`.

### Task 3: SkinSettings keeps a rhythm set

**Files:**
- Modify: `plugin/SkinSettings.h/.cpp`, `plugin/PluginProcessor.cpp` (no change expected; verify the `onSkinChanged` hook still fires)
- Test: `tests/plugin/test_skin_settings.cpp`

**Interfaces:**
- Produces: `inline constexpr int kNumSkinSets = circuit::kNumGuitars + 1;` `inline constexpr int kRhythmSet = circuit::kNumGuitars;` (set index 6). `SkinSettings::stored(int set, const char* id)`, `isEdited(int set, …)` and `skinFactoryValue(int set, const char* id)` accept set 0..6 (6 = the Jazzmaster rhythm set, whose pickup values equal the Jazzmaster's). `activeSkin()` still returns the guitar index; new `int activeSet() const`. `anyEdited(int skin)` for the Jazzmaster also looks at set 6; `resetSkin(5)` resets sets 5 and 6. State: `skinSettings` gets `skin id=6`; ids `>= kNumSkinSets` are ignored on load.
- Behaviour: the active set is `kRhythmSet` when the guitar is the Jazzmaster and `circuit == 1`, else the guitar's own set. `sync()` also listens to `ids::circuit`. When the active set changes: capture live into the old set; if both sets belong to the Jazzmaster, copy the nine pickup values from the old set into the new one first (the pickups are shared); apply the new set; call `onSkinChanged` (outside the lock) as for a skin change.

- [ ] **Step 1: Write the failing tests** (all in `test_skin_settings.cpp`, using the file's `select()` / `live()` helpers; add `selectCircuit(p, int)` that sets `ids::circuit` and calls `p.skinSettings.sync()`):
  - `"lead and rhythm wiring do not mix"`: select skin 5; `tonePotValue` live is 2 (1M); `selectCircuit(1)`: live `tonePotValue == 3` (50k), `tone1CapValue == 4`; edit rhythm `tonePotValue` to 1, `selectCircuit(0)`: live is 2 again and `stored(5, tonePotValue) == 2`, `stored(kRhythmSet, tonePotValue) == 1`.
  - `"a pickup edit is shared by both circuits"`: skin 5, rhythm, set `puFrontL` to 4.0; lead: `live puFrontL == 4.0`.
  - `"circuit is ignored away from the Jazzmaster"`: select skin 2, set `circuit` 1, sync: `activeSet() == 2`, live wiring equals Tele's factory.
  - `"switching skin and circuit quickly keeps every set"`: sequence JM lead edit `volPotValue`=1 → rhythm edit `volPotValue`=0 → Strat → JM (circuit still 1) → check live `volPotValue == 0`; `selectCircuit(0)`: live == 1.
  - `"reset this guitar resets both Jazzmaster sets"`: edit in lead and rhythm, `resetSkin(5)`: both stored values equal factory.
  - `"state round trip keeps the rhythm set; an old session opens in Lead"`: save/restore with edited rhythm set; and a state with `circuit` absent and no `skin id=6` child restores to lead with factory rhythm values; out-of-range rhythm property (e.g. `volPotValue` = 99) is clamped.
- [ ] **Step 2: Run** `build/tests/potlab_plugin_tests -r compact "lead and rhythm*,a pickup edit is shared*,circuit is ignored away*,switching skin and circuit*,reset this guitar resets both*,state round trip keeps the rhythm*"`. Expected: FAIL (no `kRhythmSet`).
- [ ] **Step 3: Implement** as in Behaviour. `sets_` becomes `std::array<Set, kNumSkinSets>`; `factoryAt(set, i)`: set 6 → pickups of guitar 5 and `kRhythmWiring`; `indexOf`/`guitarIndex` clamps become a `setIndex()` clamp to `0..kNumSkinSets-1` for the public functions that take a set; `active_` is a set index; constructor listens to `ids::circuit`; `toValueTree`/`fromValueTree` loop over `kNumSkinSets`.
- [ ] **Step 4: Run** `cd build && ctest`. Expected: all pass (the A/B skin-change test still passes: `onSkinChanged` fires for a circuit change too).
- [ ] **Step 5: Commit**: `git commit -m "SkinSettings: a rhythm set for the Jazzmaster"`.

### Task 4: Jazzmaster skin look (sunburst, red tortoiseshell guard)

**Files:**
- Create: `plugin/gui/Tortoise.h/.cpp` (`void paintTortoiseshell(juce::Graphics&, juce::Path guardShape, juce::Rectangle<float> area, uint32_t seed)`: deterministic red-brown mottled fill, lighter flecks, a cream rim line; same seed, same pixels); add to `plugin/CMakeLists.txt`
- Modify: `plugin/gui/Theme.h` (the Jazzmaster `Skin` entry: 3-tone sunburst body radial `{0xfff0c63f, 0xffd98a22, 0xffa8431a, 0xff2a0d06}` like the Strat's with a darker edge, `Surface::pickguard`, `KnobStyle::stratHat`, `SelectorStyle::toggle`, new field `bool tortoiseGuard = false;` appended after `shortName` and set true for the Jazzmaster), `plugin/PluginEditor.cpp` (Backdrop paints the guard with `paintTortoiseshell` when `skin.tortoiseGuard`)
- Test: `tests/plugin/test_tortoise.cpp` (new)

**Interfaces:**
- Consumes: Task 1's skin entry.
- Produces: `paintTortoiseshell` (above); `Skin::tortoiseGuard`.

- [ ] **Step 1: Write the failing test** `TEST_CASE("tortoiseshell is deterministic")`: paint into two `juce::Image`s (ARGB 198×424) with the same seed and compare pixels equal; with a different seed they differ; the mean colour is red-dominant (`r > g && r > b`).
- [ ] **Step 2: Run** `build/tests/potlab_plugin_tests "[tortoise]"`. Expected: compile error.
- [ ] **Step 3: Implement** `Tortoise.cpp` and the skin entry changes; wire the Backdrop. Reference look: a red-brown base, darker brown blotches, orange-red translucent flecks, a thin cream rim (see the reference photo the user sent: red tortoiseshell with a cream edge).
- [ ] **Step 4: Verify visually**: `build/tools/snapshot/potlab_snapshot --scale 2 --skin 5 /tmp/jm.png`; read the PNG and check the guard is a convincing red tortoiseshell, the screws and the gear screw show, no text collides; adjust colours until it reads as the reference. Run `ctest`.
- [ ] **Step 5: Commit**: `git commit -m "Jazzmaster skin: sunburst body, red tortoiseshell pickguard"`.

### Task 5: The rhythm plate and the dimmed selector

**Files:**
- Create: `plugin/gui/JazzmasterPlate.h/.cpp`; add to `plugin/CMakeLists.txt`
- Modify: `plugin/PluginEditor.h/.cpp` (member `gui::JazzmasterPlate plate_`, visible only on the Jazzmaster; `applyGuitar` toggles `toneSwitch_` / `plate_` visibility; `layoutTone` places the plate at the tone switch's bounds; a `circuitWatch_` `juce::ParameterAttachment` that calls `selector_.setLocked(potOnly || rhythmOn)` — merge with the existing `potOnlyWatch_` logic)
- Test: `tests/plugin/test_jazzmaster_plate.cpp` (new, headless `juce::ScopedJuceInitialiser_GUI`)

**Interfaces:**
- Produces: `class gui::JazzmasterPlate : public juce::Component` with `JazzmasterPlate(juce::RangedAudioParameter& circuit, juce::RangedAudioParameter& volume, juce::RangedAudioParameter& tone)`; `int circuitStop() const` (0 lead, 1 rhythm); mouse handling: click the slide switch (left third) toggles `circuit`; dragging a wheel horizontally changes its parameter (1 px = 0.05 knob units, clamped 0..10); Cmd-click on a wheel sets the parameter's default; wheels redraw from the parameters (`ParameterAttachment`).

- [ ] **Step 1: Write the failing tests**: construct the plate with a processor's `circuit`, `volume`, `tone` parameters; `TEST_CASE("clicking the slide switch toggles the circuit")` (send a synthetic `juce::MouseEvent` via `mouseDown/mouseUp` at the switch's centre, `getRawParameterValue("circuit")` goes 0→1→0 and `circuitStop()` follows); `TEST_CASE("a wheel drag moves its parameter, Cmd-click resets it")` (drag the volume wheel 20 px left from 10: volume ≈ 9.0; Cmd-click: back to 10).
- [ ] **Step 2: Run** `build/tests/potlab_plugin_tests "[plate]"`. Expected: compile error.
- [ ] **Step 3: Implement** the plate: layout turned 90° counter-clockwise from the reference photo (left to right: slide switch, volume wheel, tone wheel), dark plate with chrome-ringed knurled wheels and a black slide switch; size about 124×46 centred under the tone knob where `toneSwitch_` sits (the Jazzmaster has no tone switch). Wire it in the editor as listed. While Rhythm is on, `selector_` is locked and faded; if `PositionSelector` can show the neck stop without changing the parameter, do so, otherwise only fade it (ledger the ruling).
- [ ] **Step 4: Verify visually** with the snapshot tool for skin 5 in Lead and Rhythm (add `--circuit rhythm` handling to `tools/snapshot/Main.cpp`: sets the `circuit` parameter before rendering); read both PNGs; check the plate, the dimmed selector and that the Gretsch still shows its tone switch. Run `ctest`.
- [ ] **Step 5: Commit**: `git commit -m "Jazzmaster: rhythm plate, dimmed selector in rhythm"`.

### Task 6: Main panel row and gear screen selector

**Files:**
- Modify: `plugin/gui/SettingsTabs.cpp` (new row "Circuit" with radios `Lead` / `Rhythm` on `ids::circuit`, hidden unless the guitar is the Jazzmaster; the Preset switch row stays hidden unless Gretsch; `circuit` and `guitar` already trigger `refreshAll`, add `ids::circuit` to the listened ids), `plugin/gui/GearSettingsPage.cpp/.h` (a "Circuit" combo at the top of the Wiring column, Jazzmaster only, bound to `ids::circuit`)
- Test: `tests/plugin/test_jazzmaster.cpp` (additions) — the UI parts are verified with snapshots

**Interfaces:**
- Consumes: `ids::circuit`, `circuit::kJazzmasterGuitar`.

- [ ] **Step 1: Write the failing test** `TEST_CASE("the gear page edits the active circuit's values")`: processor, guitar 5, `circuit` 1, `skinSettings.sync()`; set live `tone1CapValue` to 5 (as the gear cell does through `setPlainValue`), sync: `stored(kRhythmSet, ids::tone1CapValue) == 5` and `stored(5, ids::tone1CapValue)` is still the lead factory value.
- [ ] **Step 2: Run** the test; expected: PASS already if Task 3 holds (it documents the contract) — if it fails, fix Task 3 before continuing.
- [ ] **Step 3: Implement** the main-panel row (copy how `main.radios("Preset switch", toneSwitch, 230)` is declared, row 5) and the gear combo. Make `refreshAll` hide row 4 unless Gretsch and row 5 unless Jazzmaster.
- [ ] **Step 4: Verify visually**: snapshots of the main screen and `--gear` for skin 5 in Lead and Rhythm (values: Lead 1M / 1M / 0.033 µF, Rhythm 1M / 50k / 0.022 µF), and of skin 4 (Gretsch still shows Preset switch). Run `ctest`.
- [ ] **Step 5: Commit**: `git commit -m "Jazzmaster: circuit row on the main panel and in the gear screen"`.

### Task 7: Checklist, validation, hand-over

**Files:**
- Modify: `docs/TESTING-CHECKLIST.md` (a section "Jazzmaster": the sixth skin looks right in lead and rhythm; the slide switch, both wheels and the main-panel row all move the same `circuit` / Volume / Tone; the selector is dimmed in rhythm and the sound is the neck pickup only; switching skin and circuit keeps each circuit's edited values; saving and reopening a session in rhythm; an old session opens in lead; `auval`)
- Run: `auval -v aufx GtPt Syko`, full `ctest`, snapshots of all six skins

- [ ] **Step 1: Add the checklist section** and run `cd build && ctest`; expected all pass.
- [ ] **Step 2: Run** `auval -v aufx GtPt Syko`; expected `AU VALIDATION SUCCEEDED`.
- [ ] **Step 3: Render** all six skins (`--skin 0..5`) plus the Jazzmaster in rhythm and its gear screen; send them to the user with `SendUserFile`.
- [ ] **Step 4: Commit**: `git commit -m "Testing checklist: Jazzmaster"`; ask the user before pushing.
