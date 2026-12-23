#!/usr/bin/env python3
"""Validates the minimal ESP for the Dynamic Physique MCM quest.

Runs without xEdit or Skyrim. Checks:
- That the only master is Skyrim.esm and that the plugin is a light ESP (ESL).
- That there is a single DFM_MCMQuest quest.
- That the VMAD has the MCM_ConfigBase script with ModName and Pages and the
  DPH_MCM helper script.
- That the PlayerAlias alias uses SKI_PlayerLoadGameAlias and points to PlayerRef.
- That the quest flags are Start Game Enabled, Starts Enabled and Run Once.
"""

from __future__ import annotations

import struct
import sys
from dataclasses import dataclass
from pathlib import Path

PAGES = ["Progression", "Stats", "Food", "Face Morphs", "HUD Widgets", "Timing", "Compatibility"]
QUEST_FIXED_FORMID = 0x01000800
QUEST_EDID = "DFM_MCMQuest"
QUEST_NAME = "Dynamic Physique"
EXPECTED_DNAM = bytes.fromhex("11 01 00 ff 00 00 00 00 00 00 00 00")


class ValidationError(Exception):
    pass


def fail(message: str) -> None:
    raise ValidationError(message)


def need(condition: bool, message: str) -> None:
    if not condition:
        fail(message)


@dataclass
class Reader:
    data: bytes
    pos: int = 0

    def remaining(self) -> int:
        return len(self.data) - self.pos

    def take(self, size: int, what: str) -> bytes:
        need(size >= 0, f"{what}: negative size")
        need(self.pos + size <= len(self.data), f"{what}: truncated data")
        value = self.data[self.pos : self.pos + size]
        self.pos += size
        return value

    def u8(self, what: str) -> int:
        return self.take(1, what)[0]

    def u16(self, what: str) -> int:
        return struct.unpack("<H", self.take(2, what))[0]

    def s16(self, what: str) -> int:
        return struct.unpack("<h", self.take(2, what))[0]

    def u32(self, what: str) -> int:
        return struct.unpack("<I", self.take(4, what))[0]

    def wstr(self, what: str) -> str:
        size = self.u16(f"{what} (length)")
        return self.take(size, what).decode("latin-1")


def decode_lstring(data: bytes, what: str) -> str:
    if data.endswith(b"\0"):
        data = data[:-1]
    try:
        return data.decode("latin-1")
    except UnicodeDecodeError as exc:
        fail(f"{what}: invalid text: {exc}")


def parse_script(reader: Reader, what: str) -> dict:
    name = reader.wstr(f"{what}.ScriptName")
    status = reader.u8(f"{what}.Flags")
    property_count = reader.u16(f"{what}.PropertyCount")
    properties = []
    for index in range(property_count):
        prop_name = reader.wstr(f"{what}.Property[{index}].propertyName")
        prop_type = reader.u8(f"{what}.Property[{index}].Type")
        prop_status = reader.u8(f"{what}.Property[{index}].Flags")
        if prop_type == 1:
            value = reader.take(8, f"{what}.Property[{index}].Object")
        elif prop_type == 2:
            value = reader.wstr(f"{what}.Property[{index}].String")
        elif prop_type == 3:
            value = struct.unpack("<i", reader.take(4, f"{what}.Property[{index}].Int32"))[0]
        elif prop_type == 4:
            value = struct.unpack("<f", reader.take(4, f"{what}.Property[{index}].Float"))[0]
        elif prop_type == 5:
            value = reader.u8(f"{what}.Property[{index}].Bool")
        elif prop_type == 11:
            count = reader.u32(f"{what}.Property[{index}].ArrayCount")
            value = [reader.take(8, f"{what}.Property[{index}].Object[{i}]") for i in range(count)]
        elif prop_type == 12:
            count = reader.u32(f"{what}.Property[{index}].ArrayCount")
            value = [reader.wstr(f"{what}.Property[{index}].String[{i}]") for i in range(count)]
        elif prop_type == 13:
            count = reader.u32(f"{what}.Property[{index}].ArrayCount")
            value = [struct.unpack("<i", reader.take(4, f"{what}.Property[{index}].Int32[{i}]"))[0] for i in range(count)]
        elif prop_type == 14:
            count = reader.u32(f"{what}.Property[{index}].ArrayCount")
            value = [struct.unpack("<f", reader.take(4, f"{what}.Property[{index}].Float[{i}]"))[0] for i in range(count)]
        elif prop_type == 15:
            count = reader.u32(f"{what}.Property[{index}].ArrayCount")
            value = [reader.u8(f"{what}.Property[{index}].Bool[{i}]") for i in range(count)]
        else:
            fail(f"{what}.Property[{index}]: unknown property type {prop_type}")
        properties.append(
            {"name": prop_name, "type": prop_type, "status": prop_status, "value": value}
        )
    return {"name": name, "status": status, "properties": properties}


