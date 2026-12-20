#!/usr/bin/env python3
"""Valida el ESP minimo de la quest MCM de Dynamic Physique.

Se ejecuta sin xEdit ni Skyrim. Comprueba:
- Que el unico master sea Skyrim.esm y que el plugin sea un ESP ligero (ESL).
- Que exista una sola quest DFM_MCMQuest.
- Que el VMAD tenga el script MCM_ConfigBase con ModName y Pages.
- Que el alias PlayerAlias use SKI_PlayerLoadGameAlias y apunte a PlayerRef.
- Que los flags de la quest sean Start Game Enabled, Starts Enabled y Run Once.
"""

from __future__ import annotations

import struct
import sys
from dataclasses import dataclass
from pathlib import Path

PAGES = ["Progression", "Food", "Face", "Timing", "Compatibility"]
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
        need(size >= 0, f"{what}: tamano negativo")
        need(self.pos + size <= len(self.data), f"{what}: datos truncados")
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
        size = self.u16(f"{what} (longitud)")
        return self.take(size, what).decode("latin-1")


def decode_lstring(data: bytes, what: str) -> str:
    if data.endswith(b"\0"):
        data = data[:-1]
    try:
        return data.decode("latin-1")
    except UnicodeDecodeError as exc:
        fail(f"{what}: texto no valido: {exc}")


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
            fail(f"{what}.Property[{index}]: tipo de propiedad desconocido {prop_type}")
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

    need(reader.remaining() == 0, f"VMAD: quedan {reader.remaining()} bytes sin leer")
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
        size = reader.u16(f"Subrecord {signature!r} (tamano)")
        payload = reader.take(size, f"Subrecord {signature!r}")
        subrecords.append((signature, payload))
    return subrecords


def find_qust_record(data: bytes) -> tuple[int, bytes, list[tuple[bytes, bytes]]]:
    need(len(data) >= 24, "ESP demasiado corto")
    need(data[:4] == b"TES4", "El archivo no empieza por TES4")
    tes4_size = struct.unpack_from("<I", data, 4)[0]
    tes4_end = 24 + tes4_size
    need(tes4_end <= len(data), "TES4 truncado")

    # TES4 subrecords
    header_reader = Reader(data[24:tes4_end])
    masters = []
    hedr = None
    while header_reader.remaining() > 0:
        signature = header_reader.take(4, "TES4.Signature")
        size = header_reader.u16(f"TES4 {signature!r} (tamano)")
        payload = header_reader.take(size, f"TES4 {signature!r}")
        if signature == b"MAST":
            masters.append(decode_lstring(payload, "TES4.MAST"))
        elif signature == b"HEDR":
            need(len(payload) == 12, "HEDR debe medir 12 bytes")
            hedr = struct.unpack("<fII", payload)

    flags = struct.unpack_from("<I", data, 8)[0]
    need(flags & 0x00000001 == 0, "El ESP esta marcado como ESM")
    need(flags & 0x00000080 == 0, "El ESP esta marcado como localizado")
    need(flags & 0x00000200 != 0, "El ESP debe estar marcado como ESL")
    need(masters == ["Skyrim.esm"], f"Masters inesperados: {masters}")
    need(hedr is not None, "Falta HEDR")
    version, record_count, next_object_id = hedr
    need(abs(version - 1.71) < 0.0001, f"HEDR.Version inesperada: {version}")
    need(record_count == 1, f"HEDR.NumRecords inesperado: {record_count}")
    need(next_object_id == 0x801, f"HEDR.NextObjectID inesperado: 0x{next_object_id:08X}")

    offset = tes4_end
    quests = []
    while offset < len(data):
        need(offset + 24 <= len(data), "Cabecera de grupo/registro truncada")
        signature = data[offset : offset + 4]
        if signature == b"GRUP":
            group_size = struct.unpack_from("<I", data, offset + 4)[0]
            need(group_size >= 24, "Grupo con tamano invalido")
            need(offset + group_size <= len(data), "Grupo truncado")
            label = data[offset + 8 : offset + 12]
            if label == b"QUST":
                inner = offset + 24
                while inner < offset + group_size:
                    need(inner + 24 <= len(data), "Registro QUST truncado")
                    record_signature = data[inner : inner + 4]
                    record_size = struct.unpack_from("<I", data, inner + 4)[0]
                    record_end = inner + 24 + record_size
                    need(record_end <= len(data), "Datos de QUST truncados")
                    if record_signature == b"QUST":
                        record_formid = struct.unpack_from("<I", data, inner + 12)[0]
                        record_data = data[inner + 24 : record_end]
                        quests.append((record_formid, record_data, parse_subrecords(record_data)))
                    inner = record_end
            offset += group_size
        else:
            record_size = struct.unpack_from("<I", data, offset + 4)[0]
            offset += 24 + record_size

    need(len(quests) == 1, f"Se esperaba 1 QUST y hay {len(quests)}")
    return quests[0]


