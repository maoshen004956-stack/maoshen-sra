"""MaoJam house band. Original GM arrangements written directly as SRA format B."""
from dataclasses import dataclass
from pathlib import Path
from struct import pack

DEST = Path(__file__).resolve().parents[2] / "Resources" / "Styles"
PPQ = 480
STEP = PPQ // 4
BASS, COMP, COUNTER, PAD, TOP, KIT = 1, 4, 5, 6, 7, 9
GROUPS = (range(6), range(6, 12), (12, 13), (14, 15), (16,), (17,))
STAGES = {
    "intro": (0, 6, 12, 14),
    "main": (1, 3, 7, 9),
    "fill": (2, 4, 8, 10, 16),
    "end": (5, 11, 13, 15),
    "break": (17,),
}
BARS = (1, 4, 1, 4, 1, 1, 2, 4, 1, 4, 1, 2, 2, 2, 4, 2, 1, 1)


@dataclass(frozen=True)
class Groove:
    name: str
    bpm: int
    # GM programs (zero-based). Standard kit always uses channel 10.
    voices: tuple
    # Sixteenth positions. Every second eighth can be swung up to a triplet.
    swing: int
    kick: tuple
    snare: tuple
    # (start, pitch index in bass shape, length)
    bass: tuple
    # (start, duration, velocity)
    comp: tuple
    # A responding figure used in B, C and D.
    answer: tuple
    beats: int = 4


