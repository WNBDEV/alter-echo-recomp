#!/usr/bin/env python3
"""Make survival mode's level file from the player's own game files.

Usage: make_survival_level.py <game folder> [output file]

A level only carries the enemies its own story needs. Survival is fought in
one arena, L05_A3 (Paavo Echo's), against everything in the game, so this
takes that level's file and adds the other enemies' records from the levels
that have them. The result goes to TDATA/Survival.clf in the game folder:
the Xbox's T: drive, where the port already keeps its own files. The game's
files are only read. survival.c loads it in place of L05_A3.clf during a
run, and without it falls back to the enemies L05_A3 has.

A .clf file is a 40-byte header, then blocks: "CDNE", a type (its four
letters reversed), a size, the data; a bare "CDNE" ends it. Most blocks are
the same in every level. The ones that hold an enemy's parts are lists:

  DBPY  models             DBOJ  object types, in DBPY's order
  OSCR  object scripts     PTGA  particle textures
  DBSS  sounds             PSAN  particle systems

A record that two levels share is the same in both, bytes and all, so
records can be copied as they are. What an enemy needs is what every level
that has it also has, less what the arena has already. (An enemy's sounds
and effects are not listed anywhere by enemy.)

The engine has room for 128 object types and writes past the end of its table
if a level has more. The arena's 83 and the enemies' 49 are too many, so what
only the story uses is left out: its people, its bombs and machinery, and the
bridge to the arena, which the story blows up. OBJS, the list of what stands
where in the level, loses the ones it has of those.

It has room for 128 weapon trails too (the streaks behind a swing, WTRL
blocks in the models), and all these would bring 167. The game's own levels
have 93 at most; without the Stone Drones' and the Armadillos' it is 84.
"""
import os
import struct
import sys

ARENA = "L05_A3"
OUTPUT = os.path.join("TDATA", "Survival.clf")
NEVIN = 0x2719              # his sword form, the one a level starts him in
SPOT = b"CenterOfArena"      # a marker of the level's own

# Object type ids: survival.c has the same list. L05_A3 already has the
# Armadillo (6529), the gun pod (4566) and the Paavo Echo (43D8). Not here:
# the gun turret (60E1), which has no hit points unless a level's script gives
# it some, so nothing kills it; and the last two bosses, which are part of
# their own levels.
ENEMIES = (
    0x60F1, 0x60F6,             # Plastid, elite
    0x2989, 0x6186,             # gun drone, elite
    0x41A9, 0x618B,             # grenade drone, elite
    0x2E88, 0x6190,             # laser drone, elite
    0x9F71,                     # Armadillo elite
    0x6566, 0xA1B4,             # Deflector, elite
    0x6533,                     # multi-stage drone
    0x2E66, 0x619A,             # stone drone, elite
    0x658D,                     # Mimic
    0x3286,                     # Gherran
)
MOST_TYPES = 128
STORY = {
    0x4103, 0x4108, 0x410D, 0x49E6, 0x4CE3, 0xADEE,     # Stome: gun, heads, shots
    0x33B7, 0x56CE, 0xD189, 0x3490,         # heads for the conversations
    0x5758, 0x6588,                         # the bomb and its beacon
    0x4D84, 0xCB22, 0xA016,                 # elevator, gunship, moving platform
    0x5ED2, 0xA293, 0x55B8, 0xA3FF,         # pressure plate, the first door, lasers
    0xA427, 0xA43B,                         # the bridge and its arch
    0x3FE0,                                 # the hidden extra
}
MOST_TRAILS = 93
NO_TRAILS = (0x2E66, 0x619A, 0x6529, 0x9F71)
# The music of a run: streamed, so only a name each.
MUSIC = (0xBB25, 0xBB1E, 0xBF4F, 0xB929, 0xD93A)
LISTS = ("OSCR", "PTGA", "DBPY", "DBOJ", "DBSS", "PSAN")
PSAN_SIZE = 436


class BadLevel(Exception):
    pass


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def p32(*v):
    return struct.pack("<%dI" % len(v), *v)


def cstr(b, o):
    e = b.index(b"\0", o)
    return bytes(b[o:e]), e + 1


def blocks(d):
    """[(type, offset of its header, data offset, size)] of a level file."""
    out, o = [], 40
    if d[:4] != b"FMER":
        raise BadLevel("no level header")
    while o + 4 < len(d):
        if d[o:o + 4] != b"CDNE":
            raise BadLevel("no block at %#x" % o)
        n = u32(d, o + 8)
        out.append((d[o + 4:o + 8][::-1].decode("latin1"), o, o + 12, n))
        o += 12 + n
    if d[o:] != b"CDNE":
        raise BadLevel("no end mark")
    return out


