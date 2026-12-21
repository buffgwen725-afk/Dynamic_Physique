# Changelog

## Unreleased

- Added **Last Seed** support as the recommended survival provider (safe to
  combine with SunHelm as an alternative):
  - Works with Last Seed 5.3 base and Last Seed 2026 1.4.x, both regular and
    ESL builds, using EditorID lookups for food lists and hunger globals.
  - Food points follow Last Seed's restore amounts automatically (minor 10,
    major 30, superior 50, massive 70), including runtime changes to Last
    Seed's restore-amount settings.
  - Uses `_Seed_AttributeHunger` / `_Seed_HungerLevel` for hunger, with fat
    loss starting at Hungry (`fatLossMinHunger=40` in the Last Seed variant).
  - Falls back to Last Seed's `*BASE` food lists before Last Seed populates
    its runtime lists.
- FOMOD installer now asks whether to install the **Last Seed** (recommended)
  or **SunHelm** configuration; package variants are stored under
  `variants/lastseed/` and `variants/sunhelm/`.
- Separate English MCM configuration for Last Seed: the Food page reads food
  restore amounts from Last Seed and sets the fat-loss threshold in Last
  Seed's 0–120 hunger scale (29 options; SunHelm variant keeps 33 options).
- Console `dfm_status` now shows the active provider and, for Last Seed, the
  current hunger stage level.
- Body slider mappings refined from realistic fat/dad-bod and muscular
  BodySlide presets:
  - Female fat: Chubby* base plus belly under/front/side fat, waist, hips,
    butt, thighs, calves, arms, shoulders, back and torso size.
  - Female muscle: 3BA Muscle* plus forearms, thigh and calf volume, glutes
    and back; breast/fat chest sliders are excluded, but muscular pectoral
    definition (`MusclePecs`) is included.
  - Male fat: HIMBO Regular Guy-style distribution (belly, love handles,
    torso mass/width/depth, back, legs, butt, softer chest) with Chubby as a
    general layer, including `TorsoFlatAbs` and `PecsFlatten` for the soft,
    covered/undefined look of the fat preset.
  - Male muscle: HIMBO Awaken-style arms, traps, delts, forearms, pecs,
    shoulders, back/serratus, abs, glutes, legs and calves.

## 1.0.0 — 2026-12-20

First public release of Dynamic Physique.

### Included

- Native SKSE plugin supporting Skyrim SE 1.5.97, AE 1.6.x/1.7.x and VR in a
  single DLL (Address Library).
- Independent fat and muscle scores decoupled from vanilla `Weight`, applied as
  additive `DFM_Fat` and `DFM_Muscle` morphs over OBody/RaceMenu.
- Food detection through SunHelm tiers (`_SH_*`) with `defaultPoints=0` by
  default. Fat only increases from points exceeding current SunHelm hunger
  (`_SHCurrentHungerLevel`); eating only to satisfy hunger does not add fat.
- Training driven by combat skill increases with a daily cap; training burns
  fat only when the character is hungry or worse.
- Fat loss gating: daily decay and training fat burn only reduce fat while
  SunHelm hunger is at or above `fatLossMinHunger` (140 by default, the
  “Hungry” stage). Fed or satiated characters do not lose fat.
- Visible growth rates by default; muscle decays after inactivity.
- Face morphs over the 19 vanilla `TESNPC::FaceData` morphs (18 useful) plus
  38 extended RaceMenu/ECE/EFM morphs through RaceMenu's `FaceMorph` interface;
  muscle does not alter the face. Negative base morph values are preserved and
  extended deltas are persisted in the co-save.
- Pumping Iron `Weight` guard with pre-sleep capture and baseline refresh
  (`dfm_captureweight`).
- SKSE co-save persistence tolerant of future record versions.
- English config-driven MCM for UIHOLD and SkyUI/MCM Helper with its own quest
  (`DFM_MCMQuest`), 33 options across 5 pages, including minimum hunger for fat
  loss.
- Lightweight ESL-flagged ESP with a single record and `Skyrim.esm` as its only
  master.
- Console commands `dfm_*` for debugging and reload.
- Body morph mapping: fat drives `Chubby*` sliders (including `ChubbyArms`,
  `ChubbyLegs`, `ChubbyButt`, `ChubbyWaist`, and HIMBO `Chubby`,
  `LegsChubby`, `TorsoBellyChub`) with belly/hip/chest support; muscle drives
  3BA `Muscle*` sliders and HIMBO muscle sliders.
- Base `0` leaves morphs untouched (no zero `DFM_*` keys are written). Scores
  range from `0` to `1`; growth limits are `maxMorph=1.0`, `morphCap=1.25` and
  `face.maxDelta=0.5`, with `easeOut` scaling (power 2.5) that keeps the same
  maximum at score `1`.
- Fixed AE crash in training point calculation by using the runtime-aware
  `AsActorValueOwner()->GetBaseActorValue(...)` accessor.
- Fixed negative face morph clamping so baseline values such as
  `CheeksUpDown=-0.6` are preserved on apply and removal (`[-1, 1]`).
- GIF/MP4 previews generated with animations paused and 0.20 score jumps,
  covering body and face for fat, muscle and combined growth.

### Notes

- Requires SKSE64, Address Library / VR Address Library, RaceMenu, and UIHOLD
  or SkyUI + MCM Helper.
- SunHelm is the food detection and hunger source; without it, food does not
  add fat unless tiers or `defaultPoints` are configured, and the fallback
  allows fat loss and treats all points as excess.
- 3BA (female) and HIMBO (male) are the included body maps; maps are editable
  through JSON.
- Requires the Microsoft Visual C++ Redistributable 2015-2022 x64.
