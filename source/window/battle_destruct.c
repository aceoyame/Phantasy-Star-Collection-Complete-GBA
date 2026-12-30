/*
 * battle_destruct.c - Stage26 combination effects hooked around 0x0866AAF8 (0x087F8574):
 *
 *   DESTRUCT (14) - matches BattleObj_Destruct in ps4.asm (line 82676):
 *     - Uses the resident 9-frame OBJ sheet through orb_picture() so an
 *       enemy redraw cannot overwrite part of the orb.
 *     - 31-tick lead, then the original party maps. The orb brightens in seven
 *       steps from tick 31, then holds the last step to the first flash at 54.
 *       16 white phases and 15 light blue phases of three ticks each, then
 *       a seven-step fade. The native tick-30 sound is a separate cue.
 *
 *   SHOOTINSTR (7) - partial IV-20 fix:
 *     - Applies the deep crimson cave tint measured from the original game (R kept, G->0, B/6)
 *       during the combination burst and restores the normal palette when it finishes.
 *
 *   GRANDCROSS (5) - IV-20 radiant cross burst + enemy white flash:
 *     - Unpacks the original 31-tile Nemesis cross burst (PLC $1B[2], 0x24F2FE, reversed inside the
 *       GBA ROM at 0x08958E54) and plays the 11-step symmetric sequence of loc_25F30E (0,1,2,0,1,2,
 *       0,1,2,1,0) using exact Genesis colours (0x0EEE, 0x0EC6, 0x0E80) in unused slots 0x71..0x73.
 *     - Flashes all enemies pure white via flash(0x0F) for 15 frames at impact (frames 24..38),
 *       and restores both the cross area and enemy colours cleanly afterwards.
 *
 * FIGHT->destruct packs (combo_id << 24) | frame (1-based; 0 = inactive) so FightMemory size
 * stays unchanged.
 *
 * Still open (needs sprite/tile porting from Genesis data):
 *   - SHOOTINSTR twin fireball sprites.
 */
#include "battle.h"

#define SCREEN_COLOURS ((volatile u16 *)0x05000000)
#define VRAM_WORDS ((volatile u16 *)0x06000000)
#define TILES ((u32 *)0x0203B000)                         /* shared unpack scratch buffer (battle_background.c) */
#define TILE_CODES ((u16 *)0x0203EC00)

enum {
    GRANDCROSS = 5,
    SHOOTINSTR = 7,
    DESTRUCT = 14,
    MEGID_SOUND = 0xCD,            /* confirmed in GBA combo sound callback at 0x08840038 */
    WHITE_FLASH = 0x0EEE,          /* original 12-bit Genesis white */
    LIGHT_BLUE_FLASH = 0x0EC6,     /* original 12-bit Genesis light blue */
    ORB_PAL_BASE=0x71, ORB_CX=120, ORB_CY=62,
    FRAMES_OF_BRIGHTEN = 3,        /* loc_3FD64: move.w #2, $1C(a4) */
    FRAMES_OF_A_COLOUR = 3,        /* loc_3FDB2: move.w #2, $1C(a4) */
    FRAMES_OF_FADE_OUT = 5,        /* loc_3FDF0: move.w #4, $1C(a4) */
    BRIGHTEN_STEPS = 7,
    POSE_START = 31, FIRST_FLASH = 54,
    WHITE_FLASHES = 16,
    TOTAL_COLOUR_PHASES = WHITE_FLASHES * 2 - 1,              /* 16 white + 15 light blue = 31 phases */
    FLASH_FRAMES = TOTAL_COLOUR_PHASES * FRAMES_OF_A_COLOUR,
    FADE_STEPS = 7,
    FADE_FRAMES = FADE_STEPS * FRAMES_OF_FADE_OUT,    
    FLASH_END = FIRST_FLASH + FLASH_FRAMES,
    SEQUENCE_END = FLASH_END + FADE_FRAMES,
    GC_ART = 0x24F2FE,                                        /* PLC $1B[2]: 31 Nemesis XOR tiles */
    GC_TILES = 31,
    GC_BOX_W = 160,
    GC_BOX_H = 96,
    GC_X0 = ORB_CX - GC_BOX_W / 2,
    GC_Y0 = ORB_CY - GC_BOX_H / 2,
    GC_STEP_FRAMES = 4,
    GC_SEQ_LEN = 11,
    GC_END = GC_SEQ_LEN * GC_STEP_FRAMES,                     /* 44 frames */
    GC_FLASH_START = 24,
    GC_FLASH_END = 39,                                        /* 15-frame white flash (24..38) */
    FRAME_MASK = 0x00FFFFFFu
};

