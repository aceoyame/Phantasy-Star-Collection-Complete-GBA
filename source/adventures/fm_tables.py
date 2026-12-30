"""The tables of the FM engine, computed.  Three of them go into fm_engine.s as text, the feedback waves into the ROM.

The FM chip in short: six channels with four operators each.  An operator is a sine wave with a volume that follows an
envelope.  Its output either goes to the loudspeaker (then it is a "carrier") or changes the phase of another operator (a
"modulator").  Which operator does what is one of eight patterns, the "algorithm" of the channel.
"""
import math
import struct

ALGORITHMS = 8
OPERATORS = 4
NONE, A, B, MIX = 0, 1, 2, 3                              # where an operator reads and writes: buffer A, buffer B, the mix
WRITE, ADD_TO_MIX, ADD, FIRST_IN_MIX = 0, 1, 2, 3         # how it writes

# per algorithm and operator (in the order S1 S2 S3 S4): modulated by, written to, how
ROUTES = [
    [(NONE, A, WRITE), (A, B, WRITE), (B, A, WRITE), (A, MIX, ADD_TO_MIX)],                       # S1 -> S2 -> S3 -> S4 ->
    [(NONE, A, WRITE), (NONE, A, ADD), (A, B, WRITE), (B, MIX, ADD_TO_MIX)],                      # (S1 + S2) -> S3 -> S4 ->
    [(NONE, A, WRITE), (NONE, B, WRITE), (B, A, ADD), (A, MIX, ADD_TO_MIX)],                      # (S1 + (S2 -> S3)) -> S4 ->
    [(NONE, A, WRITE), (A, B, WRITE), (NONE, B, ADD), (B, MIX, ADD_TO_MIX)],                      # ((S1 -> S2) + S3) -> S4 ->
    [(NONE, A, WRITE), (A, MIX, ADD_TO_MIX), (NONE, B, WRITE), (B, MIX, ADD_TO_MIX)],             # S1 -> S2 ->  and  S3 -> S4 ->
    [(NONE, A, WRITE), (A, MIX, ADD_TO_MIX), (A, MIX, ADD_TO_MIX), (A, MIX, ADD_TO_MIX)],         # S1 -> S2, S3, S4 ->
    [(NONE, A, WRITE), (A, MIX, ADD_TO_MIX), (NONE, MIX, ADD_TO_MIX), (NONE, MIX, ADD_TO_MIX)],   # S1 -> S2 ->, S3 ->, S4 ->
    [(NONE, MIX, ADD_TO_MIX)] * 4,                                                                # four carriers
    # algorithms 4 and 1 of three instruments whose carriers are filtered: the sum stays in buffer A
    [(NONE, A, WRITE), (A, A, WRITE), (NONE, B, WRITE), (B, A, ADD)],
    [(NONE, A, WRITE), (NONE, A, ADD), (A, B, WRITE), (B, A, WRITE)],
]
CARRIERS = [0b1000, 0b1000, 0b1000, 0b1000, 0b1010, 0b1110, 0b1110, 0b1111]                       # bit 0 = S1

# The number of the loop in fm_engine.s ("jobs") for (source, destination, how).  "feedback" = operator 1, which can modulate itself.
LOOPS = {
    (NONE, A, WRITE): 1, (NONE, B, WRITE): 2, (NONE, A, ADD): 3, (NONE, B, ADD): 4, (NONE, MIX, ADD_TO_MIX): 5,
    (NONE, MIX, FIRST_IN_MIX): 6, ("feedback", A, WRITE): 7, ("feedback", MIX, ADD_TO_MIX): 8,
    ("feedback", MIX, FIRST_IN_MIX): 9, (A, B, WRITE): 10, (B, A, WRITE): 11, (A, A, WRITE): 12, (B, A, ADD): 13,
    (A, MIX, ADD_TO_MIX): 14, (B, MIX, ADD_TO_MIX): 15, (A, MIX, FIRST_IN_MIX): 16, (B, MIX, FIRST_IN_MIX): 17,
}


