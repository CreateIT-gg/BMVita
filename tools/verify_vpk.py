"""Offline package smoke checks. Run from any directory with Python 3."""
from pathlib import Path
from re import search
from struct import unpack_from
from sys import argv
from xml.etree import ElementTree
from zipfile import ZipFile

root = Path(__file__).resolve().parents[1]
assets = root / "assets"
version = search(r"project\(BMVita VERSION ([\d.]+)", (root / "CMakeLists.txt").read_text())[1]


def check(ok, message):
    if not ok:
        raise SystemExit(message)


def sfo_values(buf):
    magic, _, keys, data, count = unpack_from("<4s4I", buf)
    check(magic == b"\0PSF", "Invalid SFO signature")
    values = {}
    for idx in range(count):
        pos, kind, size, _, offset = unpack_from("<HHIII", buf, 20 + 16 * idx)
        if kind == 0x204:
            name = buf[keys + pos:].split(b"\0", 1)[0].decode()
            value = buf[data + offset:data + offset + size].rstrip(b"\0")
            values[name] = value.decode()
    return values


with ZipFile(argv[1] if len(argv) == 2 else root / f"build-vita/BMVita-{version}.vpk") as archive:
    check(archive.testzip() is None, "Invalid ZIP checksum")
    names = archive.namelist()
    check(len(names) == len(set(names)), "Duplicate package files")
    sfo = sfo_values(archive.read("sce_sys/param.sfo"))
    for key, value in (("TITLE_ID", "BMVITA001"), ("CONTENT_ID", "HB0001-BMVITA001_00-0000000000000000"),
                       ("CATEGORY", "gd"), ("TITLE", "BMVita"), ("APP_VER", "00.32")):
        check(sfo[key] == value, f"Unexpected {key}")
    check(archive.read("eboot.bin")[:4] == b"SCE\0", "Invalid SELF signature")
    prefix = "sce_sys/livearea/contents/"
    template = ElementTree.fromstring(archive.read(prefix + "template.xml"))
    check(template.findtext("livearea-background/image") == "bg.png", "LiveArea background")
    check(template.findtext("gate/startup-image") == "startup.png", "LiveArea gate")
    for path, width, height in [("sce_sys/icon0.png", 128, 128),
                                (prefix + "bg.png", 840, 500),
                                (prefix + "startup.png", 280, 158)]:
        data = archive.read(path)
        check(unpack_from(">IIBB", data, 16) == (width, height, 8, 3), f"Bad PNG format {path}")
    drawings = sum(line.startswith("{") for line in
                   (assets.parent / "src/car_art.inc").read_text().splitlines())
    check(len(archive.read("assets/cars.bin")) == 320 * 4 * (48 + drawings * 124),
          "Bad garage artwork")
    for name in ["Barlow-SemiBold.ttf", "BarlowCondensed-Bold.ttf", "cars.bin",
                 "barlow-OFL.txt", "barlowcondensed-OFL.txt"]:
        check(archive.read("assets/" + name) == (assets / name).read_bytes(), name)
    print(f"{sfo['TITLE_ID']} {sfo['APP_VER']} verified. {len(names)} files.")
