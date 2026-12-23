# Dynamic Physique

**Dynamic Physique** lets your Skyrim character gain and lose fat and muscle separately from the vanilla `Weight` slider. Your body changes smoothly through RaceMenu/OBody body morphs, and your face changes too as your fat level rises — while muscle only affects your body.

The mod works only on the player character and is designed to fit naturally into normal play: eat to survive, overeat to gain fat, train to build muscle, and stay hungry to burn fat. It supports **Last Seed** (recommended for a more realistic range) or **SunHelm**, chosen during installation.

Preview GIFs and the release download are available on the [GitHub releases page](https://github.com/buffgwen725-afk/Dynamic_Physique/releases).

## What it does

- **Fat and muscle are separate.** You can be lean and muscular, chubby and weak, or anything in between.
- **Food matters.** Fat only increases from food eaten **beyond your current hunger**. Eating just enough to satisfy your hunger does not make you fat; overeating or eating while full does.
- **Fat is absorbed gradually.** Excess food fat is not applied all at once: it is digested progressively over game hours (8 hours by default, adjustable with `Fat absorption time`). The Stats page shows the fat still digesting and its remaining time.
- **Bigger meals add more fat.** With Last Seed, the mod automatically uses Last Seed's own hunger restore values (light 10, medium 30, filling 50, hearty 70). With SunHelm, light/medium/heavy/soup foods give 40/75/125/75 points. Unrecognised food gives nothing by default.
- **Fat loss requires hunger.** Daily fat loss and training fat burn only happen while you are hungry or worse. With Last Seed that means the **Hungry** stage or later; with SunHelm it means hunger 140 or higher. While fed or satisfied, your fat will not go down.
- **Muscle is gained while sleeping.** Raising One-Handed, Two-Handed, Block, Heavy Armor, Light Armor, Smithing or Archery builds up training stimulus, and food provides a small protein contribution. The resulting muscle is applied when you sleep (shown on the Stats page as "Muscle waiting for sleep"). If you are hungry, training also burns a little fat immediately.
- **Muscle fades without training.** After a couple of days without training, muscle slowly decreases.
- **Stats page in the MCM.** See your current fat and muscle percentages with descriptive stages, fat still digesting, muscle waiting for sleep, today's training points, hunger, weight and active survival provider.
- **Optional HUD widgets.** Two Magelight HUD icons show fat and muscle progress. They are enabled and configured on the HUD page of the MCM (enable/disable, show each icon, percentage label, position and scale).
- **Body changes match the sliders you expect.** Fat mainly uses the `Chubby*` sliders plus realistic waist, belly, hip, leg, arm and back support (and a softer chest for male dad-bod shapes), and flattens/softens abdominal definition for a more covered look; muscle builds arms, shoulders, traps, back, abs, glutes, thighs and calves. Female fat includes realistic breast/chest changes from the fat preset, while muscle uses muscular chest definition (`MusclePecs`) without fat-chest sliders; growth is balanced for a fit-to-dad-bod range.
- **Your face changes with fat.** More fat means more noticeable changes in cheeks, jaw, chin, lips and other face morphs (using vanilla and RaceMenu/ECE/EFM sliders). Muscle does not change your face.
- **It plays well with OBody.** Your OBody preset stays in place and Dynamic Physique adds its own layer on top. Vanilla `Weight` is not modified.
- **Progress is saved with your game.** Fat, muscle, pending digestion/sleep progress and face changes are stored in your save via the SKSE co-save.

## Requirements

- Skyrim SE 1.5.97, Skyrim AE 1.6.x/1.7.x, or Skyrim VR.
- [SKSE64](https://skse.silverlock.org/) and Address Library for SKSE Plugins (or VR Address Library).
- [RaceMenu](https://www.nexusmods.com/skyrimspecialedition/mods/19281) with body morphs enabled (`bEnableBodyMorph=1`, additive mode `iBodyMorphMode=0`).
- **One supported food/hunger mod** (chosen in the FOMOD installer):
  - **Last Seed** — recommended. Works with Last Seed 5.3 (base) and Last Seed 2026 1.4.x, regular or ESL build.
  - **SunHelm** — the original setup.
- **UIHOLD - Mod settings** or **SkyUI + MCM Helper** to open the in-game settings menu.
- Optional: **Magelight UI** (included with UIHOLD) for the fat and muscle HUD widgets.
- A supported body with morphs built in BodySlide (**Build Morphs**):
  - 3BA/CBBE for female characters.
  - HIMBO for male characters.
- OBody NG is optional; it works alongside Dynamic Physique.
- Pumping Iron is optional; its sleep Weight change can be ignored/restored by Dynamic Physique.
- Microsoft Visual C++ Redistributable 2015–2022 x64.

## Installation

1. Download `DynamicPhysique-1.0.0.zip` from the [release page](https://github.com/buffgwen725-afk/Dynamic_Physique/releases).
2. Install it with your mod manager (MO2, Vortex or Modhold). The FOMOD installer will ask whether you use **Last Seed** or **SunHelm** and install the matching configuration.
3. Make sure `DynamicPhysique.esp` is enabled.
4. Load your save and wait a few seconds for the mod to initialise.

For a manual install, copy `DynamicPhysique.esp`, `SKSE/Plugins/DynamicPhysique.dll`, `SKSE/Plugins/DynamicPhysique/config.schema.json`, the docs and licenses into `Data/`, then copy the contents of `variants/lastseed/` (or `variants/sunhelm/`) into `Data/`. That adds the chosen `SKSE/Plugins/DynamicPhysique/config.json` and the matching `MCM/Config/DynamicPhysique/` files.

## In-game settings (MCM)

Open the settings from **UIHOLD → Mod configuration → Dynamic Physique**, or from **SkyUI → Mod Configuration → Dynamic Physique** if you use SkyUI + MCM Helper. The menu is in English and has seven pages:

- **Progression** — how quickly fat is gained and absorbed, how much muscle training and food add at sleep, training burn, daily training limit, how much each skill contributes, body size limits and decay.
- **Stats** — live progress summary: fat and muscle percentages with stages, fat still digesting, muscle waiting for sleep, training points today, hunger, Weight and active survival provider. Values refresh when the menu opens.
- **Food** — how food affects fat and the hunger needed for fat loss. With SunHelm you can set each food tier; with Last Seed the food restore amounts come directly from Last Seed and the page only shows default food points and the minimum hunger for fat loss (40 = Hungry by default).
- **Face Morphs** — how strongly fat changes your face, how often face updates are applied, and how large a change is needed before updating.
- **HUD Widgets** — enable the Magelight fat and muscle widgets, choose which icons and percentage labels to show, and adjust their position and scale. By default the two widgets sit at the bottom right and are enabled.
- **Timing** — small performance settings for body updates and how often the mod checks for changes.
- **Compatibility** — restore Weight after sleeping with Pumping Iron, pause body/face updates while RaceMenu is open, and enable extra logging for missing face morphs.

Changes are saved in `MCM/Settings/DynamicPhysique.ini` and override the default values. If a setting does not seem to apply immediately, close the menu, wait a moment, or use the console command `dfm_reload`. To return everything to the defaults, delete `MCM/Settings/DynamicPhysique.ini`.

## Tips for playing

- **Want to gain weight?** Eat larger meals while your hunger is already low, or keep eating while full.
- **Want to stay lean?** Eat only until your hunger is satisfied. Fat will not rise from covering hunger alone.
- **Want to lose fat?** With Last Seed, let your hunger reach **Hungry** or worse and then train or let time pass. With SunHelm, reach hunger 140+.
- **Want muscle?** Use combat skills and smithing, then sleep to apply the accumulated muscle; training only burns fat when you are hungry.
- **Want faster or slower fat changes?** Adjust `Fat absorption time` on Progression (0 applies food fat instantly).
- **Want a smaller change?** Lower the gain sliders on the Progression page and the maximum face delta on the Face page.
- **Want a bigger change?** Raise `Max body morph` and `Body morph cap` on Progression, and `Maximum face delta` on Face.
- **Want a different HUD layout?** Use the HUD page to toggle either icon, hide the percentage labels, or change X/Y and scale.

## Saving, loading and removing

- Fat, muscle and face morph values are saved with your character and restored when you load the game.
- If you change your body preset in OBody, Dynamic Physique keeps its own layer on top.
- If you change `Weight` in RaceMenu, that becomes your new baseline. If you change it from the console, run `dfm_captureweight` so the mod remembers the new value.
- **Before uninstalling**, open the console, run `dfm_clear`, and save the game. Then remove the mod. If you remove the DLL without clearing first, leftover body or face morphs may remain in that save.

## Troubleshooting

- **The MCM menu does not appear:** make sure `DynamicPhysique.esp` is enabled and that you have UIHOLD or SkyUI + MCM Helper installed.
- **The HUD widgets do not appear:** make sure Magelight UI is installed, `Enable HUD widgets` is on in the HUD page, `Data/Magelight/DynamicPhysique/views/hud/index.html` is installed, and the game was restarted after installing the mod.
- **The Stats page shows old values:** close and reopen the MCM; stats refresh when the menu opens.
- **Fat is not increasing from food:** check that your chosen survival mod (Last Seed or SunHelm) is active and that you are eating more than your current hunger. Unrecognised foods give 0 points unless you change `Default food points` on the Food page. You can run `dfm_status` in the console to see which provider is active and your current hunger.
- **Fat is not decreasing:** fat loss only works while your hunger is at or above the minimum for fat loss (Last Seed: 40 = Hungry; SunHelm: 140 by default).
- **The face changes too much or too little:** adjust `Maximum face delta` on the Face page.
- **The body does not change:** confirm your body has BodySlide morphs built and RaceMenu body morphs are enabled.
- **The wrong survival mod was selected during installation:** reinstall the ZIP with your mod manager and choose the other option. If their files were overwritten, delete `MCM/Settings/DynamicPhysique.ini` before reinstalling so the new defaults are used.
- **Logs:** if you need to report a problem, the log is at `Documents/My Games/Skyrim Special Edition/SKSE/Dynamic_Physique.log`.

## Compatibility and limitations

- Supports female 3BA/CBBE and male HIMBO body morphs by default. Other body variants can be configured by editing the JSON, though most players will not need to.
- Face changes use face morph sliders (vanilla, RaceMenu, ECE and EFM). Sculpt edits and custom geometry are not changed.
- Last Seed 5.3 and Last Seed 2026 1.4.x (regular and ESL) use the same hunger, food restore values and food lists; Dynamic Physique reads them directly from Last Seed.
- SunHelm is supported as an alternative. Without the chosen survival mod active, food gives no fat unless configured, and fat loss is always allowed.
- Survival Mode food/hunger is not used.
- The mod affects the player only; NPCs are not changed.
- The in-game menu requires UIHOLD or SkyUI + MCM Helper.
- The HUD widgets require Magelight UI (included with UIHOLD); there is no PrismaUI/iWant Widgets HUD backend.

## Credits and license

Dynamic Physique is created by **BuffGwen** and released under the **GNU GPL v3.0 or later**. See `LICENSE` and `NOTICE.md` for license and third-party credits (CommonLibSSE-NG, nlohmann/json and the RaceMenu interface).

Technical build and development notes are in the `docs` folder.
