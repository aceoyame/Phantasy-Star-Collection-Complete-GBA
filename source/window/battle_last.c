/*
 * battle_last.c - the last battle: the waves behind the Profound Darkness, and how it changes its form.
 *
 * In the original its sky consists of upright stripes with stars, and every line stands a little further to the left or to the right,
 * so that waves run down the screen.  In our picture 24 colours stand side by side, again and again, the same in all 90 lines of the
 * sky (battle_background.c); which colours these are changes after each line, while the screen is drawn (DMA 0).  So the waves need
 * no drawing at all, only a table with 24 colours for each line.  Every picture begins with the first line of the table again; that
 * is done in the interrupt of the picture chip (battle.s: wave_interrupt), because the game itself is sometimes late.
 */
#include "battle.h"

#define SCREEN_COLOURS ((volatile u16 *)0x05000000)
#define WAVE_TABLE ((u16 (*)[WAVE_DOTS])0x0203DB00)     /* 90 lines; the end of the room that is used while unpacking */
#define DMA0_CONTROL (*(volatile u32 *)0x040000B8)
#define INTERRUPT_HANDLER (*(volatile u32 *)0x03007FFC)
extern const u32 wave_interrupt[];
enum { FIRST_GLOWING = 10 };
enum { SINE = 0x423CC };                                /* the original's table for half a wave: 128 bytes, 0 to 127 and back */

/* The 24 colours of one line, from a place in the row where they stand twice. */
FAST_IN_WIDE_FIGHTS void copy_colours(u32 *to, const u16 *from)
{
    u32 n = WAVE_DOTS / 2;
    if ((u32)from & 2) {                                /* not at the beginning of a word */
        const u32 *words = (const u32 *)(from + 1);
        u32 last = *from;
        for (; n; n--) {
            u32 next = *words++;
            *to++ = last | next << 16;
            last = next >> 16;
        }
    } else {
        const u32 *words = (const u32 *)from;
        for (; n; n--)
            *to++ = *words++;
    }
}

/* Divisions take long on this processor; these are right for all numbers up to 255 and 383. */
#define THIRD(x) ((x) * 171 >> 9)
#define MODULO_24(x) ((x) - 24 * ((x) * 171 >> 12))

/* Where the row of colours begins in a line.  In the original the sine moves on by 4 with every line and by 1 with every frame.  If the
 * dots of this line stand further to the right (change of form), the colours have to go back to the left. */
static u32 shift_of_line(u32 line)
{
    u32 angle = FIGHT->wave_time + 4 * (line + THIRD(line));
    int sine = byte_at(SINE + (angle & 127)) * 3;       /* three quarters of its 16 dots */
    int way = (angle & 128 ? sine >> 5 : -sine >> 5) - FIGHT->sky_moves[line];
    way = way > 0 ? WAVE_DOTS - way : -way;
    return way >= WAVE_DOTS ? way - WAVE_DOTS : way;
}

/* Every line is computed in every other frame, because it moves on by a dot in every third one at most; all of them if there are new
 * colours. */
static void compute_line(u32 line)
{
    /* The fast room holds copy_colours only in a fight with a wide enemy (prepare_fast_room).  Others have this sky too -
     * Prophallus - and there it runs where it stands: calling into the fast room would end in the middle of another routine. */
    void (*copy_them)(u32 *, const u16 *) = copy_colours;
    if (wide_kind())
        copy_them = WIDE_IN_FAST_ROOM(copy_colours);
    copy_them((u32 *)WAVE_TABLE[line], FIGHT->wave_colours[MODULO_24(line)] + shift_of_line(line));
}

static void compute_lines(u32 first, u32 step)
{
    for (u32 line = first; line < WAVE_LINES; line += step)
        compute_line(line);
}

/* The battlefield has new colours. */
void wave_colours(void)
{
    if (!FIGHT->waves)
        return;
    for (u32 row = 0; row < WAVE_ROWS; row++)
        for (u32 x = 0; x < WAVE_DOTS; x++)
            FIGHT->wave_colours[row][x] = FIGHT->wave_colours[row][x + WAVE_DOTS] = PALETTE[LINE_BACKGROUND + FIGHT->wave[row][x]];
    compute_lines(0, 1);
}