BAND = [
    Groove(
        "Velvet Pop",
        98,
        (33, 4, 25, 49, 11),
        5,
        (0, 6, 8, 11),
        (4, 12),
        ((0, 0, 5.4), (6, 2, 1.4), (8, 0, 2.6), (11, 3, 2.6), (14, 2, 1.2)),
        ((0, 4.5, 72), (6, 1.5, 65), (8, 2.5, 62), (11, 3.6, 71)),
        ((2, 2), (4, 1), (7, 0), (10, 2), (13, 3), (15, 1)),
    ),
    Groove(
        "Moonlit Swing",
        132,
        (32, 0, 26, 48, 11),
        40,
        (0, 8),
        (4, 12),
        ((0, 0, 3.85), (4, 1, 3.7), (8, 2, 3.8), (12, 3, 3.7)),
        ((0, 1.8, 67), (6, 3.1, 72), (12, 1.5, 56)),
        ((0, 1), (4, 2), (8, 1), (12, 2)),
    ),
    Groove(
        "Coral Bossa",
        114,
        (32, 24, 4, 49, 11),
        0,
        (0, 6, 8, 14),
        (0, 6, 12),
        ((0, 0, 5.75), (6, 0, 1.5), (8, 2, 5.6), (14, 2, 1.6)),
        ((0, 2.1, 79), (3, 2.6, 70), (6, 2.4, 75), (10, 1.8, 66), (12, 2.5, 76)),
        ((2, 3), (5, 2), (11, 1), (14, 2)),
    ),
    Groove(
        "Pocket Funk",
        106,
        (34, 7, 28, 17, 62),
        11,
        (0, 3, 7, 8, 10, 14),
        (4, 12),
        (
            (0, 0, 2.4),
            (3, 3, 0.7),
            (5, 0, 0.75),
            (7, 2, 0.8),
            (8, 3, 1.6),
            (10, 0, 0.7),
            (14, 2, 0.65),
            (15, 3, 0.65),
        ),
        ((0, 1.2, 78), (3, 0.8, 72), (6, 1.1, 65), (9, 0.7, 66), (11, 0.85, 78), (14, 0.7, 71)),
        ((1, 2), (5, 1), (7, 2), (10, 3), (13, 1), (15, 2)),
    ),
    Groove(
        "Paper Ballad",
        74,
        (35, 0, 25, 48, 10),
        0,
        (0, 8, 10),
        (4, 12),
        ((0, 0, 7.4), (8, 0, 1.7), (10, 2, 5.6)),
        ((0, 7.6, 68), (8, 4.9, 63), (14, 1.6, 54)),
        ((0, 0), (2, 1), (4, 2), (6, 3), (8, 2), (10, 1), (12, 2), (14, 1)),
    ),
    Groove(
        "Skyline Rock",
        122,
        (34, 29, 27, 18, 30),
        0,
        (0, 2, 6, 8, 9, 14),
        (4, 12),
        (
            (0, 0, 1.8),
            (2, 0, 1.4),
            (4, 0, 1.7),
            (6, 2, 1.75),
            (8, 0, 1.8),
            (10, 0, 1.5),
            (12, 3, 1.65),
            (14, 2, 1.65),
        ),
        ((0, 3.7, 72), (4, 1.7, 61), (6, 1.7, 76), (8, 3.7, 71), (12, 1.5, 61), (14, 1.7, 78)),
        ((0, 0), (2, 2), (6, 1), (8, 0), (10, 2), (12, 3), (14, 2)),
    ),
    Groove(
        "Amber Waltz",
        102,
        (32, 0, 24, 48, 73),
        8,
        (0,),
        (4, 8),
        ((0, 0, 5.7), (6, 2, 5.6)),
        ((0, 2.8, 57), (4, 2.6, 70), (8, 2.9, 61)),
        ((0, 0), (2, 1), (4, 2), (6, 3), (8, 2), (10, 1)),
        3,
    ),
    Groove(
        "Neon Disco",
        120,
        (38, 4, 28, 50, 81),
        0,
        (0, 4, 8, 12),
        (4, 12),
        (
            (0, 0, 1.55),
            (2, 3, 1.2),
            (4, 0, 1.5),
            (6, 3, 1.1),
            (8, 0, 1.6),
            (10, 3, 1.1),
            (12, 0, 1.3),
            (14, 2, 0.8),
            (15, 3, 0.8),
        ),
        ((0, 3.6, 67), (6, 1.55, 72), (8, 3.7, 70), (14, 1.55, 76)),
        ((2, 2), (5, 1), (6, 2), (10, 1), (13, 2), (14, 3)),
    ),
    Groove(
        "Island Skank",
        82,
        (33, 27, 16, 4, 56),
        7,
        (8,),
        (8,),
        ((0, 0, 3.7), (5, 0, 1.4), (8, 2, 2.7), (11, 3, 2.5), (14, 2, 1.6)),
        ((2, 0.95, 82), (6, 0.95, 75), (10, 0.95, 85), (14, 0.95, 72)),
        ((1, 0), (3, 1), (5, 1), (7, 2), (9, 1), (11, 0), (13, 2), (15, 1)),
    ),
    Groove(
        "Copper Blues",
        92,
        (33, 0, 26, 17, 59),
        40,
        (0, 6, 8, 14),
        (4, 12),
        (
            (0, 0, 2.6),
            (2, 0, 1.2),
            (4, 1, 2.5),
            (6, 1, 1.2),
            (8, 2, 2.5),
            (10, 2, 1.2),
            (12, 1, 2.55),
            (14, 2, 1.25),
        ),
        ((0, 2, 76), (4, 1.7, 73), (6, 1.05, 57), (8, 2.1, 72), (12, 1.6, 78), (14, 1, 61)),
        ((2, 2), (6, 1), (10, 3), (14, 1)),
    ),
]


def vlq(v):
    out = [v & 127]
    while v > 127:
        v >>= 7
        out.insert(0, 128 | (v & 127))
    return bytes(out)


