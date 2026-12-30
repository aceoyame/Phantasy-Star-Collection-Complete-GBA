/* plus_ui.c - what New Game Plus looks like in Phantasy Star II and III. */
#include "ui.h"
#include "plus_ui.h"

enum { MOST_SAVES = 2 };

int plus_choose_save(const struct SaveLine *saves, int count)
{
    if (!saves || count < 1 || count > MOST_SAVES)
        return -1;
    char lines[MOST_SAVES][28];
    const char *names[MOST_SAVES];

    for (int i = 0; i < count; i++) {
        char *out = fmt_str(lines[i], "SAVE ");
        *out++ = '1' + saves[i].slot;
        out = fmt_str(out, "  LV ");
        out = fmt_dec(out, saves[i].level, 2);
        fmt_dec(out, saves[i].meseta, 9);
        names[i] = lines[i];
    }
    ui_restore(0, 0, 31, 21);
    ui_help(UI_HELP("Its levels, things and"), UI_HELP("Meseta carry over."));
    int chosen = ui_list(1, 2, 28, names, count, 0);
    return chosen < 0 || chosen >= count ? -1 : saves[chosen].slot;
}

void plus_offer(int game, int (*take_over)(void))
{
    ui_open(game);
    for (int i = 0; i < 20; i++)
        hw_frame();
    while (hw_keys() & K_CLOSE)
        hw_frame();
    if (!ui_ask(UI_HELP("NEW GAME PLUS: start with"), UI_HELP("the party of a save?")) || !take_over()) {
        ui_restore(0, 0, 31, 21);
        ui_say(UI_HELP("Later: START, before your"), UI_HELP("first battle."));
    }
    ui_close();
}