def parse_vmad(data: bytes) -> dict:
    reader = Reader(data)
    version = reader.u16("VMAD.Version")
    object_format = reader.u16("VMAD.ObjectFormat")
    script_count = reader.u16("VMAD.ScriptCount")
    scripts = [parse_script(reader, f"VMAD.Script[{i}]") for i in range(script_count)]

    fragment_unknown = reader.u8("VMAD.Fragments.Unknown")
    fragment_count = reader.u16("VMAD.Fragments.FragmentCount")
    file_name = reader.wstr("VMAD.Fragments.FileName")
    fragments = []
    for index in range(fragment_count):
        fragments.append(
            {
                "index": reader.u16(f"VMAD.Fragments[{index}].Index"),
                "unknown": reader.s16(f"VMAD.Fragments[{index}].Unknown"),
                "log_entry": reader.u32(f"VMAD.Fragments[{index}].LogEntry"),
                "unknown2": reader.u8(f"VMAD.Fragments[{index}].Unknown2"),
                "script_name": reader.wstr(f"VMAD.Fragments[{index}].ScriptName"),
                "fragment_name": reader.wstr(f"VMAD.Fragments[{index}].FragmentName"),
            }
        )

    alias_count = reader.u16("VMAD.AliasCount")
    aliases = []
    for index in range(alias_count):
        unused = reader.u16(f"VMAD.Alias[{index}].Unused")
        alias_id = reader.s16(f"VMAD.Alias[{index}].Alias")
        form_id = reader.u32(f"VMAD.Alias[{index}].FormID")
        alias_version = reader.u16(f"VMAD.Alias[{index}].Version")
        alias_object_format = reader.u16(f"VMAD.Alias[{index}].ObjectFormat")
        alias_script_count = reader.u16(f"VMAD.Alias[{index}].ScriptCount")
        alias_scripts = [
            parse_script(reader, f"VMAD.Alias[{index}].Script[{j}]")
            for j in range(alias_script_count)
        ]
        aliases.append(
            {
                "unused": unused,
                "alias_id": alias_id,
                "form_id": form_id,
                "version": alias_version,
                "object_format": alias_object_format,
                "scripts": alias_scripts,
            }
        )

    need(reader.remaining() == 0, f"VMAD: {reader.remaining()} bytes left unread")
    return {
        "version": version,
        "object_format": object_format,
        "scripts": scripts,
        "fragment_unknown": fragment_unknown,
        "fragment_count": fragment_count,
        "file_name": file_name,
        "fragments": fragments,
        "aliases": aliases,
    }


def parse_subrecords(record_data: bytes) -> list[tuple[bytes, bytes]]:
    reader = Reader(record_data)
    subrecords = []
    while reader.remaining() > 0:
        signature = reader.take(4, "Subrecord.Signature")
        size = reader.u16(f"Subrecord {signature!r} (size)")
        payload = reader.take(size, f"Subrecord {signature!r}")
        subrecords.append((signature, payload))
    return subrecords