class Bar:
    def __init__(self, style, slot, pos, kind):
        self.s, self.pos, self.kind = style, pos, kind
        self.steps = style.beats * 4
        self.stage, self.level = next((k, a.index(slot)) for k, a in STAGES.items() if slot in a)
        self.last = pos == BARS[slot] - 1
        self.events = []
        self.notes = []
        self.id = style.name.split()[1]
        third = 3 if kind == 1 else 4
        self.low = [36, 36 + third, 43, 48, 48 + third]
        # A doubled root and real seventh in the seventh family let SRA
        # resolve ninths, altered dominants, maj7 and half-diminished chords.
        self.shape = (
            48,
            52 if kind != 1 else 51,
            55,
            58 if kind == 2 else 60,
            60,
            60 + third,
            67,
            70 if kind == 2 else 72,
        )
        self.chord = [self.shape[j] for j in (1, 2, 3, 4)] if kind == 2 else list(self.shape[1:4])
        if self.id == "Rock":
            self.chord = [48, 55, 60]
        self.limit = self.steps
        self.gain = 0
        self.seed = (BAND.index(style) + 1) * 111 + pos * 43 + slot * 37

    def human(self, step, channel, radius):
        return (self.seed + channel * 11 + int(step * 17)) % (2 * radius + 1) - radius

    def tick(self, step):
        # Bend adjacent sixteenths linearly around the displaced eighth.
        off = 1 - abs((step % 4) - 2) / 2
        return round(STEP * (step + off * self.s.swing / 60))

    def note(self, ch, pitch, t, dur, v, delay=0):
        if t >= self.limit:
            return
        # Deterministic microtiming. All three harmony tracks share the
        # identical envelope so a live chord change stays phase aligned.
        start = max(0, self.tick(t) + delay + (self.human(t, ch, 4) if t else 0))
        end = min(self.tick(min(t + dur, self.limit)) - 2, self.steps * STEP - 1)
        if end <= start:
            return
        v = max(15, min(121, v + self.human(t, ch, 3) + self.gain))
        self.notes.append((start, end, ch, pitch, v))

    def materialize(self):
        active = {}
        for start, end, ch, pitch, v in sorted(self.notes):
            previous = active.get((ch, pitch))
            if previous and previous[1][0] >= start:
                # One active voice per pitch/channel, even on a retrigger.
                if previous[0][0] == start:
                    previous[0][2][2] = max(v, previous[0][2][2])
                    continue
                previous[1][0] = start - 1
            on = [start, 2, [0x90 + ch, pitch, v]]
            off = [end, 1, [0x80 + ch, pitch, 0]]
            active[ch, pitch] = on, off
            self.events.extend([on, off])
        return sorted(self.events, key=lambda evt: (evt[0], evt[1]))

    def kit(self, pitch, t, v, dur=0.55):
        self.note(KIT, pitch, t, dur, v)

    def hit(self, ch, keys, t, length, v, spread=3):
        for i, key in enumerate(keys):
            self.note(ch, key, t, length, v - 4 + 3 * i, i * spread)

    def init(self):
        # Balance the different GM patches on the bundled GeneralUser bank.
        trim = {
            "Disco": 0.855,
            "Rock": 0.91,
            "Blues": 0.965,
            "Skank": 1.05,
            "Waltz": 1.04,
            "Swing": 1.025,
            "Bossa": 1.02,
        }.get(self.id, 1)
        for ch, prog, vol, pan in zip(
            (BASS, COMP, COUNTER, PAD, TOP, KIT),
            self.s.voices + (0,),
            (110, 96, 83, 70, 74, 106),
            (64, 53, 82, 69, 47, 64),
        ):
            for cc, value in (
                (110, 64 if ch in (COMP, PAD) else 0),
                (111, 127 if ch != BASS else 0),
                (7, round(vol * trim)),
                (10, pan),
            ):
                self.events.append([0, 0, [0xB0 + ch, cc, value]])
            self.events.append([0, 0, [0xC0 + ch, prog]])

    def rhythm(self):
        end, g = self.steps, self.id
        pulse = 1 if g == "Funk" and self.level else 2
        if g in ("Ballad", "Skank", "Swing", "Waltz"):
            pulse = 4 if self.level < 2 else 2
        if g == "Bossa":
            pulse = 2
        for p in range(0, end, pulse):
            if g == "Swing":
                self.kit(51, p, 74 if p % 4 == 0 else 52, 1.55)
                if pulse == 4 and p % 8 == 4:
                    self.kit(51, p + 2, 52, 1)
            elif g == "Bossa":
                self.kit(69 if self.level else 42, p, 58 if p % 4 == 2 else 38)
            elif g == "Disco" and p % 4 == 2:
                self.kit(46, p, 71, 1.7)
            elif self.level >= 2 and p == end - 2 and g in ("Rock", "Pop", "Blues", "Funk"):
                self.kit(46, p, 66, 1.5)
            else:
                self.kit(42, p, (62, 32, 48, 39)[p % 4] - (13 if g in ("Ballad", "Waltz") else 0))
        for p in self.s.kick:
            v = 107 if p % 4 == 0 else 88
            if g in ("Swing", "Bossa", "Waltz", "Ballad"):
                v -= 27
            self.kit(36, p, v)
        for p in self.s.snare:
            if g in ("Bossa", "Skank", "Waltz") or (g in ("Ballad", "Pop") and not self.level):
                self.kit(37, p, 76 if g != "Waltz" else 53)
            elif g == "Swing":
                self.kit(44, p, 73)
            else:
                self.kit(38, p, 102 if g in ("Funk", "Rock") else 90)
                if g == "Disco" or self.level == 3 and g == "Pop":
                    self.kit(39, p, 73)
        if g == "Swing":
            self.kit(38, (6, 10, 14, 2)[self.pos % 4], 61)
        elif g == "Bossa":
            self.kit(64, 8, 63)
            self.kit(63, 14 if self.pos % 2 else 10, 52)
        elif g == "Skank":
            for p in (2, 6, 10, 14):
                self.kit(44, p, 66)
        if self.level >= 1 and g in ("Pop", "Funk", "Blues", "Rock"):
            self.kit(38, (9, 3, 7, 11)[self.pos % 4], 39)
        if self.level >= 2 and g in ("Disco", "Bossa", "Rock", "Pop", "Waltz", "Ballad"):
            for p in range(2, end, 4):
                self.kit(54, p, 46)
        if self.level >= 2 and self.pos == 0 and g in ("Disco", "Rock", "Pop", "Blues"):
            self.kit(49, 0, 77, 3)
        if self.pos == 3 and g in ("Rock", "Funk", "Pop", "Ballad", "Disco", "Skank", "Waltz"):
            self.kit(45, end - 2, 68)
            self.kit(50, end - 1, 67)

    def harmony(self):
        g = self.id
        for p, i, dur in self.s.bass:
            if self.pos % 2 and p >= self.steps - 4:
                i = 1 if i == 2 else 2
            if self.pos == 2 and p == 8 and g in ("Swing", "Pop", "Bossa", "Rock"):
                i = 3
            self.note(BASS, self.low[i], p, dur, 98 if not p else (88 if p % 4 == 0 else 79))
        comp = self.s.comp
        if self.pos % 2:
            if g == "Swing":
                comp = ((2, 2.6, 65), (8, 2.7, 73), (14, 1.4, 68))
            if g == "Bossa":
                comp = ((2, 1.7, 78), (4, 2.7, 66), (7, 2, 75), (10, 2.4, 66), (14, 1.7, 76))
            if g == "Pop":
                comp = ((0, 5, 70), (7, 2, 63), (10, 2.4, 67), (14, 1.5, 63))
        shape = self.chord[:]
        if g != "Rock" and (self.pos in (1, 2) or self.level == 2):
            shape = shape[1:] + [shape[0] + 12]
        for t, dur, v in comp:
            self.hit(COMP, shape, t, dur, v, 8 if g in ("Rock", "Bossa", "Skank") else 3)
        if self.level >= 1 or g == "Ballad":
            for p, j in self.s.answer:
                pitch = self.shape[(0, 2, 4, 5)[j]]
                if g in ("Disco", "Funk", "Swing", "Blues", "Skank"):
                    self.hit(
                        COUNTER,
                        [self.shape[4], self.shape[5 if j % 2 else 6]],
                        p,
                        0.66 if g in ("Disco", "Funk", "Skank") else 1.2,
                        59,
                        6,
                    )
                else:
                    self.note(
                        COUNTER, pitch, p, 2.5 if g == "Ballad" else 1.65, 64 if p % 4 == 0 else 55
                    )
        if self.level >= 2:
            if g in ("Funk", "Swing", "Blues"):
                self.hit(PAD, shape[-2:], self.steps - 6, 4.85, 51)
            else:
                self.hit(PAD, [55, 60, self.shape[5]], 0, self.steps - 0.2, 56)
        if self.level >= 3 and (self.pos % 2 or self.stage == "intro"):
            for offset, j in ((6, 6), (4, 5), (2, 4)):
                self.note(TOP, self.shape[j], self.steps - offset, 1.5, 64)

    def build(self):
        self.init()
        end = self.steps
        if self.stage == "end" and self.last:
            self.kit(36, 0, 108)
            self.kit(49 if self.level else 51, 0, 76, 5)
            self.note(BASS, 36, 0, end * 0.63, 101)
            self.hit(COMP, self.chord, 0, end * 0.7, 83, 7)
            if self.level:
                self.hit(PAD, [55, 60, self.shape[5]], 0, end * 0.75, 55)
                self.note(TOP, 72, 2, 4, 65)
        elif self.stage == "break":
            self.kit(36, 0, 112)
            self.kit(39, 0, 84)
            self.hit(COMP, self.chord, 0, 1.65, 92)
            self.note(BASS, 36, 0, 1.75, 104)
            self.kit(37, end - 2, 68)
        else:
            pickup = self.stage == "fill" or self.stage == "intro" and self.last
            if self.stage == "end" or pickup:
                self.limit = end - 4 - 2 * min(2, self.level)
            if self.stage == "intro" and not self.last:
                self.gain = -10 + self.pos * 3
                self.harmony()
                if self.pos > 0:
                    self.rhythm()
                else:
                    self.kit(36, 0, 86)
                    for t in range(0, end, 4):
                        self.kit(44, t, 63)
            else:
                self.rhythm()
                self.harmony()
            if pickup or self.stage == "end":
                start = self.limit
                self.limit = end
                self.note(BASS, 43, start, 1.55, 90)
                self.hit(COMP, self.chord, start, 1.65, 66)
                figure = (
                    ((0, 38), (2, 45)),
                    ((0, 38), (1, 38), (2, 50), (4, 45), (5, 41)),
                    ((0, 38), (2, 36), (3, 38), (4, 47), (6, 43)),
                    ((0, 50), (1, 48), (2, 47), (3, 45), (4, 38), (5, 38), (6, 36), (7, 41)),
                    ((0, 36), (3, 37), (4, 36), (6, 38), (7, 38)),
                )[self.level]
                for t, pitch in figure:
                    self.kit(pitch, start + t, 84 if t % 2 == 0 else 66)
                if self.level and self.stage != "end":
                    self.note(BASS, 48, end - 2, 1.6, 80)
                    self.kit(46, end - 2, 57, 1.6)
        return self.materialize()