def channel_program(algorithm, audible, first_channel):
    """The work for one channel as four bytes, first job in the lowest byte: operator step in bits 6-7, loop number * 3.

    audible: bit 3 = operator 1 ... bit 0 = operator 4.  Operators that nobody hears are left out; whoever they would have
    modulated then runs without modulation.  first_channel: this channel is the first one in the mix buffer.
    """
    jobs = []
    empty = set()                                         # buffers that nobody has written
    previous = 0
    heard = False
    for operator, (source, target, how) in enumerate(ROUTES[algorithm]):
        if not audible >> (3 - operator) & 1:
            if how == WRITE:
                empty.add(target)
            continue
        if how == ADD and target in empty:
            how = WRITE
        if source in empty:
            source = NONE
        if target == MIX:
            heard = True
            if first_channel:
                how, first_channel = FIRST_IN_MIX, False
        if operator == 0:
            source = "feedback"
        jobs.append((operator - previous) << 6 | LOOPS[source, target, how] * 3)
        previous = operator
        if how == WRITE:
            empty.discard(target)
    if algorithm >= ALGORITHMS:
        heard = A not in empty
    return sum(job << 8 * place for place, job in enumerate(jobs)) if heard else 0


def _lines(name, kind, values, per_line=16):
    """An assembler table."""
    rows = [values[at:at + per_line] for at in range(0, len(values), per_line)]
    return f"{name}:\n" + "".join(f"    {kind} {','.join(row)}\n" for row in rows)


def gain_mantissas():
    """32767 * 2^(-i/64): 64 steps down to the half.  The rest of the volume is a shift."""
    return [round(32767 * 2 ** (-step / 64)) for step in range(64)]


def fast_tables():
    """Tables that fm_engine.s reads relative to its own place in fast memory."""
    # from which gain on an operator is worth computing: 128 for a carrier, 48 for a modulator; S1 in the highest byte
    thresholds = [sum((128 if CARRIERS[algorithm] >> operator & 1 else 48) << (24 - 8 * operator)
                      for operator in range(OPERATORS)) for algorithm in range(ALGORITHMS)]
    return (_lines("thrtab", ".word", [f"0x{value:08x}" for value in thresholds], 8)
            + _lines("gmant", ".hword", [str(value) for value in gain_mantissas()]))


def slow_tables():
    """Tables in the ROM."""
    # 2^33 / n for blocks of n = 4, 8 ... 64 samples; the first two do not fit exactly
    reciprocals = [0, 0x7FFFFFFF] + [-(-(1 << 33) // samples) for samples in range(8, 68, 4)]

    # the detune of the chip: how much it adds to the frequency number, per key code (32) and detune value (0-3)
    fine = (16, 17, 19, 20, 22, 24, 27, 29)
    detune = []
    for key_code in range(32):
        code = min(key_code, 28)
        detune.append(0)
        for extra in (0, 2, 3):
            octave = (code >> 2) + 9 + extra
            detune.append(fine[(octave & 1) << 2 | code & 3] >> (9 - (octave >> 1)))

    text = ".global recip,prog_first,prog_add,detune\n"
    text += _lines("recip", ".word", [f"0x{value:08x}" for value in reciprocals], 8)
    text += _lines("detune", ".byte", [str(value) for value in detune])
    for name, first in (("prog_first", True), ("prog_add", False)):
        text += _lines(name, ".word", [f"0x{channel_program(algorithm, audible, first):08x}"
                                       for algorithm in range(len(ROUTES)) for audible in range(16)], 8)
    return text


def feedback_waves():
    """What comes out of an operator that modulates itself: 21 waves of 512 numbers, four depths per octave from 0.1 on.

    The loop of the chip is computed at 128 samples per wave for 40 waves; the last 20 are averaged, because at larger
    depths the loop swings between two states.
    """
    samples, depths_per_octave, waves, points = 128, 4, 40, 512
    result = bytearray()
    for row in range(21):
        depth = 0.1 * 2 ** (row / depths_per_octave)
        before, before_that = 0.0, 0.0
        average = [0.0] * samples
        for time in range(samples * waves):
            now = math.sin(2 * math.pi * time / samples + depth * (before + before_that) / 2)
            before, before_that = now, before
            if time >= samples * waves // 2:
                average[time % samples] += now / (waves / 2)
        average.append(average[0])
        for point in range(points):
            place = (point + 0.5) / points * samples
            left = int(place)
            value = average[left] + (average[left + 1] - average[left]) * (place - left)
            result += struct.pack("<h", round(value * 8191))
    return bytes(result)
