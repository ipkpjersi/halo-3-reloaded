// objectslibxbox/device_terminals.obj: from the records 0x3647f8 0x364818 0x364bc8 0x364d08 0x365c60 0x365e38 0x365ea8 0x366018 0x366250 0x366298 0x366430 0x495f20
#include "game/player_control_deterministic_globals.h"
#include "math/real_math_constants.h"
#include "render/scripted_exposure.h"
#include "game/player_control_globals.h"
#include "memory/tls_globals.h"
#include "sound/game_sound.h"
#include "game/game_achievements_types.h"
#include "interface/c_player_profile.h"
#include "interface/controller_types.h"
#include "interface/controller_inline.h"
#include "shell/shell.h"
#include "cseries/cseries_wrapped.h"
#include "game/game_globals_storage.h"
#include <math.h>
#include "math/real_math.h"
#include "memory/data.h"
#include "interface/gui_widget.h"
#include <new>
#include <string.h>
#include "game/game_time_types.h"
#include "interface/user_interface_messages.h"
#include "game/players.h"
#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"
#include "interface/user_interface_memory.h"
#include "objects/objects.h"
#include "camera/director.h"
#include "items/equipment.h"
#include "render/camera_fx_settings.h"
#include "devices/device_terminals.h"
#include "devices/device_datum.h"
#include "devices/device_definitions.h"
#include "game/player_types.h"
#include "interface/gui_custom_bitmap_widget.h"
#include "interface/gui_screens/terminals/gui_screen_terminals.h"
#include "objects/object_datum.h"
#include "sound/game_sound_definitions.h"
#include "cache/cache_files.h"
#include "tag_files/tag_groups.h"
#include "interface/c_gui_screen_widget.h"
#include "interface/c_window_manager.h"
#include "interface/user_interface_window_manager.h"
#include "render/camera_fx_globals.h"
#include "game/game_achievements.h"
#include "hs/hs_function_globals.h"
#include "interface/chud/chud_persistent_global_data.h"
#include "items/equipment_globals.h"
#include "game/players_globals_types.h"
#include "game/player_control_types.h"
#include "camera/camera_scripting_globals.h"
#include "objects/object_header.h"
#include "game/game_time_inline.h"
#include "game/game_globals_inline.h"
#include "math/random_math_range.h"
#include "tag_files/string_ids.h"
// @address 0x36504 k_scripted_sound_default_decibels
// @address 0x1201f5c x_persistent_global_data
// @address 0x1201e7c players_globals
// @compiler xdk6130
// @flags /TP /O2 /Oc
// @address 0x37a6d8 ?apply_initial_state@c_load_terminal_screen_message@@UBAXPAVc_gui_screen_widget@@@Z
// @address 0x37a6f8 ?device_terminal_new@@YA_NJPAUobject_placement_data@@PA_N@Z
// @address 0x37bd90 ?terminal_seek@@YAXJMMM@Z
// @address 0x37bf00 ?terminal_seek_to_zero@@YAXJM@Z
// @address 0x37c138 ?terminal_get_reading_mode@@YA_NJ@Z
// @address 0x37c318 ?device_terminal_compute_function_value@@YA_NJJJPAMPA_N1@Z
// @address 0x4ad210 ?get_scroll_rate@c_gui_screen_terminal@@QBAMXZ


class c_load_terminal_screen_message : public c_load_screen_message
{
public:
    __forceinline c_load_terminal_screen_message(e_controller_index controller_index, e_window_index window_index, long layered_position, long terminal_index)
        : c_load_screen_message(_string_id_gui__terminal_screen, controller_index, window_index, layered_position), m_terminal_index(terminal_index)
    {
    }
    virtual void apply_initial_state(c_gui_screen_widget *screen_widget) const;
private:
    long m_terminal_index;
};

typedef char terminal_flags_offset[(offsetof(_terminal_datum, flags) == 0x228) ? 1 : -1];
typedef char terminal_state_timer_offset[(offsetof(_terminal_datum, state_timer) == 0x22c) ? 1 : -1];
typedef char terminal_screen_state_timer_offset[(offsetof(_terminal_datum, screen_state_timer) == 0x230) ? 1 : -1];
typedef char terminal_reading_mode_transition_ticks_offset[(offsetof(_terminal_datum, reading_mode_transition_ticks) == 0x25a) ? 1 : -1];
typedef char terminal_seek_initial_position_offset[(offsetof(_terminal_datum, seek_initial_position) == 0x284) ? 1 : -1];
typedef char terminal_can_exit_offset[(offsetof(_terminal_datum, can_exit) == 0x29c) ? 1 : -1];

void c_load_terminal_screen_message::apply_initial_state(c_gui_screen_widget *screen_widget) const
{
    c_gui_screen_terminal *terminal_screen = static_cast<c_gui_screen_terminal *>(screen_widget);
    terminal_screen->initialize(m_terminal_index);
}

