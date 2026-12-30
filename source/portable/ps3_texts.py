"""ps3_texts.py - Phantasy Star III: the texts of the story that are different from the original.

The GBA version has a second form of each text in which a name stands that the option NAMES changes, with new ends of lines where the names
are longer.  A few texts are corrected in it.  This file finds out to which text of the original each of them belongs.  build_portable.py
writes the result into ps3_other_texts.h, which collection/ps3_names.c includes.

The story is a row of texts.  Each begins at an even address with four bytes for the program (another text, and the flags of the story that
decide between the two), and ends with FC.  The GBA version keeps it upside down, so there it goes on towards lower addresses; it writes
1F for a space, and its author has corrected a few texts, so the places are not simply the same with another beginning.
"""
import difflib
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "ingame"))
import ps3_improved                                       # noqa: E402

STORY, STORY_END = 0x25F0A, 0x30C70                       # in the original
GBA_STORY, GBA_STORY_END = 0x080F8185, 0x080ED452
HEADER, END_OF_TEXT, FIRST_CONTROL_CODE = 4, 0xFC, 0xE0

# Tables of the GBA version, 32 bit words.  A text is named by the address of its first byte, the highest one.
WHOLE_TEXTS = 0x08E3AC10                                  # text, other text; ends with 0
ROWS_OF_TEXTS = 0x0905496C                                # lowest address, first address behind, lowest address of the other texts; ends with 0
STRETCHES, STRETCH_COUNT = 0x093D72F8, 95                 # the same, but looked up for every letter

DOOR_TEXT = 0x28738                                       # "The ... glows and you are inside!": see collection/ps3_tunnels.c

# The questions whom to marry, which the GBA version has in its program: two lines, now with a full stop behind both.
JAPANESE_CHOICES = {0x17EAC: b"I'll marry Marlena.\xF8I will marry Lena.\xFC", 0x17ED2: b"I will marry Lann.\xF8I will marry Lynn.\xFC",
                    0x17EF7: b"I will marry Laia.\xF8I will marry Luise.\xFC"}
CORRECTED_CHOICES = {0x17ED2: b"I will marry Thea.\xF8I will marry Sari.\xFC", 0x17EF7: b"I will marry Laya.\xF8I will marry Alair.\xFC"}


class GbaStory:
    def __init__(self, rom):
        self.rom = rom
        self.whole_texts = dict(self._table(WHOLE_TEXTS, 2))
        self.rows = list(self._table(ROWS_OF_TEXTS, 3))
        self.stretches = list(self._table(STRETCHES, 3, STRETCH_COUNT))

    def _table(self, address, width, count=None):
        """Rows of 32 bit words, up to a zero if there is no count."""
        while count is None or count > 0:
            at = address - 0x08000000
            row = tuple(int.from_bytes(self.rom[at + 4 * i:at + 4 * i + 4], "little") for i in range(width))
            if count is None and not row[0]:
                return
            yield row
            address += 4 * width
            count = count and count - 1

    def text(self, address, with_names=False):
        """The letters from here to the end of the text."""
        letters = bytearray()
        while not letters or letters[-1] != END_OF_TEXT:
            place = address
            for first, behind, other in self.stretches if with_names else ():
                if first <= place < behind:
                    place += other - first
                    break
            letter = self.rom[place - 0x08000000]
            letters.append(0x20 if letter == 0x1F else letter)
            address -= 1
        return bytes(letters)

    def texts(self, known_texts):
        """The addresses of the texts.  Where a corrected text has one letter more, there is no filling byte before the next one."""
        address = GBA_STORY
        while address > GBA_STORY_END:
            if not address & 1 and self.text(address - HEADER) not in known_texts:
                address -= 1
            yield address
            address -= HEADER + len(self.text(address - HEADER))

    def other_text(self, address):
        if address in self.whole_texts:
            return self.text(self.whole_texts[address] - HEADER)
        for first, behind, other in self.rows:
            if first <= address < behind:
                return self.text(address + other - first - HEADER)
        return self.text(address - HEADER, with_names=True)


