# Dynamic Physique

**Dynamic Physique** lets your Skyrim character gain and lose fat and muscle separately from the vanilla `Weight` slider. Your body changes smoothly through RaceMenu/OBody body morphs, and your face changes too as your fat level rises — while muscle only affects your body.

The mod works only on the player character and is designed to fit naturally into normal play: eat to survive, overeat to gain fat, train to build muscle, and stay hungry to burn fat.

Preview GIFs and the release download are available on the [GitHub releases page](https://github.com/buffgwen725-afk/Dynamic_Physique/releases).

## What it does

- **Fat and muscle are separate.** You can be lean and muscular, chubby and weak, or anything in between.
- **Food matters.** Fat only increases from food eaten **beyond your current SunHelm hunger**. Eating just enough to satisfy your hunger does not make you fat; overeating or eating while full does.
- **Bigger meals add more fat.** Light meals (40 points), medium meals/soups (75 points) and heavy meals (125 points) give different amounts. Unrecognised food gives nothing by default.
- **Fat loss requires hunger.** Daily fat loss and training fat burn only happen when SunHelm shows you are **Hungry, Ravenous or Starving** (hunger 140 or higher). While fed or satisfied, your fat will not go down.
- **Training builds muscle.** Raising One-Handed, Two-Handed, Block, Heavy Armor, Light Armor, Smithing or Archery increases muscle. If you are hungry, training also burns a little fat.
- **Muscle fades without training.** After a couple of days without training, muscle slowly decreases.
- **Body changes match the sliders you expect.** Fat mainly uses the `Chubby*` sliders (including arms, legs, waist, butt and belly support); muscle uses the `Muscle*` sliders on 3BA and HIMBO.
- **Your face changes with fat.** More fat means more noticeable changes in cheeks, jaw, chin, lips and other face morphs (using vanilla and RaceMenu/ECE/EFM sliders). Muscle does not change your face.
- **It plays well with OBody.** Your OBody preset stays in place and Dynamic Physique adds its own layer on top. Vanilla `Weight` is not modified.
- **Progress is saved with your game.** Fat, muscle and face changes are stored in your save via the SKSE co-save.

## Requirements

- Skyrim SE 1.5.97, Skyrim AE 1.6.x/1.7.x, or Skyrim VR.
- [SKSE64](https://skse.silverlock.org/) and Address Library for SKSE Plugins (or VR Address Library).
- [RaceMenu](https://www.nexusmods.com/skyrimspecialedition/mods/19281) with body morphs enabled (`bEnableBodyMorph=1`, additive mode `iBodyMorphMode=0`).
- **SunHelm** — used for food detection and hunger. The food and fat-loss logic is built around SunHelm.
- **UIHOLD - Mod settings** or **SkyUI + MCM Helper** to open the in-game settings menu.
- A supported body with morphs built in BodySlide (**Build Morphs**):
  - 3BA/CBBE for female characters.
  - HIMBO for male characters.
- OBody NG is optional; it works alongside Dynamic Physique.
- Pumping Iron is optional; its sleep Weight change can be ignored/restored by Dynamic Physique.
- Microsoft Visual C++ Redistributable 2015–2022 x64.

## Installation

1. Download `DynamicPhysique-1.0.0.zip` from the [release page](https://github.com/buffgwen725-afk/Dynamic_Physique/releases).
2. Install it with your mod manager (MO2, Vortex or Modhold). The FOMOD installer will guide you.
3. Make sure `DynamicPhysique.esp` is enabled.
4. Load your save and wait a few seconds for the mod to initialise.

For a manual install, copy the contents of the ZIP into your `Data` folder (`DynamicPhysique.esp`, `SKSE/Plugins/DynamicPhysique*` and `MCM/Config/DynamicPhysique/*`).

## In-game settings (MCM)

Open the settings from **UIHOLD → Mod configuration → Dynamic Physique**, or from **SkyUI → Mod Configuration → Dynamic Physique** if you use SkyUI + MCM Helper. The menu is in English and has five pages:

- **Progression** — how quickly fat and muscle change, training burn, daily training limit, how much each skill contributes, body size limits and decay.
- **Food** — how many points light, medium, heavy and soup foods give, what unrecognised food gives, and the minimum hunger needed for fat loss.
- **Face** — how strongly fat changes your face, how often face updates are applied, and how large a change is needed before updating.
- **Timing** — small performance settings for body updates and how often the mod checks for changes.
- **Compatibility** — restore Weight after sleeping with Pumping Iron, pause body/face updates while RaceMenu is open, and enable extra logging for missing face morphs.

Changes are saved in `MCM/Settings/DynamicPhysique.ini` and override the default values. If a setting does not seem to apply immediately, close the menu, wait a moment, or use the console command `dfm_reload`. To return everything to the defaults, delete `MCM/Settings/DynamicPhysique.ini`.

## Tips for playing

- **Want to gain weight?** Eat heavy meals while your SunHelm hunger is already low, or keep eating while full.
- **Want to stay lean?** Eat only until your hunger is satisfied. Fat will not rise from covering hunger alone.
- **Want to lose fat?** Let your SunHelm hunger reach the Hungry stage (140+) and then train or simply let time pass.
- **Want muscle?** Use combat skills and smithing; training only burns fat when you are hungry.
- **Want a smaller change?** Lower the gain sliders on the Progression page and the maximum face delta on the Face page.
- **Want a bigger change?** Raise `Max body morph` and `Body morph cap` on Progression, and `Maximum face delta` on Face.

## Saving, loading and removing

- Fat, muscle and face morph values are saved with your character and restored when you load the game.
- If you change your body preset in OBody, Dynamic Physique keeps its own layer on top.
- If you change `Weight` in RaceMenu, that becomes your new baseline. If you change it from the console, run `dfm_captureweight` so the mod remembers the new value.
- **Before uninstalling**, open the console, run `dfm_clear`, and save the game. Then remove the mod. If you remove the DLL without clearing first, leftover body or face morphs may remain in that save.

## Troubleshooting

- **The MCM menu does not appear:** make sure `DynamicPhysique.esp` is enabled and that you have UIHOLD or SkyUI + MCM Helper installed.
- **Fat is not increasing from food:** check that SunHelm is active and that you are eating more than your current hunger. Unrecognised foods give 0 points unless you change `Default food points` in the Food page.
- **Fat is not decreasing:** fat loss only works while SunHelm hunger is at or above the minimum hunger setting (140 by default).
- **The face changes too much or too little:** adjust `Maximum face delta` on the Face page.
- **The body does not change:** confirm your body has BodySlide morphs built and RaceMenu body morphs are enabled.
- **Logs:** if you need to report a problem, the log is at `Documents/My Games/Skyrim Special Edition/SKSE/Dynamic_Physique.log`.

## Compatibility and limitations

- Supports female 3BA/CBBE and male HIMBO body morphs by default. Other body variants can be configured by editing the JSON, though most players will not need to.
- Face changes use face morph sliders (vanilla, RaceMenu, ECE and EFM). Sculpt edits and custom geometry are not changed.
- SunHelm is required for the intended food and hunger behaviour. Without it, food gives no fat unless configured, and fat loss is always allowed.
- Survival Mode food/hunger is not used.
- The mod affects the player only; NPCs are not changed.
- The in-game menu requires UIHOLD or SkyUI + MCM Helper.

## Credits and license

Dynamic Physique is created by **BuffGwen** and released under the **GNU GPL v3.0 or later**. See `LICENSE` and `NOTICE.md` for license and third-party credits (CommonLibSSE-NG, nlohmann/json and the RaceMenu interface).

Technical build and development notes are in the `docs` folder.
