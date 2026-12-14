#!/usr/bin/env python3
import os
import struct
import zipfile
from pathlib import Path
from datetime import datetime

VERSION = "0.2701"
RELEASE_DATE = "2026-12-14"
TARGET_TIME = datetime(1986, 5, 28, 1, 31, 0)

BYTES_PER_SEC = 512
SECTORS_PER_CLUSTER = 1
RESERVED_SECTORS = 1
FATS = 2
ROOT_ENTRIES = 224
TOTAL_SECTORS_16 = 2880
MEDIA_DESCRIPTOR = 0xF0
SECTORS_PER_FAT = 9
SECTORS_PER_TRACK = 18
HEADS = 2
HIDDEN_SECTORS = 0
TOTAL_SECTORS_32 = 2880
DRIVER_NUMBER = 0
BOOT_SIGNATURE = 0x29
VOLUME_ID = 0x12345678
VOLUME_LABEL = "KLUTECH   "
FS_TYPE = "FAT12   "
IMG_SIZE = TOTAL_SECTORS_16 * BYTES_PER_SEC  # 1474560 Bytes (1,44 MB)

script_dir = Path(__file__).parent.resolve()
repo_root = script_dir.parent
bin_dir = repo_root / "bin"
docs_dir = repo_root / "Docs"
release_dir = repo_root / "Releases"

exe_file = bin_dir / "KHEDIT.EXE"
hlp_file = docs_dir / "KHEDIT.HLP"
readme_txt = script_dir / "README.TXT"
license_file = repo_root / "LICENSE.txt"
img_file = release_dir / "khedit-144mb.img"
zip_file = release_dir / "KLUTECH-EDITOR-bin.zip"


def set_fat12_entry(fat_data: bytearray, cluster: int, value: int) -> None:
    """Setzt einen 12-Bit-FAT12-Eintrag (value: 0x000..0xFFF)."""
    offset = (cluster * 3) // 2
    val = value & 0x0FFF
    if cluster % 2 == 0:
        fat_data[offset] = val & 0xFF
        fat_data[offset + 1] = (fat_data[offset + 1] & 0xF0) | ((val >> 8) & 0x0F)
    else:
        fat_data[offset] = (fat_data[offset] & 0x0F) | ((val << 4) & 0xF0)
        fat_data[offset + 1] = (val >> 4) & 0xFF


def make_dos_83(filename: str) -> tuple[bytes, bytes]:
    """Wandelt einen Dateinamen in 8.3-Format (8 Bytes Name, 3 Bytes Ext) um."""
    name_part = os.path.basename(filename).upper()
    if "." in name_part:
        dot_idx = name_part.index(".")
        name_8 = name_part[:dot_idx].ljust(8, " ")[:8]
        ext_3 = name_part[dot_idx + 1 :].ljust(3, " ")[:3]
    else:
        name_8 = name_part.ljust(8, " ")[:8]
        ext_3 = "   "
    return name_8.encode("ascii", errors="replace"), ext_3.encode("ascii", errors="replace")


