#!/usr/bin/env python3
"""Makes the lists of Mission & Moments Replay from your own copy of the game (build 1.0.2.1).

The Linux counterpart of tools/lists/get-lists.ps1 (GPL-3.0, bwcon/vice-mission-replay), with the same output:
starts.txt, rules.txt, flow.txt, details.txt and tiles/*.png, and shared-names.txt from upstream's file of scene names.
It only reads the game, through vicerpf 0.3.3 (MIT, https://github.com/0x000NULL/vicerpf), and downloads nothing.

usage: get_lists.py --game DIR --vicerpf FILE [--out DIR] [--no-recap]
"""
import argparse
import concurrent.futures
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from decimal import ROUND_HALF_UP, Decimal
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent.parent / "tools"
STARTS = "pack/story000/story000_script.rpf/levels/americas/script/scriptdatb_final.rpf/2df2f9204443fc32.zdatb"
RULES = "pack/story000/story000.rpf/levels/americas/worldevents/worldeventsstory000.rpf/24d8a811d6e1dab7.zmt"
FLOW = "pack/story000/story000.rpf/levels/americas/script_data.rpf/flow_core.zmt"
TEXTS = "data.rpf/data/lang/american_final.rpf/global.zldbmt"
PAGE = "data.rpf/data/ui/ui_content.rpf/bb07e51b07f62c2d.zmt"
PICTURES = "data/ttdb/ui/ttdb_ui.ttpf"


def source(name):
    """A list of upstream: beside this script in the installed mod, in tools/ in the repository."""
    beside = HERE / Path(name).name
    return beside if beside.is_file() else TOOLS / name


def default_out():
    """The data folder PengVIn gives the mod, when this script is in <mods>/mission-replay/tools."""
    mod = HERE.parent
    return mod.parent / ".pengvin/data" / mod.name / "MissionReplay/game" if (mod / "libmission_replay.so").is_file() else None


def joaat(text):
    h = 0
    for c in text.lower().encode("utf-16-le")[::2]:
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


def hash_of(text):
    """A number, a hash as 0x..., or a name that vicerpf knows."""
    if text.startswith("0x"):
        return int(text, 16)
    return int(text) & 0xFFFFFFFF if re.fullmatch(r"[+-]?\d+", text) else joaat(text)


def find_starts(data, wanted):
    """A record: mission id hash, kind, x, y, z, 4 more bytes. The first one with a place on the map counts."""
    found = {}
    for at in range(0, len(data) - 23, 4):
        mission = struct.unpack_from("<I", data, at)[0]
        if mission not in wanted or mission in found:
            continue
        kind, x, y, z = struct.unpack_from("<Ifff", data, at + 4)
        if kind < 64 and 1 < abs(x) < 20000 and 1 < abs(y) < 20000 and -100 < z < 2000:
            found[mission] = (x, y, z)
    return found


def inner(node):
    return "".join(node.itertext()).strip()


def flow_lines(path):
    """The story graph: tables of "property: (step, value)". The lines of flow.txt, see upstream's flow_rules.h."""
    tables = {}
    for parent in ET.parse(path).getroot().findall("_0xEAB9E422/*"):
        for table in parent.findall("Item"):
            name, rows = table.find("_0x6098A50E"), table.find("_0x063FA3F2")
            if name is None or rows is None:
                continue
            values = tables.setdefault(hash_of(inner(name)), {})
            for row in rows:
                step, value = row.find("_0x6098A50E"), row.find("_0x063FA3F2")
                if step is not None and value is not None:
                    values[hash_of(inner(step))] = inner(value)

    def get(key):
        return dict(sorted(tables.get(key, {}).items()))

    timeout, offer = get(joaat("Timeout")), get(0xFBD0AE3C)
    state, now = get(joaat("Config")), get(joaat("forceapply"))
    lines = [f"done {k:08X} {hash_of(v):08X}" for k, v in get(0x6B2D33C9).items()]
    lines += [f"done {k:08X} {hash_of(v):08X}" for k, v in get(0x6E4A88BF).items() if k in timeout]
    lines += [f"while {k:08X} {hash_of(v):08X}" for k, v in get(joaat("ContentTag")).items()]
    lines += [f"offer {k:08X} {v.lower()}" for k, v in get(joaat("ContentId")).items() if k in offer]
    lines += [f"map {k:08X} {hash_of(v):08X} {hash_of(state[k]):08X} {int(now.get(k) == 'true')}"
              for k, v in get(joaat("Selector")).items() if k in state]
    return lines


def field(item, tag):
    node = item.find(f"_0x{tag}")
    return "" if node is None else inner(node)