/* One quadrant piece of loc_25F30E (mirrored across all 4 quadrants around the center). */
struct GcPiece { u8 dx, dy, w, h, tile; };
static const struct GcPiece GC_P0[2] = { {  8,  0, 2, 1,  0 }, {  0,  0, 1, 2,  2 } };
static const struct GcPiece GC_P1[3] = { { 16,  0, 4, 1,  4 }, {  0,  0, 2, 2,  8 }, {  0, 16, 1, 2, 12 } };
static const struct GcPiece GC_P2[4] = { { 48,  0, 4, 1, 14 }, { 24,  0, 3, 1, 18 }, {  0,  0, 3, 2, 21 }, {  0, 16, 1, 4, 27 } };
static const u8 GC_SEQ[11] = { 0, 1, 2, 0, 1, 2, 0, 1, 2, 1, 0 };

/* 087F8564..68 places three further arguments on the stack. Passing only r0-r3
 * makes 0866AB06..0A interpret this wrapper's saved registers as battle data. */
typedef u32 (*CheckRoutine)(u32, u32, u32, u32, u32, const u32 *, u32);
#define GAME_CHECK ((CheckRoutine)(0x0866AAF8 | 1))  /* game's combination check/runner; r3 = combo id */

static u32 pack_state(u32 combo, u32 frame)
{
    return (combo << 24) | (frame & FRAME_MASK);
}

static void init_gc_palette(void)
{
    static const u16 colours[3] = { 0x0EEE, 0x0EC6, 0x0E80 };  /* index 1=white, 10=cyan, 11=deep blue */
    for (u32 i = 0; i < 3; i++)
        PALETTE[ORB_PAL_BASE + i] = SCREEN_COLOURS[ORB_PAL_BASE + i] = gba_colour(colours[i]);
}

/* The cross is at most 160 wide for the middle 32 rows and just 16
 * wide above and below them. Pack those rows into 6144 bytes. The old
 * 160 x 96 rectangle clobbered WAVE_TABLE in the final battle. */
enum { GC_ARM = 32, GC_STEM = 16, GC_INSET = (GC_BOX_W - GC_STEM) / 2,
       GC_BYTES = GC_ARM * (GC_BOX_W + 2 * GC_STEM) };
_Static_assert(0x0203C000 + GC_BYTES <= 0x0203DB00, "cross hits wave table");

static u32 inset(u32 y) { return y >= GC_ARM && y < 2 * GC_ARM ? 0 : GC_INSET; }
static u8 *gc_line(u8 *buf, u32 y)
{
    if (y < GC_ARM) return buf + y * GC_STEM;
    if (y < 2 * GC_ARM) return buf + GC_ARM * GC_STEM + (y - GC_ARM) * GC_BOX_W;
    return buf + GC_ARM * GC_BOX_W + (y - GC_ARM) * GC_STEM;
}

static void stamp_gc_piece(u8 *buf, int dx, int dy, u32 w, u32 h, u32 tile0, int hf, int vf)
{
    int base_x = (GC_BOX_W / 2) + dx;
    int base_y = (GC_BOX_H / 2) + dy;

    for (u32 tx = 0; tx < w; tx++) {
        for (u32 ty = 0; ty < h; ty++) {
            u32 ti = tile0 + tx * h + ty;
            if (ti >= GC_TILES)
                continue;
            const u32 *rows = &TILES[ti * 8];
            int dx0 = base_x + (int)(hf ? (w - 1 - tx) : tx) * 8;
            int dy0 = base_y + (int)(vf ? (h - 1 - ty) : ty) * 8;
            for (u32 py = 0; py < 8; py++) {
                int y = dy0 + (int)py;
                if ((u32)y >= GC_BOX_H)
                    continue;
                u32 row = rows[vf ? 7 - py : py];
                int left = (int)inset(y);
                if (dx0 < left || dx0 + 8 > GC_BOX_W - left) continue;
                u8 *dst = gc_line(buf, y) + (dx0 - left);
                for (u32 px = 0; px < 8; px++) {
                    u32 sx = hf ? 7 - px : px;
                    u32 idx = (row >> (sx * 4)) & 15;
                    if (idx == 1)
                        dst[px] = (u8)ORB_PAL_BASE;
                    else if (idx == 10 || idx == 11)
                        dst[px] = (u8)(ORB_PAL_BASE + (idx - 9));
                }
            }
        }
    }
}

static void copy_gc(u8 *buf, int seed)
{
    for (u32 y = 0; y < GC_BOX_H; y++) {
        u32 left = inset(y);
        u32 off = (GC_Y0 + y) * SCREEN_W + GC_X0 + left;
        const u32 *src = (const u32 *)(PAGE + off);
        volatile u32 *dst = (volatile u32 *)(0x06000000 + off);
        if (buf) {
            u32 *line = (u32 *)gc_line(buf,y);
            if (seed) dst = line;
            else src = line;
        }
        for (u32 i = 0; i < (GC_BOX_W - left * 2) / 4; i++) dst[i] = src[i];
    }
}
static void restore_gc_area(void) { copy_gc(0,0); }