def build_dir_entry(fname: str, size: int, first_cluster: int, dt: datetime) -> bytearray:
    """Erstellt einen 32-Byte-FAT12-Verzeichniseintrag mit Zielzeitstempel."""
    name_8, ext_3 = make_dos_83(fname)
    entry = bytearray(32)
    entry[0:8] = name_8
    entry[8:11] = ext_3
    entry[11] = 0x20  # Archiv-Attribut

    fat_time = (
        ((dt.second // 2) & 0x1F)
        | ((dt.minute & 0x3F) << 5)
        | ((dt.hour & 0x1F) << 11)
    )
    fat_date = (
        (dt.day & 0x1F)
        | ((dt.month & 0x0F) << 5)
        | (((dt.year - 1980) & 0x7F) << 9)
    )
    struct.pack_into("<H", entry, 16, fat_time)
    struct.pack_into("<H", entry, 24, fat_date)
    struct.pack_into("<H", entry, 26, first_cluster & 0xFFFF)
    struct.pack_into("<I", entry, 28, size)
    return entry


def create_disk_image() -> None:
    """Erstellt das 1,44-MB FAT12-Floppy-Image inklusive KHEDIT.EXE und KHEDIT.HLP."""
    release_dir.mkdir(parents=True, exist_ok=True)
    img = bytearray(IMG_SIZE)

    # Bootsektor (Offset 0, 512 Bytes) + BPB
    img[0] = 0xEB
    img[1] = 0x3C
    img[2] = 0x90
    img[3:11] = b"MSWIN4.1"

    struct.pack_into("<H", img, 11, BYTES_PER_SEC)
    img[13] = SECTORS_PER_CLUSTER
    struct.pack_into("<H", img, 14, RESERVED_SECTORS)
    img[16] = FATS
    struct.pack_into("<H", img, 17, ROOT_ENTRIES)
    struct.pack_into("<H", img, 19, TOTAL_SECTORS_16)
    img[21] = MEDIA_DESCRIPTOR
    struct.pack_into("<H", img, 22, SECTORS_PER_FAT)
    struct.pack_into("<H", img, 24, SECTORS_PER_TRACK)
    struct.pack_into("<H", img, 26, HEADS)
    struct.pack_into("<I", img, 28, HIDDEN_SECTORS)
    struct.pack_into("<I", img, 32, TOTAL_SECTORS_32)
    img[36] = DRIVER_NUMBER
    img[38] = BOOT_SIGNATURE
    struct.pack_into("<I", img, 39, VOLUME_ID)
    img[43:54] = VOLUME_LABEL.encode("ascii").ljust(11, b" ")[:11]
    img[54:62] = FS_TYPE.encode("ascii").ljust(8, b" ")[:8]
    img[510] = 0x55
    img[511] = 0xAA

    # FAT1 und FAT2 initialisieren
    fat_size_bytes = SECTORS_PER_FAT * BYTES_PER_SEC
    fat_data = bytearray(fat_size_bytes)
    set_fat12_entry(fat_data, 0, 0xFF0 | (MEDIA_DESCRIPTOR & 0x0F))
    set_fat12_entry(fat_data, 1, 0xFFF)

    cluster_size = BYTES_PER_SEC * SECTORS_PER_CLUSTER
    root_dir_offset = (RESERVED_SECTORS + FATS * SECTORS_PER_FAT) * BYTES_PER_SEC
    data_start_offset = root_dir_offset + ROOT_ENTRIES * 32
    max_clusters = (IMG_SIZE - data_start_offset) // cluster_size + 2

    # Dateien sammeln (EXE, HLP und optional README.TXT)
    files_to_add: list[tuple[str, bytes]] = []
    if exe_file.exists():
        files_to_add.append(("KHEDIT.EXE", exe_file.read_bytes()))
    if hlp_file.exists():
        files_to_add.append(("KHEDIT.HLP", hlp_file.read_bytes()))
    if readme_txt.exists():
        files_to_add.append(("README.TXT", readme_txt.read_bytes()))

    next_cluster = 2
    dir_slot = 0

    for fname, fdata in files_to_add:
        if dir_slot >= ROOT_ENTRIES:
            raise RuntimeError("Wurzelverzeichnis im FAT12-Image voll.")

        needed_clusters = max(1, (len(fdata) + cluster_size - 1) // cluster_size)
        if next_cluster + needed_clusters > max_clusters:
            raise RuntimeError(f"Nicht genug Platz im FAT12-Image fuer {fname}.")

        first_cluster = next_cluster
        for c_idx in range(needed_clusters):
            cur_c = next_cluster + c_idx
            chunk_start = c_idx * cluster_size
            chunk_end = min(len(fdata), chunk_start + cluster_size)
            data_offset = data_start_offset + (cur_c - 2) * cluster_size
            img[data_offset : data_offset + (chunk_end - chunk_start)] = fdata[chunk_start:chunk_end]

            fat_val = (cur_c + 1) if (c_idx + 1 < needed_clusters) else 0xFFF
            set_fat12_entry(fat_data, cur_c, fat_val)

        next_cluster += needed_clusters

        entry = build_dir_entry(fname, len(fdata), first_cluster, TARGET_TIME)
        entry_off = root_dir_offset + dir_slot * 32
        img[entry_off : entry_off + 32] = entry
        dir_slot += 1

    # FAT1 und FAT2 ins Image schreiben
    fat1_off = RESERVED_SECTORS * BYTES_PER_SEC
    fat2_off = fat1_off + fat_size_bytes
    img[fat1_off : fat1_off + fat_size_bytes] = fat_data
    img[fat2_off : fat2_off + fat_size_bytes] = fat_data

    img_file.write_bytes(img)


def add_zip_member(zf: zipfile.ZipFile, src_path: Path, arcname: str) -> None:
    """Fuegt eine Datei mit TARGET_TIME ins ZIP-Archiv ein."""
    if not src_path.exists():
        return
    zi = zipfile.ZipInfo(
        filename=arcname,
        date_time=(
            TARGET_TIME.year,
            TARGET_TIME.month,
            TARGET_TIME.day,
            TARGET_TIME.hour,
            TARGET_TIME.minute,
            TARGET_TIME.second,
        ),
    )
    zi.compress_type = zipfile.ZIP_DEFLATED
    zf.writestr(zi, src_path.read_bytes())


def create_zip_archive() -> None:
    """Erstellt das ZIP-Archiv mit EXE, HLP, README und Lizenz."""
    release_dir.mkdir(parents=True, exist_ok=True)
    if zip_file.exists():
        zip_file.unlink()

    with zipfile.ZipFile(zip_file, "w", zipfile.ZIP_DEFLATED) as zf:
        add_zip_member(zf, exe_file, "KHEDIT.EXE")
        add_zip_member(zf, hlp_file, "KHEDIT.HLP")
        add_zip_member(zf, readme_txt, "README.TXT")
        add_zip_member(zf, license_file, "LICENSE.txt")

    print(f"ZIP erstellt: {zip_file}")


def main() -> None:
    print(f"KLUTECH EDITOR Release Packaging Script v{VERSION} ({RELEASE_DATE})")
    print(f"Zielzeitstempel: {TARGET_TIME.strftime('%d.%m.%Y %H:%M')}")
    print()

    if exe_file.exists():
        print(f"EXE gefunden: {exe_file}")
    else:
        print(f"[WARNUNG] EXE nicht gefunden: {exe_file}")

    if hlp_file.exists():
        print(f"HLP gefunden: {hlp_file}")
    else:
        print(f"[WARNUNG] HLP nicht gefunden: {hlp_file}")

    create_disk_image()
    create_zip_archive()

    print()
    print("Fertig!")
    print(f"  IMG: {img_file}")
    print(f"  ZIP: {zip_file}")


if __name__ == "__main__":
    main()