// @address 0x24880 k_terminal_scroll_rates
// @rdata 0x82024880..0x8202489c
const float k_terminal_scroll_rates[7] = { 1.64f, 3.68f, 1.82f, 5.53f, 4.43f, 15.76f, 1.82f };
// @rdata-end

// @address 0x11bcc00 layer1_x_value
// @address 0x11bcc04 layer1_y_value
float layer1_x_value;
float layer1_y_value;

static __forceinline void device_terminals_seek_direction(float speed, real_vector2d *velocity)
{
    float angle = _real_random_range(tls_random_seed(), 0.0f, 6.2831855f);
    set_real_vector2d(velocity, (float)cos(angle), (float)sin(angle));
    scale_vector2d(velocity, speed, velocity);
}

bool device_terminal_new(long terminal_index, object_placement_data *placement, bool *)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    terminal->flags = 0;
    terminal->state = _terminal_state_default;
    terminal->state_timer = 0;
    terminal->reader_unit_index = -1;
    terminal->screen_state = _terminal_screen_inactive;
    float *orientation = &terminal->activation_error_and_frame_color_values.i;
    orientation[0] = 0.0f;
    orientation[1] = 0.0f;
    terminal->screen_state_timer = 0;
    orientation[2] = 0.0f;
    terminal->scroll_velocity = *global_zero_vector2d;
    real_point2d origin = *global_origin2d;
    terminal->reading_mode = 0.0f;
    terminal->overlay_intensity = 0.0f;
    terminal->desired_reading_mode = false;
    terminal->hex_intensity = 1.0f;
    terminal->reading_mode_transition_ticks = 0;
    terminal->reading_mode_max_transition_ticks = 0;
    terminal->currently_seeking = false;
    terminal->scroll_position = origin;
    terminal->finished_seek = false;
    terminal->seek_transitioning_to_zero = false;
    terminal->seek_transition_ticks = 0;
    terminal->seek_transition_max_ticks = 0;
    terminal->seek_ticks = 0;
    terminal->seek_desired_velocity = *global_zero_vector2d;
    terminal->seek_original_velocity = *global_zero_vector2d;
    terminal->seek_b = *global_zero_vector2d;
    real_vector2d jerk = *global_zero_vector2d;
    terminal->can_exit = false;
    terminal->seek_c = jerk;
    return true;
}

// @address 0x37aab0 terminal_end
extern "C" void terminal_end(long terminal_index)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    terminal_definition *definition = TAG_GET('term', terminal_definition, terminal->definition_index);
    c_gui_screen_widget *screen = g_window_manager.get_screen_by_name(_console_window, _string_id_gui__terminal_screen);
    if (screen)
        screen->transition_out_with_transition_type(_transition_out_normal, _screen_transition_type_normal);
    players_globals->reading_terminal = false;
    player_control_globals->action_test_flags &= ~FLAG(_player_control_action_test_dismiss_ui_bit);
    float value_a = scripted_exposure_game_globals->m_exposure_stops;
    render_animate_exposure_full(value_a, value_a, scripted_exposure_game_globals->m_exposure_blend, 0.0f, 0.5f);
    long sound_index = definition->deactivation_sound.index;
    if (sound_index != -1)
        scripted_sound_new_internal(sound_index, terminal_index, 1.0f, k_scripted_sound_default_decibels, k_scripted_sound_default_decibels, -1, 0);
    director_script_camera(false);
    c_chud_manager::x_persistent_global_data->m_chud_scripting_globals.m_show_all = true;
    if (terminal->reader_unit_index != -1)
        object_set_hidden(terminal->reader_unit_index, false);
    terminal = (_terminal_datum *)object_get(terminal_index);
    terminal->screen_state = _terminal_screen_inactive;
    terminal->screen_state_timer = 0;
}

// @address 0x37bd20 terminal_is_unread
extern "C" unsigned char terminal_is_unread(int terminal_index)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    terminal_definition *definition = TAG_GET('term', terminal_definition, terminal->definition_index);
    unsigned char result = true;
    if (((1 << (definition->terminal_number - 1)) & players_globals->terminals_read) != 0)
        result = false;
    return result;
}

void terminal_seek(long terminal_index, float transition_time, float max_velocity, float seek_time)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    device_terminals_seek_direction(max_velocity, &terminal->seek_desired_velocity);
    terminal->seek_original_velocity = terminal->scroll_velocity;
    terminal->seek_transition_ticks = 0;
    terminal->seek_transition_max_ticks = (short)game_seconds_to_ticks_round(transition_time);
    terminal->seek_ticks = (short)game_seconds_to_ticks_round(seek_time);
    terminal->currently_seeking = true;
    terminal->finished_seek = false;
    terminal->seek_transitioning_to_zero = false;
}