def rule_line(mission, event):
    """One line of rules.txt: id, first hour, last hour (-1: any), id of the world event, what the player must know."""
    start = end = -1
    words = []
    for rule in event.findall("_0xAD61EF62/Item"):
        kind = rule.get("type")
        if kind == "_0x9E68A6C0":
            start, end = int(field(rule, "C8B89731")), int(field(rule, "D99968E9"))
            words.append(f"{start}:00 to {end}:00")
        elif kind == "_0xC4BEF015":  # the same as parts of a day
            start = round(24 * float(field(rule, "B72C5E85"))) % 24
            end = round(24 * float(field(rule, "1A68C028"))) or 24
            words.append(f"{start}:00 to {end}:00")
        elif kind == "_0x09C6852F":
            people = {field(p, "F249CB70"): field(p, "6C4F581A") for p in rule.iter("Item") if p.get("type") == "_0x88D8E44E"}
            names, modes = list(people), list(dict.fromkeys(people.values()))  # partner: 0 allowed, 1 not allowed, 2 needed
            how = {"0": "", "1": ", not grouped", "2": ", grouped"}
            if modes == ["2"]:
                say = "Jason and Lucia grouped" if len(names) == 2 else f"play as {names[0]}, grouped with the other"
            elif len(modes) == 1:
                say = "play as " + " or ".join(names) + how.get(modes[0], "")
            else:
                say = "play as " + " or ".join(n + how.get(people[n], "") for n in names)
            words.insert(0, say)
    return "\t".join([mission, str(start), str(end), field(event, "E30A73B2"), "; ".join(words)])


class Vicerpf:
    def __init__(self, program, game, work):
        self.program, self.game, self.work = program, game, work

    def run(self, *args, **more):
        return subprocess.run([self.program, *map(str, args)], stdin=subprocess.DEVNULL, capture_output=True, check=False, **more)

    def convert(self, entry, name, suffix):
        out = self.work / name
        done = self.run("convert", self.game / entry, "-o", out)
        files = sorted(out.rglob(f"*{suffix}"))
        if done.returncode or not files:
            raise RuntimeError(f"vicerpf could not read {entry}: {done.stderr.decode(errors='replace').strip()[-300:]}")
        return files[0]

    def cat(self, entry):
        done = self.run("cat", self.game / entry)
        if done.returncode or not done.stdout:
            raise RuntimeError(f"vicerpf could not read {entry}: {done.stderr.decode(errors='replace').strip()[-300:]}")
        return done.stdout


def write(path, lines):
    path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


def make_lists(tool, out):
    missions = [m for m in source("lists/missions.txt").read_text().split() if m]
    hashes = {m: hash_of(m) for m in missions}
    starts_at = find_starts(tool.cat(STARTS), set(hashes.values()))
    events = {}
    for event in ET.parse(tool.convert(RULES, "rules", ".xml")).getroot().iter("Item"):
        if event.get("type") == "_0x199C43CD":
            events[field(event, "F8628AD3")] = event
    rules, starts = [], []
    for m in missions:
        event, place = events.get(f"0x{hashes[m]:08X}"), starts_at.get(hashes[m])
        if event is not None:
            rules.append(rule_line(m, event))
            if place is None and m.startswith("0x"):  # a side mission: the place of its event
                at = [float(v) for v in field(event, "250C9748").split(",") if v.strip()]
                if len(at) >= 3 and abs(at[0]) > 1 and abs(at[1]) > 1:
                    place = at
        if place is not None:
            # as .NET's F2: half away from zero, of the shortest text of the number
            starts.append(" ".join([m] + [str(Decimal(short(v)).quantize(Decimal("0.01"), ROUND_HALF_UP)) for v in place[:3]]))
    flow = flow_lines(tool.convert(FLOW, "flow", ".xml"))
    if len(flow) < 500 or len(starts) < 50 or len(rules) < 50:
        raise RuntimeError(f"only {len(starts)} starts, {len(rules)} rules and {len(flow)} story steps found: "
                           "this mod needs game build 1.0.2.1")
    write(out / "starts.txt", starts)
    write(out / "rules.txt", rules)
    write(out / "flow.txt", flow)
    print(f"{len(starts)} start places, {len(rules)} start rules, {len(flow)} story steps")


def short(value):
    """The shortest decimal text of a 32-bit float (a Python float prints the digits of a 64-bit one)."""
    for digits in range(6, 10):
        text = f"{value:.{digits}g}"
        if struct.pack("<f", float(text)) == struct.pack("<f", value):
            return text
    return repr(value)


def make_names(out):
    lines = [n for n in source("stages/player_names.txt").read_text(encoding="utf-8").splitlines()
             if re.fullmatch(r"[0-9A-F]{8} [0-9A-F]{8} \S+", n)]
    if lines:
        write(out / "shared-names.txt", lines)
    print(f"{len(lines)} scene names from players")


