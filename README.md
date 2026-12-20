# Dynamic Physique

A Skyrim SE/AE/VR mod that decouples **fat** and **muscle** from vanilla `Weight` and applies them additively over OBody through RaceMenu body morphs and RaceMenu/ECE/EFM face morphs.

- Player only.
- Single DLL for Skyrim SE 1.5.97, AE 1.6.x/1.7.x and VR (Address Library).
- Minimal ESL-flagged ESP used only for the MCM quest; no custom Papyrus scripts or PEX files.
- No JContainers or PapyrusUtil dependency.
- Persistent state stored in the SKSE co-save.

Preview GIF/MP4 clips (body and face at 0.20 score steps) and the release ZIP are attached to the [GitHub release](https://github.com/bellonchristian-cloud/Dynamic_Physique/releases).

## Requirements

- Skyrim SE 1.5.97, AE 1.6.x/1.7.x or VR.
- SKSE64.
- Address Library for SKSE Plugins (SE/AE) or VR Address Library.
- Microsoft Visual C++ Redistributable 2015-2022 x64 (the DLL uses the dynamic CRT, `/MD`).
- RaceMenu with `bEnableBodyMorph=1` and `iBodyMorphMode=0` (additive mode).
- UIHOLD - Mod settings **or** SkyUI + MCM Helper. The `DFM_MCMQuest` quest registers the menu through both; the menu content comes from `MCM/Config/DynamicPhysique/config.json`.
- A body with BodySlide morphs built (**Build Morphs**):
  - 3BA/CBBE for female characters.
  - HIMBO for male characters.
- OBody NG optional (morphs stack on top of its preset).
- SunHelm (food detection via its keywords and form lists; also the hunger source for fat gain and fat loss gating).
- Pumping Iron optional (skill increases can drive training; its sleep Weight change can be guarded).

## Installation

The release ZIP includes a FOMOD installer for MO2/Vortex. For a manual install, copy the ZIP contents into `Data/`:

```text
DynamicPhysique.esp
SKSE/Plugins/DynamicPhysique.dll
SKSE/Plugins/DynamicPhysique/config.json
MCM/Config/DynamicPhysique/config.json
MCM/Config/DynamicPhysique/settings.ini
```

The lightweight ESL-flagged ESP contains only the MCM quest (`DFM_MCMQuest`, script `MCM_ConfigBase`, `ModName=DynamicPhysique`, 5 pages). There is no BSA and there are no custom PEX files.

The quest is the **single registration path**. UIHOLD supports SkyUI/MCM Helper quests, so both use the same quest; the pages and controls are generated from `MCM/Config/DynamicPhysique/config.json` in both cases.

## How it works

- **Score range**: base is `0` (no morph changes: no `DFM_*` keys or face deltas are written). Scores range from `0` to `1`. Growth limits are `body.maxMorph=1.0`, `body.morphCap=1.25`, `face.maxDelta=0.5`.
- **Food**: detection uses SunHelm keywords (`_SH_*FoodKeyword`) and form lists (`_SHFood*List`, `_SHSoupList`), excluding drinks and ignored items. Fat only increases from points that exceed current SunHelm hunger (`_SHCurrentHungerLevel`): eating only to satisfy hunger does not add fat; overeating (or eating while full) does. The small muscle/protein fraction from food still uses total points. Unclassified food gives nothing by default (`defaultPoints=0`). There is no Survival Mode integration.
- **Training**: listens to `SkillIncrease` for `OneHanded`, `TwoHanded`, `Block`, `HeavyArmor`, `LightArmor`, `Smithing` and `Archery`. It raises muscle and burns fat (only while the character is hungry or worse).
- **Fat loss**: both daily decay and training fat burn only reduce fat while SunHelm reports hunger at or above `food.fatLossMinHunger` (`_SHCurrentHungerLevel >= 140` by default, the “Hungry” stage). While fed or satiated, fat does not decrease.
- **Inactivity**: muscle decays after several days without training. Fat decays over time only while hungry or worse; without overeating there is no new fat gain. If SunHelm is not active, the classic fallback applies (all points count as excess and fat loss is allowed).
- **Body**: writes `DFM_Fat` and `DFM_Muscle` through RaceMenu. It never touches the `OBody` key; RaceMenu stacks the keys. Fat primarily drives `Chubby*` sliders (including arms: `ChubbyArms`, plus `ChubbyWaist`, `ChubbyButt`, `ChubbyLegs`, with belly/hip/chest support); muscle drives 3BA `Muscle*` sliders. HIMBO uses `Chubby`, `LegsChubby`, `TorsoBellyChub` and HIMBO muscle sliders.
- **Face**: fat applies deltas to the 18 useful vanilla `TESNPC::FaceData` morphs **and** to RaceMenu/ECE/EFM extended morphs (`RANs_Weight`, `CME_CheeksBlow`, `CME_JawWidth`, `NSK_*`, `EFM_Cheek_*`, `EFM_Jaw_*`, `EFM_Chin_*`, etc.) through RaceMenu's `FaceMorph` interface. Muscle does not change the face. Negative base morph values are preserved. No geometry edits. Face morphs are applied on limits (sleep, wait, closing RaceMenu, or every `timing.faceMinHours`) to avoid flicker.
- **Weight**: the mod does not use or modify vanilla `Weight`. If Pumping Iron changes it on sleep, the pre-sleep value is restored when `compat.restoreWeightAfterSleep` is enabled. Changing Weight in RaceMenu updates the baseline; use `dfm_captureweight` after changing it from the console.

## Configuration

`SKSE/Plugins/DynamicPhysique/config.json`. `config.schema.json` is optional and provides validation/autocomplete in editors.

Main sections:

- `state`: gain, burn and decay rates.
- `food`: keyword/form-list tiers, ignore lists, `fatLossMinHunger` (minimum SunHelm hunger for fat loss; 140 = Hungry) and per-EditorID overrides in points.
- `exercise`: weights per skill.
- `body.female` / `body.male`: fat and muscle sliders; `body.easing` / `easingPower` control the scaling curve (default `easeOut`, power 2.5).
- `face`: vanilla fat morphs (`fat`), extended RaceMenu/ECE/EFM morphs (`extended`) and `maxDelta` (0.5). Muscle only affects the body.
- `timing`: debounce, face threshold and tick interval.
- `compat`: Pumping Iron, RaceMenu and logging options.

Slider or morph names that do not exist on the installed body are ignored without breaking the rest.

## Logs

`Documents/My Games/Skyrim Special Edition/SKSE/Dynamic_Physique.log`.

## MCM

The MCM is in **English** and includes 33 options across 5 pages.

With UIHOLD - Mod settings, open **Journal → System → Mod configuration → Dynamic Physique** (or the Tab menu if configured there). With SkyUI + MCM Helper, open **Mod Configuration → Dynamic Physique**.

Pages:

- **Progression**: fat/muscle gains, training burn, daily training cap, skill weights, body morph scaling, gain curves and decay.
- **Food**: default points and per-tier points (light/medium/heavy/soup), plus minimum hunger for fat loss (`fFatLossMinHunger`, default 140).
- **Face**: maximum delta, update threshold and update interval.
- **Timing**: body debounce and tick interval.
- **Compatibility**: Pumping Iron Weight guard, pause morphs while RaceMenu is open, and missing-face-morph logging.

MCM values are stored in `MCM/Settings/DynamicPhysique.ini` and **take priority** over equivalent keys in `SKSE/Plugins/DynamicPhysique/config.json`. The rest of the JSON (slider maps, keywords, etc.) remains the main source. If a change does not appear to apply, run `dfm_reload` in the console. To return to JSON defaults, delete `MCM/Settings/DynamicPhysique.ini` (or use “reset to default” in the menu).

## Console commands

Require RaceMenu to be loaded:

```text
dfm_status
dfm_setfat 0.5
dfm_setmuscle 0.7
dfm_apply
dfm_clear
dfm_reset
dfm_reload
dfm_weight
dfm_face
dfm_captureweight
```

- `dfm_clear` removes `DFM_Fat`, `DFM_Muscle` and face deltas.
- `dfm_reset` clears morphs and state.
- `dfm_reload` re-reads `config.json` and MCM values.
- `dfm_captureweight` sets the Weight baseline to the current value (useful after changing Weight from the console; RaceMenu already updates it on close).

## Limitations

- The face combines the 19 vanilla `TESNPC::FaceData` morphs (18 useful) with RaceMenu/ECE/EFM extended morphs exposed through skee64's `FaceMorph` interface. Sculpt data and custom geometry are not included.
- Default slider maps target 3BA (female) and HIMBO (male). Names are editable in the JSON for other body variants.
- The MCM relies on UIHOLD/MCM Helper; there is no native custom MCM. Keys not exposed in the menu are edited in the JSON.
- The DLL uses the dynamic CRT and requires the Visual C++ Redistributable.

## Uninstallation

1. In the console, run `dfm_clear`.
2. Save the game.
3. Remove the DLL, `DynamicPhysique.esp` and the `DynamicPhysique` folder.

If the DLL is removed without running `dfm_clear`, `DFM_*` morphs and face deltas may remain in the save.

## License

Dynamic Physique is distributed under **GPL-3.0-or-later**. See `LICENSE` and `NOTICE.md` for third-party notices (CommonLibSSE-NG, nlohmann/json and the RaceMenu interface). Version history is in `CHANGELOG.md`.

## Testing and build

- Pure logic tests: `./scripts/test-linux.sh`.
- Generate the lightweight MCM quest ESP: `python3 scripts/build-esp.py`.
- Validate the ESP: `python3 scripts/validate-esp.py`.
- Build from Linux: `./scripts/build-linux.sh --clean` (see `docs/BUILD.md`).
- Package release ZIP: `./scripts/package.sh 1.0.0`.
- In-game test checklist: `docs/TESTING.md`.

## Status

Version 1.0.0 includes:

- Native SKSE plugin with SE/AE/VR support and logging.
- Config JSON, schema and defaults.
- English MCM (33 options, 5 pages) with a single quest for UIHOLD and SkyUI/MCM Helper, no custom PEX.
- State, scoring and SKSE co-save persistence (including extended face deltas).
- Hook-based tick, food intake, skill-based training and hunger-gated fat loss.
- Additive body morphs through RaceMenu (Chubby/Muscle slider mapping for 3BA and HIMBO).
- Vanilla and extended face morphs with throttling.
- Pumping Iron Weight guard.
- Console debug commands.
