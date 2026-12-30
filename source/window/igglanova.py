"""igglanova - the first boss at full size also where the story lets the party meet her (battle.c, IGGLANOVA_TOO)."""
from rompatch import words

SETTINGS, SOURCES = ("-DIGGLANOVA_TOO",), ("battle_igglanova.s",)

# Where the game asks "is this Igglanova's fight in the story?" for the rules and not for the picture: she calls back her Xanafalgues.
# These numbers are the address of EVENT_FIGHT; they become that of NOT_IGGLANOVAS_FIGHT.
EVENT_FIGHT, NOT_IGGLANOVAS_FIGHT = 0x02028D04, 0x0203ABF8
RULES = (0x0866BF84, 0x087FE674, 0x087FE7F0, 0x08C1F038, 0x08CD3E04, 0x0884ED48, 0x090524EC)


def apply(rom, address):
    rom.replace(0x08804258, words(0x090502A0), words(address["battlefield_number_entry"]))
    for at in RULES:
        rom.replace(at, words(EVENT_FIGHT), words(NOT_IGGLANOVAS_FIGHT))