/* The battlefield is unpacked. */
void prepare_waves(void)
{
    FIGHT->waves = 1;
    for (u32 line = 0; line < WAVE_LINES; line++)
        FIGHT->sky_moves[line] = 0;
    background_colours();
    FIGHT->handler = INTERRUPT_HANDLER;
    INTERRUPT_HANDLER = (u32)wave_interrupt;
}

/* The hair of the third form and the ground around it glow: three of its colours, a step every four frames. */
static void glow(void)
{
    static const u16 greens[6] = {0x0AC6, 0x08A4, 0x0682, 0x0460, 0x0682, 0x08A4};
    if (wide_kind() != PROFOUND_DARKNESS + 2 || FIGHT->flashing || FIGHT->wave_time & 3)
        return;
    u32 step = FIGHT->wave_time / 4;
    for (u32 i = 0; i < 3; i++)
        PALETTE[ENEMY_LINE(0) + FIRST_GLOWING + i] = SCREEN_COLOURS[ENEMY_LINE(0) + FIRST_GLOWING + i] = gba_colour(greens[(step + 5 * i) % 6]);
}

/* Between two pictures. */
void next_wave(void)
{
    if (!FIGHT->waves)
        return;
    FIGHT->wave_time++;
    glow();
    compute_lines(FIGHT->wave_time & 1, 2);
}

/* The fight is over, or the game fades the whole screen: the sky keeps the colours of its first line. */
void stop_waves(void)
{
    if (!FIGHT_IS_OURS || !FIGHT->waves)
        return;
    FIGHT->waves = 0;
    INTERRUPT_HANDLER = FIGHT->handler;
    DMA0_CONTROL = 0;
    for (u32 i = 0; i < WAVE_DOTS; i++)
        PALETTE[LINE_WAVES + i] = SCREEN_COLOURS[LINE_WAVES + i] = WAVE_TABLE[0][i];
}

/* ==== the change of form ==== */

/*
 * The Profound Darkness has three forms.  When the first one appears, its lines sway far to the left and to the right, and come to rest
 * while the white screen becomes darker.  When it is weak, its own turn is spent on becoming the next one (skills 67 and 68): it grows
 * dark, then line after line of it begins to fly away sideways, faster than the eye can follow; meanwhile it becomes another one, whose
 * lines come to rest one after the other, from the bottom to the top; and it grows bright again.
 *
 * It stands in the background in the picture memory (battle_enemies.c), and the lines go from there to the screen, each one at its own
 * place.  The sky does not move with them: its colours in this line move the other way.
 */
enum { FIRST_CHANGE = 0x67, SECOND_CHANGE = 0x68 };     /* skills */
enum { SPEEDS = 0x2FA1E, LINES_OF_SKY = 120 };          /* the original's table: dots in each frame, for 120 lines; then it begins again */
enum { ALL_LINES = 192, BETWEEN = 172, FRAMES = 2 * ALL_LINES + BETWEEN, ROUND = 512 };         /* lines of the original; dots after which a line comes back */
enum { SOUND_OF_FLYING = 0xDD, SOUND_SILENCE = 0xF6, SOUND_SECOND_FORM = 0xED, MUSIC_THIRD_FORM = 0xB4, BRIGHTNESS_TIME = 8 };
enum { SWAY_FRAMES = 189, SWAY_LESS = 62, SWAY_BEGIN = 68 };

#define LOAD_ENEMY ((void (*)(u32, u8 *))0x08C1B634)    /* fills his record */
#define PREPARE_MOVING_PARTS ((void (*)(u8 *, u32))0x08836F38)
#define SHOW_SPRITES ((void (*)(u8 *, u32))(0x087FDBAC | 1))
#define SCREEN ((u16 *)0x06000000)

void play(u32 sound)
{
    SOUND_WANTED[0] = sound;
    PLAY(sound);
}

