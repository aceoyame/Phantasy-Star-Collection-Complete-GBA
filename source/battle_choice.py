"""battle_choice - what the battles of Phantasy Star IV look like: four choices that do not depend on each other, and one exception.

    backgrounds  resized: the battlefields squeezed to the GBA's screen     scaled: a part of them at full size
    enemies      resized: ordinary enemies at three quarters                scaled: at full size
    bosses       the same choice for the bosses of the story
    party        resized: the party at three quarters (resized)             scaled: at full size (scaled)
    edge         the battlefield of The Edge, the last dungeon: resized, scaled, or inherit = as the other battlefields

The presets "resized" and "scaled" are the two ROMs as they always were, byte for byte: for them nothing here changes the build.

Ordinary enemies, the party, and the places and sizes of all effects belong together: they are what the whole layout of a fight is made
for.  Therefore `enemies` and `party` must agree, and they also say on which lane the ROM is built (lane()):

    both of Resized   on Resized.  Battlefields and bosses may be those of either side.  Then each fight takes one of two renderers: mixed.py
    both of Scaled    on Scaled.   The battlefields may be those of either side.  Bosses are those of Scaled

Who is a boss?  The data of the original decide, see bosses().
"""
import dataclasses
import itertools

from window import fields

RESIZED, SCALED, INHERIT = "resized", "scaled", "inherit"
SIDES = (RESIZED, SCALED)
# other words for the same: the party's sizes under the names of the lanes
PARTY_WORDS = {side: side for side in SIDES}


@dataclasses.dataclass(frozen=True)
class Choice:
    backgrounds: str = RESIZED
    enemies: str = RESIZED
    party: str = RESIZED
    bosses: str = RESIZED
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
        full = self.enemies == SCALED
        if full != (self.party == SCALED):
            raise ValueError("ordinary enemies and the party must have the same size: a fight has one layout for both")
        if full and self.bosses != SCALED:
            raise ValueError("small bosses among full-size enemies do not exist")
        return "SCALED" if full else "RESIZED"

    def full_size_fields(self):
        """Numbers of the battlefields that are shown as in Scaled."""
        chosen = set(range(fields.COUNT)) if self.backgrounds == SCALED else set()
        chosen.discard(fields.THE_EDGE)
        return chosen | ({fields.THE_EDGE} if self.edge_side == SCALED else set())

    def is_lane(self, lane):
        """Is this what the lane always was?"""
        wanted = PRESETS["resized" if lane == "RESIZED" else "scaled"]
        return dataclasses.replace(self, edge=self.edge_side) == dataclasses.replace(wanted, edge=wanted.edge_side)

    def name(self):
        """The preset that this is, or its label."""
        for name, preset in PRESETS.items():
            if dataclasses.replace(self, edge=self.edge_side) == dataclasses.replace(preset, edge=preset.edge_side):
                return name
        return self.label()

    def label(self):
        """For the name of the file: r or s for battlefields, enemies, party, bosses and The Edge."""
        return "bg{}-en{}-pt{}-bo{}-ed{}".format(*(word[0] for word in (
            self.backgrounds, self.enemies, self.party, self.bosses, self.edge_side)))


PRESETS = {
    "resized": Choice(RESIZED, RESIZED, RESIZED, RESIZED),
    "scaled": Choice(SCALED, SCALED, SCALED, SCALED),
    # the owner's choice of 28 December 2026: everything at the size of Scaled, but The Edge with Resized's calm colours.  Igglanova has
    # her full size in the story, too
    "merged-experiment": Choice(SCALED, SCALED, SCALED, SCALED, RESIZED),
    # the battlefields and bosses of Scaled, but ordinary enemies and the party as small as in Resized
    "proportional": Choice(SCALED, RESIZED, RESIZED, SCALED, RESIZED),
}


def every_combination():
    """All that exist (Choice.lane), The Edge as Resized or as Scaled."""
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
    would not fit side by side between Resized's places."""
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
    return dataclasses.replace(PRESETS[args.preset or "resized"], **single)
