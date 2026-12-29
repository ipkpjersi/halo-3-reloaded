// interfacelibxbox/c_controller.obj: from the records 0x89640 0x89910 0x89ae8 0x8a238 0x8a2c8 0x8a4c8 0x8a698 0x8ac48 0x8af98 0x8b050 0x8ea58 0x968c8 0x132060 0x47ba48 0x47bab8 0x47bb78 0x47bcf8 0x47bd98 0x47be10 0x47bf18 0x47c0d0 0x47c1c8 0x4a8ad0 0x4b09e0 0x4c1ec0 0x4c1f50 0x580b90 0x70a4c8 0x70cbe0
#include "saved_games/saved_item_limits.h"
#include "interface/controller_runtime_storage.h"
#include "interface/user_interface_clock.h"
#include "shell/utility_drive.h"
// @address 0x8274e0 g_online_cached_users
// @address 0x8c3f05 g_utility_drive_mounted
#include "interface/c_player_marketplace.h"
#include "interface/user_interface_controller_globals.h"
#include "networking/online/online_cached_user.h"
// @flags /TP /O2
// @split_bss
#include "interface/controller_state_flags.h"
#include "interface/c_player_profile.h"
// @shared_bss 0x828274d8..0x82829748
// @shared_bss_zero_gaps
#include "cseries/cseries_wrapped.h"
#include "game/player_types.h"
#include "shell/shell.h"
#include "game/game_types.h"
#include "game/game_globals_storage.h"
#include "interface/user_interface_messages.h"
// @address 0x9acf0 c_player_marketplace::update_states
// @address 0x9a698 ?is_guest@c_controller_interface@@QBA_NXZ
// @address 0x9afd8 ?is_silver_or_gold_live@c_controller_interface@@QBA_NXZ
// @tu0-address 0x8ea58 controller_update_signin_cache
// @address 0xa6678 ?have_users_changed@c_signed_in_users_watcher@@QAA_NXZ
// @address 0x9a2c8 ?get_player_identifier@c_controller_interface@@QBAPBUs_player_identifier@@PAU2@@Z
// @address 0x9a4c8 ?is_signed_in_to_machine@c_controller_interface@@QBA_NXZ
// @address 0x141fd0 ?get_hash_bits@c_controller_interface@@QAA_KJ@Z
// @address 0x4929c0 ?controller_get_first_signed_in_controller@@YA?AW4e_controller_index@@XZ
// @address 0x492d10 ?set_as_unsigned_in_user@c_controller_interface@@QAAX_N@Z
// @address 0x492e90 ?sign_in_controller@c_controller_interface@@AAAXPBUs_player_identifier@@_N@Z
// @address 0x4c0448 main_menu_screen_widget_compute_active_players
// @address 0x4d9d50 get_unlocked_primary_skulls
// @address 0x4d9de0 get_unlocked_secondary_skulls
// @address 0x596d30 ?start@c_online_marketplace_consume_asset_task@@UAAKPAX@Z
#include <ppcintrinsics.h>
#include "memory/data.h"
#include "interface/user_interface_error_manager.h"
#include "networking/network_time_types.h"
#include "networking/session/network_session_interface_types.h"
#include "interface/controller_types.h"
// @address 0x119cb88 g_controller_globals
#include "input/input.h"
#include "input/input_globals.h"
#include "interface/c_signed_in_users_watcher.h"
#include "networking/online/voice_interface_types.h"
#include "cseries/data_mining_event_types.h"
#include "memory/data_types.h"
#include <xtl.h>
#include "memory/tls_globals.h"
#include "interface/c_controller.h"
#include "networking/logic/logic_managed_user.h"
#include "saved_games/saved_game_files.h"
#include "saved_games/campaign_autosave.h"
#include "interface/achievement_globals_types.h"
#include "networking/online/online_globals_types.h"
#include "interface/controller_achievements_types.h"
#include "networking/logic/network_session_interface.h"
#include "saved_games/content_catalogue.h"
#include "networking/online/voice_xenon.h"
#include "interface/user_interface_controller.h"
#include "networking/network_utilities.h"
#include "networking/online/online_xenon.h"
#include "interface/user_interface_memory.h"
#include <xaudio.h>
#include <xhv.h>
#include <string.h>
#include <wchar.h>
// @address 0x5a5750 wcsncmp
#include <stdlib.h>
#include "cseries/async_xoverlapped_types.h"
#include "cseries/async_xoverlapped_memory.h"
#include "interface/c_controller_externs.h"
#include "saved_games/content_catalogue_externs.h"
#include "text/unicode_constants.h"
#include "tag_files/string_ids.h"
// @address 0xa74 k_empty_wide_string
struct s_89910_storage_task;
struct s_89910_storage_device;
struct s_89910_catalogues;
struct s_89910_error;
struct s_89910_error_manager;



