#ifndef SAVED_GAMES_SAVED_ITEM_LIMITS_H
#define SAVED_GAMES_SAVED_ITEM_LIMITS_H

// How many content packages (saved maps, game types, films, screenshots, downloaded maps) one profile's catalogue and
// each menu list of them hold. PORT_CONTENT_LIST_CAPACITY (port/sdk/kernel/content.c) lists as many.
#ifdef HALO3_64BIT
enum { k_maximum_saved_items = 2048 };
#else
enum { k_maximum_saved_items = 151 };
#endif

#endif // SAVED_GAMES_SAVED_ITEM_LIMITS_H