def validate(path: Path) -> None:
    data = path.read_bytes()
    form_id, record_data, subrecords = find_qust_record(data)
    need(form_id == QUEST_FIXED_FORMID, f"FormID de la quest inesperado: 0x{form_id:08X}")

    by_signature = {}
    for signature, payload in subrecords:
        by_signature.setdefault(signature, []).append(payload)

    for required in (b"EDID", b"FULL", b"VMAD", b"DNAM", b"ANAM", b"ALST", b"ALID", b"FNAM", b"ALFR", b"VTCK", b"ALED"):
        need(required in by_signature, f"Falta el subregistro {required!r}")

    edid = decode_lstring(by_signature[b"EDID"][0], "EDID")
    full = decode_lstring(by_signature[b"FULL"][0], "FULL")
    need(edid == QUEST_EDID, f"EDID inesperado: {edid!r}")
    need(full == QUEST_NAME, f"FULL inesperado: {full!r}")
    need(by_signature[b"DNAM"][0] == EXPECTED_DNAM, f"DNAM inesperado: {by_signature[b'DNAM'][0].hex(' ')}")
    need(struct.unpack("<I", by_signature[b"ANAM"][0])[0] == 1, "ANAM debe ser 1")

    alst = struct.unpack("<I", by_signature[b"ALST"][0])[0]
    alid = decode_lstring(by_signature[b"ALID"][0], "ALID")
    fnam = struct.unpack("<I", by_signature[b"FNAM"][0])[0]
    alfr = struct.unpack("<I", by_signature[b"ALFR"][0])[0]
    vtck = struct.unpack("<I", by_signature[b"VTCK"][0])[0]
    need(alst == 0, f"ALST inesperado: {alst}")
    need(alid == "PlayerAlias", f"ALID inesperado: {alid!r}")
    need(fnam == 0, f"FNAM inesperado: {fnam}")
    need(alfr == 0x14, f"ALFR debe ser PlayerRef (0x14), es 0x{alfr:08X}")
    need(vtck == 0, f"VTCK inesperado: {vtck}")
    need(by_signature[b"ALED"][0] == b"", "ALED debe estar vacio")

    vmad = parse_vmad(by_signature[b"VMAD"][0])
    need(vmad["version"] == 5, f"VMAD.Version inesperada: {vmad['version']}")
    need(vmad["object_format"] == 2, f"VMAD.ObjectFormat inesperado: {vmad['object_format']}")
    need(len(vmad["scripts"]) == 1, f"VMAD: se esperaba 1 script y hay {len(vmad['scripts'])}")

    script = vmad["scripts"][0]
    need(script["name"] == "MCM_ConfigBase", f"Script inesperado: {script['name']!r}")
    need(script["status"] == 1, f"Flags del script inesperados: {script['status']}")
    props = {prop["name"]: prop for prop in script["properties"]}
    need(set(props) == {"ModName", "Pages"}, f"Propiedades inesperadas: {sorted(props)}")
    need(props["ModName"]["type"] == 2, "ModName debe ser String")
    need(props["ModName"]["status"] == 1, "ModName debe estar Edited")
    need(props["ModName"]["value"] == "DynamicPhysique", f"ModName inesperado: {props['ModName']['value']!r}")
    need(props["Pages"]["type"] == 12, "Pages debe ser Array of String")
    need(props["Pages"]["status"] == 1, "Pages debe estar Edited")
    need(props["Pages"]["value"] == PAGES, f"Pages inesperado: {props['Pages']['value']}")

    need(vmad["fragment_unknown"] == 2, f"Fragments.Unknown inesperado: {vmad['fragment_unknown']}")
    need(vmad["fragment_count"] == 0, f"Fragments.FragmentCount inesperado: {vmad['fragment_count']}")
    need(vmad["file_name"] == "", f"Fragments.FileName inesperado: {vmad['file_name']!r}")
    need(len(vmad["aliases"]) == 1, f"VMAD: se esperaba 1 alias y hay {len(vmad['aliases'])}")

    alias = vmad["aliases"][0]
    need(alias["unused"] == 0, f"Alias.Unused inesperado: {alias['unused']}")
    need(alias["alias_id"] == 0, f"Alias.Alias inesperado: {alias['alias_id']}")
    need(alias["form_id"] == QUEST_FIXED_FORMID, f"Alias.FormID inesperado: 0x{alias['form_id']:08X}")
    need(alias["version"] == 5, f"Alias.Version inesperada: {alias['version']}")
    need(alias["object_format"] == 2, f"Alias.ObjectFormat inesperado: {alias['object_format']}")
    need(len(alias["scripts"]) == 1, f"Alias: se esperaba 1 script y hay {len(alias['scripts'])}")
    alias_script = alias["scripts"][0]
    need(alias_script["name"] == "SKI_PlayerLoadGameAlias", f"Alias script inesperado: {alias_script['name']!r}")
    need(alias_script["status"] == 0, f"Alias script Flags inesperados: {alias_script['status']}")
    need(alias_script["properties"] == [], "El alias no debe tener propiedades")

    print(f"OK: {path}")
    print(f"  FormID fijo: 0x{QUEST_FIXED_FORMID:08X}")
    print(f"  Masters: Skyrim.esm")
    print(f"  Quest: {edid} ({full})")
    print(f"  VMAD: {script['name']} ModName={props['ModName']['value']!r} Pages={PAGES}")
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