#define TEST_BIT16(flags, bit) (_rotl((flags), 32 - (bit)) & 1)
#if defined(_XBOX) && !defined(__clang__)
class c_achievements_enumerate_overlapped_task;
extern "C" {
// @address 0x829708 g_achievement_enumerate_task
static c_achievements_enumerate_overlapped_task *g_achievement_enumerate_task;
}
#endif



// 0x8ea58 (no dev name): keeps each controller's cache entry in step with its signed-in state. A controller
// that becomes valid takes its key and info key from the sign-in info; one that stops being valid is cleared.
#include "main/player_profile_summary_types.h"


#include "networking/logic/logic_managed_user_types.h"


#include "saved_games/content_catalogue_types.h"
// @address 0x6d2f88 XMarketplaceConsumeAssets

#include "networking/online/voice_engine_xenon.h"
#include "interface/controller_inline.h"
#include "networking/online/online_marketplace.h"
#include "saved_games/storage_device.h"

#include "networking/network_time_access.h"

static __forceinline s_achievement_globals &c_controller_achievement_storage()
{
#if defined(_XBOX) && !defined(__clang__)
    // match: 0x492af0: a unit-local object here hoists its address (r27) ahead of g_controller_globals (r28)
    return *reinterpret_cast<s_achievement_globals *>(&g_achievement_enumerate_task);
#else
    return g_achievement_globals;
#endif
}

// @address 0x11bd630 g_controller_silver_or_gold_live_cache
bool g_controller_silver_or_gold_live_cache[4];

static __forceinline long controller_window_value(c_enum<e_window_index, long, 0, 5> window)
{
    return window;
}

// @address 0x99640 controllers_update
extern "C" void controllers_update(unsigned long current_milliseconds)
{
    game_globals_storage *game_globals = tls_game_globals();
    bool game_active = false;
    if (game_globals && game_globals->game_in_progress &&
        !game_globals->initializing && game_globals->map_active)
        game_active = true;

    controllers_process_messages();
    for (long controller_index = 0; controller_index < sizeof(controller_globals().controller)
        / sizeof(controller_globals().controller[0]); ++controller_index)
    {
        ((c_controller_interface *)&controller_globals().controller[controller_index])->update(current_milliseconds);
        controller_globals().in_use_controller_game_window_indices[controller_index] = _console_window;
    }

    if (game_active)
    {
        long window_index = _window0;
        for (long user_index = 0; user_index < 4; ++user_index)
        {
            long controller_index = controller_index_from_user_index(user_index);
            if (controller_index != -1)
            {
                c_controller_interface *controller = (c_controller_interface *)&controller_globals().controller[controller_index];
                bool in_use = controller->is_signed_in_to_machine() ||
                    TEST_BIT16(((const c_controller_interface *)controller)->m_state_flags, _temporary_bit);
                controller_globals().in_use_controller_game_window_indices[controller_index] = in_use ? controller_window_value((e_window_index)window_index++) : _console_window;
            }
        }
    }
    controller_globals().input_devices_changed = false;
}

// @address 0x9a238 ?voice_device_is_connected@@YA_NW4e_controller_index@@@Z
bool voice_device_is_connected(e_controller_index controller_index)
{
    bool connected = false;
    if (g_voice_interface_globals.initialized &&
        g_voice_interface_globals.controller_states[controller_index].status_flags.test(_voice_controller_valid))
        connected = g_voice_engine.local_user_voice_device_connected(controller_index);
    return connected;
}

// The owner's slot key (zeroed when the slot index is out of range or the slot is unused).
// Without __restrict, update_controller_properties also reorders its presence/purchase_content stores.
// match: 0x99ae8: without __restrict the inlined copy colours its zero register r14 instead of r24
struct s_player_identifier const * c_controller_interface::get_player_identifier(struct s_player_identifier *__restrict player_identifier) const
{
  const c_controller_interface *owner = this;
  short index = owner->m_user_index;
  bool found = index >= 0 && index < 4 && network_session_interface_get_local_user_identifier(owner->m_user_index, player_identifier, true);
  if (!found)
    memset(player_identifier, 0, sizeof(*player_identifier));
  return player_identifier;
}

bool c_controller_interface::is_signed_in_to_machine() const
{
  const c_controller_interface *controller = (const c_controller_interface *)this;
  bool signed_in = controller->m_user_index >= 0 && controller->m_user_index < 4 &&
                   (long)g_network_session_interface_local_users[controller->m_user_index].state == _network_session_interface_user_state_exists &&
                   !TEST_BIT16(controller->m_state_flags, _temporary_bit);
  long state = XUserGetSigninState(controller - controller_globals().controller);
  bool connected = state == 1 || state == 2;
  return signed_in & connected;
}

static __forceinline unsigned __int64 network_session_interface_get_local_user_xuid(long user_index)
{
    return g_network_session_interface_local_users[user_index].xuid;
}