def find_qust_record(data: bytes) -> tuple[int, bytes, list[tuple[bytes, bytes]]]:
    need(len(data) >= 24, "ESP too short")
    need(data[:4] == b"TES4", "File does not start with TES4")
    tes4_size = struct.unpack_from("<I", data, 4)[0]
    tes4_end = 24 + tes4_size
    need(tes4_end <= len(data), "TES4 truncated")

    # TES4 subrecords
    header_reader = Reader(data[24:tes4_end])
    masters = []
    hedr = None
    while header_reader.remaining() > 0:
        signature = header_reader.take(4, "TES4.Signature")
        size = header_reader.u16(f"TES4 {signature!r} (size)")
        payload = header_reader.take(size, f"TES4 {signature!r}")
        if signature == b"MAST":
            masters.append(decode_lstring(payload, "TES4.MAST"))
        elif signature == b"HEDR":
            need(len(payload) == 12, "HEDR must be 12 bytes")
            hedr = struct.unpack("<fII", payload)

    flags = struct.unpack_from("<I", data, 8)[0]
    need(flags & 0x00000001 == 0, "ESP is flagged as ESM")
    need(flags & 0x00000080 == 0, "ESP is flagged as localized")
    need(flags & 0x00000200 != 0, "ESP must be flagged as ESL")
    need(masters == ["Skyrim.esm"], f"Unexpected masters: {masters}")
    need(hedr is not None, "Missing HEDR")
    version, record_count, next_object_id = hedr
    need(abs(version - 1.71) < 0.0001, f"Unexpected HEDR.Version: {version}")
    need(record_count == 1, f"Unexpected HEDR.NumRecords: {record_count}")
    need(next_object_id == 0x801, f"Unexpected HEDR.NextObjectID: 0x{next_object_id:08X}")

    offset = tes4_end
    quests = []
    while offset < len(data):
        need(offset + 24 <= len(data), "Truncated group/record header")
        signature = data[offset : offset + 4]
        if signature == b"GRUP":
            group_size = struct.unpack_from("<I", data, offset + 4)[0]
            need(group_size >= 24, "Group with invalid size")
            need(offset + group_size <= len(data), "Truncated group")
            label = data[offset + 8 : offset + 12]
            if label == b"QUST":
                inner = offset + 24
                while inner < offset + group_size:
                    need(inner + 24 <= len(data), "Truncated QUST record")
                    record_signature = data[inner : inner + 4]
                    record_size = struct.unpack_from("<I", data, inner + 4)[0]
                    record_end = inner + 24 + record_size
                    need(record_end <= len(data), "Truncated QUST data")
                    if record_signature == b"QUST":
                        record_formid = struct.unpack_from("<I", data, inner + 12)[0]
                        record_data = data[inner + 24 : record_end]
                        quests.append((record_formid, record_data, parse_subrecords(record_data)))
                    inner = record_end
            offset += group_size
        else:
            record_size = struct.unpack_from("<I", data, offset + 4)[0]
            offset += 24 + record_size

    need(len(quests) == 1, f"Expected 1 QUST but found {len(quests)}")
    return quests[0]