def original_texts(image):
    address = STORY
    while address < STORY_END:
        address += address & 1
        end = image.index(END_OF_TEXT, address + HEADER) + 1
        yield address, image[address + HEADER:end]
        address = end


def length_of_headers(text):
    """Some texts have several headers, because the program begins at one or another of them.  Letters are 20 and more."""
    length = 0
    while text[length] < FIRST_CONTROL_CODE and min(text[length:length + HEADER]) < 0x20:
        length += HEADER
    return length


def pairs(gba, image):
    """For every text: (address of its first letter in the original, its letters there, address of the copy in the GBA version)."""
    original = list(original_texts(image))
    copy = list(gba.texts({text for _, text in original}))
    matcher = difflib.SequenceMatcher(None, [text for _, text in original], [gba.text(address - HEADER) for address in copy], autojunk=False)
    for what, first, last, copy_first, copy_last in matcher.get_opcodes():
        if last - first == copy_last - copy_first:        # one text is missing in the GBA version, and has no name in it
            for (address, text), copy_address in zip(original[first:last], copy[copy_first:copy_last]):
                headers = length_of_headers(text)
                yield address + HEADER + headers, text[headers:], copy_address


def other_texts(rom, image):
    """The texts for NAMES = JAPANESE and the corrected ones: two tables {address in the original: letters}."""
    gba = GbaStory(rom)
    japanese, corrected = dict(JAPANESE_CHOICES), dict(CORRECTED_CHOICES)
    for address, text, copy_address in pairs(gba, image):
        with_headers, other = gba.text(copy_address - HEADER), gba.other_text(copy_address)
        copy = with_headers[length_of_headers(with_headers):]
        if other != with_headers:
            japanese[address] = other[length_of_headers(other):]
        if copy != text and address != DOOR_TEXT:
            corrected[address] = copy
    return japanese, corrected


def improved_texts(rom, image):
    """SCRIPT: IMPROVED.  Two tables like the others: with the English names, and with the Japanese ones where that makes a difference."""
    gba, places, english, japanese = GbaStory(rom), {}, {}, {}
    for address, _, copy_address in pairs(gba, image):
        headers = length_of_headers(gba.text(copy_address - HEADER))
        for header in range(0, headers + 1, HEADER):      # each of them has words of its own here
            places[GBA_STORY - copy_address + header] = address - headers + header
    for distance, text in ps3_improved.read_texts():
        english[places[distance]] = ps3_improved.finished(text, False)
        with_names = ps3_improved.finished(text, True)
        if with_names != english[places[distance]]:
            japanese[places[distance]] = with_names
    return english, japanese


def write_header(rom, image, improved=False):
    """The C file as text.  Without the image of the original the tables have only one empty entry."""
    nothing = {0: bytes([END_OF_TEXT])}
    tables = {"japanese_texts": nothing, "corrected_texts": nothing}
    if image:
        tables = dict(zip(tables, other_texts(rom, image)))
    if improved:
        tables |= zip(("improved_texts", "improved_japanese_texts"), improved_texts(rom, image) if image else (nothing, nothing))
    lines, letters = ["/* made by ps3_texts.py - do not edit */"], b""
    for name, texts in tables.items():
        lines.append(f"static const struct OtherText {name}[] = {{")
        for address, text in sorted(texts.items()):
            lines.append(f"    {{ 0x{address:05X}, PS3_OTHER_TEXTS + {len(letters)} }},")
            letters += text
        lines.append("};")
    lines += ["static const uint8_t letters_of_other_texts[] = {",
              *("    " + ", ".join(map(str, letters[at:at + 32])) + "," for at in range(0, len(letters), 32)), "};"]
    return "\n".join(lines) + "\n"