def png_size(path):
    with path.open("rb") as f:
        head = f.read(24)
    return struct.unpack(">II", head[16:24]) if head[:8] == b"\x89PNG\r\n\x1a\n" else (0, 0)


def make_recap(tool, out):
    """The Story Recap of the game: one line of text and a picture for each mission. The menu shows only finished ones."""
    texts = json.loads(tool.convert(TEXTS, "text", ".json").read_text(encoding="utf-8"))
    table = {}

    def collect(node):
        for key, value in node.items() if isinstance(node, dict) else enumerate(node):
            if isinstance(value, (dict, list)):
                collect(value)
            elif isinstance(key, str) and isinstance(value, str) and key.lower().startswith("0x"):
                table.setdefault(int(key, 16), value)

    collect(texts)
    page = tool.convert(PAGE, "page", ".xml").read_text(encoding="utf-8")
    lines, wanted = [], {}
    for block in page.split("<ID>")[1:]:
        mission = block[:block.index("<")]
        label = re.search(r"<DescriptionLabel>(\w+_DESC_REPLAY)<", block)
        if not label or mission in wanted:
            continue
        text = re.sub(r"\s+", " ", re.sub(r"~[^~\s]*~", " ", table.get(joaat(label[1]), ""))).strip()
        if text:
            lines.append(f"{mission}\t{text}")
        # The page names some pictures that the store does not have. The second kind of name is there.
        own = re.search(r"<DisplayTiledTextureId>(\w+)<", block)
        wanted[mission] = ([own[1]] if own else []) + [f"GRID_SML_L_CH{i}_{mission}" for i in range(1, 6)]
    if len(lines) < 50:
        raise RuntimeError(f"only {len(lines)} texts found")
    write(out / "details.txt", lines)
    tiles = out / "tiles"
    tiles.mkdir(exist_ok=True)

    def picture(mission):
        target = tiles / f"{mission}.png"
        if target.exists():
            return True
        if not re.fullmatch(r"[\w-]+", mission):
            return False
        for name in wanted[mission]:
            entry = tool.run("hash", "name64", name).stdout.decode().strip().lower().removeprefix("0x")
            one = tool.work / f"tile-{mission}"
            tool.run("convert", tool.game / PICTURES / entry, "-o", one)
            for found in sorted(one.rglob("*.png")):
                if min(png_size(found)) > 0:
                    part = target.with_suffix(".part")
                    shutil.copyfile(found, part)
                    part.replace(target)
                    shutil.rmtree(one)
                    return True
            shutil.rmtree(one, ignore_errors=True)
        return False

    with concurrent.futures.ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
        done = sum(pool.map(picture, wanted))
    print(f"recap: {len(lines)} texts, {done} of {len(wanted)} pictures")


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--game", type=Path, required=True, help='the game folder, the one with the folder "pack" in it')
    p.add_argument("--out", type=Path, default=default_out(), help="where the lists go (default: the data folder of the installed mod)")
    p.add_argument("--vicerpf", default="vicerpf")
    p.add_argument("--no-recap", action="store_true", help="without the recap texts and pictures")
    a = p.parse_args()
    if not a.out:
        p.error("--out is needed, because this script is not in an installed mod")
    for need in ("pack/story000/story000_script.rpf", "pack/story000/story000.rpf"):
        if not (a.game / need).is_file():
            sys.exit(f"This is not the game folder, because it has no {need}: {a.game}")
    out = a.out.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    # The new set is made beside the old one and takes its place only when it is whole.
    fresh = Path(tempfile.mkdtemp(prefix=f".{out.name}-", dir=out.parent))
    try:
        with tempfile.TemporaryDirectory(prefix="mission-replay-") as work:
            tool = Vicerpf(a.vicerpf, a.game.resolve(), Path(work))
            version = tool.run("--version").stdout.decode().strip()
            print(f"game: {a.game}, {version}")
            make_lists(tool, fresh)
            make_names(fresh)
            if not a.no_recap:
                try:
                    make_recap(tool, fresh)
                except (OSError, RuntimeError, ValueError) as error:
                    print(f"no recap: {error}. The mod works without it.", file=sys.stderr)
        fresh.chmod(0o755)
        old = out.with_name(f".{out.name}-old")
        shutil.rmtree(old, ignore_errors=True)
        if out.exists():
            out.rename(old)
        fresh.rename(out)
        shutil.rmtree(old, ignore_errors=True)
    except (OSError, RuntimeError, ValueError, ET.ParseError) as error:
        sys.exit(f"It did not work: {error}. Nothing was changed.")
    finally:
        shutil.rmtree(fresh, ignore_errors=True)


if __name__ == "__main__":
    main()