def model_end(b, o):
    """The end of the model file embedded at o."""
    if b[o:o + 4] != b"FMER":
        raise BadLevel("no model at %#x" % o)
    o += 40
    while b[o:o + 4] == b"CDNE":
        t = b[o + 4:o + 8]
        if len(t) < 4 or not all(32 <= c < 127 for c in t):
            return o + 4
        o += 12 + u32(b, o + 8)
    raise BadLevel("a model runs on at %#x" % o)


def trails(rec, drop=False):
    """How many weapon trails a DBPY record has, and the record; with drop,
    without them (many WTRL blocks have none: a 3 and a 0)."""
    _, start = cstr(rec, 5)
    out, n, o = [rec[:start + 44]], 0, start + 44
    while o + 8 <= len(rec):
        size = u32(rec, o + 8)
        block = rec[o:o + 12 + size]
        if rec[o + 4:o + 8] == b"LRTW" and u32(rec, o + 16):
            if drop:
                block = rec[o:o + 8] + p32(8, u32(rec, o + 12), 0)
            else:
                n += u32(rec, o + 16)
        out.append(block)
        o += 12 + size
    return n, b"".join(out) + rec[o:]


def records(kind, b, models=None):
    """[(key, record bytes)] of one list block, and what follows the list."""
    out = []
    if kind in ("OSCR", "PTGA"):            # name, size, data (PTGA: a flag first)
        o = 4
        for _ in range(u32(b, 0)):
            s = o
            name, o = cstr(b, o + (kind == "PTGA"))
            o += 4 + u32(b, o)
            out.append((name.lower(), b[s:o]))
    elif kind == "DBPY":                    # id, flag, name, number, model file
        o = 12
        for _ in range(u32(b, 8)):
            s = o
            _, o = cstr(b, o + 5)
            o = model_end(b, o + 4)
            out.append((u32(b, s), b[s:o]))
    elif kind == "DBOJ":                    # id, model id, ...: no size, but in
        if u32(b, 0) != len(models):        # the models' order
            raise BadLevel("objects and models differ in number")
        o, starts = 4, []
        for m in models:
            while u32(b, o + 4) != m or not 0 < u32(b, o) < 0x10000:
                o += 1
            starts.append(o)
            o += 8
        if starts and starts[0] != 4:
            raise BadLevel("objects do not start where they should")
        starts.append(len(b))
        out = [(u32(b, s), b[s:e]) for s, e in zip(starts, starts[1:])]
        o = len(b)
    elif kind == "DBSS":                    # id, flag, name, size, data; flag 1:
        o = 8                               # streamed, so no size or data
        for _ in range(u32(b, 4)):
            s = o
            _, o = cstr(b, o + 5)
            if b[s + 4] != 1:
                o += 4 + u32(b, o)
            out.append((u32(b, s), b[s:o]))
    else:                                   # PSAN: one size, then two name lists
        n = u32(b, 4)
        o = 8 + PSAN_SIZE * n
        out = [(u32(b, 8 + PSAN_SIZE * i), b[8 + PSAN_SIZE * i:8 + PSAN_SIZE * (i + 1)])
               for i in range(n)]
        names, extra = [], []
        k, o = u32(b, o), o + 4
        for _ in range(k):
            s, o = cstr(b, o)
            names.append(s)
        k, o = u32(b, o), o + 4
        for _ in range(k):
            i = u32(b, o)
            s, o = cstr(b, o + 4)
            extra.append((i, s))
        if o != len(b):
            raise BadLevel("PSAN ends early")
        return out, (names, extra)
    if o != len(b):
        raise BadLevel("%s ends early" % kind)
    return out, None


def placed(b):
    """[(type, record bytes)] of OBJS: a type, 32 bytes of where, its name, its
    own script's name, a byte."""
    o, out = 8, []
    for _ in range(u32(b, 4)):
        s = o
        _, o = cstr(b, o + 36)
        _, o = cstr(b, o)
        o += 1
        out.append((u32(b, s), b[s:o]))
    if u32(b, 0) != 1 or o != len(b):
        raise BadLevel("OBJS ends early")
    return out


def start_in_arena(recs):
    """Nevin's own record with the arena's middle for its place: the level
    starts him on the elevator far below, and the camera starts with him."""
    where = [r[4:36] for _, r in recs if cstr(r, 36)[0] == SPOT]
    if len(where) != 1 or sum(t == NEVIN for t, _ in recs) != 1:
        raise BadLevel("nowhere to start Nevin")
    return [(t, r[:4] + where[0] + r[36:] if t == NEVIN else r) for t, r in recs]


def read_level(path):
    with open(path, "rb") as f:
        d = f.read()
    at = {t: (o, n) for t, _, o, n in blocks(d)}
    lists, tail = {}, None
    for kind in LISTS:
        o, n = at[kind]
        models = [k for k, _ in lists["DBPY"]] if kind == "DBOJ" else None
        lists[kind], t = records(kind, d[o:o + n], models)
        tail = t or tail
    return d, lists, tail