def validate(path: Path) -> None:
    data = path.read_bytes()
    form_id, record_data, subrecords = find_qust_record(data)
    need(form_id == QUEST_FIXED_FORMID, f"Unexpected quest FormID: 0x{form_id:08X}")

    by_signature = {}
    for signature, payload in subrecords:
        by_signature.setdefault(signature, []).append(payload)

    for required in (b"EDID", b"FULL", b"VMAD", b"DNAM", b"ANAM", b"ALST", b"ALID", b"FNAM", b"ALFR", b"VTCK", b"ALED"):
        need(required in by_signature, f"Missing subrecord {required!r}")

    edid = decode_lstring(by_signature[b"EDID"][0], "EDID")
    full = decode_lstring(by_signature[b"FULL"][0], "FULL")
    need(edid == QUEST_EDID, f"Unexpected EDID: {edid!r}")
    need(full == QUEST_NAME, f"Unexpected FULL: {full!r}")
    need(by_signature[b"DNAM"][0] == EXPECTED_DNAM, f"Unexpected DNAM: {by_signature[b'DNAM'][0].hex(' ')}")
    need(struct.unpack("<I", by_signature[b"ANAM"][0])[0] == 1, "ANAM must be 1")

    alst = struct.unpack("<I", by_signature[b"ALST"][0])[0]
    alid = decode_lstring(by_signature[b"ALID"][0], "ALID")
    fnam = struct.unpack("<I", by_signature[b"FNAM"][0])[0]
    alfr = struct.unpack("<I", by_signature[b"ALFR"][0])[0]
    vtck = struct.unpack("<I", by_signature[b"VTCK"][0])[0]
    need(alst == 0, f"Unexpected ALST: {alst}")
    need(alid == "PlayerAlias", f"Unexpected ALID: {alid!r}")
    need(fnam == 0, f"Unexpected FNAM: {fnam}")
    need(alfr == 0x14, f"ALFR must be PlayerRef (0x14), is 0x{alfr:08X}")
    need(vtck == 0, f"Unexpected VTCK: {vtck}")
    need(by_signature[b"ALED"][0] == b"", "ALED must be empty")

    vmad = parse_vmad(by_signature[b"VMAD"][0])
    need(vmad["version"] == 5, f"Unexpected VMAD.Version: {vmad['version']}")
    need(vmad["object_format"] == 2, f"Unexpected VMAD.ObjectFormat: {vmad['object_format']}")
    need(len(vmad["scripts"]) == 2, f"VMAD: expected 2 scripts but found {len(vmad['scripts'])}")

    script = vmad["scripts"][0]
    need(script["name"] == "MCM_ConfigBase", f"Unexpected script: {script['name']!r}")
    need(script["status"] == 1, f"Unexpected script flags: {script['status']}")
    props = {prop["name"]: prop for prop in script["properties"]}
    need(set(props) == {"ModName", "Pages"}, f"Unexpected properties: {sorted(props)}")
    need(props["ModName"]["type"] == 2, "ModName must be String")
    need(props["ModName"]["status"] == 1, "ModName must be Edited")
    need(props["ModName"]["value"] == "DynamicPhysique", f"Unexpected ModName: {props['ModName']['value']!r}")
    need(props["Pages"]["type"] == 12, "Pages must be Array of String")
    need(props["Pages"]["status"] == 1, "Pages must be Edited")
    need(props["Pages"]["value"] == PAGES, f"Unexpected Pages: {props['Pages']['value']}")

    helper = vmad["scripts"][1]
    need(helper["name"] == "DPH_MCM", f"Unexpected helper script: {helper['name']!r}")
    need(helper["status"] == 0, f"Unexpected helper script flags: {helper['status']}")
    need(helper["properties"] == [], "Helper script must have no properties")

    need(vmad["fragment_unknown"] == 2, f"Unexpected Fragments.Unknown: {vmad['fragment_unknown']}")
    need(vmad["fragment_count"] == 0, f"Unexpected Fragments.FragmentCount: {vmad['fragment_count']}")
    need(vmad["file_name"] == "", f"Unexpected Fragments.FileName: {vmad['file_name']!r}")
    need(len(vmad["aliases"]) == 1, f"VMAD: expected 1 alias but found {len(vmad['aliases'])}")

    alias = vmad["aliases"][0]
    need(alias["unused"] == 0, f"Unexpected Alias.Unused: {alias['unused']}")
    need(alias["alias_id"] == 0, f"Unexpected Alias.Alias: {alias['alias_id']}")
    need(alias["form_id"] == QUEST_FIXED_FORMID, f"Unexpected Alias.FormID: 0x{alias['form_id']:08X}")
    need(alias["version"] == 5, f"Unexpected Alias.Version: {alias['version']}")
    need(alias["object_format"] == 2, f"Unexpected Alias.ObjectFormat: {alias['object_format']}")
    need(len(alias["scripts"]) == 1, f"Alias: expected 1 script but found {len(alias['scripts'])}")
    alias_script = alias["scripts"][0]
    need(alias_script["name"] == "SKI_PlayerLoadGameAlias", f"Unexpected alias script: {alias_script['name']!r}")
    need(alias_script["status"] == 0, f"Unexpected alias script flags: {alias_script['status']}")
    need(alias_script["properties"] == [], "Alias must have no properties")

    print(f"OK: {path}")
    print(f"  Fixed FormID: 0x{QUEST_FIXED_FORMID:08X}")
    print(f"  Masters: Skyrim.esm")
    print(f"  Quest: {edid} ({full})")
    print(f"  VMAD: {script['name']} ModName={props['ModName']['value']!r} Pages={PAGES}; helper={helper['name']}")
    print(f"  Alias: {alid} -> PlayerRef, script {alias_script['name']}")


def main() -> int:
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("DynamicPhysique.esp")
    try:
        validate(path)
    except (OSError, ValidationError, struct.error) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