void terminal_seek_to_zero(long terminal_index, float transition_time)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    terminal->seek_original_velocity = terminal->scroll_velocity;
    terminal->seek_desired_velocity = *global_zero_vector2d;
    terminal->seek_transition_ticks = 0;
    terminal->seek_transition_max_ticks = (short)game_seconds_to_ticks_round(transition_time);
    terminal->seek_ticks = 0;
    terminal->finished_seek = false;
    terminal->seek_transitioning_to_zero = true;
    transition_time = (float)terminal->seek_transition_max_ticks * tls_game_time_globals()->tick_length;
    bool negative_x = terminal->scroll_velocity.i < 0.0f;
    bool negative_y = terminal->scroll_velocity.j < 0.0f;
    float offset_x = negative_x ? -0.625f : 0.375f;
    float offset_y = negative_y ? -0.625f : 0.375f;
#if (!defined(_XBOX) || defined(__clang__)) && (defined(PORT_MACOS_ARM64) || defined(PORT_ANDROID))
    // Windows packs the converted dwords with PACKSSDW before the conditional
    // word negation. A two-lane short store alone would truncate the dwords.
    long wide_turns_x = (long)(terminal->scroll_velocity.i * transition_time * 0.75f);
    long wide_turns_y = (long)(terminal->scroll_velocity.j * transition_time * 0.75f);
    short turns_x = (short)PIN(wide_turns_x, -32768L, 32767L);
    short turns_y = (short)PIN(wide_turns_y, -32768L, 32767L);
#else
    short turns_x = (short)(terminal->scroll_velocity.i * transition_time * 0.75f);
    short turns_y = (short)(terminal->scroll_velocity.j * transition_time * 0.75f);
#endif
    if (negative_x) turns_x = -turns_x;
    if (negative_y) turns_y = -turns_y;
    real_point2d destination = { (float)turns_x + offset_x, (float)turns_y + offset_y };
    terminal->seek_initial_position = terminal->scroll_position;
    float time_squared = transition_time * transition_time;
    float time_cubed = time_squared * transition_time;
    real_vector2d displacement;
    vector_from_points2d(&terminal->seek_initial_position, &destination, &displacement);
    float jerk_x = terminal->seek_original_velocity.i / time_squared - displacement.i / time_cubed * 2.0f;
    float acceleration_x = terminal->seek_original_velocity.i / transition_time * -0.5f - jerk_x * transition_time * 1.5f;
    terminal->seek_b.i = acceleration_x;
    terminal->seek_c.i = jerk_x;
    float jerk_y = terminal->seek_original_velocity.j / time_squared - displacement.j / time_cubed * 2.0f;
    float acceleration_y = terminal->seek_original_velocity.j / transition_time * -0.5f - jerk_y * transition_time * 1.5f;
    terminal->seek_b.j = acceleration_y;
    terminal->seek_c.j = jerk_y;
}

bool terminal_get_reading_mode(long terminal_index)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    if (terminal->reading_mode_max_transition_ticks == terminal->reading_mode_transition_ticks)
        return terminal->desired_reading_mode;
    else
        return !terminal->desired_reading_mode;
}

static __forceinline bool device_terminals_controller_flag_test(const c_controller_interface *controller, long bit)
{
    return (controller->m_state_flags & (1 << bit)) != 0;
}


// @address 0x37c180 terminal_mark_as_read
extern "C" void terminal_mark_as_read(long terminal_index)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    terminal_definition *definition = TAG_GET('term', terminal_definition, terminal->definition_index);
    short difficulty = game_is_campaign() ? tls_game_globals()->options.campaign_difficulty : _campaign_difficulty_level_normal;
    bool legendary = difficulty >= _campaign_difficulty_level_impossible;
    for (e_controller_index controller_index = _controller0; controller_index != k_no_controller;
        controller_index = next_controller(controller_index))
    {
        c_controller_interface *controller = controller_get(controller_index);
        bool valid = controller->is_signed_in_to_machine() || device_terminals_controller_flag_test(controller, _temporary_bit);
        if (valid)
        {
            c_player_profile_interface *profile = controller->get_player_profile_interface();
            long completed;
            if (legendary)
                completed = profile->get_campaign_terminal_read_level2_bitvector();
            else
                completed = profile->get_campaign_terminal_read_level1_bitvector();
            long terminal_bit = 1 << (definition->terminal_number - 1);
            if ((terminal_bit & completed) == 0)
            {
                long new_completed = terminal_bit | completed;
                if ((new_completed & 0x7f) == 0x7f)
                    game_grant_achievement_to_local_player(controller_index, _achievement_complete_access_all_terminals, false);
                if (legendary)
                    profile->set_campaign_terminal_read_level2_bitvector((short)new_completed, true);
                else
                    profile->set_campaign_terminal_read_level1_bitvector((short)new_completed, true);
            }
        }
    }
    if (definition->terminal_number > 0)
        players_globals->terminals_read |= 1 << (definition->terminal_number - 1);
}

