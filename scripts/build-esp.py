#!/usr/bin/env python3
"""Generates the lightweight (ESL-flagged) ESP for the Dynamic Physique MCM quest.

Does not need xEdit or the Creation Kit. The plugin contains only:
- The DFM_MCMQuest quest (Start Game Enabled, Starts Enabled, Run Once).
- The MCM_ConfigBase script with ModName and the 7 MCM pages.
- The DPH_MCM helper script (MCM action entry point for rerolling NPCs).
- The PlayerAlias alias with SKI_PlayerLoadGameAlias.
- A single master: Skyrim.esm.
"""

from __future__ import annotations

import struct
import sys
from pathlib import Path

MOD_NAME = "DynamicPhysique"
QUEST_EDID = "DFM_MCMQuest"
QUEST_FULL = "Dynamic Physique"
QUEST_FIXED_FORMID = 0x01000800
PAGES = ["Progression", "Stats", "Food", "Face Morphs", "HUD Widgets", "Timing", "Compatibility"]
DNAM = bytes.fromhex("11 01 00 ff 00 00 00 00 00 00 00 00")


def u16(value: int) -> bytes:
    return struct.pack("<H", value)


def u32(value: int) -> bytes:
    return struct.pack("<I", value)


def wstr(value: str) -> bytes:
    encoded = value.encode("latin-1")
    return u16(len(encoded)) + encoded


def zstr(value: str) -> bytes:
    return value.encode("latin-1") + b"\0"


def subrecord(signature: bytes, payload: bytes) -> bytes:
    return signature + u16(len(payload)) + payload


def string_property(name: str, value: str) -> bytes:
    return wstr(name) + bytes([2, 1]) + wstr(value)


def string_array_property(name: str, values: list[str]) -> bytes:
    payload = wstr(name) + bytes([12, 1]) + u32(len(values))
    for value in values:
        payload += wstr(value)
    return payload


def build_vmad() -> bytes:
    properties = string_property("ModName", MOD_NAME)
    properties += string_array_property("Pages", PAGES)

    vmad = u16(5) + u16(2) + u16(2)
    vmad += wstr("MCM_ConfigBase")
    vmad += bytes([1])  # Inherited
    vmad += u16(2)  # ModName, Pages
    vmad += properties
    vmad += wstr("DPH_MCM")
    vmad += bytes([0])
    vmad += u16(0)

    # QUST fragments: unknown=2, no fragments, no file name.
    vmad += bytes([2]) + u16(0) + wstr("")

    # One alias: PlayerAlias (0), script SKI_PlayerLoadGameAlias.
    vmad += u16(1)
    vmad += u16(0) + u16(0) + u32(QUEST_FIXED_FORMID)
    vmad += u16(5) + u16(2) + u16(1)
    vmad += wstr("SKI_PlayerLoadGameAlias")
    vmad += bytes([0]) + u16(0)
    return vmad


def build_quest_record() -> bytes:
    payload = subrecord(b"EDID", zstr(QUEST_EDID))
    payload += subrecord(b"VMAD", build_vmad())
    payload += subrecord(b"FULL", zstr(QUEST_FULL))
    payload += subrecord(b"DNAM", DNAM)
    payload += subrecord(b"NEXT", b"")
    payload += subrecord(b"ANAM", u32(1))
    payload += subrecord(b"ALST", u32(0))
    payload += subrecord(b"ALID", zstr("PlayerAlias"))
    payload += subrecord(b"FNAM", u32(0))
    payload += subrecord(b"ALFR", u32(0x14))  # PlayerRef
    payload += subrecord(b"VTCK", u32(0))
    payload += subrecord(b"ALED", b"")

    header = b"QUST" + u32(len(payload)) + u32(0)
    header += u32(QUEST_FIXED_FORMID) + u32(0) + u16(44) + u16(0)
    return header + payload


def build_tes4() -> bytes:
    hedr = struct.pack("<fII", 1.71, 1, 0x801)
    payload = subrecord(b"HEDR", hedr)
    payload += subrecord(b"CNAM", b"\0")
    payload += subrecord(b"MAST", zstr("Skyrim.esm"))
    payload += subrecord(b"DATA", bytes(8))

    header = b"TES4" + u32(len(payload)) + u32(0x00000200)  # ESL-flagged
    header += u32(0) + u32(0) + u16(44) + u16(0)
    return header + payload


def build_esp() -> bytes:
    quest = build_quest_record()
    group = b"GRUP" + u32(24 + len(quest)) + b"QUST" + bytes(12) + quest
    return build_tes4() + group


def main() -> int:
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("DynamicPhysique.esp")
    data = build_esp()
    path.write_bytes(data)
    print(f"Generated {path} ({len(data)} bytes)")
    print(f"  Quest {QUEST_EDID}: {QUEST_FULL}")
    print(f"  Fixed FormID 0x{QUEST_FIXED_FORMID:08X}, master Skyrim.esm")
    print(f"  ModName={MOD_NAME!r}, Pages={PAGES}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
