"""battle_choice - what the battles of Phantasy Star IV look like: four choices that do not depend on each other, and one exception.

    backgrounds  mainline: the battlefields squeezed to the GBA's screen     stage26: a part of them at full size
    enemies      mainline: ordinary enemies at three quarters                stage26: at full size
    bosses       the same choice for the bosses of the story
    party        resized: the party at three quarters (mainline)             scaled: at full size (stage26)
    edge         the battlefield of The Edge, the last dungeon: mainline, stage26, or inherit = as the other battlefields

The presets "mainline" and "stage26" are the two ROMs as they always were, byte for byte: for them nothing here changes the build.

Ordinary enemies, the party, and the places and sizes of all effects belong together: they are what the whole layout of a fight is made
for.  Therefore `enemies` and `party` must agree, and they also say on which lane the ROM is built (lane()):

    both of Mainline   on Mainline.  Battlefields and bosses may be those of either side.  Then each fight takes one of two renderers: mixed.py
    both of Stage26    on Stage26.   The battlefields may be those of either side.  Bosses are those of Stage26

Who is a boss?  The data of the original decide, see bosses().
"""
import dataclasses
import itertools

from window import fields

MAINLINE, STAGE26, INHERIT, RESIZED, SCALED = "mainline", "stage26", "inherit", "resized", "scaled"
SIDES = (MAINLINE, STAGE26)
# other words for the same: the party's sizes under the names of the lanes
PARTY_WORDS = {RESIZED: RESIZED, MAINLINE: RESIZED, SCALED: SCALED, STAGE26: SCALED}


@dataclasses.dataclass(frozen=True)
class Choice:
    backgrounds: str = MAINLINE
    enemies: str = MAINLINE
    party: str = RESIZED
    bosses: str = MAINLINE
    edge: str = INHERIT

    def __post_init__(self):
        for name, allowed in (("backgrounds", SIDES), ("enemies", SIDES), ("bosses", SIDES), ("party", (RESIZED, SCALED)),
                              ("edge", (*SIDES, INHERIT))):
            if getattr(self, name) not in allowed:
                raise ValueError(f"{name}: {getattr(self, name)!r} is not one of {', '.join(allowed)}")

    @property
    def edge_side(self):
        return self.backgrounds if self.edge == INHERIT else self.edge

    def lane(self):
        """The lane it is built on.  ValueError if this combination does not exist."""
        full = self.enemies == STAGE26
        if full != (self.party == SCALED):
            raise ValueError("ordinary enemies and the party must have the same size: a fight has one layout for both")
        if full and self.bosses != STAGE26:
            raise ValueError("small bosses among full-size enemies do not exist")
        return "STAGE26" if full else "MAINLINE"

    def full_size_fields(self):
        """Numbers of the battlefields that are shown as in Stage26."""
        chosen = set(range(fields.COUNT)) if self.backgrounds == STAGE26 else set()
        chosen.discard(fields.THE_EDGE)
        return chosen | ({fields.THE_EDGE} if self.edge_side == STAGE26 else set())

    def is_lane(self, lane):
        """Is this what the lane always was?"""
        wanted = PRESETS["mainline" if lane == "MAINLINE" else "stage26"]
        return dataclasses.replace(self, edge=self.edge_side) == dataclasses.replace(wanted, edge=wanted.edge_side)

    def name(self):
        """The preset that this is, or its label."""
        for name, preset in PRESETS.items():
            if dataclasses.replace(self, edge=self.edge_side) == dataclasses.replace(preset, edge=preset.edge_side):
                return name
        return self.label()

    def label(self):
        """For the name of the file: m or s for battlefields, enemies, party, bosses and The Edge."""
        return "bg{}-en{}-pt{}-bo{}-ed{}".format(*(word[0] for word in (
            self.backgrounds, self.enemies, {RESIZED: MAINLINE, SCALED: STAGE26}[self.party], self.bosses, self.edge_side)))


PRESETS = {
    "mainline": Choice(MAINLINE, MAINLINE, RESIZED, MAINLINE),
    "stage26": Choice(STAGE26, STAGE26, SCALED, STAGE26),
    # the owner's choice of 28 December 2026: everything at the size of Stage26, but The Edge with Mainline's calm colours.  Igglanova has
    # her full size in the story, too
    "merged-experiment": Choice(STAGE26, STAGE26, SCALED, STAGE26, MAINLINE),
    # the battlefields and bosses of Stage26, but ordinary enemies and the party as small as in Mainline
    "proportional": Choice(STAGE26, MAINLINE, RESIZED, STAGE26, MAINLINE),
}


def every_combination():
    """All that exist (Choice.lane), The Edge as Mainline or as Stage26."""
    result = []
    for parts in itertools.product(SIDES, SIDES, (RESIZED, SCALED), SIDES, SIDES):
        choice = Choice(*parts)
        try:
            choice.lane()
        except ValueError:
            continue
        result.append(choice)
    return result


# ---- who is a boss ----

EVENT_GROUPS, RANDOM_GROUPS = 0x284F7C, (0x283E6C, 0x2842BC, 0x28471C, 0x284B8C)       # packed lists of the original
FIRST_KIND, KIND_COUNT = 7, 4                           # in a group: the first kind (every other byte), and how many
IGGLANOVA, GUILGENOVA = 12, 13                          # bosses, although each also leads one group of ordinary fights
LATER_FORMS = (134, 135, 140)                           # Profound Darkness 2 and 3, and Zio again: no group names them


def groups(rom, at):
    data, at = fields.kosinski(fields.original(rom, at, 0x1200), 0), 0
    result = []
    while (end := data.find(0xFF, at)) >= 0:
        group = data[at:end]
        if len(group) > FIRST_KIND:
            result.append(tuple(group[FIRST_KIND::2][:group[KIND_COUNT]]))
        at = end + 1
    return result


def bosses(rom):
    """Whom the story lets fight alone, and nobody meets by chance.  Three Dominators or four Prophallus are not bosses: at full size they
    would not fit side by side between Mainline's places."""
    by_chance = {kind for at in RANDOM_GROUPS for group in groups(rom, at) for kind in group}
    alone = {group[0] for group in groups(rom, EVENT_GROUPS) if len(group) == 1}
    return frozenset(alone - by_chance | {IGGLANOVA, GUILGENOVA, *LATER_FORMS})


def helpers(rom, chosen):
    """{(kind, places)} of all groups that lead with one of these and have somebody else in it"""
    every = [group for at in (EVENT_GROUPS, *RANDOM_GROUPS) for group in groups(rom, at)]
    return {group for group in every if set(group) & chosen and set(group) - chosen}


def from_arguments(args):
    """Command line -> Choice, or None for the usual pair of lanes."""
    single = {"backgrounds": args.battle_backgrounds, "enemies": args.normal_enemies, "bosses": args.bosses, "edge": args.edge_backgrounds,
              "party": PARTY_WORDS.get(args.party_render_size)}
    single = {name: value for name, value in single.items() if value}
    if not args.preset and not single:
        return None
    return dataclasses.replace(PRESETS[args.preset or "mainline"], **single)