bool device_terminal_compute_function_value(long terminal_index, long function_index, long, float *value, bool *active, bool *)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    float result = 0.0f;
    bool valid = true;
    switch (function_index)
    {
    case _string_id_global__terminal_error:
        result = terminal->activation_error_and_frame_color_values.j;
        break;
    case _string_id_global__activation:
        result = terminal->activation_error_and_frame_color_values.i;
        break;
    case _string_id_global__layer0_x:
        result = terminal->scroll_position.x;
        break;
    case _string_id_global__layer0_y:
        result = terminal->scroll_position.y;
        break;
    case _string_id_global__layer1_x:
        result = layer1_x_value;
        break;
    case _string_id_global__layer1_y:
        result = layer1_y_value;
        break;
    case _string_id_global__hex_intensity:
        result = terminal->activation_error_and_frame_color_values.i <= terminal->hex_intensity ? terminal->activation_error_and_frame_color_values.i : terminal->hex_intensity;
        break;
    case _string_id_global__overlay_intensity:
        result = terminal->overlay_intensity;
        break;
    case _string_id_global__reading_mode:
        result = terminal->reading_mode;
        break;
    case _string_id_global__frame_color:
        result = terminal->activation_error_and_frame_color_values.k;
        break;
    case _string_id_global__scroll_speed:
        result = sqrtf(terminal->scroll_velocity.i * terminal->scroll_velocity.i + terminal->scroll_velocity.j * terminal->scroll_velocity.j) * 0.16666667f;
        break;
    default:
        valid = false;
        break;
    }
    if (valid)
    {
        result = (result > 0.0f ? result : 0.0f) < 1.0f ? (result > 0.0f ? result : 0.0f) : 1.0f;
        *value = result;
        *active = result > 0.0f;
    }
    return valid;
}

float c_gui_screen_terminal::get_scroll_rate() const
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(m_terminal_index);
    terminal_definition *definition = TAG_GET('term', terminal_definition, terminal->definition_index);
    long index = definition->terminal_number - 1;
    if (index < 0 || index >= 7)
        index = 0;
    return k_terminal_scroll_rates[index];
}

// @rdata 0x82022578
static const float k_terminal_zero = 0.0f;
// @rdata 0x82029ca4
static const float k_terminal_facing_cosine = 0.70710677f;
// @rdata 0x8202a6fc pooled
static const float k_terminal_player_distance_squared = 4.0f;

static __forceinline void device_terminals_direction(const real_point3d *position, const real_point3d *origin, real_vector3d *direction)
{
    direction->i = position->x - origin->x;
    direction->j = position->y - origin->y;
    direction->k = k_terminal_zero;
}

static __forceinline float device_terminals_distance_limit()
{
    return k_terminal_player_distance_squared;
}

// @address 0x37bb48 device_terminal_allow_interaction
extern "C" bool device_terminal_allow_interaction(long terminal_index, const real_point3d *point)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    bool result = false;
    if (terminal->state == _terminal_state_default && !(static_cast<unsigned short>(terminal->flags) & FLAG(_terminal_start_bit)))
    {
        if (point)
        {
            real_point3d origin;
            real_vector3d forward, up;
            object_get_origin(terminal_index, &origin);
            object_get_orientation(terminal_index, &forward, &up);
            real_vector3d direction;
            device_terminals_direction(point, &origin, &direction);
            normalize3d(&direction);
            if ((forward.i * direction.i + direction.j * forward.j) + direction.k * forward.k > k_terminal_facing_cosine)
            {
                result = true;
                if (tls_game_globals()->options.game_mode == _game_mode_campaign && players_get_active_and_in_game_count(true) > 1)
                {
                    c_data_iterator<player_datum> iterator;
                    iterator.m_iterator.absolute_index = -1;
                    iterator.m_iterator.index = -1;
                    iterator.m_iterator.data = tls_player_data();
                    while (iterator.next())
                    {
                        player_datum *player = iterator.get_datum();
                        if (player->unit_index != -1)
                        {
                            real_point3d player_position;
                            object_get_origin(player->unit_index, &player_position);
                            float x = origin.x - player_position.x;
                            float y = origin.y - player_position.y;
                            float z = origin.z - player_position.z;
                            if (x*x + (z*z + y*y) > device_terminals_distance_limit())
                            {
                                result = false;
                                break;
                            }
                        }
                    }
                }
            }
        }
        else
            result = true;
    }
    return result;
}