static void draw_gc_frame(u32 frame_idx)
{
    const struct GcPiece *pieces = (frame_idx == 0) ? GC_P0 : (frame_idx == 1) ? GC_P1 : GC_P2;
    u32 count = (frame_idx == 0) ? 2 : (frame_idx == 1) ? 3 : 4;
    u8 *buf = (u8 *)0x0203C000;
    copy_gc(buf,1);
    for (u32 i = 0; i < count; i++) {
        const struct GcPiece *p = &pieces[i];
        int pw = (int)p->w * 8, ph = (int)p->h * 8;
        int rx = (int)p->dx, ry = (int)p->dy;
        stamp_gc_piece(buf, -rx - pw, -ry - ph, p->w, p->h, p->tile, 0, 0);
        stamp_gc_piece(buf,      rx, -ry - ph, p->w, p->h, p->tile, 1, 0);
        stamp_gc_piece(buf, -rx - pw,     ry, p->w, p->h, p->tile, 0, 1);
        stamp_gc_piece(buf,      rx,      ry, p->w, p->h, p->tile, 1, 1);
    }
    copy_gc(buf,0);
}

/* Paint battlefield palette slots 1..13 with one 12-bit Genesis colour (0x0BGR). */
static void paint(u32 colour)
{
    u16 gba = gba_colour(colour);
    for (u32 i = 1; i <= 13; i++)
        PALETTE[LINE_BACKGROUND + i] = gba;
    FIGHT->new_colours |= BACKGROUND_FLASHES;
}

/* Blend battlefield slots 1..13 between original palette (white_weight = 0) and white (white_weight = steps). */
static void paint_blend(u32 white_weight, u32 steps)
{
    u32 base_weight = steps - white_weight;
    u16 white_gba = gba_colour(WHITE_FLASH);
    u32 wr = white_gba & 31, wg = white_gba >> 5 & 31, wb = white_gba >> 10 & 31;

    background_colours();
    for (u32 i = 1; i <= 13; i++) {
        u16 base = PALETTE[LINE_BACKGROUND + i];
        u32 br = base & 31, bg = base >> 5 & 31, bb = base >> 10 & 31;
        u32 r = (br * base_weight + wr * white_weight) / steps;
        u32 g = (bg * base_weight + wg * white_weight) / steps;
        u32 b = (bb * base_weight + wb * white_weight) / steps;
        PALETTE[LINE_BACKGROUND + i] = (u16)(r | g << 5 | b << 10);
    }
    FIGHT->new_colours |= BACKGROUND_FLASHES;
}

/* Apply the crimson cave tint measured from the original SHOOTINSTR (R kept, G=0, B/6). */
static void paint_red_tint(void)
{
    background_colours();
    for (u32 i = 1; i <= 13; i++) {
        u16 base = PALETTE[LINE_BACKGROUND + i];
        u32 br = base & 31, bb = base >> 10 & 31;
        PALETTE[LINE_BACKGROUND + i] = (u16)(br | (bb / 6) << 10);
    }
    FIGHT->new_colours |= BACKGROUND_FLASHES;
}

static void begin_combo(u32 combination)
{
    FIGHT->destruct = pack_state(combination, 1);
    if (combination == SHOOTINSTR)
        paint_red_tint();
}

/* loc_3FD38 selects map +0A on the fighter's art list (+0E for Wren).
 * The normal Stage26 tile drawer can render each one at its own party
 * position by giving it that map for the current idle cache entry.
 * Invalidate each borrowed entry immediately. The eighth row of the
 * status panel and all non-party colours are left alone. */
static void party_pose(int cast)
{
    static const int centre[5]={120,72,168,24,216};
    const u8 *fighters=*(const u8 *const volatile *)0x02024048;
    const u32 n=*(const volatile u32 *)0x0202404C;
    if (!fighters || n>5) return;
    for (u32 slot=0;slot<n;slot++) {
        if (!(FIGHT->casting & (1u<<slot))) continue;
        u32 who=fighters[62*slot+KIND];
        if (who>=11) continue;
        u32 list=0x825E + half_at(0x825E + 2*who);
        struct Pose *p=&FIGHT->poses[slot];
        int left=centre[slot]-24;
        for (int y=PARTY_TOP;y<PARTY_END;y++) {
            u8 *row=PAGE+y*SCREEN_W+left;
            const u8 *bg=(const u8 *)BACKGROUND_LINE(y)+left;
            for (int x=0;x<48;x++) if ((row[x]&0xF0)==LINE_WINDOWS) row[x]=bg[x];
        }
        p->who=0;
        if (cast) {
            get_map_slowly(long_at(list+(who==7?14:10)),0,p->cells,42);
            p->who=who+1;
            p->pose=0;
        }
        draw_party_member(slot,who);
        p->who=0;
    }
    const u32 *src=(const u32 *)(PAGE+PARTY_TOP*SCREEN_W);
    volatile u32 *dst=(volatile u32 *)(0x06000000+PARTY_TOP*SCREEN_W);
    for (u32 i=0;i<(PARTY_END-PARTY_TOP)*SCREEN_W/4;i++) dst[i]=src[i];
}

