"""Names from players for the parts of missions.

    python names.py check EVENT.json REPORT.md    # reads the form of an issue, writes a table, prints good=true or false
    python names.py apply EVENT.json REPORT.md    # also writes the names to player_names.txt and stages.txt, but only if the
                                                  # comment of the event is "/approve CODE" with the code of exactly these names
    python names.py                               # the self-check

The workflow .github/workflows/scene-names.yml runs this. A line of the form: "SCRIPT-STAGE | where | name". Only the
numbers and the name count. A line of player_names.txt: "SCRIPT STAGE name_with_underscores".
"""
import hashlib, json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
STAGES, PLAYERS = os.path.join(HERE, "stages.txt"), os.path.join(HERE, "player_names.txt")
STORY = os.path.join(HERE, "..", "mission-replay", "third_party", "storylist.h")
LINE = re.compile(r"^\s*([0-9A-Fa-f]{8})-([0-9A-Fa-f]{8})\s*\|[^|]*\|(.*)$")
MAX, LINES = 48, 200  # the length of a name as in player_lists.h, and the lines in one form


def joaat(s):
    h = 0
    for c in s.lower().encode():
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


def clean(name):  # the same rules as cleanName in player_lists.h
    return re.sub(r" +", " ", re.sub(r"[^A-Za-z0-9 ',.!?&()/:-]", "", name)).strip()[:MAX].strip()


def missions():
    """joaat of a mission id -> (title, chapter)"""
    with open(STORY, encoding="utf-8") as h:
        rows = re.findall(r'\{0x[0-9A-F]{8}, "((?:[^"\\]|\\.)*)", "([^"]+)", "[^"]*", (\d+),', h.read())
    return {joaat(i): (title, int(chapter)) for title, i, chapter in rows}


def read_stages(text):
    """(script, stage) -> (name, part, mission number)"""
    out = {}
    for line in text.splitlines():
        f = line.split(" ")
        for part, s in enumerate(f[4:], 1):
            stage, name = s.split("=", 1)
            out[f[0], stage] = (name.replace("_", " "), part, int(f[3], 16))
    return out


def read_form(body):
    """The lines of the first field: good ones as (script, stage, name), and the number of bad ones."""
    field = re.search(r"### Scene names\s*\n(.*?)(?=\n### |\Z)", body.replace("\r", ""), re.S)
    good, bad = {}, 0
    for line in (field[1] if field else "").split("\n")[:LINES]:
        if not line.strip() or line.strip().startswith("```"):
            continue
        m = LINE.match(line)
        name = clean(m[3]) if m else ""
        if name:
            good[m[1].upper(), m[2].upper()] = name
        else:
            bad += 1
    return [(*k, n) for k, n in good.items()], bad


def report(rows, bad, stages, story):
    """The table for the reviewer, and the rows that can go in."""
    ok, late, table = [], False, []
    for script, stage, name in rows:
        if (script, stage) not in stages:
            bad += 1
            continue
        old, part, mission = stages[script, stage]
        title, chapter = story.get(mission, ("mission not known", 0))
        late |= not 1 <= chapter <= 3
        state = "new" if not old else "the same" if old.lower() == name.lower() else "**changes a name**"
        ok.append((script, stage, name))
        table.append(f"| {chapter or '?'} | {title.replace('|', '/')} | {part} | {old or '-'} | `{name}` | {state} |")
    text = ["| Chapter | Mission | Part | Name now | Sent name | |", "|---|---|---|---|---|---|"] + table if table else ["No usable line found."]
    if late and table:
        text = ["<details><summary>Late story: open this only if you finished the game</summary>", ""] + text + ["", "</details>"]
    if bad:
        text += ["", f"{bad} line(s) not used: the numbers are not in the parts list, or there is no name. "
                 "Please use **Send scene names** in the mod, which writes the lines for you."]
    return "\n".join(text) + "\n", ok


def code(rows):  # ties an approval to the names that the reviewer read. A changed form has another code
    return hashlib.sha256(json.dumps(rows).encode()).hexdigest()[:32]


def how(rows):
    return f"\nFor the owner of this repository: to put exactly these names into the mod, write this comment:\n\n```\n/approve {code(rows)}\n```\n" if rows else ""


def approved(comment, rows):
    return bool(rows) and comment.strip() == "/approve " + code(rows)


