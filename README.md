# Dynamic Physique

Dynamic Physique gives your Skyrim character a body that responds to how they actually live. Food, hunger, training and rest all leave their mark, changing fat and muscle independently of the vanilla `Weight` slider. Body changes are layered over your RaceMenu or OBody preset, while higher fat also softens and fills out your character's face. Muscle only changes the body.

The player character grows and changes gradually through normal gameplay. Humanoid NPCs also receive a one-time random fat and muscle roll that stays fixed for the rest of the playthrough, with the same body morphs applied on top of their preset. NPC faces are not changed. You can be lean and strong, soft and out of shape, or anything in between.

Preview GIFs and the download are on the [GitHub releases page](https://github.com/buffgwen725-afk/Dynamic_Physique/releases).

## What it does

- **Fat and muscle are tracked separately.** Both are scores from 0 to 1, applied as additive body morphs, so you can build muscle while carrying extra fat or lose one without losing the other.
- **Eating beyond hunger adds fat.** Food eaten to satisfy your current hunger keeps you fed; food eaten past that point becomes excess and gradually increases your fat over the next game hours. You can adjust how long that takes on the Progression page (8 hours by default).
- **Bigger meals have more impact.** With Last Seed, Dynamic Physique follows Last Seed's own hunger restore amounts (minor 10, major 30, superior 50, massive 70). With SunHelm, light, medium, heavy and soup foods give 40, 75, 125 and 75 points. Unrecognised food gives 10 points by default (adjustable as `Default food points`).
- **Fat loss needs hunger.** Daily fat loss and the extra burn from training only happen when you are hungry or worse. With Last Seed that starts at the Hungry stage (40); with SunHelm it starts at hunger 140. While well fed or satisfied, your fat will not drop.
- **Training builds muscle while you sleep.** Using One-Handed, Two-Handed, Block, Heavy Armor, Light Armor, Smithing or Archery builds up training stimulus from skill XP by default (and still works at skill level 100). You can switch to granting training only on skill increases from Progression. The actual muscle is applied when you sleep, so the Stats page shows how much is waiting for rest. Training also burns a little fat immediately if you are hungry.
- **Optional Skill Tree Hold compatibility.** If Skill Tree Hold is installed, Dynamic Physique hooks its tree XP and uses the physical trees for training instead of vanilla skill XP to avoid double-counting: Blademaster, Axeman and Crusher use the One-handed and Two-handed weights; Knife Fighter, Dual Wielder and Brawler use One-handed; Bowman and Crossbowman use Archery; Shieldbearer uses Block; Juggernaut uses Heavy armor; Skirmisher and Athlete use Light armor; and Blacksmith uses Smithing. Unarmed Brawler XP therefore trains muscle too. Turn **Train muscle from Skill Tree Hold XP** off on Progression to use vanilla skill XP instead.
- **Muscle fades if you stop using it.** After a couple of days without training, muscle slowly starts to decrease.
- **Your face changes with fat.** Higher fat adds fullness to the cheeks, cheekbones, jaw, chin and lips through vanilla and RaceMenu/ECE/EFM face morphs. Muscle never changes the face. NPCs keep their own faces untouched.
- **Your body matches real slider sets.** Fat uses the `Chubby*` sliders plus waist, belly, hip, leg, arm, back and chest support, and softens abdominal definition for a covered look. Muscle builds arms, shoulders, traps, back, abs, glutes, thighs and calves. Female fat includes realistic breast changes, while female muscle uses `MusclePecs` for definition without adding fat to the chest.
- **Stats show what is happening.** The Stats page in the MCM shows your current fat and muscle percentages and stages, fat still digesting, muscle waiting for sleep, today's training points, hunger, Weight and the active survival provider.
- **Optional HUD widgets.** Two small icons for fat and muscle can sit on your HUD, showing progress with a gradual fill and an optional percentage label. They are enabled by default at the bottom right and can be turned on or off, moved or rescaled from the HUD Widgets page.
- **NPCs get their own fixed rolls.** Every humanoid NPC gets one random fat and muscle value when the playthrough starts or the save is first loaded with this version. The roll is stored once per NPC base and never changes, even if you reload or revisit the NPC. NPCs do not use food, training, decay or pending mechanics; they only keep those two rolled values and the body morphs they drive. You can turn NPC rolls and morphs off or reroll every NPC from the Progression page.
- **Works with OBody.** Your OBody preset stays in place and Dynamic Physique adds its own morph layer on top. Vanilla `Weight` is not touched.
- **Everything is saved with your character.** The player's fat, muscle, pending digestion and sleep progress, and face changes, plus the NPC roll table, are stored in the SKSE co-save.

## Requirements

- Skyrim SE 1.5.97, Skyrim AE 1.6.x/1.7.x, or Skyrim VR.
- [SKSE64](https://skse.silverlock.org/) and Address Library for SKSE Plugins (or VR Address Library).
- [RaceMenu](https://www.nexusmods.com/skyrimspecialedition/mods/19281) with body morphs enabled (`bEnableBodyMorph=1`, additive mode `iBodyMorphMode=0`).
- One supported food and hunger mod, detected automatically in game:
  - **Last Seed** — recommended. Works with Last Seed 5.3 and Last Seed 2026 1.4.x, regular or ESL builds.
  - **SunHelm** — supported alternative.
- **UIHOLD - Mod settings** or **SkyUI + MCM Helper** to open the in-game settings.
- Optional: **Magelight UI** (included with UIHOLD) for the fat and muscle HUD widgets.
- A supported body built with BodySlide **Build Morphs**:
  - 3BA/CBBE for female characters.
  - HIMBO for male characters.
- OBody NG is optional and works alongside Dynamic Physique.
- Pumping Iron is optional; Dynamic Physique can undo its sleep Weight change.
- Skill Tree Hold is optional; when installed, its physical skill tree XP can drive muscle training (see Progression and Compatibility).
- Microsoft Visual C++ Redistributable 2015–2022 x64.

## Installation

1. Download `DynamicPhysique-1.1.8.zip` from the [releases page](https://github.com/buffgwen725-afk/Dynamic_Physique/releases).
2. Install it with your mod manager (MO2, Vortex or Modhold). It installs one shared config that automatically detects whether Last Seed or SunHelm is loaded.
3. Make sure `DynamicPhysique.esp` is enabled and only one supported survival mod is active.
4. Load your save and give the mod a moment to start.

If you prefer to install manually, copy the contents of the ZIP into `Data/` (keeping its `SKSE/`, `Scripts/`, `MCM/` and `Magelight/` folders). The log reports `Config: detected survival provider=...` once the game data has loaded.

## In-game settings

Open the menu from **UIHOLD → Mod configuration → Dynamic Physique**, or from **SkyUI → Mod Configuration → Dynamic Physique** when using SkyUI with MCM Helper. The menu has seven pages:

- **Progression** — NPC roll enable/disable and **Reroll all NPCs** controls, plus fat gain and absorption speed, muscle gain from training and food, training burn, daily training limit, the **Train muscle from skill XP** and **Train muscle from Skill Tree Hold XP** toggles, skill weights, body morph scaling and decay.
- **Stats** — your current progress: fat and muscle stages, fat digesting, muscle waiting for sleep, training points today, hunger, Weight and survival provider. The values refresh when you open the menu.
- **Food** — default food points, separate Last Seed and SunHelm minimum hunger thresholds for fat loss, and the SunHelm tier point sliders. The active survival mod is detected automatically; with Last Seed the restore amounts come directly from Last Seed.
- **Face Morphs** — how strongly fat changes your face, how often updates are applied, and how large a change is needed before updating.
- **HUD Widgets** — enable or disable the Magelight widgets, choose which icons and percentage labels to show, and adjust their position and scale. The widgets start enabled at the bottom right.
- **Timing** — performance settings for body updates and the mod's update interval.
- **Compatibility** — dependency status alerts (DLL, RaceMenu/BodyMorph and FaceMorph, Last Seed/SunHelm, food provider, MCM UI, Magelight UI, OBody NG, Pumping Iron and Skill Tree Hold), plus undo Pumping Iron's Weight change after sleeping, pause morph updates while RaceMenu is open, and enable extra logging for missing face morphs. An overall dependency summary also appears on the start page.

Settings are stored in `MCM/Settings/DynamicPhysique.ini` and override the defaults. If a change does not seem to apply right away, close the menu and wait a moment, or run `skee dfm_reload` in the console. Deleting that file resets everything to the defaults.

RaceMenu registers Dynamic Physique's console commands under its `skee` command: use `skee dfm_status`, `skee dfm_reload`, `skee dfm_apply`, and so on. Run `skee help` in the console to see every registered command and its description.

## Tips for playing

- **Gaining weight:** eat larger meals while your hunger is low, or keep eating while already full.
- **Staying lean:** eat only until your hunger is satisfied. Covering your hunger does not raise fat.
- **Losing fat:** let your hunger reach Hungry (Last Seed) or 140+ (SunHelm), then train or let game time pass.
- **Building muscle:** train with weapons, armor, Block or Smithing, then sleep to apply the gains. Training only burns fat while you are hungry.
- **Changing the pace:** adjust `Fat absorption time` on Progression to make food fat apply faster or slower (0 applies it immediately).
- **Smaller or larger changes:** lower the gain sliders and `Maximum face delta` for a subtler look, or raise `Max body morph`, `Body morph cap` and `Maximum face delta` for a stronger one.
- **Moving the HUD:** on HUD Widgets you can hide either icon, hide the percentages, or change X, Y and scale.
- **Tuning NPC rolls:** edit the `npc` section in `SKSE/Plugins/DynamicPhysique/config.json`. `fatMin`/`fatMax` and `muscleMin`/`muscleMax` default to `0.0`–`0.5`; `enabled` turns NPC rolls off. NPC faces are not changed.

## Saving and removing the mod

- Fat, muscle, pending progress, face changes and the fixed NPC roll table are saved with your character and restored when you load. NPC rolls stay the same for the rest of that playthrough.
- Changing your preset in OBody keeps Dynamic Physique's layer on top.
- If you change `Weight` in RaceMenu, it becomes your new baseline. If you change it in the console, run `skee dfm_captureweight` so the mod remembers the value.
- Before uninstalling, open the console, run `skee dfm_clear` and save the game. Then remove the mod. `skee dfm_clear` clears the player and loaded NPCs. Removing the DLL without clearing first may leave body or face morphs behind in that save.

## Troubleshooting

- **The MCM does not appear:** make sure `DynamicPhysique.esp` is enabled and that UIHOLD or SkyUI + MCM Helper is installed.
- **Checking missing dependencies:** open the **Compatibility** page in the MCM. It shows whether the DLL, RaceMenu BodyMorph/FaceMorph, Last Seed/SunHelm hunger, MCM UI, Magelight UI, OBody NG, Pumping Iron and Skill Tree Hold are detected; the start page shows an overall OK or WARNING summary. If the DLL is not loaded, the defaults show a warning until the SKSE log reports it loaded.
- **Skill Tree Hold training does not seem to trigger:** check that Skill Tree Hold is enabled (`bEnabled=1` in `Data/SKSE/Plugins/Skill Tree Hold.ini`), that **Train muscle from Skill Tree Hold XP** is on, and look for `SkillTraining: SkillTreeHold.dll Engine::Grant hook installed` and the first-use line `SkillTraining: Skill Tree Hold 'Brawler' ...` in `Dynamic_Physique.log`. Magic, stealth, social, exploration, faith and guild STH trees do not add muscle; only the physical trees listed under What it does do. When compatibility is active, Skill Tree Hold XP replaces vanilla skill XP for training.
- **The HUD widgets are missing:** make sure Magelight UI is installed, `Enable HUD widgets` is on in HUD Widgets, `Data/Magelight/DynamicPhysique/views/hud/index.html` is present, and restart the game after installing.
- **Stats look out of date:** close and reopen the MCM; the page refreshes when opened.
- **Food does not raise fat:** check that Last Seed or SunHelm is active and that you are eating beyond your current hunger. Unrecognised food gives 10 points by default, adjustable with `Default food points`. Run `skee dfm_status` in the console to see the active provider and hunger; the log also reports `Config: detected survival provider=...` (Last Seed is preferred if both plugin files are loaded). Each eaten food is logged with its points, excess above current hunger and resulting pending fat.
- **Fat does not go down:** fat loss only happens at or above the minimum hunger for fat loss (Last Seed: 40 = Hungry; SunHelm: 140 by default).
- **Face changes are too strong or too subtle:** adjust `Maximum face delta` on Face Morphs.
- **The body does not change:** check that your body was built with BodySlide morphs and that RaceMenu body morphs are enabled.
- **Reporting a problem:** the log is at `Documents/My Games/Skyrim Special Edition/SKSE/Dynamic_Physique.log`.

## Compatibility and notes

- Supports female 3BA/CBBE and male HIMBO body morphs by default. Other body variants can be edited in the JSON if needed.
- Face changes use face morph sliders from vanilla, RaceMenu, ECE and EFM. Sculpt edits and custom geometry are not changed.
- Last Seed 5.3 and Last Seed 2026 1.4.x (regular and ESL) use the same hunger, food restore values and food lists, which Dynamic Physique reads directly.
- Dependency status checks and food provider detection include ESL-flagged (light) plugins, so `SkyUI_SE.esp`, `OBody.esp`, ESL Last Seed builds and other light plugins are detected correctly.
- SunHelm is supported as an alternative. The provider is detected in game from the loaded `LastSeed.esp` or `SunHelmSurvival.esp` plugin. Without an active survival provider, food does not add fat unless configured, and fat loss is always allowed.
- Skyrim VR requires SKSEVR and VR Address Library. `DynamicPhysique.esp` is ESL-flagged; vanilla Skyrim VR ignores the ESL flag and loads it as a regular plugin, taking one normal plugin slot. Skyrim VR ESL Support makes it load as a light plugin.
- Extended face morphs use RaceMenu's `FaceMorph` interface when it is available; with RaceMenu versions that do not provide it, extended morphs are skipped and vanilla face morphs and body morphs still work.
- Survival Mode's food and hunger are not used.
- Every humanoid NPC base is rolled once per playthrough and stored as a single list in the co-save. Creatures, children and the player are excluded. NPCs only keep their rolled fat and muscle values; they do not have food, training, decay or pending progress. NPC faces are not changed.
- The in-game menu requires UIHOLD or SkyUI + MCM Helper.
- The HUD widgets use Magelight UI (included with UIHOLD); PrismaUI and iWant Widgets are not used.
- Skill Tree Hold compatibility is optional. When `SkillTreeHold.dll` is loaded and enabled, Dynamic Physique hooks its `Engine::Grant` tree XP and maps only physical trees to the existing exercise weights. While active, Skill Tree Hold XP replaces vanilla skill XP for training so the same weapon hit is not counted twice. If Skill Tree Hold is missing, disabled in its INI, or its function signature changes in an update, compatibility is skipped and vanilla skill XP training remains active; the log reports the reason.

## Credits and license

Dynamic Physique is created by **BuffGwen** and released under the **GNU GPL v3.0 or later**. See `LICENSE` and `NOTICE.md` for the license and third-party credits, including CommonLibSSE-NG, nlohmann/json, RaceMenu and Magelight UI.