static __forceinline bool online_xuid_is_guest_account(unsigned __int64 xuid)
{
    unsigned int account_flags = (unsigned int)(xuid >> 48);
    bool result = (account_flags & 15) == 9 && (account_flags & 192) != 0;
    return result;
}

bool c_controller_interface::is_guest() const
{
    bool result = false;
    if (get_user_index() >= 0 && get_user_index() < 4)
        result = online_xuid_is_guest_account(network_session_interface_get_local_user_xuid(get_user_index()));
    const long controller_index = (long)(this - controller_globals().controller);
    if (!result && (unsigned long)controller_index < 4)
        result = port_profile_user_is_guest((unsigned int)controller_index) != 0;
    return result;
}

// @address 0x9af20 ?is_signed_in_to_live@c_controller_interface@@QBA_NXZ
bool c_controller_interface::is_signed_in_to_live() const
{
    bool result = false;
    if (get_user_index() >= 0 && get_user_index() < 4) {
        result = is_signed_in_to_machine() && is_silver_or_gold_live();
        long state = XUserGetSigninState(get_controller_index());
        result &= state == 2;
    }
    return result;
}

static __forceinline bool user_interface_xbox_guide_is_active()
{
    return g_message_globals.m_xbox_guide_active;
}

static __forceinline bool c_controller_online_is_silver_or_gold_live(long controller_index)
{
    bool result = g_online_cached_users[controller_index].is_silver_or_gold_xbox_live;
    return result;
}

bool c_controller_interface::is_silver_or_gold_live() const
{
    bool result = false;
    if (get_user_index() >= 0 && get_user_index() < 4)
    {
        e_controller_index controller_index = get_controller_index();
        if (user_interface_xbox_guide_is_active())
            result = g_controller_silver_or_gold_live_cache[controller_index];
        else
        {
            result = c_controller_online_is_silver_or_gold_live(controller_index);
            g_controller_silver_or_gold_live_cache[controller_index] = result;
        }
    }
    return result;
}


bool c_signed_in_users_watcher::have_users_changed()
{
    bool changed = false;
    long index = 0;
    do {
        const c_controller_interface *controller = (const c_controller_interface *)&controller_globals().controller[index];
        s_player_identifier identifier;
        memset(&identifier, 0, sizeof(identifier));
        if (watched_state != _watched_state_online_users || controller->is_signed_in_to_live())
            (controller)->get_player_identifier(&identifier);
        if (memcmp(&identifier, &player_ids[index], sizeof(identifier)) != 0) {
            changed = true;
            memcpy(&player_ids[index], &identifier, sizeof(player_ids[index]));
        }
        ++index;
    } while (index < 4);
    return changed;
}

unsigned __int64 c_controller_interface::get_hash_bits(long)
{
    c_controller_interface *object = this;
    game_globals_storage *globals = tls_game_globals();
    unsigned __int64 key;
    bool active = globals && (globals->initializing || globals->map_active);
    unsigned __int64 blockKey;
    if (active && &globals->options)
        blockKey = globals->options.game_instance;
    else
        blockKey = 0;
    key = blockKey;
    if (object->m_hash_bits == 0 || key != object->m_hash_bits_last_game_instance) {
        unsigned __int64 slotKey = 0;
        object->m_hash_bits_last_game_instance = key;
        short index = object->m_user_index;
        if (index >= 0 && index < 4)
            slotKey = g_network_session_interface_local_users[index].xuid;
        unsigned __int64 slotKeyCopy = slotKey;
        int hashContext[24];
        int slotDigest[8];
        int blockDigest[8];
        XHashMemoryBegin((XHASH_STATE *)hashContext);
        XHashMemoryUpdate((XHASH_STATE *)hashContext, &slotKeyCopy, 8);
        XHashMemoryEnd((XHASH_STATE *)hashContext, (unsigned char *)slotDigest);
        XHashMemoryBegin((XHASH_STATE *)hashContext);
        XHashMemoryUpdate((XHASH_STATE *)hashContext, &blockKey, 8);
        XHashMemoryEnd((XHASH_STATE *)hashContext, (unsigned char *)blockDigest);
        object->m_hash_bits = (unsigned int)((blockDigest[0] << 16) & 0x3fff0000) | ((unsigned __int64)(unsigned int)slotDigest[0] & 0xffffffff0000ffffui64);
    }
    return object->m_hash_bits;
}

// TU2 (12070): TU0's controller_update_signin_cache (0x8ea58) is gone; c_spartan_program_handler::update_player_states
// (0x221f88, main.cpp) fills larger, per-playlist states instead.

e_controller_index controller_get_first_signed_in_controller()
{
    e_controller_index index;
    for (index = first_controller(); index != k_no_controller; index = next_controller(index))
    {
        if (controller_get(index)->is_signed_in_to_machine())
            break;
    }
    return index;
}

