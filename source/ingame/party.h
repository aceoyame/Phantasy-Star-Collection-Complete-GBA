/* party.h - who is in the party of a main game and how they are, read from its work RAM.  For second screens: the portable version
 * (portable/collection/live.c) and the DS (nds/).  Nothing here changes the game; the ROM for the GBA does not contain it. */
#ifndef PARTY_H
#define PARTY_H

enum { PARTY_MOST = 5 };

struct Party {
    int people;                               /* 0: nobody is playing yet */
    struct PartyPerson {
        char name[12];
        int level, hp, most_hp, tp, most_tp;
    } person[PARTY_MOST];
};

void party_look(int game, struct Party *party);           /* game: 1 to 4 */
#endif