// @rdata 0x82024774 alias
static const long device_terminals_primary_labels[5] = { _string_id_gui__error_window0, _string_id_gui__error_window1, _string_id_gui__error_window2, _string_id_gui__error_window3, _string_id_gui__error_window4 };
// @rdata 0x82024844 alias
static const long device_terminals_secondary_labels[3] = { _string_id_gui__military, _string_id_gui__public, _string_id_gui__private };
// @rdata 0x82024850 alias
static const long device_terminals_icon_labels[10] = { _string_id_gui__military, _string_id_gui__public, _string_id_gui__private, _string_id_gui__librarian, _string_id_gui__didact, _string_id_gui__mendicant, _string_id_gui__offensive, _string_id_gui__gravemind, _string_id_gui__fleet, _string_id_gui__spark };

static __forceinline long device_terminals_get_label(const long *const &labels, short index)
{
    return labels[index];
}

static __forceinline void device_terminals_set_reading_mode(long terminal_index, bool reading, short duration)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    if (terminal->desired_reading_mode != reading)
    {
        terminal->desired_reading_mode = reading;
        terminal->reading_mode_max_transition_ticks = duration;
        terminal->reading_mode_transition_ticks = 0;
    }
    if (reading)
        terminal->currently_seeking = false;
}

static __forceinline void device_terminals_set_screen_state(long terminal_index, short state)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    terminal->screen_state = state;
    terminal->screen_state_timer = 0;
}

static __forceinline void device_terminals_stop_seeking(long terminal_index)
{
    ((_terminal_datum *)object_get(terminal_index))->currently_seeking = false;
}

static __forceinline void device_terminals_screen_set_final_state(c_gui_screen_terminal *terminal)
{
    short i;
    terminal_difficulty_setting *display;
    terminal_definition *definition;
    short difficulty;
    c_gui_widget *child;
    short icon_flags;
    short icon_mask;
    c_gui_custom_bitmap_widget *image_widget;
    short image_index;
    unsigned short image_id;

    if (terminal->m_state == c_gui_screen_terminal::_story)
        return;
    display = 0;
    definition = TAG_GET('term', terminal_definition, ((_terminal_datum *)object_get(terminal->m_terminal_index))->definition_index);
    difficulty = game_is_campaign() ? tls_game_globals()->options.campaign_difficulty : _campaign_difficulty_level_normal;
    if (difficulty >= 0 && difficulty < k_campaign_difficulty_levels_count)
        display = &definition->settings[difficulty];
    terminal->m_state = c_gui_screen_terminal::_story;
    terminal->m_screen_index = 0;
    terminal->m_state_timer = 0;
    gui_screen_terminal_set_screen_index(terminal, 0);
    terminal->m_prescreen_delay_ticks = (short)game_seconds_to_ticks_round(1.0f);
    child = ((c_gui_widget *)terminal)->get_child_widget(_gui_text, _string_id_gui__main);
    child->set_visible(false);
    child = ((c_gui_widget *)terminal)->get_child_widget(_gui_bitmap, _string_id_gui__start_icon);
    icon_flags = 0;
    if (display)
        icon_flags = display->story_content_flags;
    if (child)
        child->set_visible(true);
    for (i = 0; i < 3; ++i)
    {
        child = ((c_gui_widget *)terminal)->get_child_widget(_gui_group, device_terminals_get_label(device_terminals_secondary_labels, i));
        if (child)
            child->set_visible(((1 << i) & (short)icon_flags) != 0);
    }
    icon_mask = (short)(icon_flags & 0x3f8);
    for (i = 0; i < 10; ++i)
    {
        child = ((c_gui_widget *)terminal)->get_child_widget(_gui_bitmap, device_terminals_get_label(device_terminals_icon_labels, i));
        if (child)
            child->set_visible(((1 << i) & icon_mask) != 0);
    }
    for (i = 0; i < 5; ++i)
    {
        child = ((c_gui_widget *)terminal)->get_child_widget(_gui_group, device_terminals_get_label(device_terminals_primary_labels, i));
        if (child)
            child->set_visible(false);
    }
    if (!display)
        return;
    child = ((c_gui_widget *)terminal)->get_child_widget(_gui_bitmap, _string_id_gui__terminals_images);
    if (!child)
        return;
    image_widget = (c_gui_custom_bitmap_widget *)child;
    image_index = -1;
    image_id = display->story_image_frame_index;
    if (image_id != 0xffff)
        image_index = (short)image_id;
    else
        child->set_visible(false);
    if (image_index >= 0 && image_index < 8)
    {
        strncpy(image_widget->m_desired_async_file_to_display, g_terminal_image_filenames[image_index], 0x100);
        image_widget->m_use_compressed_format = false;
        image_widget->m_desired_aspect_ratio = _custom_bitmap_desired_aspect_ratio_stretch_to_fit;
        child->set_visible(true);
    }
}

