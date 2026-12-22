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
- Body slider mappings refined proportionally from the client's selected
  BodySlide presets (`Chubby Belly`, `TRBC2 - Muscle Mother`,
  `HIMBO PAU Bola V5` and `HIMBO PAU Medium V Shape`): each weight is the
  preset's big/small value normalized by category max and scaled to the target
  peak, after filtering disallowed/non-fat or non-muscle sliders.
  - Female fat: Chubby* base plus waist, belly fat zones, hips, butt,
    thighs, calves, arms, back and torso size, plus realistic breast/chest
    sliders from the Chubby Belly preset (`Breasts`, `BreastCenterBig`,
    `BreastGravity2`, `BreastWidth`, `BreastCenter`, `ChestWidth`).
  - Female muscle: 3BA Muscle* plus arms/forearms, `MusclePecs`, thighs,
    calves, glutes and back; fat-chest sliders are not used for muscle.
  - Male fat: Chubby + smooth belly, waist enlargement, torso mass/width,
    back, glutes/sides, leg backs, softer chest and flats
    (`TorsoFlatAbs`, `PecsFlatten`) for a soft, undefined dad-bod look.
  - Male muscle: PAU V-shape arms, delts, traps, pecs, chest depth/width,
    shoulders, back/serratus/obliques, V-line, glutes, legs and calves.
- Face fat increased and rebalanced toward cheeks/jowls and cheekbones, not
  just the jaw: raised `CheeksUpDown`, `CheeksForwardBack`, `RANs_Weight`,
  `CME_CheeksBlow`, `CME_CheeksWidth`, `CME_CheeksBoneInOut`,
  `NSK_CheekShape` and `EFM_Cheek_*`, plus slight lip/under-chin fullness.
- Fat now also reduces abdominal definition for a softer, more covered look:
  male fat raises `TorsoFlatAbs` to 0.80 and `PecsFlatten` to 0.40, and
  female fat adds negative `MuscleAbs`/`MuscleMoreAbs_v2` weights. Body morph
  weights now support signed values (clamped to the morph cap).
- Toned down the female mappings for immersion/realism (not "glamazon"):
  athletic instead of bodybuilder muscle weights, lower glute/leg emphasis,
  and removed stylized apple/round/fold butt sliders from the fat mapping.
- Raised the female muscle scale in two steps (proportional peak 0.45 → 0.55
  → ~0.715, the last one a further 30% increase; e.g. `MuscleAbs/Legs/Pecs`
  0.27 → 0.33 → 0.43, `MuscleArms` 0.23 → 0.28 → 0.36, `MuscleButt`
  0.45 → 0.55 → 0.72) while keeping the preset ratios and avoiding the
  glamazon look.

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
