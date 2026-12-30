/* games.c - the games of the collection, in the order of the lists. */
#include "../megadrive/megadrive.h"
#include "adventures.h"
#include "eightbit.h"
#include "game.h"
#include "megadrive_games.h"

#define MASTER_SYSTEM SMS_WIDTH, SMS_HEIGHT, eightbit_start, eightbit_run_frame, eightbit_visit_state, eightbit_state_restored
#define GAME_GEAR     GG_WIDTH, GG_HEIGHT, eightbit_start, eightbit_run_frame, eightbit_visit_state, eightbit_state_restored
#define TEXT(there)   MD_MOST_COLUMNS, MD_VISIBLE_LINES, there ? adventure_start : 0, adventure_run_frame, adventure_visit_state, md_state_restored
#define MEGA_DRIVE(there) MD_MOST_COLUMNS, MD_VISIBLE_LINES, there ? megadrive_start : 0, megadrive_run_frame, megadrive_visit_state, megadrive_state_restored

const struct Game games[] = {
    { "PHANTASY STAR", "MASTER SYSTEM", 1, PHANTASY_STAR_1, MASTER_SYSTEM },
    { "PHANTASY STAR II", "MEGA DRIVE", 1, PHANTASY_STAR_2, MEGA_DRIVE(HAS_PHANTASY_STAR_2) },
    { "PHANTASY STAR III", "MEGA DRIVE", 1, PHANTASY_STAR_3, MEGA_DRIVE(HAS_PHANTASY_STAR_3) },
    { "PHANTASY STAR IV", "MEGA DRIVE", 1, PHANTASY_STAR_4, MEGA_DRIVE(HAS_PHANTASY_STAR_4) },
    { "PHANTASY STAR ADVENTURE", "GAME GEAR", 0, ADVENTURE, GAME_GEAR },
    { "PHANTASY STAR GAIDEN", "GAME GEAR", 0, GAIDEN, GAME_GEAR },
    { "PSII TEXT ADVENTURE ANNE", "MEGA CD", 0, ANNE, TEXT(TA_AVAILABLE(ANNE)) },
    { "PSII TEXT ADVENTURE RUDGER", "MEGA CD", 0, RUDGER, TEXT(TA_AVAILABLE(RUDGER)) },
    { "PSII TEXT ADVENTURE KINDS", "MEGA CD", 0, KINDS, TEXT(TA_AVAILABLE(KINDS)) },
    { "PSII TEXT ADVENTURE SHILKA", "MEGA CD", 0, SHILKA, TEXT(TA_AVAILABLE(SHILKA)) },
    { "PSII TEXT ADVENTURE AMIA", "MEGA CD", 0, AMIA, TEXT(TA_AVAILABLE(AMIA)) },
    { "PSII TEXT ADVENTURE HUEY", "MEGA CD", 0, HUEY, TEXT(TA_AVAILABLE(HUEY)) },
    { "PSII TEXT ADVENTURE EUSIS", "MEGA CD", 0, EUSIS, TEXT(TA_AVAILABLE(EUSIS)) },
    { "PSII TEXT ADVENTURE NEI", "MEGA CD", 0, NEI, TEXT(TA_AVAILABLE(NEI)) },
    { 0 },
};