// @rdata 0x8202a6fc pooled
static const float device_terminals_activation_seconds = 4.0f;
// @rdata 0x82022c68
static const float device_terminals_seek_seconds = 2.5f;
// @rdata 0x82022e18
static const float device_terminals_seek_speed = 0.1f;
// @rdata 0x820266e4
static const float device_terminals_reading_seconds = 1.5f;
// @rdata 0x82032ef4
static const float device_terminals_reading_delay_seconds = 20.0f;
// @rdata 0x820228ac
static const float device_terminals_scroll_seconds = 10.0f;
// @rdata 0x820242c0
static const float device_terminals_exit_seek_seconds = 5.0f;
// @rdata 0x82039de0
static const float device_terminals_exit_seek_speed = 6.0f;

// @rdata 0x82036504 alias
static const float device_terminals_zero_decibels = 0.0f;

static __forceinline void device_terminals_play_reading_sound(long definition_index, long terminal_index, const real_decibel &gain)
{
    scripted_sound_new_internal(definition_index, terminal_index, k_real_one, gain, gain, -1, 0);
}

static __forceinline long device_terminals_update_seconds_to_ticks_round(float seconds, float half_tick)
{
    return (long)(seconds * (float)tls_game_time_globals()->tick_rate + half_tick);
}

static __forceinline long device_terminals_update_round_ticks(const float &ticks, float half_tick)
{
    return (long)(ticks + half_tick);
}

static __forceinline long device_terminals_update_half_seconds_to_ticks_round(float seconds, float half_tick)
{
    float ticks = (float)tls_game_time_globals()->tick_rate * seconds;
    return device_terminals_update_round_ticks(ticks * half_tick, half_tick);
}

static __forceinline bool device_terminals_update_flag_test(unsigned long flags, long bit)
{
    return _rotl(flags, 32 - bit) & 1;
}

static __forceinline float device_terminals_update_random_range(unsigned long *seed, float lower, float upper, float scale)
{
    random_seed_next(seed);
    return lower + (upper - lower) * (scale * (float)(*seed >> 16));
}

