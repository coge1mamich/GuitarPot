# Jazzmaster skin with lead / rhythm circuit — design

Date: 2026-11-12. Status: draft for review.

## 1. Goal

Add a sixth guitar and skin, a Fender Jazzmaster, with its own two-circuit wiring. The Jazzmaster has a lead circuit (3-way toggle, 1 MΩ volume and tone) and a rhythm circuit (neck pickup only, its own volume and tone wheels, a darker voice), chosen with a slide switch on the upper horn.

## 2. Decisions (agreed with the user)

| Topic | Decision |
|---|---|
| Rhythm controls | The volume and tone wheels are the same parameters as the Volume / Tone knobs (option A): turning one moves the other. No new automatable parameters except the circuit switch. |
| Rhythm UI position | Where the Gretsch tone switch is (under the tone knob). The Jazzmaster's upper-horn plate (slide switch, volume wheel, tone wheel) turned 90° counter-clockwise: left to right = switch, volume wheel, tone wheel. |
| Main panel | A "Circuit: Lead / Rhythm" row at the Gretsch "Preset switch" row's place (row 4, shown only on the Jazzmaster). |
| Rhythm parts | Editable in the gear screen: a "Circuit" selector (Lead / Rhythm) at the top of the Wiring column, Jazzmaster only; the cells below edit the active circuit's values (the live parameters). |
| Skin look | 3-tone sunburst body, red tortoiseshell pickguard with a cream rim, Strat-style knobs (`KnobStyle::stratHat`). Reference photo: a 1960s Jazzmaster in 3-tone sunburst. |
| Selector in rhythm | The pickup selector is fixed to the neck and drawn dimmed. The Volume / Tone knobs are not dimmed (they are the same controls as the wheels). |

## 3. Circuit

The core (`circuit/`) is unchanged. The rhythm circuit is "neck pickup only, with other pots and cap", which the existing model already expresses:

- `kGuitars` gets a sixth entry, "Jazzmaster", `Layout::twoPickupOneTone` (a shared volume and tone, as the Telecaster). Pickups front / rear from published reissue figures (not measurements): about 3.2 H, 6.8 kΩ, 120 pF each; the middle slot is unused.
- `kPotValues` / `kPotChoices` get a fourth entry, 50k, appended (existing saved indices stay valid).
- New parameter `circuit` (choice: Lead = 0, Rhythm = 1, default Lead), global, outside the A/B set (it changes what the wiring numbers mean). In `makeUserParams`, when the guitar is the Jazzmaster and `circuit` is Rhythm, `position` becomes the front pickup (5); for every other guitar `circuit` is ignored.
- `kGuitarChoices`, `kNumGuitars`, `kFactoryWiring` and the skin table each get the sixth entry; `SkinId` gets `jazzmaster` appended (id 5).

Factory values (provisional; the rhythm volume pot is 1 MΩ in some sources and 50 kΩ in others; all are editable):

| | Volume pot | Tone pot | Tone cap |
|---|---|---|---|
| Lead | 1M | 1M | 0.033 µF |
| Rhythm | 1M | 50k | 0.022 µF |

The treble bleed is off in both. The rhythm circuit's real wiring has details this model does not have (for example the rhythm circuit's extra voicing parts); the model keeps to pickup, volume pot, tone pot and cap.

## 4. Per-skin settings

`SkinSettings` keeps one set of values per skin. For the Jazzmaster it keeps two: a lead set and a rhythm set. The live parameters remain the working copy of the active set (the active skin, and for the Jazzmaster the active circuit).

- A circuit change, like a skin change, writes the live values back into the old set and loads the other one (through `sync()`, listener and `AsyncUpdater` as today, `onSkinChanged` unchanged in meaning).
- Effective circuit = Rhythm only when the guitar is the Jazzmaster and `circuit` is Rhythm. A skin change away from the Jazzmaster therefore selects that skin's single set.
- Saved state: the `skinSettings` child gets, for skin 5, a second child for the rhythm set. A session without it (or without `circuit`) opens in Lead with factory values for the rhythm set. Values are clamped on load as today.
- Reset this guitar / Reset all guitars reset both sets of the Jazzmaster.
- The A/B copy after a skin change (`copyActiveToOtherFor`) is unchanged; `circuit` is not part of it.

## 5. Interface

- **Skin:** body, pickguard and knobs as in section 2. The pickguard surface is a new procedural tortoiseshell (deterministic, same seed gives the same pixels), under the existing pickguard cache. The gear button takes the pickguard's top-right screw position as on the other skins.
- **Rhythm plate** (Jazzmaster only; the Gretsch tone switch is hidden there): a small plate under the tone knob holding the slide switch and two knurled wheels. Clicking the slide switch or dragging it sets `circuit`; a wheel is dragged to change Volume or Tone; Cmd-click on a wheel returns it to the default value, as the knobs.
- **Selector:** dimmed and not clickable while Rhythm is on.
- **Main panel:** a "Circuit" row with two radio buttons, Lead and Rhythm, at the Gretsch "Preset switch" row; the pot value and cap read-outs on the Volume and Tone rows show the active circuit's values.
- **Gear screen:** pickups in two rows (front, rear) as the Telecaster; for the Jazzmaster the Wiring column starts with a "Circuit" selector (Lead / Rhythm, the same `circuit` parameter as the main panel and the plate). The cells below always edit the active circuit's values, so the rhythm pot, tone pot and cap are edited by switching to Rhythm (values differing from the factory in amber, Cmd-click to reset one).
- The skin switcher gets a sixth stop (short name "Jazzmaster").

## 6. Testing

New ctest cases (written first):

- Rhythm selects the neck pickup (position 5) whatever the selector says; Lead follows the selector.
- Lead and rhythm wiring do not mix: edit one circuit's pot, switch, switch back.
- `circuit` is ignored on every other guitar; a saved "Rhythm" on a non-Jazzmaster guitar behaves as Lead.
- State round trip keeps both sets; an old session opens in Lead with factory rhythm values; out-of-range values are clamped.
- Reset this guitar / all guitars reset both sets.
- Factory values equal the table in section 3; the 50k choice does not move the saved indices of the existing 250k / 500k / 1M.
- Existing tests keep passing unchanged (all-bypass is flat, 33 parameters now 34, and so on; the parameter-count test is updated).

By hand: `auval -v aufx GtPt Syko`; the new rhythm plate (drag, click, Cmd-click), dimmed selector, skin switching in and out of the Jazzmaster while Rhythm is on, session recall in a DAW.

## 7. Out of scope

Modelling the rhythm circuit's further parts, a Jaguar, separate rhythm knobs (option B), the lead circuit's own tone-switch variants.