// March has no pairing or decorated name for this added controller query.
// @address 0x492a30 controller_get_first_non_guest_signed_in_controller
extern "C" e_controller_index controller_get_first_non_guest_signed_in_controller()
{
    e_controller_index index;
    for (index = first_controller(); index != k_no_controller; index = next_controller(index))
    {
        c_controller_interface *controller = controller_get(index);
        if (controller->is_signed_in_to_machine() && !controller->is_guest())
            break;
    }
    return index;
}

// March has no pairing or decorated name for this lazy user-slot allocation.
// @address 0x492c70 controller_interface_get_or_create_user_index
extern "C" short controller_interface_get_or_create_user_index(c_controller_interface *controller)
{
    long user_index = controller->get_user_index();
    if (user_index == -1)
    {
        bool used[4] = { false };
        long controller_index = 0;
        do
        {
            c_controller_interface *other = &controller_globals().controller[controller_index];
            if (other->m_user_index != -1)
                used[other->m_user_index] = true;
        } while (++controller_index < 4);
        for (unsigned long index = 0; index < 4; ++index)
        {
            if (!used[index])
            {
                user_index = index;
                break;
            }
        }
        ((c_controller_interface *)controller)->m_user_index = (short)user_index;
    }
    return (short)user_index;
}




void c_controller_interface::set_as_unsigned_in_user(bool activate)
{
    c_controller_interface *record = (c_controller_interface *)this;
    if (activate)
        generate_random_display_name();
    else
        memset(record->m_display_name, 0, sizeof(record->m_display_name));
    m_state_flags.set(_temporary_bit, activate);
}



static __forceinline s_network_session_interface_user *network_session_interface_get_local_user(long user_index)
{
    return (s_network_session_interface_user *)&g_network_session_interface_local_users[user_index].state;
}

static __forceinline void network_session_interface_add_local_user(long user_index, const s_player_identifier *player_identifier)
{
    s_network_session_interface_user *user = network_session_interface_get_local_user(user_index);
    for (unsigned long index = 0; index < 4; ++index)
    {
        if (network_session_interface_get_local_user(index)->user_state == _network_session_interface_user_state_error_not_signed_in)
            network_session_interface_get_local_user(index)->user_state = _network_session_interface_user_state_none;
    }
    memset(user, 0, sizeof(*user));
    user->user_state = _network_session_interface_user_state_exists;
    memcpy(user->player_identifier, player_identifier, sizeof(*player_identifier));
}

class c_content_catalogue;
__forceinline void c_content_catalogue::initialize(long controller_index)
    {
        bool bit2 = m_flags.test(_render_debug_info_open_content_items_bit);
        bool bit3 = m_flags.test(_render_debug_info_all_content_items_bit);
        content_catalogue_initialize(this, controller_index);
        m_content_item_data_array = (s_data_array *)data_new_disconnected("content items", k_maximum_saved_items, sizeof(s_content_item), 0, &g_overlapped_allocation);
        m_flags.set(_render_debug_info_open_content_items_bit, bit2);
        m_flags.set(_render_debug_info_all_content_items_bit, bit3);
    }

static __forceinline void content_catalogue_controller_sign_in(e_controller_index controller_index)
{
    ((c_content_catalogue *)&g_content_catalogue_globals.user_catalogues[controller_index])->initialize(controller_index);
}

void c_controller_interface::sign_in_controller(const s_player_identifier *player_identifier, bool is_temporary)
{
    network_session_interface_add_local_user(controller_interface_get_or_create_user_index(this), player_identifier);
    m_state_flags.set(_temporary_bit, is_temporary);
    e_controller_index controller_index = get_controller_index();
    user_interface_controller_update_network_properties(controller_index);
    this->m_hash_bits = 0;
    c_datamine event(0, "controller-sign-in", 2, "ui", "controller");
    content_catalogue_controller_sign_in(controller_index);
    ++g_saved_game_personal_storage_generation;
}

__forceinline void c_controller_interface::controller_reset_achievements()
{
    memset(&m_achievements.get_writeable_bits_direct()[0], 0, sizeof(unsigned long));
    memset(&m_achievements.get_writeable_bits_direct()[1], 0, sizeof(unsigned long));
    // TU2 (12070): 96 achievement bits, so a third word.
    memset(&m_achievements.get_writeable_bits_direct()[2], 0, sizeof(unsigned long));
}