static void end_combo(void)
{
    u32 state = FIGHT->destruct;
    if (!state)
        return;
    u32 combo = state >> 24;
    FIGHT->destruct = 0;
    if (combo == GRANDCROSS) {
        restore_gc_area();
        flash(0);
    } else {
        if (combo == DESTRUCT) {
            if ((state & FRAME_MASK)>POSE_START) party_pose(0);
            orb_picture(9);
        }
        background_colours();
        FIGHT->new_colours |= BACKGROUND_FLASHES;
    }
}

/* Hook replacing the direct call to 0x0866AAF8 at 0x087F8574 (Stage26 only). */
u32 check_combination(u32 a, u32 b, u32 c, u32 combination, u32 target, const u32 *slots, u32 count)
{
    u32 result;

    if (combination == DESTRUCT || combination == SHOOTINSTR || combination == GRANDCROSS)
        begin_combo(combination);
    FIGHT->casting = 0;
    if (count <= 5 && slots) {
        for (u32 i = 0; i < count; i++)
            if (slots[i] < 5) FIGHT->casting |= 1u << slots[i];
    }
    FIGHT->current_combo = combination;
    result = GAME_CHECK(a, b, c, combination, target, slots, count);
    end_combo();
    FIGHT->current_combo = FIGHT->casting = 0;
    return result;
}

/* Called once per frame from show_colours() while a fight is active. */
void next_destruct_colours(void)
{
    u32 state = FIGHT->destruct;

    if (!state)
        return;
    u32 combo = state >> 24;
    u32 frame = state & FRAME_MASK;
    u32 t = frame - 1;

    if (combo == SHOOTINSTR) {
        paint_red_tint();
        FIGHT->destruct = pack_state(combo, frame + 1);
        return;
    }

    if (combo == GRANDCROSS) {
        if (t == 0) {
            get_tiles(GC_ART, GC_TILES, TILES, TILE_CODES);
            init_gc_palette();
        }
        if (t == GC_FLASH_START)
            flash(0x0F);
        else if (t == GC_FLASH_END)
            flash(0);
        if (t >= GC_END) {
            restore_gc_area();
            flash(0);
            FIGHT->destruct = 0;
            return;
        }
        if (!(t % GC_STEP_FRAMES)) draw_gc_frame(GC_SEQ[t / GC_STEP_FRAMES]);
        FIGHT->destruct = pack_state(combo, frame + 1);
        return;
    }

    /* DESTRUCT (14) */
    if (t < POSE_START) {
        FIGHT->destruct=pack_state(combo,frame+1);
        return;
    }
    if (t == POSE_START) {
        party_pose(1);

    }
    if (t >= SEQUENCE_END) {
        end_combo();
        return;
    }
    if (t < FIRST_FLASH) {
        u32 elapsed=t-POSE_START;
        u32 step=elapsed / FRAMES_OF_BRIGHTEN;
        if (step < BRIGHTEN_STEPS && elapsed % FRAMES_OF_BRIGHTEN == 0) {
            paint_blend(step+1,BRIGHTEN_STEPS);
            orb_picture(step);
        }
    } else if (t < FLASH_END) {
        u32 elapsed=t-FIRST_FLASH;
        if (elapsed % FRAMES_OF_A_COLOUR == 0) {
            u32 blue=(elapsed / FRAMES_OF_A_COLOUR)&1;
            paint(blue ? LIGHT_BLUE_FLASH : WHITE_FLASH);
            if (!blue) play(MEGID_SOUND);
            orb_picture(blue ? 7 : 8);
        }
    } else {
        u32 fade_t = t - FLASH_END;
        if (fade_t == 0)
            orb_picture(9);
        if (fade_t % FRAMES_OF_FADE_OUT == 0) {
            u32 step = fade_t / FRAMES_OF_FADE_OUT + 1;  /* 1..7 back to normal */
            paint_blend(FADE_STEPS - step, FADE_STEPS);
        }
    }
    FIGHT->destruct = pack_state(combo, frame + 1);
}
