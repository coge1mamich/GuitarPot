# Gear screen, per-skin settings and presets — design

Date: 2026-11-09. Status: draft for review.

## 1. Goal

Today a skin (guitar) change overwrites the pickup values with that guitar's factory values, and the user's edits live in the Adv tab. Edits are lost on every skin change.

New behaviour: every skin keeps its own settings, edited from a gear screen aimed at advanced users. On top of that the plugin gains the usual plugin features (user presets, release notes, update check, About). The work is split into three sub-projects, each with its own plan:

1. **Per-skin settings and the gear screen** (this document, in full).
2. **User presets** (save / load, preset bar on the main screen). Designed here, built after 1.
3. **Release notes, update check, About** (only their tabs and entry points are in 1; content later).

## 2. Decisions (agreed with the user)

| Topic | Decision |
|---|---|
| Who edits | End users (advanced). Adv tab is removed. |
| Per-skin items (S2) | Pickups: front / middle / rear × L, R, Cp. Wiring parts: volume / tone pot value and taper, tone cap (value, type), treble bleed (on, method, cap, resistor). |
| Global (not per skin) | Knob positions, cable length, bypasses, pickup-mode ("Recorded with"), preset switch (Gretsch), input impedance, tone cap deviation. (The Adv tab's "Method" row is the treble-bleed method, a per-skin wiring item.) |
| Storage | Approach 2: the 33 existing parameters stay as the working copy of the active skin; per-skin values live in a ValueTree in the saved state. No new automatable parameters. |
| Gear screen | A full-editor overlay (V1) with a left tab column: Settings / Release notes / Updates / About. |
| Reset | Per value (Cmd-click, the plugin's existing gesture; double-click types a value), this guitar (confirm), all guitars (confirm). Values that differ from factory are shown in the accent colour. |
| Presets (P3) | A preset holds the A/B parameters, all skins' settings and the selected skin. |
| Preset UI | On the main screen, in the graph's button row (right of A / B / A→B / −24dB): previous / next arrows, name (with `*` when modified), menu (save, save as, load, reset to factory). |
| Preset files | One XML file each in `~/Library/Audio/Presets/Syko/GuitarPot/`. Factory presets (the current 3) are listed first and are read-only. |

## 3. Data model

The saved state gains a `skinSettings` child with one `skin` child per skin id (order of `gui::SkinId`):

```
skinSettings
  skin id=0..4
    pickups: frontL frontR frontCp middleL middleR middleCp rearL rearR rearCp
    wiring:  volPot volTaper tonePot toneTaper cap1Value cap1Type tbOn tbType tbCap tbRes
```

- Factory values: the guitar's own pickup values (`pickupPresetValue`, from `circuit::kGuitars`). `kGuitars` has no wiring today, so a factory wiring table (one entry per guitar) is added; every entry starts at today's parameter defaults (250k pots, taper A, 0.047 µF ceramic cap, treble bleed off), so no guitar sounds different until someone tunes its entry.
- The live parameters (pickup parameters, `volPotValue`, `volPotTaper`, `tonePotValue`, `tonePotTaper`, `tone1CapType` and value, `tbOn`, `tbType`, `tbCap`, `tbRes`) are the working copy of the selected skin.
- **Skin change:** write the live values into the old skin's node, then load the new skin's node into the live parameters (main thread, through the existing parameter set path so smoothing applies; no clicks).
- **Edit in the gear screen:** set the live parameter and write the same value into the selected skin's node.
- **Loading old sessions** (no `skinSettings`): adopt the current live values for the selected skin; all other skins take factory values.
- Out-of-range values are clamped to each parameter's range.
- The parameter count stays 33; `kAllParamIds` / `kAbParamIds` do not change.

## 4. Gear screen

- Entry: a gear button at the top right of the main screen. Closes with ✕ or by pressing the gear again.
- Overlay over the whole editor; left tab column (Settings, Release notes, Updates, About). In this sub-project only Settings has content; the other three show a placeholder.
- Settings tab, for the selected skin:
  - header: previous / next skin arrows and the skin name;
  - Pickups: 3×3 grid (L, R, Cp for front / middle / rear; the middle row is hidden for guitars without one);
  - Wiring: volume and tone pot value and taper, tone cap, treble bleed (method / cap / resistor rows disabled while it is off);
  - Global: the non-skin items from the old Adv tab (input impedance, tone cap deviation);
  - Reset this guitar, Reset all guitars (both with a confirmation dialog);
  - values that differ from factory are drawn in the accent colour; Cmd-click resets one value (drag changes it, double-click types one).
- The main screen's Main/Adv column is removed together with the Adv tab. The Main page becomes the plain panel (no tabs) and keeps its rows (volume, tone, cable, tone cap, treble bleed, preset switch); those controls edit the same parameters as the gear screen's Wiring section. The "pickups edited" dot is dropped.
- Mockup: `docs/mockups/gear-screen.png`.

## 5. Presets (built in sub-project 2)

- File: XML holding the A/B parameter values, `skinSettings`, and the selected skin.
- Preset bar as in section 2. Loading a preset replaces every skin's settings; when the current state is modified a confirmation dialog is shown first.
- Factory presets (current 3, A/B parameters only) load with factory `skinSettings`.
- Whether user presets also show up as DAW programs (`getNumPrograms`) is decided in the sub-project 2 plan.
- Errors: unreadable or malformed files are ignored in the list; a failed save leaves the state unchanged and shows an inline message; same-name save asks before overwriting; characters that are not allowed in file names are removed.

## 6. Testing

New ctest cases:

- a skin's edits survive switching away and back;
- edits to one skin do not change another;
- reset this guitar / reset all guitars;
- state round trip keeps every skin's values;
- an old session (no `skinSettings`) loads;
- out-of-range values are clamped;
- (sub-project 2) preset save / load restores all skins and the selected skin; a broken file is ignored.

Existing tests (33 parameters, everything bypassed is flat, pot-only tone, etc.) must keep passing unchanged. By hand: `auval -v aufx GtPt Syko`, session recall in a DAW.

## 7. Out of scope

Release notes and update-check content (the update source cannot be the private repository; a public location must be chosen in sub-project 3), per-skin knob positions / bypasses, a separate settings window.