def song(groove):
    track = bytearray()

    def meta(tag, data, dt=0):
        track.extend(vlq(dt) + bytes((255, tag)) + vlq(len(data)) + data)

    meta(3, ("MaoJam | " + groove.name).encode("ascii"))
    meta(0x51, round(60000000 / groove.bpm).to_bytes(3, "big"))
    meta(0x58, bytes((groove.beats, 2, 24, 8)))
    meta(0x7F, b"SRA" + pack(">21H", groove.bpm, 4, groove.beats, *BARS))
    bar = PPQ * groove.beats
    now, boundary = 0, bar
    for group in GROUPS:
        for kind in range(3):
            for slot in group:
                for pos in range(BARS[slot]):
                    events = Bar(groove, slot, pos, kind).build()
                    assert events[0][0] == 0 and events[-1][0] < bar
                    for tick, _, message in events:
                        assert all(0 <= d <= 127 for d in message[1:])
                        new = boundary + tick
                        assert 0 <= new - now <= 16383
                        track.extend(vlq(new - now) + bytes(message))
                        now = new
                    boundary += bar
    meta(0x2F, b"", boundary - now)
    return pack(">4sI3H4sI", b"MThd", 6, 0, 1, PPQ, b"MTrk", len(track)) + track


if __name__ == "__main__":
    DEST.mkdir(parents=True, exist_ok=True)
    for index, groove in enumerate(BAND, 1):
        dest = DEST / f"{index:02d} {groove.name}.mid"
        dest.write_bytes(song(groove))
        print(dest.name, groove.bpm, f"{groove.beats}/4", dest.stat().st_size, "bytes")
