"""Write src/game/<version>/leonida_menu.h: which rows and labels each supported
Leonida Enhanced Edition release puts into the Settings block.

    python tools/leonida_menu.py <checkout of 3.3.0> <checkout of 3.4.0>

Reads data_tab.h, caves.map and the version of each checkout. VI.QSSR joins Leonida's menu only when
the block in the game matches one of these lists exactly."""
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VERSIONS = ("01.003.001", "01.002.001")
VERSION_PATTERN = r'#define\s+VERSION\s+"([0-9.]+)"'
BASE = 0x400000            # data_tab.h holds pointers for this image base


def number(text, name):
    return int(re.search(rf"#define {name}\s+(0x[0-9a-fA-F]+)", text)[1], 16)


def sequence(text, name):
    body = text.split(" " + name + "[] = {")[1].split("};")[0]
    return [int(n, 16) for n in re.findall("0x[0-9a-f]+", body)]


def release_of(checkout):
    text = (checkout / "src/leonida.h").read_text(encoding="utf-8", errors="replace")
    return re.search(VERSION_PATTERN, text)[1]


def limit(name):
    return int(re.search(rf"#define {name} (\d+)", (ROOT / "src/menu.h").read_text())[1])


def check_places(checkout, version):
    """Nothing VI.QSSR writes may be reserved by an option of Leonida's own."""
    data = (ROOT / "src/game" / version / "data_qssr.h").read_text()
    area = (ROOT / "src/menu.h").read_text()
    ours = [(a, number(text, a), number(text, b)) for text, a, b in (
        (data, "QS_PM4", "QS_PM4_END"), (data, "QS_CODE", "QS_LIMIT"),
        (data, "QS_STATE", "QS_END"), (area, "QS_AREA", "QS_AREA_END"))]
    for path in (checkout / "src/caves.map", checkout / "src/game" / version / "caves.map"):
        for line in path.read_text(encoding="utf-8").splitlines():
            part = [x.strip() for x in line.split("|")]
            if line.startswith("#") or len(part) < 5 or part[4] == "ext":
                continue           # ext: another mod, not Leonida
            low, high = int(part[1], 16), int(part[2], 16)
            for name, start, end in ours:
                if low < end and start < high:
                    raise ValueError(f"{version}: {name} is inside Leonida's {part[3]} ({low:#x}..{high:#x})")


def menu(checkout, version):
    tab = (checkout / "src/game" / version / "data_tab.h").read_text()
    abi = (ROOT / "src/game" / version / "menu_abi.h").read_text()
    memory = {}
    lines = tab.split("g_names[]")[1].split("\n};")[0]
    for at, size, new in re.findall(r'\{(0x[0-9a-fA-F]+),\s*(\d+),\s*"[0-9a-f]*",\s*"([0-9a-f]*)"', lines):
        data = bytes.fromhex(new)
        assert len(data) == int(size)
        memory.update((int(at, 16) + i, b) for i, b in enumerate(data))

    def read(at, n):
        return bytes(memory.get(at + i, 0) for i in range(n))

    def q(at):
        return struct.unpack("<Q", read(at, 8))[0]

    # The same menu code in every supported release, or the join is not safe.
    for site, body in (("LOOKUP_SITE", "lookup_site"), ("VISIT_SITE", "visit_site"), ("LOOKUP", "lookup_body"),
                       ("ACCESS", "access_body"), ("VISIT", "visit_body")):
        want = bytes(sequence(abi, body))
        if read(number(abi, site), len(want)) != want:
            raise ValueError(f"{version}: {body} differs from this Leonida release")
    if [q(number(abi, "VISITOR") + 8 * i) - BASE for i in range(2)] != sequence(abi, "visitor"):
        raise ValueError(f"{version}: visitor differs from this Leonida release")
    # The first two are the code checked above. The third is a function of the
    # game, and standalone VI.QSSR does not use the same one in every version.
    row_class = [q(number(abi, "VT") + 8 * i) - BASE for i in range(3)]
    if row_class[:2] != sequence(abi, "row_class")[:2]:
        raise ValueError(f"{version}: row class differs from this Leonida release")
    fields = [q(number(abi, "FIELDS") + 8 * i) for i in range(len(sequence(abi, "fields")))]
    if [v - BASE if v and not i & 1 else v for i, v in enumerate(fields)] != sequence(abi, "fields"):
        raise ValueError(f"{version}: fields differ from this Leonida release")

    rows, at = [], number(abi, "ROWS")
    while q(at):
        rows.append(q(at) - BASE)
        at += 8
    labels = number(abi, "LABELS")
    count = q(labels)
    objects = labels + 8 + 16 * count
    keys = []
    for i in range(count):
        if q(labels + 16 + 16 * i) - BASE != objects + 16 * i:
            raise ValueError(f"{version}: unexpected label layout")
        keys.append(q(labels + 8 + 16 * i))
    # Leonida leaves these rows out: two on a base PS5, one outside the AU/NZ copy.
    titles = [q(row + 0x60) - BASE + 16 for row in rows]
    hide = [titles.index(number(tab, f"OWNTOG_TITLE_{i}")) for i in (26, 27, 52)]
    assert hide == sorted(hide) and len(set(keys)) == len(keys)
    if len(rows) > limit("LE_ROWS_MAX") or len(keys) > limit("LE_KEYS_MAX"):
        raise ValueError(f"{version}: raise LE_ROWS_MAX or LE_KEYS_MAX in src/menu.h")
    return rows, keys, hide, row_class


def array(kind, name, values):
    out = [f"static const {kind} {name}[] = {{"]
    for i in range(0, len(values), 10):
        out.append("    " + ",".join(f"{v:#x}" for v in values[i:i + 10]) + ",")
    return out + ["};"]


def main():
    releases = [(release_of(path), path) for path in (Path(a).resolve() for a in sys.argv[1:])]
    if not releases:
        raise SystemExit(__doc__)
    for version in VERSIONS:
        out = ["/* Written by tools/leonida_menu.py. Leonida Enhanced Edition's rows and labels",
               f"   in GTA VI {version}, one list per release. Addresses are relative to the image. */", "#pragma once"]
        table, classes, seen = [], [], []
        for name, checkout in releases:
            check_places(checkout, version)
            rows, keys, hide, row_class = menu(checkout, version)
            if (rows, keys) in seen:
                raise ValueError(f"{version}: {name} has the menu of an earlier release and already works")
            seen.append((rows, keys))
            classes.append(row_class)
            tag = name.replace(".", "")
            out += array("uint32_t", f"le_rows_{tag}", rows) + array("uint32_t", f"le_keys_{tag}", keys)
            table.append(f'    {{"{name}",le_rows_{tag},le_keys_{tag},{len(rows)},{len(keys)},'
                         f'{{{",".join(map(str, hide))}}}}},')
            print(version, name, len(rows), "rows", len(keys), "labels, hidden", hide)
        if classes.count(classes[0]) != len(classes):
            raise ValueError(f"{version}: the releases have different row classes")
        out += array("uint32_t", "le_row_class", classes[0])
        out += ["static const struct le_menu le_menus[] = {"] + table + ["};"]
        (ROOT / "src/game" / version / "leonida_menu.h").write_text("\n".join(out) + "\n", newline="\n")


if __name__ == "__main__":
    main()
