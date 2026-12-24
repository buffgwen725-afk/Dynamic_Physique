#!/usr/bin/env python3
"""Validates the single automatic-provider config before packaging.

Checks that the plugin config contains both Last Seed and SunHelm profiles,
that the MCM config agrees with them, that every MCM setting exists in
settings.ini, and that the MCM keeps the seven pages and the reroll action.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PAGES = ["Progression", "Stats", "Food", "Face Morphs", "HUD Widgets", "Timing", "Compatibility"]
ACTION_FORM = "DynamicPhysique.esp|800"

PLUGIN_CONFIG = ROOT / "config/DynamicPhysique/config.json"
SCHEMA_CONFIG = ROOT / "config/DynamicPhysique/config.schema.json"
MCM_CONFIG = ROOT / "config/DynamicPhysique/mcm/config.json"
SETTINGS_INI = ROOT / "config/DynamicPhysique/mcm/settings.ini"

EXPECTED_PROFILES = {
    "lastseed": {
        "fatLossMinHunger": 40.0,
        "tiers": [
            ("minor", 10.0, "_Seed_RestoreHungerMinorAmount", "_Seed_Food_RestoreHungerMinor"),
            ("major", 30.0, "_Seed_RestoreHungerMajorAmount", "_Seed_Food_RestoreHungerMajor"),
            ("superior", 50.0, "_Seed_RestoreHungerSuperiorAmount", "_Seed_Food_RestoreHungerSuperior"),
            ("massive", 70.0, "_Seed_RestoreHungerMassiveAmount", "_Seed_Food_RestoreHungerMassive"),
        ],
    },
    "sunhelm": {
        "fatLossMinHunger": 140.0,
        "tiers": [
            ("light", 40.0, "_SH_LightFoodKeyword", "_SHFoodLightList"),
            ("medium", 75.0, "_SH_MediumFoodKeyword", "_SHFoodMediumList"),
            ("heavy", 125.0, "_SH_HeavyFoodKeyword", "_SHFoodHeavyList"),
            ("soup", 75.0, "_SH_SoupKeyword", "_SHSoupList"),
        ],
    },
}


def need(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def walk_nodes(node):
    if isinstance(node, dict):
        yield node
        for value in node.values():
            yield from walk_nodes(value)
    elif isinstance(node, list):
        for value in node:
            yield from walk_nodes(value)


def parse_ini(path: Path) -> dict[str, dict[str, str]]:
    values: dict[str, dict[str, str]] = {}
    section = None
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith(";"):
            continue
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1]
            values[section] = {}
        elif "=" in line and section is not None:
            key, value = line.split("=", 1)
            values[section][key] = value
    return values


def validate() -> None:
    plugin = json.loads(PLUGIN_CONFIG.read_text(encoding="utf-8"))
    schema = json.loads(SCHEMA_CONFIG.read_text(encoding="utf-8"))
    mcm = json.loads(MCM_CONFIG.read_text(encoding="utf-8"))
    settings = parse_ini(SETTINGS_INI)

    need(plugin.get("schemaVersion") == 1, "plugin: schemaVersion must be 1")
    food = plugin["food"]
    need(food.get("provider") == "auto", "plugin: food.provider must be auto")
    need(food.get("defaultPoints") == 10.0, "plugin: food.defaultPoints must be 10.0")
    need(
        settings.get("Food", {}).get("fDefaultPoints") == "10.0",
        "settings.ini: fDefaultPoints must be 10.0",
    )
    need(
        plugin.get("exercise", {}).get("useSkillXpTraining") is True,
        "plugin: exercise.useSkillXpTraining must default to true",
    )
    need(
        settings.get("Exercise", {}).get("bSkillXpTraining") == "1",
        "settings.ini: bSkillXpTraining must be 1",
    )
    need(
        plugin.get("exercise", {}).get("useSkillTreeHoldTraining") is True,
        "plugin: exercise.useSkillTreeHoldTraining must default to true",
    )
    need(
        settings.get("Exercise", {}).get("bSkillTreeHoldTraining") == "1",
        "settings.ini: bSkillTreeHoldTraining must be 1",
    )
    need(
        schema["properties"]["exercise"]["properties"]
        .get("useSkillTreeHoldTraining", {})
        .get("default")
        is True,
        "schema: exercise.useSkillTreeHoldTraining must default to true",
    )
    profiles = food.get("profiles", {})
    need(set(profiles) == set(EXPECTED_PROFILES), "plugin: profiles must contain lastseed and sunhelm")

    for provider, expected in EXPECTED_PROFILES.items():
        profile = profiles[provider]
        need(
            profile.get("fatLossMinHunger") == expected["fatLossMinHunger"],
            f"plugin: {provider} fatLossMinHunger mismatch",
        )
        tiers = profile.get("tiers", [])
        need(len(tiers) == len(expected["tiers"]), f"plugin: {provider} tier count mismatch")
        for tier, (name, points, field, form_list) in zip(tiers, expected["tiers"]):
            need(tier.get("name") == name, f"plugin: {provider} tier name mismatch")
            need(tier.get("points") == points, f"plugin: {provider}.{name} points mismatch")
            need(tier.get("formLists") == [form_list], f"plugin: {provider}.{name} formLists mismatch")
            if provider == "lastseed":
                need(tier.get("amountGlobal") == field, f"plugin: {provider}.{name} amountGlobal mismatch")
            else:
                need(tier.get("keywords") == [field], f"plugin: {provider}.{name} keywords mismatch")

    schema_food = schema["properties"]["food"]["properties"]
    need("auto" in schema_food["provider"]["enum"], "schema: provider enum must include auto")
    need("profiles" in schema_food, "schema: missing food.profiles")

    need(mcm.get("modName") == "DynamicPhysique", "mcm: modName mismatch")
    need([page["pageDisplayName"] for page in mcm["pages"]] == PAGES, "mcm: page list mismatch")

    nodes = list(walk_nodes(mcm))
    xp_toggle = next((n for n in nodes if n.get("id") == "bSkillXpTraining:Exercise"), None)
    need(xp_toggle is not None, "mcm: missing bSkillXpTraining:Exercise")
    need(
        xp_toggle["valueOptions"]["defaultValue"] is True,
        "mcm: bSkillXpTraining default must be true",
    )
    sth_toggle = next((n for n in nodes if n.get("id") == "bSkillTreeHoldTraining:Exercise"), None)
    need(sth_toggle is not None, "mcm: missing bSkillTreeHoldTraining:Exercise")
    need(
        sth_toggle["valueOptions"]["defaultValue"] is True,
        "mcm: bSkillTreeHoldTraining default must be true",
    )
    default_food_node = next((n for n in nodes if n.get("id") == "fDefaultPoints:Food"), None)
    need(default_food_node is not None, "mcm: missing fDefaultPoints:Food")
    need(
        default_food_node["valueOptions"]["defaultValue"] == 10.0,
        "mcm: fDefaultPoints default must be 10.0",
    )
    provider_node = next((node for node in nodes if node.get("id") == "sStatsProvider:Stats"), None)
    need(provider_node is not None, "mcm: missing sStatsProvider:Stats")
    need(
        provider_node["valueOptions"]["defaultValue"] == "Auto",
        "mcm: sStatsProvider default must be Auto",
    )
    need(
        settings.get("Stats", {}).get("sStatsProvider") == "Auto",
        "settings.ini: sStatsProvider must be Auto",
    )

    for setting_id, expected_default in (
        ("fFatLossMinHungerLastSeed:Food", 40.0),
        ("fFatLossMinHungerSunHelm:Food", 140.0),
    ):
        node = next((n for n in nodes if n.get("id") == setting_id), None)
        need(node is not None, f"mcm: missing {setting_id}")
        need(
            node["valueOptions"]["defaultValue"] == expected_default,
            f"mcm: {setting_id} default mismatch",
        )

    required_dependency_ids = {
        "sDepSummary:Compat",
        "sDepDLL:Compat",
        "sDepRaceMenu:Compat",
        "sDepFaceMorph:Compat",
        "sDepLastSeed:Compat",
        "sDepSunHelm:Compat",
        "sDepProvider:Compat",
        "sDepUI:Compat",
        "sDepMagelight:Compat",
        "sDepOBody:Compat",
        "sDepPumpingIron:Compat",
        "sDepSkillTreeHold:Compat",
    }
    found_ids = {node.get("id") for node in nodes}
    missing_dependency_ids = sorted(required_dependency_ids - found_ids)
    need(not missing_dependency_ids, f"mcm: missing dependency status IDs {missing_dependency_ids}")

    action = next((node["action"] for node in nodes if "action" in node), None)
    need(action is not None, "mcm: missing action")
    need(
        action.get("type") == "CallFunction"
        and action.get("form") == ACTION_FORM
        and action.get("scriptName") == "DPH_MCM"
        and action.get("function") == "RerollNpcs",
        "mcm: reroll action mismatch",
    )

    for node in nodes:
        if "id" in node and ":" in node["id"]:
            key, section = node["id"].split(":", 1)
            need(key in settings.get(section, {}), f"settings.ini: missing {section}.{key}")

    print("OK: automatic Last Seed/SunHelm config and MCM")


def main() -> int:
    try:
        validate()
    except (OSError, KeyError, TypeError, ValueError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