def apply(rows, text, players):
    new = {(s, t): n.replace(" ", "_") for s, t, n in rows}
    lines = []
    for line in text.splitlines():
        f = line.split(" ")
        f[4:] = [f"{s.split('=', 1)[0]}={new.get((f[0], s.split('=', 1)[0]), s.split('=', 1)[1])}" for s in f[4:]]
        lines.append(" ".join(f))
    known = {tuple(p.split(" ")[:2]): p.split(" ")[2] for p in players.splitlines() if p}
    known.update(new)
    return "\n".join(lines) + "\n", "".join(f"{s} {t} {n}\n" for (s, t), n in sorted(known.items()))


def main(mode, event, out):
    with open(event, encoding="utf-8") as h:
        event = json.load(h)
    body = event["issue"]["body"] or ""
    with open(STAGES, encoding="utf-8") as h:
        text = h.read()
    rows, bad = read_form(body)
    table, ok = report(rows, bad, read_stages(text), missions())
    head = "Names in this form:\n\n"
    if mode == "apply":
        if not approved(event["comment"]["body"] or "", ok):
            with open(out, "w", encoding="utf-8", newline="\n") as h:
                h.write("Not applied: the code is not for the names in the form now. Read this table again.\n\n" + table + how(ok))
            print("good=false")
            return
        players = open(PLAYERS, encoding="utf-8").read() if os.path.exists(PLAYERS) else ""
        text, players = apply(ok, text, players)
        for path, data in ((STAGES, text), (PLAYERS, players)):
            with open(path, "w", encoding="utf-8", newline="\n") as h:
                h.write(data)
        head = "Thank you! These names are in the next version:\n\n"
    with open(out, "w", encoding="utf-8", newline="\n") as h:
        h.write(head + table + (how(ok) if mode == "check" else ""))
    print("good=" + ("true" if ok else "false"))


def selftest():
    stages = "0045711D 4CF4D9DC68034EA8 70 C14E510A 33824F3B=intro_cs 73696EA9= FA191670=enclosure\n"
    body = ("### Scene names\n\n```text\n0045711d-73696EA9 | Any, part 2 | Test  NAME! @you $(rm) `x`\n"
            "0045711D-FA191670 | Any | Enclosure\n0045711D-00000001 | Any | Not there\nrubbish\n0045711D-33824F3B | Any | \n```\n\n### Version\n\n0.10.0\n"
            "0045711D-33824F3B | x | outside the field\n")
    rows, bad = read_form(body)
    assert rows[0] == ("0045711D", "73696EA9", "Test NAME! you (rm) x") and len(rows) == 3 and bad == 2, rows
    table, ok = report(rows, bad, read_stages(stages), {0xC14E510A: ("A | B", 2)})
    assert len(ok) == 2 and "| 2 | A / B | 2 | - | `Test NAME! you (rm) x` | new |" in table and "the same" in table and "3 line(s)" in table and "<details>" not in table
    assert "<details>" in report(rows, 0, read_stages(stages), {0xC14E510A: ("A", 5)})[0]
    text, players = apply(ok[:1], stages, "0045711D 33824F3B old\n")
    assert "73696EA9=Test_NAME!_you_(rm)_x FA191670=enclosure" in text and text.count("\n") == 1
    assert players == "0045711D 33824F3B old\n0045711D 73696EA9 Test_NAME!_you_(rm)_x\n"
    other = [(*ok[0][:2], "Other"), ok[1]]
    assert approved(f"/approve {code(ok)}\r\n", ok) and f"/approve {code(ok)}" in how(ok) and how([]) == ""
    assert not approved(f"/approve {code(ok)}", other) and not approved(f"/approve {code(ok)}", ok[:1]) and not approved("/approve ", ok) and not approved("/approve " + code([]), [])
    assert read_form("") == ([], 0) and clean("x" * 60) == "x" * MAX
    real = read_stages(open(STAGES, encoding="utf-8").read())
    story = missions()
    assert len(real) > 2000 and story[joaat("ban_safe")] == ("Safe Word", 3)
    assert apply([], open(STAGES, encoding="utf-8").read(), "")[0] == open(STAGES, encoding="utf-8").read()
    print("names.py ok")


if __name__ == "__main__":
    selftest() if len(sys.argv) < 4 else main(*sys.argv[1:4])