/* The enemy's colours, so many of seven steps darker than they are, and at least as bright as FIGHT->white. */
static void enemy_brightness(u32 kind, u32 darker)
{
    static const u8 bright[8] = {0, 4, 9, 13, 18, 22, 27, 31};
    const u16 *colours = (const u16 *)0x08D4523C + 16 * kind;
    for (u32 i = 1; i < 16; i++) {
        u32 result = 0;
        for (u32 part = 0; part < 15; part += 5) {
            u32 level = ((colours[i] >> part & 31) * 7 + 15) / 31;
            level = level > darker ? level - darker : 0;
            result |= bright[level > FIGHT->white ? level : FIGHT->white] << part;
        }
        PALETTE[ENEMY_LINE(0) + i] = result;
    }
    FIGHT->new_colours |= 1;
}

static void copy(u16 *to, const u16 *from, u32 halfwords)
{
    *(volatile u32 *)0x040000D4 = (u32)from;
    *(volatile u32 *)0x040000D8 = (u32)to;
    *(volatile u32 *)0x040000DC = 0x80000000 | halfwords;
}

/*
 * A line of the picture on the screen, so many dots further to the right (even, 0 to 382).  Lines of the original are 512 dots wide,
 * three quarters of that are 384: behind the 240 dots of the picture there are 144 more, which show only sky, or nothing.
 */
enum { AROUND = ROUND * 3 / 4, BESIDE = AROUND - SCREEN_W };
#define LINE_BESIDE(line) ((u16 *)FIGHT->behind[1] + ((line) < WAVE_LINES ? 0 : BESIDE / 2))

static void prepare_lines(void)
{
    for (u32 x = 0; x < BESIDE; x += 2) {
        LINE_BESIDE(0)[x / 2] = (LINE_WAVES + MODULO_24(x)) * 0x0101 + 0x0100;
        LINE_BESIDE(WAVE_LINES)[x / 2] = LINE_BACKGROUND * 0x0101;
    }
}

static void place_line(u32 line, u32 right)
{
    u16 *to = SCREEN + line * (SCREEN_W / 2);
    u32 at = right ? AROUND - right : 0;

    for (u32 missing = SCREEN_W; missing; ) {
        const u16 *from = at < SCREEN_W ? (const u16 *)BACKGROUND_LINE(line) + at / 2 : LINE_BESIDE(line) + (at - SCREEN_W) / 2;
        u32 count = (at < SCREEN_W ? SCREEN_W : AROUND) - at;
        if (count > missing)
            count = missing;
        copy(to, from, count / 2);
        to += count / 2;
        missing -= count;
        at += count;
        if (at == AROUND)
            at = 0;
    }
    if (line < WAVE_LINES) {
        FIGHT->sky_moves[line] = MODULO_24(right);
        compute_line(line);
    }
}

/* Line of the original, counted from the beginning of the sky or from its end. */
static u32 number_of_line(u32 line)
{
    u32 number = line + THIRD(line);
    return number < LINES_OF_SKY ? number : number - LINES_OF_SKY;
}

/* The game calls this when the first picture of a fight is there; nothing happens if it is another enemy. */
void take_shape(void *party, u32 members, u8 *enemies)
{
    (void)party, (void)members;
    if (!enemies || ENEMY_COUNT != 1 || enemies[KIND] != PROFOUND_DARKNESS)
        return;
    FIGHT->flashing = 1;                                /* its colours belong to us now */
    prepare_lines();
    for (u32 frame = 0; frame < SWAY_FRAMES; frame++) {
        if (frame % BRIGHTNESS_TIME == 6 && FIGHT->white) {
            FIGHT->white--;
            enemy_brightness(PROFOUND_DARKNESS, 0);
            background_colours();
            FIGHT->new_colours |= BACKGROUND_FLASHES;
        }
        WAIT_FOR_PICTURE();
        int less = frame > SWAY_LESS ? frame - SWAY_LESS : 0;
        for (u32 line = 0; line < PARTY_END; line++) {
            u32 angle = SWAY_BEGIN + 2 * frame + 4 * number_of_line(line);
            int way = byte_at(SINE + (angle & 127)) - less;
            way = way > 0 ? way * 3 / 4 & ~1 : 0;
            place_line(line, way && angle & 128 ? ROUND * 3 / 4 - way : way);
        }
    }
    FIGHT->flashing = 0;
    FIGHT->party_is_away = 0;
}

