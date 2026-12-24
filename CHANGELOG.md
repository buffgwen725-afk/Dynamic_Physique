# Changelog

## 1.1.8 — 2026-12-24

- Added optional **Skill Tree Hold** compatibility. When `SkillTreeHold.dll`
  is loaded and enabled, Dynamic Physique hooks STH's `Engine::Grant` and turns
  physical skill-tree XP into training points using each tree's own level
  curve (`6 * level^2 + 40` XP per level). It works in both skill-XP mode
  (continuous, including high levels) and skill-up mode (on STH tree level
  increases).
- Mapped STH trees use the existing exercise weights on Progression:
  Blademaster/Axeman/Crusher average One-handed and Two-handed; Knife
  Fighter/Dual Wielder/Brawler use One-handed (so unarmed Brawler XP trains
  muscle); Bowman/Crossbowman use Archery; Shieldbearer uses Block; Juggernaut
  uses Heavy armor; Skirmisher/Athlete use Light armor; Blacksmith uses
  Smithing.
- While the STH compatibility hook is active and enabled, STH tree XP replaces
  vanilla skill XP as the training source to avoid double-counting. Turning
  **Train muscle from Skill Tree Hold XP** off on Progression restores vanilla
  skill XP training. If STH is not installed, disabled in its INI, or its
  signature is not recognised, compatibility is skipped and vanilla training
  remains active.
- Added a Skill Tree Hold status row on the Compatibility MCM page and
  diagnostic logs for hook installation, unavailable signatures and first
  training gain per STH tree (`SkillTraining: Skill Tree Hold 'Brawler' ...`).
- Added a safety check when reading STH tree levels; worker-thread XP grants
  are applied on the main thread.

## 1.1.7 — 2026-12-24

- Added skill-XP based muscle training and made it the default method. A hook on
  `PlayerCharacter::UseSkill` converts each skill XP gain into the equivalent
  fraction of a skill level-up and awards training points continuously, so
  training continues even after a skill reaches level 100.
- Added the **Train muscle from skill XP** toggle on Progression
  (`Exercise.bSkillXpTraining` / MCM `bSkillXpTraining:Exercise`, default on).
  Turning it off restores the previous behaviour where training is granted only
  on skill increases.
- Existing exercise weights apply to both modes; the per-skill training cap and
  daily training cap remain unchanged.

## 1.1.6 — 2026-12-24

- Changed the default `food.defaultPoints` for unrecognised or unlisted foods
  from `0` to `10` points (the minor Last Seed food tier). Unrecognised foods
  now still contribute something to protein/pending muscle and, when eaten
  beyond hunger, to pending fat. The value remains adjustable on the Food page.
- Updated the default settings, MCM default and config validation accordingly.

## 1.1.5 — 2026-12-24

- Fixed Last Seed food tier matching when the runtime formlist is partially
  populated but the food is present in the matching `...BASE` formlist (for
  example `FoodBeefStew` / `000F4314` in `_Seed_Food_RestoreHungerMassiveBASE`).
  The base list is now also checked when the runtime list does not contain the
  food.
- Added diagnostic logging when a food is recognised but matches no Last Seed
  tier, listing each tier formlist's runtime/base state (`has`, `other`,
  `empty`, `missing`).

## 1.1.4 — 2026-12-24

- Food intake is now logged at info level for diagnostics. Each consumed food
  logs its EditorID and FormID, Last Seed/SunHelm points, excess points above
  current hunger, current hunger, whether the player is hungry, and the
  resulting pending fat. Foods that are recognised but give 0 points are also
  logged so unrecognised or ignored foods can be distinguished from a failed
  food event.
- No gameplay behaviour changed; the logging is intended to diagnose reports
  where eating food does not appear to raise pending fat.

## 1.1.3 — 2026-12-24

- Fixed dependency status detection for ESL-flagged (light) plugins. The game
  stores light plugins in a separate loaded-mod list, so plugins such as
  `SkyUI_SE.esp`, `OBody.esp` and ESL builds of `LastSeed.esp` could be
  reported as missing even when they were loaded. Plugin checks now search both
  regular and light plugin lists for the MCM dependency status rows, food
  provider selection, Pumping Iron handling and food tier resolution.
- Made survival provider and food detection recover if the initial startup
  check runs before the plugin list is ready. Failed plugin/form lookups are
  no longer cached permanently, provider detection is retried on game load and
  when opening the MCM, and repeated identical provider log messages are
  suppressed.
- Corrected the documented console command syntax. RaceMenu runs registered
  plugin commands through its `skee` console command, so use
  `skee dfm_reload`, `skee dfm_status`, `skee dfm_apply`, etc., or run
  `skee help` to list them. Earlier docs incorrectly showed bare command names.

## 1.1.2 — 2026-12-23

- Added **dependency status alerts** to the MCM. The start page now shows an
  overall dependency summary (`OK` or `WARNING` with the missing items), and
  the **Compatibility** page has a detailed **Dependency status** section for:
  - Dynamic Physique DLL
  - RaceMenu BodyMorph and extended FaceMorph interfaces
  - Last Seed and SunHelm (loaded and hunger active/inactive)
  - Active food provider
  - MCM UI (UIHOLD or SkyUI + MCM Helper)
  - Magelight UI for the optional HUD widgets
  - OBody NG and Pumping Iron (optional)
- If the DLL is not loaded, the MCM defaults show a warning instead of a
  silent empty or stale dependency section.
- Added validation for the dependency status controls and their settings
  defaults.

## 1.1.1 — 2026-12-23