def build(folder, enemies=ENEMIES):
    """The arena's level file with the enemies added."""
    files = sorted(f for f in os.listdir(folder) if f.lower().endswith(".clf"))
    arena = [f for f in files if f.lower() == ARENA.lower() + ".clf"]
    if not arena:
        raise BadLevel("no %s.clf in %s" % (ARENA, folder))
    base, lists, (names, extra) = read_level(os.path.join(folder, arena[0]))
    drop = STORY if enemies else set()
    keep = [k not in drop for k, _ in lists["DBOJ"]]
    for k in ("DBOJ", "DBPY"):
        lists[k] = [r for r, ok in zip(lists[k], keep) if ok]
    have = {k: {key for key, _ in lists[k]} for k in LISTS}

    needs, found = {}, {k: {} for k in LISTS}
    for f in files:
        if f == arena[0] or f.lower().startswith("menu"):
            continue
        _, other, (n2, e2) = read_level(os.path.join(folder, f))
        here = {k: {key for key, _ in other[k]} for k in LISTS}
        hit = [e for e in enemies if e in here["DBOJ"]]
        if enemies:
            for key, rec in other["DBSS"]:
                if key in MUSIC and key not in have["DBSS"]:
                    found["DBSS"].setdefault(key, bytes(rec))
        for e in hit:
            needs[e] = {k: needs[e][k] & here[k] for k in LISTS} if e in needs else here
        if hit:
            for k in LISTS:
                for key, rec in other[k]:
                    if key not in have[k]:
                        found[k].setdefault(key, bytes(rec))
            names += [n for n in n2 if n not in names]
            extra += [x for x in e2 if x not in extra]
    missing = [e for e in enemies if e not in needs]
    missing += [m for m in MUSIC if enemies and m not in found["DBSS"]]
    if missing:
        raise BadLevel("no level has " + ", ".join("%X" % e for e in missing))

    # The models and the objects are two lists in one order: add an object
    # with its model, which is the id after its own.
    add = {k: [] for k in LISTS}
    for e in enemies:
        for k in LISTS:
            if k != "DBPY":
                add[k] += sorted(x for x in needs[e][k] if x not in have[k]
                                 and not (k == "DBOJ" and x in drop))
                have[k] |= needs[e][k]
    add["DBSS"] += [m for m in MUSIC if m in found["DBSS"] and m not in have["DBSS"]]
    add["DBPY"] = [u32(found["DBOJ"][o], 4) for o in add["DBOJ"]]

    if len(lists["DBOJ"]) + len(add["DBOJ"]) > MOST_TYPES:
        raise BadLevel("too many object types")

    new = {}
    for k in LISTS:
        recs = [r for _, r in lists[k]] + [found[k][key] for key in add[k]]
        if k == "DBPY" and enemies:
            types = [key for key, _ in lists["DBOJ"]] + add["DBOJ"]
            recs = [trails(r, t in NO_TRAILS)[1] for t, r in zip(types, recs)]
            if sum(trails(r)[0] for r in recs) > MOST_TRAILS:
                raise BadLevel("too many weapon trails")
        body = b"".join(recs)
        if k in ("OSCR", "PTGA", "DBOJ"):
            new[k] = p32(len(recs)) + body
        elif k == "DBPY":
            new[k] = p32(0xDEADC0DE, 1, len(recs)) + body
        else:
            new[k] = p32(2, len(recs)) + body
    new["PSAN"] += p32(len(names)) + b"".join(n + b"\0" for n in names)
    new["PSAN"] += p32(len(extra)) + b"".join(p32(i) + n + b"\0" for i, n in extra)

    for t, _, o, n in blocks(base):
        if t == "OBJS":
            recs = start_in_arena(placed(base[o:o + n]))
            recs = [r for kind, r in recs if kind not in drop]
            new[t] = p32(1, len(recs)) + b"".join(recs)

    out = [base[:40]]
    for t, h, o, n in blocks(base):
        data = new.get(t)
        out.append(base[h:o + n] if data is None else base[h:h + 8] + p32(len(data)) + data)
    out.append(b"CDNE")
    return b"".join(out)


def find(folder, *names):
    """folder/names..., whatever the case of each name on disk."""
    for name in names:
        got = [f for f in os.listdir(folder) if f.lower() == name.lower()]
        if not got:
            raise BadLevel("no %s in %s" % (name, folder))
        folder = os.path.join(folder, got[0])
    return folder


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__.split("\n\n")[1])
    game = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) == 3 else os.path.join(game, OUTPUT)
    try:
        data = build(find(game, "ODB Data", "ODB MEDIA", "clf"))
        os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
        with open(out + ".new", "wb") as f:
            f.write(data)
        os.replace(out + ".new", out)
    except (BadLevel, OSError, struct.error, ValueError, KeyError) as e:
        sys.exit("survival's level was not made: %s" % e)
    print("%s: %.1f MB, %d enemies added" % (out, len(data) / 1e6, len(ENEMIES)))


if __name__ == "__main__":
    main()
