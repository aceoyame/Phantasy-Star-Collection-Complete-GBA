"""When are the debug menus open?  In a test build always, in a production build once the game has been finished."""
from psc import games

PORTABLE = True                               # the portable version can do this, too

def run(report, rom_path):
    production = games.build_kind(rom_path) == "P"
    for game_class in games.ALL_GAMES:
        game = game_class.at_field(rom_path)
        state = game.console.state()
        for finished in (False, True):
            game.console.restore(state)
            if game.name == "psiv":
                game.spend_some_money()
            game.set_finished(finished)
            game.console.run(5)
            if game.name == "psiv":
                game.open_menu(row=4)
            else:
                game.open_menu()
            is_open = finished or not production
            name = f"{game.name}_menu_{'open' if is_open else 'locked'}{'_finished' if finished else ''}"
            if game.name == "gaiden":
                areas = (game.MENU_WINDOW,)
            elif game.name != "psiv":
                areas = ()
            elif is_open:
                areas = (game.list_window(6), game.HELP_WINDOW)
            else:
                areas = (game.HELP_WINDOW,)
            report.picture(game.console.screen(), name, areas)

            if is_open and game.name != "psiv":                  # PSIV has shown its debug list already
                game.console.press("DOWN", 4, 14)
                game.console.press("A", 4, 60)
                page = f"{game.name}_debug_page{'_finished' if finished else ''}"
                report.picture(game.console.screen(), page)
