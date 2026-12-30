#ifndef SAVED_GAMES_SAVED_ITEM_LIMITS_H
#define SAVED_GAMES_SAVED_ITEM_LIMITS_H

// The host can list a whole profile in one request. The game chooses its catalogue size at launch.
enum { k_retail_saved_items = 151, k_maximum_saved_items = 2048 };

#ifdef __cplusplus
#if defined(HALO3_64BIT) && (!defined(_XBOX) || defined(__clang__))
extern "C" int __cdecl port_config_expanded_saves(void);
static inline long saved_item_limit()
{
    return port_config_expanded_saves() ? k_maximum_saved_items : k_retail_saved_items;
}
#else
#define saved_item_limit() k_retail_saved_items
#endif
#endif

#endif // SAVED_GAMES_SAVED_ITEM_LIMITS_H