// @address 0x37abf0 ?device_terminal_update@@YA_NJ@Z
bool device_terminal_update(long terminal_index)
{
    _terminal_datum *terminal = (_terminal_datum *)object_get(terminal_index);
    long old_state = terminal->state;
    long new_state = old_state;
    terminal_definition *definition = TAG_GET('term', terminal_definition, terminal->definition_index);
    float half_tick = k_real_half;
    switch (old_state)
    {
    case _terminal_state_default:
        if (static_cast<unsigned short>(terminal->flags) & FLAG(_terminal_start_bit))
        {
            terminal_start(terminal_index);
            new_state = _terminal_state_fly_in;
        }
        break;
    case _terminal_state_fly_in:
        if (terminal->state_timer > device_terminals_update_seconds_to_ticks_round(device_terminals_activation_seconds, half_tick))
        {
            void *memory = user_interface_malloc_tracked(sizeof(c_load_terminal_screen_message), 0, 0);
            c_load_terminal_screen_message *message =
                memory ? new (memory) c_load_terminal_screen_message(k_any_controller, _console_window, _string_id_gui__top_most, terminal_index) : 0;
            if (message)
                user_interface_messaging_post(message);
            player_control_globals->action_test_flags &= ~FLAG(_player_control_action_test_dismiss_ui_bit);
            new_state = _terminal_state_ui;
        }
        break;
    case _terminal_state_ui:
        if (terminal->state_timer > 5 && device_terminals_update_flag_test((long)g_player_control_globals_deterministic->deterministic_action_test_flags, _player_control_action_test_dismiss_ui_bit))
        {
            terminal_end(terminal_index);
            new_state = _terminal_state_default;
        }
        break;
    }
    if (new_state != old_state)
    {
        terminal->state = (e_terminal_state)new_state;
        terminal->state_timer = 0;
    }
    else if (terminal->state_timer < 0x7fff)
        ++terminal->state_timer;

    switch (terminal->state)
    {
    case _terminal_state_default:
        if (terminal->activation_error_and_frame_color_values.i > 0.0f)
        {
            short duration = (short)device_terminals_update_seconds_to_ticks_round(k_real_two, half_tick);
            if (terminal->state_timer > duration)
                terminal->activation_error_and_frame_color_values.i = 0.0f;
            else
                terminal->activation_error_and_frame_color_values.i = k_real_one - (float)terminal->state_timer / (float)duration;
        }
        else
            terminal->activation_error_and_frame_color_values.i = 0.0f;
        terminal->activation_error_and_frame_color_values.k = 0.0f;
        break;
    case _terminal_state_fly_in:
        terminal->activation_error_and_frame_color_values.i = (float)terminal->state_timer /
            (float)device_terminals_update_seconds_to_ticks_round(device_terminals_activation_seconds, half_tick);
        terminal->activation_error_and_frame_color_values.k = (k_real_one - terminal->activation_error_and_frame_color_values.i) * k_real_third + 0.666f;
        break;
    case _terminal_state_ui:
        terminal->activation_error_and_frame_color_values.i = k_real_one;
        break;
    }

    float orientation_scale = k_real_third;
    c_gui_screen_terminal *screen = (c_gui_screen_terminal *)g_window_manager.get_screen_by_name(_console_window, _string_id_gui__terminal_screen);
    float random_scale = 1.0f / 65535.0f;
    bool update_screen = true;
    while (update_screen)
    {
        short old_screen_state = terminal->screen_state;
        short new_screen_state = old_screen_state;
        update_screen = false;
        switch (old_screen_state)
        {
        case _terminal_screen_inactive:
            device_terminals_set_reading_mode(terminal_index, false, (short)device_terminals_update_seconds_to_ticks_round(k_real_one, half_tick));
            break;
        case _terminal_screen_intro:
            if (terminal->screen_state_timer < device_terminals_update_seconds_to_ticks_round(device_terminals_activation_seconds, half_tick))
            {
                if (!terminal->currently_seeking || terminal->finished_seek)
                {
                    float time = device_terminals_update_random_range(tls_random_seed(), device_terminals_seek_seconds, 3.5f, random_scale);
                    float speed = device_terminals_update_random_range(tls_random_seed(), device_terminals_seek_speed, 0.5f, random_scale);
                    terminal_seek(terminal_index, time, speed, 0.0f);
                }
            }
            else if (terminal->finished_seek)
            {
                if (!terminal->seek_transitioning_to_zero)
                {
                    float time = device_terminals_update_random_range(tls_random_seed(), device_terminals_seek_seconds, 3.5f, random_scale);
                    terminal_seek_to_zero(terminal_index, time);
                }
                else
                    new_screen_state = (1 << (definition->terminal_number - 1)) & players_globals->terminals_read ? _terminal_screen_story : _terminal_screen_dummy;
            }
            break;
        case _terminal_screen_dummy:
            device_terminals_set_reading_mode(
                terminal_index, true, (short)device_terminals_update_seconds_to_ticks_round(device_terminals_reading_seconds, half_tick));
            if (terminal_get_reading_mode(terminal_index) && screen)
                gui_screen_terminal_set_state(screen, c_gui_screen_terminal::_dummy);
            if (!device_terminals_update_flag_test(terminal->flags, _terminal_disallow_error_bit) &&
                terminal->screen_state_timer > device_terminals_update_seconds_to_ticks_round(device_terminals_reading_delay_seconds, half_tick))
            {
                new_screen_state = _terminal_screen_error;
                if (definition->error_sound.index != -1)
                {
                    device_terminals_play_reading_sound(
                        definition->error_sound.index, terminal_index, *(const real_decibel *)&device_terminals_zero_decibels);
                }
            }
            terminal->activation_error_and_frame_color_values.j = 0.0f;
            terminal->activation_error_and_frame_color_values.k = terminal->reading_mode * orientation_scale + 0.666f;
            break;
        case _terminal_screen_error:
        {
            float duration;
            if (screen)
            {
                gui_screen_terminal_set_state(screen, c_gui_screen_terminal::_error);
                duration = screen->get_scroll_rate() + device_terminals_activation_seconds;
            }
            else
                duration = device_terminals_scroll_seconds;
            terminal->activation_error_and_frame_color_values.j = k_real_one;
            terminal->activation_error_and_frame_color_values.k = orientation_scale;
            if (!terminal_is_unread(terminal_index))
            {
                if (terminal->screen_state_timer > device_terminals_update_half_seconds_to_ticks_round(duration, half_tick))
                {
                    new_screen_state = _terminal_screen_dummy;
                    terminal->flags |= FLAG(_terminal_disallow_error_bit);
                }
            }
            else if (terminal->screen_state_timer > device_terminals_update_seconds_to_ticks_round(duration, half_tick))
                new_screen_state = _terminal_screen_seek;
            break;
        }
        case _terminal_screen_seek:
            if (screen)
                gui_screen_terminal_set_state(screen, c_gui_screen_terminal::_clear);
            device_terminals_set_reading_mode(terminal_index, false, (short)device_terminals_update_seconds_to_ticks_round(k_real_one, half_tick));
            if (!terminal_get_reading_mode(terminal_index))
            {
                if (!terminal->currently_seeking)
                    terminal_seek(terminal_index, device_terminals_exit_seek_seconds, device_terminals_exit_seek_speed, device_terminals_activation_seconds);
                else if (terminal->finished_seek)
                {
                    if (!terminal->seek_transitioning_to_zero)
                        terminal_seek_to_zero(terminal_index, device_terminals_exit_seek_seconds);
                    else
                    {
                        terminal_mark_as_read(terminal_index);
                        new_screen_state = _terminal_screen_story;
                    }
                }
            }
            terminal->activation_error_and_frame_color_values.j = terminal->reading_mode;
            terminal->activation_error_and_frame_color_values.k = (k_real_one - terminal->reading_mode + k_real_one) * orientation_scale;
            break;
        case _terminal_screen_story:
            device_terminals_set_reading_mode(
                terminal_index, true, (short)device_terminals_update_seconds_to_ticks_round(device_terminals_reading_seconds, half_tick));
            if (terminal_get_reading_mode(terminal_index))
            {
                if (screen)
                    device_terminals_screen_set_final_state(screen);
                terminal->can_exit = true;
            }
            terminal->activation_error_and_frame_color_values.k = terminal->reading_mode * orientation_scale + 0.666f;
            break;
        }
        if (new_screen_state != old_screen_state)
        {
            device_terminals_set_screen_state(terminal_index, new_screen_state);
            update_screen = true;
        }
        else if (terminal->screen_state_timer < 0x7fff)
            ++terminal->screen_state_timer;
    }

    if (terminal->state == _terminal_state_fly_in || terminal->state == _terminal_state_ui)
    {
        if (terminal->seek_transition_ticks < terminal->seek_transition_max_ticks)
        {
            ++terminal->seek_transition_ticks;
            if (terminal->seek_transitioning_to_zero)
            {
                float time = (float)terminal->seek_transition_ticks * tls_game_time_globals()->tick_length;
                float time_squared = time * time;
                float time_cubed = time_squared * time;
                float acceleration_i = terminal->seek_b.i;
                float jerk_i = terminal->seek_c.i;
                float start_x = terminal->seek_initial_position.x;
                float start_velocity_i = terminal->seek_original_velocity.i;
                float acceleration_j = terminal->seek_b.j;
                float jerk_j = terminal->seek_c.j;
                float start_y = terminal->seek_initial_position.y;
                float start_velocity_j = terminal->seek_original_velocity.j;
                terminal->scroll_velocity.i = jerk_i * time_squared * 3.0f + acceleration_i * time * 2.0f + start_velocity_i;
                terminal->scroll_velocity.j = jerk_j * time_squared * 3.0f + acceleration_j * time * 2.0f + start_velocity_j;
                terminal->scroll_position.x = (acceleration_i * time_squared + (jerk_i * time_cubed + start_velocity_i * time)) + start_x;
                terminal->scroll_position.y = (acceleration_j * time_squared + (jerk_j * time_cubed + start_velocity_j * time)) + start_y;
            }
            else
            {
                float seek_fraction = (float)terminal->seek_transition_ticks / (float)terminal->seek_transition_max_ticks;
                real_vector2d velocity_change;
                subtract_vectors2d(&terminal->seek_desired_velocity, &terminal->seek_original_velocity, &velocity_change);
                point_from_line2d(&terminal->seek_original_velocity, &velocity_change, seek_fraction, &terminal->scroll_velocity);
            }
        }
        else
        {
            terminal->scroll_velocity = terminal->seek_desired_velocity;
            if (terminal->seek_ticks > 0)
                --terminal->seek_ticks;
            if (terminal->seek_ticks <= 0)
                terminal->finished_seek = true;
        }
        point_from_line2d(&terminal->scroll_position, &terminal->scroll_velocity, tls_game_time_globals()->tick_length, &terminal->scroll_position);
        float x = fmod(terminal->scroll_position.x, k_real_one);
        float y = fmod(terminal->scroll_position.y, k_real_one);
        if (x < 0.0f)
            x += 1.0f;
        if (y < 0.0f)
            y += 1.0f;
        terminal->scroll_position.x = PIN(x, 0.0f, 1.0f);
        terminal->scroll_position.y = PIN(y, 0.0f, 1.0f);
    }
    else
        terminal->scroll_velocity = *global_zero_vector2d;

    float reading_fraction;
    if ((short)terminal->reading_mode_transition_ticks < (short)terminal->reading_mode_max_transition_ticks)
    {
        ++terminal->reading_mode_transition_ticks;
        reading_fraction = (float)(short)terminal->reading_mode_transition_ticks / (float)(short)terminal->reading_mode_max_transition_ticks;
        if (!terminal->desired_reading_mode)
            reading_fraction = 1.0f - reading_fraction;
    }
    else
        reading_fraction = terminal->desired_reading_mode ? 1.0f : 0.0f;
    terminal->reading_mode = (1.0f - (float)cos(reading_fraction * 3.1415927f)) * 0.5f;
    terminal->overlay_intensity = reading_fraction;
    terminal->hex_intensity = 1.0f - reading_fraction * 0.25f;
    terminal->activation_error_and_frame_color_values.i = PIN(terminal->activation_error_and_frame_color_values.i, 0.0f, 1.0f);
    return true;
}

// @address 0x75c0c8 k_real_third
extern "C" {
float k_real_third = 0.333f;
}