static void become(u8 *enemies, u32 place, u32 kind)
{
    LOAD_ENEMY(kind, enemies + 62 * place);
    PREPARE_MOVING_PARTS(enemies, ENEMY_COUNT);
    *(volatile u8 *)(0x02028F74 + place) = 0;           /* nothing of the old one is waiting any more */
    *(volatile u8 *)0x02028D03 = 0;
    *(volatile u8 *)0x02028D13 &= ~(1 << place);
    *(volatile u8 *)0x02028F96 &= ~(1 << place);
    *(volatile u32 *)0x0202402C = 0;
    WAIT_FOR_PICTURE();
    unpack_background((FIGHT->background & 0xFF) - 1);
    prepare_enemies();
    FIGHT->flashing = 1;
    WAIT_FOR_PICTURE();
    draw_wide_enemy_into_background();
}

/* The game asks us before each action of an enemy.  Returns 0 if this is not a change of form. */
int change_form(void *party, u32 members, u8 *enemies, u32 place, u32 skill)
{
    u32 kind = enemies[62 * place + KIND];
    zio_acts(kind, skill);
    s16 *right = (s16 *)FIGHT->behind[0];               /* for each line; nobody else needs this room now */

    if (!(kind == PROFOUND_DARKNESS && skill == FIRST_CHANGE) && !(kind == PROFOUND_DARKNESS + 1 && skill == SECOND_CHANGE))
        return 0;
    if (skill == SECOND_CHANGE)
        play(SOUND_SILENCE);
    FIGHT->flashing = 1;
    prepare_lines();
    WAIT_FOR_PICTURE();
    for (u32 line = 0; line < PARTY_END; line++) {      /* without the party */
        right[line] = 0;
        place_line(line, 0);
    }
    for (int frame = -2 * BRIGHTNESS_TIME; frame < FRAMES + BRIGHTNESS_TIME; frame++) {
        if (frame % 4 == 0 && frame < FRAMES - BRIGHTNESS_TIME)
            play(SOUND_OF_FLYING);
        if (frame == -BRIGHTNESS_TIME || frame == 0)
            enemy_brightness(kind, frame ? 1 : 2);
        if (frame == FRAMES / 2) {
            become(enemies, place, ++kind);
            enemy_brightness(kind, 2);
        }
        if (frame == FRAMES)
            play(skill == SECOND_CHANGE ? MUSIC_THIRD_FORM : SOUND_SECOND_FORM);
        WAIT_FOR_PICTURE();
        for (u32 line = 0; frame > 0 && frame <= FRAMES && line < PARTY_END; line++) {
            int number = line + THIRD(line), rests = !right[line];
            int flies = number < frame && number <= FRAMES - frame;
            if (flies ? (int)(line ^ frame) & 1 : rests)    /* so many lines take longer than a frame: each one moves in every other frame */
                continue;
            right[line] = flies ? right[line] + 2 * (s16)half_at(SPEEDS + 2 * number_of_line(line)) : 0;
            place_line(line, (right[line] & (ROUND - 1)) * 3 / 4 & ~1);
        }
    }
    if (skill == SECOND_CHANGE)
        SOUND_WANTED[1] = SOUND_SECOND_FORM;
    enemy_brightness(kind, 1);
    for (u32 i = 0; i < BRIGHTNESS_TIME; i++)
        WAIT_FOR_PICTURE();
    enemy_brightness(kind, 0);
    FIGHT->flashing = 0;
    NEW_PICTURE(party, members, enemies, place, NOBODY);
    SHOW_PICTURE();
    SHOW_SPRITES(enemies, 0);
    return 1;
}