// @address 0x493140 ?sign_out_controller@c_controller_interface@@AAAX_N@Z
void c_controller_interface::sign_out_controller(bool)
{
    e_controller_index controller_index = get_controller_index();
    saved_game_files_wait_for_async_autosave(controller_index);
    memset(&managed_user_globals.managed_user_data[controller_index], 0, sizeof(managed_user_globals.managed_user_data[controller_index]));
    short user_index = this->m_user_index;
    if (user_index != -1)
        network_session_interface_remove_local_user(user_index);
    c_player_profile_interface *profile = get_player_profile_interface();
    profile->m_flags = 0;
    profile->m_settings_read_retry_count = 0;
    profile->m_next_settings_read_retry_time_milliseconds = 0;
    profile->initialize_to_default_settings();
    ((c_content_catalogue *)&g_content_catalogue_globals.user_catalogues[controller_index])->dispose();
    m_state_flags.set(_storage_device_selection_performed_bit, false);
    user_interface_controller_reset(controller_index);
    memset(&this->m_hash_bits, 0, sizeof(this->m_hash_bits));
    controller_reset_achievements();
    m_state_flags.set(_storage_device_selection_performed_bit, false);
    ++g_saved_game_personal_storage_generation;
}

static __forceinline void c_controller_copy_display_name(wchar_t *dest, const wchar_t *source, long size)
{
    const wchar_t *s = source;
    for (long i = 0; i <= size - 1; ++i)
    {
        wchar_t c = *s;
        dest[i] = c;
        if (c == 0)
            break;
        ++s;
    }
    dest[size - 1] = 0;
}

// @address 0x493048 ?generate_random_display_name@c_controller_interface@@AAAXXZ
void c_controller_interface::generate_random_display_name()
{
    wchar_t name[16];
    name[0] = *(const wchar_t *)k_empty_wide_string;
    memset(name + 1, 0, sizeof(name) - sizeof(name[0]));
    for (long attempt = 0; attempt < 20; ++attempt)
    {
        bool unique = true;
        if (network_get_random_player_name(name, 16))
        {
            for (unsigned long index = 0; index < 4; ++index)
            {
                const c_controller_interface *display = (const c_controller_interface *)&controller_globals().controller[index];
                if (wcsncmp(name, display->m_display_name, 16) == 0)
                {
                    unique = false;
                    break;
                }
            }
            if (unique)
                break;
        }
    }
    c_controller_interface *self = (c_controller_interface *)this;
    memset(self->m_display_name, 0, sizeof(self->m_display_name));
    c_controller_copy_display_name(self->m_display_name, name, 16);
}

// @address 0x11bd788 g_controller_live_gold_nonguest_cache
bool g_controller_live_gold_nonguest_cache[4];

static __forceinline bool c_controller_online_enabled(e_controller_index controller_index)
{
    const s_online_user_globals &user = g_online_cached_users[controller_index];
    bool result = user.is_online_enabled;
    return result;
}

static __forceinline bool c_controller_online_restricted(e_controller_index controller_index)
{
    const s_online_user_globals &user = g_online_cached_users[controller_index];
    bool result = user.is_free_live_gold;
    return result;
}

// @address 0x492d88 controller_interface_is_gold_live
extern "C" bool controller_interface_is_gold_live(c_controller_interface *controller)
{
    bool result = false;
    if (controller->get_user_index() >= 0 && controller->get_user_index() < 4)
    {
        e_controller_index controller_index = controller->get_controller_index();
        if (user_interface_xbox_guide_is_active())
            result = g_controller_live_gold_nonguest_cache[controller_index];
        else
        {
            result = controller->is_silver_or_gold_live() &&
                c_controller_online_enabled(controller->get_controller_index()) &&
                !controller->is_guest() &&
                !c_controller_online_restricted(controller->get_controller_index());
            g_controller_live_gold_nonguest_cache[controller_index] = result;
        }
    }
    return result;
}

extern "C" void main_menu_screen_widget_compute_active_players(void *unused, s_player_identifier *active_players)
{
    for (long index = 0; index < 4; ++index)
    {
        c_controller_interface *controller = controller_get((e_controller_index)index);
        bool valid = controller->is_signed_in_to_machine() ||
                     controller->m_state_flags.test(_temporary_bit);
        if (valid)
            (controller)->get_player_identifier(&active_players[index]);
        else
            memset(&active_players[index], 0, sizeof(active_players[index]));
    }
}

// @address 0x4c8828 gui_start_menu_hq_service_record_file_share_user_meets_file_share_requirements
extern "C" bool gui_start_menu_hq_service_record_file_share_user_meets_file_share_requirements(e_controller_index controller_index, long *out_failure_reason)
{
    bool result = false;
    if (g_utility_drive_mounted != 0)
    {
        c_controller_interface *controller = controller_get(controller_index);
        result = controller->is_signed_in_to_live() && !controller->is_guest();
        if (out_failure_reason)
            *out_failure_reason = 0;
    }
    else
    {
        if (out_failure_reason)
            *out_failure_reason = 1;
    }
    return result;
}

// 0x4c1ec0
extern "C" unsigned long get_unlocked_primary_skulls()
{
    unsigned long result = 0;
    for (e_controller_index index = first_controller(); index != k_no_controller; index = next_controller(index))
    {
        c_controller_interface *controller = controller_get(index);
        bool valid = controller->is_signed_in_to_machine() ||
                     controller->m_state_flags.test(_temporary_bit);
        if (valid)
            result |= controller->m_player_profile.m_campaign.awarded_primary_skull_bitvector;
    }
    return result;
}

