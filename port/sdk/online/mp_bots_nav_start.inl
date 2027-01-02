// A shipped survey can cover more than one terrain signature. Check for an
// exact bake first, including when a later release adds one for this layout.
static unsigned long bot_shipped_terrain(long map, unsigned long terrain)
{
    // Matchmaking Sandbox adds six crates at z=39, well above the highest
    // surveyed waypoint (z=-3). Only this full set of solids shares the graph.
    if (map == _map_id_sandbox && terrain == 0x7fbf2f6dul) {
        for (int i = 0; i < k_bot_shipped_map_count; ++i)
            if (k_bot_shipped_maps[i].map_id == map && k_bot_shipped_maps[i].terrain == terrain)
                return terrain;
        return 0xd4141a0ful;
    }
    return terrain;
}
