"""Write stages.txt for MissionReplay: the stages of every mission script, in order.

Input: the folder that `openrage-cli script export <script folder> -o <out>` writes (github.com/ragetools/openrage),
with its names lists. See README.md.

A line: SCRIPT CLASS OFFSET MISSION STAGE=name STAGE=name ...   (hex, but the name)
  SCRIPT  joaat of the script name         CLASS  64-bit type hash of the mission's own class in that script
  MISSION joaat of the mission id, for example bil_fun. 0: not found
  name    for people: "_" stands between words and is not part of the hashed name
  OFFSET  where an object of that class keeps its current stage (the class has one of two base classes)
"""
import glob, itertools, os, re, sys

BASES = {"94E1A0545218483E": 0x70, "752610ECA5D5315D": 0x18}
WORDS = """go goto get getto drive driveto ride walk walkto talk meet meetat enter exit leave follow escape fight dance
party arrive return start play watch find chase lose reach board swim fly wait collect deliver race pick pickup take give
help carry stop hangout jetski jetskis yacht club bar boat mattia kat lucia jason wakeup morning night cutscene to the and
with at in of car home hotel house friends room beach water table booth stage upstairs downstairs inside outside dock shore
sea swimming dive phone call cops police door van truck plane bike gate garage shop store bank safe guard guards kill search
sneak steal drop dropoff climb jump cover defend shootout combat outro intro cs mission setup end 1 2 3 4""".split()
# Names from people who played the mission. They are not the names of the game.
SEEN = {  # Safe Word
    0xBFC5DFB9: "Pool_Boy",
    0xCB3DF754: "Apply_Lotion,_Fight_Rodney",  # the script has both in this part
    0x25660439: "After_the_Fight,_Participate_or_Not",  # the game calls it postbrawlcs
    0x3766EB3E: "Safe_Chase",
}
EXTRA = ["follow_mattia_jetski", "drive_to_yacht_2", "race_jet_skies", "drive_to_pickup", "go_to_vip", "vip_cs"]


def joaat(s):
    h = 0
    for c in s.lower().encode():
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


def value(token, names):
    m = re.search(r'Hash\("([^"]+)"\)', token)
    if m:
        names[joaat(m[1])] = m[1]
        return joaat(m[1])
    m = re.search(r"0x([0-9A-Fa-f]+)", token)
    return int(m[1], 16) if m else None


def read(text, names):
    """(script hash, class hash, offset, mission, stages) of one exported script, or None."""
    script = re.search(r"program 0x([0-9A-F]{8})", text[:400])
    mission = re.findall(r"class type_([0-9A-F]{16}) : type_(%s)\b" % "|".join(BASES), text)
    if not script or len(mission) != 1:
        return None
    # The function that makes one object per stage tells which of the lists of hashes is the list of stages.
    made = set()
    for body in re.findall(r"switch \(.*?\)\s*\{(.*?)\n        \}", text, re.S):
        cases = re.findall(r"case ([^:]+):\s*return new type_", body)
        if len(cases) > len(made):
            made = {value(c, names) for c in cases}
    best = []
    for body in re.findall(r"new HashString\[\] \{(.*?)\}", text, re.S):
        stages = [v for v in (value(t, names) for t in body.split(",")) if v is not None]
        if len(stages) >= 2 and made and len(made & set(stages)) >= 0.8 * len(made) and len(stages) > len(best):
            best = stages
    # The configuration of the mission: +4 the script itself, +0x10 the mission id.
    config = re.search(r'local_0\.f_4 = (?:unchecked\(\(int\))?(?:0x%s|Hash\("[^"]+"\))\)?;(.*?)return local_0;' % script[1], text, re.S)
    ident = config and re.search(r"local_0\.f_10 = ([^;]+);", config[1])
    return (script[1], mission[0][0], BASES[mission[0][1]], (ident and value(ident[1], names)) or 0, best) if best else None


def main(src, out):
    names, rows = {}, []
    for f in sorted(glob.glob(os.path.join(src, "*.cs"))):
        with open(f, encoding="utf-8") as h:
            text = h.read()
        if any(b in text for b in BASES) and (row := read(text, names)):
            rows.append(row)
    for n in (2, 1):  # three words give false names
        for c in itertools.product(WORDS, repeat=n):
            names[joaat("".join(c))] = "_".join(c).replace("driveto", "drive_to").replace("walkto", "walk_to")
    for e in EXTRA:
        names[joaat(e.replace("_", ""))] = e
    names.update(SEEN)
    players = os.path.join(os.path.dirname(os.path.abspath(__file__)), "player_names.txt")  # names.py writes it
    own = {}
    if os.path.exists(players):
        with open(players, encoding="utf-8") as h:
            own = {tuple(p.split(" ")[:2]): p.split(" ")[2] for p in h.read().splitlines() if p}
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as h:
        for script, cls, off, ident, stages in rows:
            h.write(" ".join([script, cls, "%X" % off, "%08X" % ident] + ["%08X=%s" % (s, own.get((script, "%08X" % s)) or names.get(s, "")) for s in stages]) + "\n")
    print(len(rows), "scripts,", sum(len(r[4]) for r in rows), "stages,",
          sum(s in names for r in rows for s in r[4]), "with a name")


if __name__ == "__main__":
    assert joaat("drivetoyacht") == 0x87596796
    main(sys.argv[1], sys.argv[2])