// 0x4c1f50
extern "C" unsigned long get_unlocked_secondary_skulls()
{
    unsigned long result = 0;
    for (e_controller_index index = first_controller(); index != k_no_controller; index = next_controller(index))
    {
        c_controller_interface *controller = controller_get(index);
        bool valid = controller->is_signed_in_to_machine() ||
                     controller->m_state_flags.test(_temporary_bit);
        if (valid)
            result |= controller->m_player_profile.m_campaign.awarded_secondary_skull_bitvector;
    }
    return result;
}

unsigned long c_online_marketplace_consume_asset_task::start(void *platform_handle)
{
    unsigned long result = E_FAIL;
    if (controller_get(m_controller_index)->is_signed_in_to_live())
    {
        result = XMarketplaceConsumeAssets(m_controller_index, 1, &m_asset, static_cast<XOVERLAPPED *>(platform_handle));
    }
    return result;
}

// @address 0x492af0 controllers_process_messages
extern "C" void controllers_process_messages()
{
    const c_message *message = 0;
    if (!user_interface_messaging_get_next_message(-1, k_any_controller, k_any_window, &message))
        return;
    do
    {
        if (message->get_type() == _message_type_xenon)
        {
            long xenon_type = ((const c_xenon_message *)message)->get_xenon_message_type();
            bool handled = false;
            switch (xenon_type)
            {
            case c_xenon_message::_signed_in_users_changed:
            {
                long controllers = ((const c_xenon_message *)message)->get_event_value();
                for (e_controller_index index = first_controller(); index != k_no_controller; index = next_controller(index))
                {
                    if (((1 << index) & controllers) != 0)
                        controller_get(index)->is_signed_in_to_machine();
                }
                handled = true;
                break;
            }
            case c_xenon_message::_input_devices_changed:
                handled = controller_globals().input_devices_changed = true;
                break;
            case c_xenon_message::_profile_settings_changed:
            {
                long controllers = ((const c_xenon_message *)message)->get_event_value();
                unsigned char *enumeration_pending = c_controller_achievement_storage().pending_enumerations;
                for (e_controller_index index = first_controller(); index != k_no_controller; index = next_controller(index))
                {
                    if (((1 << index) & controllers) != 0)
                    {
                        enumeration_pending[index] = true;
                        controller_globals().controller[index].m_player_profile.mark_for_update_from_storage();
                    }
                }
                handled = true;
                break;
            }
            }
            if (handled)
            {
                user_interface_messaging_pop(message);
                message->~c_message();
                ::user_interface_free((void const *)(message));
                message = 0;
            }
        }
    } while (user_interface_messaging_get_next_message(-1, k_any_controller, k_any_window, &message));
}

// @address 0x9abd0 c_player_marketplace::update
void c_player_marketplace::update()
{
    c_controller_interface *controller = controller_get(m_controller_index);
    long old_state = m_state;
    long new_state = update_states(controller, m_state);
    if (m_state != new_state)
        transition_state(controller, m_state, new_state);
    if (old_state == _marketplace_state_none)
    {
        if (m_state != _marketplace_state_none)
            ++x_active_count;
    }
    else if (m_state == _marketplace_state_none)
        --x_active_count;
    if (m_purchase_task.get_task_state() == _overlapped_task_state_succeeded)
    {
        if (m_purchase_task.m_purchase_result == 0)
            g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__bnet_bought_subscription_wait_for_download, 0, 0, m_purchase_task.m_controller_index, false, true);
        m_purchase_task.c_overlapped_task::reset();
        m_needs_refresh = true;
    }
    if (m_needs_refresh && m_consumable_assets_checked == _task_state_complete && m_subscription_info_checked == _task_state_complete)
    {
        m_consumable_assets_checked = _task_state_none;
        m_subscription_info_checked = _task_state_none;
        m_needs_refresh = false;
    }
}

static __forceinline bool user_interface_get_storage_device_selection_deferred()
{
    unsigned long clock_bits = g_user_interface_globals.flags.peek();
    return TEST_BIT16(clock_bits, 3) != 0;
}


void gamer_achievements_begin_retrieval(e_controller_index controller_index)
{
    c_controller_achievement_storage().pending_enumerations[controller_index] = true;
}

static __forceinline bool network_session_interface_get_is_user_signed_in(long user_index)
{
    bool signed_in = false;
    const long state = network_session_interface_get_local_user(user_index)->user_state;
    if (state > _network_session_interface_user_state_none && state <= _network_session_interface_user_state_error_no_split_screen_on_alpha)
        signed_in = true;
    return signed_in;
}

