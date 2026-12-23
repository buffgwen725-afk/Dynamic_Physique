# Dynamic Physique — License notice

Copyright (C) 2026 BuffGwen

Dynamic Physique is licensed under the **GNU General Public License v3.0 or later**
(`GPL-3.0-or-later`). The full license text is in `LICENSE`.

This project statically links **CommonLibSSE-NG**, which is licensed under
GPL-3.0-or-later with the CommonLibSSE-NG Modding Exception and GPL-3.0 Linking
Exception (with Corresponding Source). See `licenses/CommonLibSSE-NG-COPYING.txt` and `licenses/CommonLibSSE-NG-EXCEPTIONS.md`.

## Third-party components

- **CommonLibSSE-NG** — GPL-3.0-or-later WITH Modding Exception AND GPL-3.0
  Linking Exception (with Corresponding Source). Copyright (c) 2018
  Ryan-rsm-McKenzie and contributors. Source:
  https://github.com/alandtse/CommonLibSSE-NG
- **nlohmann/json** v3.12.0 — MIT License. Copyright (c) 2013-2025 Niels Lohmann.
  Source: https://github.com/nlohmann/json
- **Magelight UI public API header** (`src/third_party/MagelightUI_API.h`) —
  copied from Severause/MagelightUI via OMilkEconomy's API header; MIT License.
  Used only for the optional click-through HUD view; resolved at runtime via
  `GetModuleHandleW`/`GetProcAddress` with no link dependency. Magelight UI is
  by Severause and contributors.
- **RaceMenu plugin interface header** (`src/racemenu/IPluginInterface.h`) —
  copied from the RaceMenu modder resource for `IBodyMorphInterface` /
  `IActorUpdateManager` interoperability. RaceMenu is by Expired6978 and
  contributors; see `src/racemenu/README.md` for the reference version.
- Build-only libraries referenced by the ClibDT scaffold: **ClibUtil** (MIT,
  Copyright (c) 2022-2024 powerof3) and **xbyak** (BSD-3-Clause, Copyright (c)
  2007 MITSUNARI Shigeo). They are not part of the mod's runtime payload.

Runtime dependencies that are not bundled: SKSE64, Address Library for SKSE
Plugins / VR Address Library, RaceMenu, OBody NG, SunHelm or Last Seed, Pumping
Iron, UIHOLD or SkyUI + MCM Helper, optional Magelight UI for HUD widgets, and
any body meshes/body slide morphs. They remain under
the terms of their respective authors.