- **Automatic survival provider detection in game.** The FOMOD no longer asks
  whether you use Last Seed or SunHelm and no longer ships separate variants.
  A single `config.json`, MCM config and `settings.ini` are installed. At data
  load the DLL checks for `LastSeed.esp` and `SunHelmSurvival.esp` and selects
  the matching food tiers, hunger scale and fat-loss threshold automatically.
  The log reports `Config: detected survival provider=...`.
- Existing 1.1.0 configs with `"provider": "lastseed"` or `"sunhelm"` and
  top-level `tiers` still work. Existing `MCM/Settings/DynamicPhysique.ini`
  values are preserved; the old `fFatLossMinHunger` key is still read when the
  new provider-specific keys are absent.
- Fixed the Last Seed MCM config showing `SunHelm` as the default Stats
  provider. The Stats provider now starts as `Auto` and updates to
  `Last Seed` or `SunHelm` from the detected provider.
- The Food MCM page now shows provider-neutral default food points, separate
  Last Seed and SunHelm fat-loss thresholds, and the SunHelm tier sliders
  (used when SunHelm is loaded).
- Added `scripts/validate-configs.py` to verify the unified config, profiles,
  MCM pages and settings before packaging.
- Verified game-version compatibility with successful multi-runtime, SE-only,
  AE-only and VR-only builds. Documented that the ESL-flagged ESP loads as a
  normal plugin in vanilla VR (or as light with Skyrim VR ESL Support) and that
  missing RaceMenu `FaceMorph` support skips extended face morphs gracefully.

## 1.1.0 — 2026-12-23

- Added fixed random fat and muscle rolls for all humanoid NPCs. The initial
  roll scans humanoid NPC bases in small chunks, saves one compact table
  (`base FormID -> fat, muscle`) in the SKSE co-save (record version 3), and
  applies the values with the same `DFM_Fat` / `DFM_Muscle` body layer as the
  player. NPCs do not use food, training, decay, pending progress or HUD
  widgets; their rolled values never change during the playthrough. Creatures,
  children and the player are excluded. NPC faces are not changed.
- Added MCM controls on the **Progression** page: **Enable NPC rolls and
  morphs** disables new NPC rolls and removes body morphs from loaded NPCs
  (saved rolls are kept for re-enabling), and **Reroll all NPCs** assigns fresh
  random values and reapplies them. Includes the small `DPH_MCM`/`DPH_Native`
  Papyrus scripts and native `DPH_Native.RerollNpcs` hook, packaged under
  `Scripts/`.
- Added `npc` JSON settings (`enabled`, `fatMin`, `fatMax`, `muscleMin`,
  `muscleMax`; defaults `0.0`–`0.5` for fat and muscle) to both SunHelm and
  Last Seed configs and to `config.schema.json`, plus the MCM setting
  `bEnableNpcRolls` in `[NPC]`.
- Added `dfm_npc` console command to inspect the selected NPC's base FormID,
  humanoid status, saved roll and applied status. `dfm_status` now reports NPC
  roll and applied counts; `dfm_clear` clears loaded NPC morphs too.

## 1.0.0 — 2026-12-23

First public release of Dynamic Physique.

- Fixed UIHOLD MCM pages and display formatting: renamed the **Face** and
  **HUD** pages to **Face Morphs** and **HUD Widgets** (UIHOLD 0.1.184 showed
  those two page names blank), added a populated Start Page summary, and added
  UIHOLD/MCM Helper `formatString` values (`{N}` decimals) so small slider
  defaults display correctly instead of rounding to `0`.
- Moved the default HUD widget position to the bottom right (same X, Y 675 on
  Magelight's 720-high grid); widgets remain enabled by default and can be
  disabled on the **HUD Widgets** page.
- MCM reviewed and expanded to seven pages. Added **Stats** page showing
  current fat/muscle percentages and stages, fat digesting, muscle waiting for
  sleep, training points today, hunger, Weight and survival provider; added
  **HUD** page with widget enable/disable, per-icon toggles, percentage label
  mode, position and scale.
- Added optional **HUD widgets** on Magelight UI (same click-through HUD view
  approach as OMilkEconomy's widgets), packaged at
  `Magelight/DynamicPhysique/views/hud/index.html`. Two SVG widgets show fat
  and muscle progress with gradual fills; settings live in the MCM HUD page
  and `config.json` `hud` section.
- **Muscle is now applied when sleeping.** Training skill-ups and food protein
  accumulate as pending muscle; `TESSleepStopEvent` calls `ApplySleep` to apply
  it (with the existing gain curve). Training fat burn remains immediate when
  hungry. `dfm_status` shows pending values and `dfm_sleep` applies a test rest.
- **Food fat is now absorbed progressively.** Excess food fat enters a pending
  absorption pool released linearly over `fatAbsorptionHours` (default 8 h,
  configurable 0–48 h in MCM, 0 = instant) instead of increasing fat all at
  once. Pending progress and absorption time persist in the co-save (record
  version 2; older version 1 saves load with zero pending progress).
- Added MCM settings `fFatAbsorptionHours:State`, `[HUD]` settings
  (`bShowHud`, `bShowFat`, `bShowMuscle`, `iLabelMode`, `iHudX`, `iHudY`,
  `iHudScalePercent`) and `hud` JSON/schema entries; MCM Stats strings update
  via `MCM_ConfigBase.SetModSettingString`/`RefreshMenu`.
- MCM help text reviewed for provider-neutral wording and to explain sleep and
  gradual fat absorption; Last Seed Food page duplicate header cleaned up.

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