static __forceinline void network_session_interface_set_local_user_properties(long user_index, unsigned __int64 xuid,
    bool silver_or_gold, bool online_enabled, bool online_restricted, bool can_use_file_share, bool can_use_friends_user_created_content)
{
    s_network_session_interface_user *user = network_session_interface_get_local_user(user_index);
    if (xuid != user->player_data.client.xuid || silver_or_gold != user->player_data.client.is_silver_or_gold_live || online_enabled != user->player_data.client.is_online_enabled ||
        online_restricted != user->player_data.client.is_free_live_gold_account || can_use_file_share != user->player_data.client.is_user_created_content_allowed ||
        can_use_friends_user_created_content != user->player_data.client.is_friend_created_content_allowed)
    {
        user->player_data.client.xuid = xuid;
        user->player_data.client.is_silver_or_gold_live = silver_or_gold;
        user->player_data.client.is_online_enabled = online_enabled;
        user->player_data.client.is_free_live_gold_account = online_restricted;
        user->player_data.client.is_user_created_content_allowed = can_use_file_share;
        user->player_data.client.is_friend_created_content_allowed = can_use_friends_user_created_content;
        user->player_update_number++;
    }
}

static __forceinline void user_interface_controller_attached(e_controller_index controller_index)
{
    g_user_interface_controller_globals.controller_removed_dialog_required[controller_index] = false;
    g_gui_error_manager.clear_error(_string_id_gui_alert__controller_detached, controller_index, 0);
    user_interface_controller_update_network_properties(controller_index);
}

// @address 0x99ae8 ?update_controller_properties@c_controller_interface@@AAAXXZ
void c_controller_interface::update_controller_properties()
{
    // match: 0x99ae8: member-direct access folds address CSE and shrinks the function by 36B
    c_flags<e_controller_state_flags, short, 13> *flags = &this->m_state_flags;
    c_controller_interface *record = (c_controller_interface *)this;
    e_controller_index controller_index = get_controller_index();
    bool was_attached = flags->test(_attached_bit);
    bool has_gamepad = input_has_gamepad((short)controller_index);
    bool online_signed_in = online_has_signed_in_user(controller_index);
    bool session_signed_in = (get_user_index() >= 0 && get_user_index() < 4)
        ? network_session_interface_get_is_user_signed_in(get_user_index()) : false;
    if (!session_signed_in && get_user_index() != -1 && network_session_interface_get_local_user(get_user_index())->user_state == _network_session_interface_user_state_none)
        this->m_user_index = -1;

    bool voice_device_connected = has_gamepad && voice_device_is_connected(controller_index);
    bool communications = false;
    bool communications_friends_only = false;
    bool profile_viewing = false;
    bool profile_viewing_friends_only = false;
    bool purchase_content = false;
    bool presence = false;
    bool presence_friends_only = false;

    if (online_signed_in || flags->test(_temporary_bit))
    {
        bool sign_in_required = !session_signed_in;
        unsigned __int64 current_identifier = 0;
        unsigned __int64 xuid = 0;
        bool silver_or_gold = false;
        bool online_enabled = false;
        bool online_restricted = false;
        if (session_signed_in)
            get_player_identifier((s_player_identifier *)&current_identifier);
        if (online_signed_in)
        {
            xuid = online_user_get_xuid(controller_index);
            silver_or_gold = online_local_xuid_is_silver_or_gold_live(controller_index);
            online_enabled = online_xenon_user_is_online_enabled(controller_index);
            online_restricted = online_local_xuid_is_online_restricted(controller_index);
        }
        bool can_use_file_share = online_xenon_user_can_use_file_share(controller_index);
        bool can_use_friends_user_created_content = online_xenon_user_get_unknown5(controller_index);
        unsigned __int64 player_identifier = online_user_get_player_identifier(controller_index);
        if (sign_in_required || current_identifier != player_identifier)
        {
            ((c_content_catalogue *)&g_content_catalogue_globals.user_catalogues[controller_index])->dispose();
            flags->set(_storage_device_selection_performed_bit, false);
            if (session_signed_in)
                sign_out_controller(true);
            memset(&managed_user_globals.managed_user_data[controller_index], 0, sizeof(managed_user_globals.managed_user_data[controller_index]));
            if (!flags->test(_temporary_bit))
            {
                (get_player_profile_interface())->mark_for_update_from_storage();
                gamer_achievements_begin_retrieval(controller_index);
            }
            sign_in_controller((const s_player_identifier *)&player_identifier, flags->test(_temporary_bit));
        }
        if (!flags->test(_temporary_bit))
        {
            memset(record->m_display_name, 0, sizeof(record->m_display_name));
            const wchar_t *name = online_user_get_name(controller_index);
            if (name)
                c_controller_copy_display_name(record->m_display_name, name, 16);
        }
        network_session_interface_set_local_user_properties(get_user_index(), xuid,
            silver_or_gold, online_enabled, online_restricted, can_use_file_share, can_use_friends_user_created_content);
        if (online_signed_in)
        {
            BOOL privilege_result;
            if ((long)XUserCheckPrivilege(controller_index, XPRIVILEGE_COMMUNICATIONS, &privilege_result) == ERROR_SUCCESS && privilege_result)
                communications = true;
            else if ((long)XUserCheckPrivilege(controller_index, XPRIVILEGE_COMMUNICATIONS_FRIENDS_ONLY, &privilege_result) ==
                    ERROR_SUCCESS &&
                privilege_result)
                communications_friends_only = true;
            if ((long)XUserCheckPrivilege(controller_index, XPRIVILEGE_PROFILE_VIEWING, &privilege_result) == ERROR_SUCCESS && privilege_result)
                profile_viewing = true;
            else if ((long)XUserCheckPrivilege(controller_index, XPRIVILEGE_PROFILE_VIEWING_FRIENDS_ONLY, &privilege_result) ==
                    ERROR_SUCCESS &&
                privilege_result)
                profile_viewing_friends_only = true;
            if ((long)XUserCheckPrivilege(controller_index, XPRIVILEGE_PURCHASE_CONTENT, &privilege_result) == ERROR_SUCCESS && privilege_result)
                purchase_content = true;
            if ((long)XUserCheckPrivilege(controller_index, XPRIVILEGE_PRESENCE, &privilege_result) == ERROR_SUCCESS && privilege_result)
                presence = true;
            else if ((long)XUserCheckPrivilege(controller_index, XPRIVILEGE_PRESENCE_FRIENDS_ONLY, &privilege_result) == ERROR_SUCCESS && privilege_result)
                presence_friends_only = true;
        }
        flags->set(_has_voice_bit, voice_device_connected);
        flags->set(_online_communications_allowed_everyone_bit, communications);
        flags->set(_online_communications_allowed_friends_only_bit, communications_friends_only);
        flags->set(_online_profile_viewing_allowed_everyone_bit, profile_viewing);
        flags->set(_online_profile_viewing_allowed_friends_only_bit, profile_viewing_friends_only);
        flags->set(_online_content_purchase_allowed_bit, purchase_content);
        flags->set(_online_presence_allowed_everyone_bit, presence);
        flags->set(_online_presence_allowed_friends_only_bit, presence_friends_only);
        record->m_time_controller_signed_out = 0;
    }
    else if (session_signed_in)
    {
        unsigned long sign_out_time = record->m_time_controller_signed_out;
        if (sign_out_time == 0)
        {
            record->m_time_controller_signed_out = network_time_get();
        }
        else if ((long)(network_time_get() - sign_out_time) > 1000)
        {
            sign_out_controller(false);
            flags->clear();
            memset(record->m_display_name, 0, sizeof(record->m_display_name));
            record->m_time_controller_signed_out = 0;
        }
    }

    flags->set(_attached_bit, has_gamepad);
    if (has_gamepad != was_attached)
    {
        if (has_gamepad)
        {
            if (in_use())
                user_interface_controller_attached(controller_index);
        }
        else
        {
            if (in_use())
                user_interface_controller_detached(controller_index);
        }
    }
}

// @address 0x99910 ?update@c_controller_interface@@QAAXK@Z
void c_controller_interface::update(unsigned long)
{
    update_controller_properties();
    if (is_signed_in_to_machine()) {
        if (!user_interface_get_storage_device_selection_deferred()) {
        e_controller_index controller_index = get_controller_index();
        const c_content_catalogue *catalogue = (const c_content_catalogue *)&content_catalogues().user_catalogues[controller_index];
        if (!content_catalogue_has_storage_device(catalogue) && !TEST_BIT16(this->m_state_flags, _storage_device_selection_performed_bit)) {
            if (!content_catalogues().user_storage_devices[controller_index].is_being_selected()) {
                if (!user_interface_error_manager_get()->any_error_active_for_controller(controller_index))
                    content_catalogue_display_device_selection_guide_interface(controller_index);
            }
        }
        }
    }
    bool in_use = is_signed_in_to_machine() || TEST_BIT16(this->m_state_flags, _temporary_bit);
    if (in_use) {
        c_player_profile_interface *profile = get_player_profile_interface();
        profile->update(get_controller_index());
    }
    content_catalogue_update_enumeration_task(&content_catalogues().user_catalogues[get_controller_index()]);
    m_marketplace->update();
}

__forceinline c_controller_interface::c_controller_interface() :
    m_state_flags(0),
    m_user_index(-1)
{
    memset(m_display_name, 0, sizeof(m_display_name));
    m_hash_bits = 0;
    m_hash_bits_last_game_instance = 0;
    m_achievements.clear();
    m_achievements.clear();
}

__forceinline c_controller_interface::~c_controller_interface()
{
}

__forceinline s_controller_globals::s_controller_globals()
{
}

__forceinline s_controller_globals::~s_controller_globals()
{
}

extern "C" {
s_controller_globals g_controller_globals;
}

