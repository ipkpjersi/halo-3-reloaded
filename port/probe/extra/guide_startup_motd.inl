// Included by guide_ingame_ui.cpp. A one-button Guide request keeps the main menu underneath from
// taking input. The presentation is full-screen even when the player has a split-screen profile.
static bool startup_motd_showing(const guide_view *view)
{
    return view->pane_count == 1 && view->panes[0].page == GUIDE_PAGE_MESSAGE_BOX &&
        view->panes[0].page_arg == GUIDE_MESSAGE_STARTUP_MOTD;
}

static IDirect3DTexture9 *startup_motd_art(bool &portrait)
{
    // Once opened, keep the same picture through dismissal and the fade, including across expiry.
    const port_startup_motd *message = port_live_startup_motd();
    static s_guide_picture picture = {};
    static bool is_portrait;
    if (!message || !message->jpeg_size || picture.invalid)
        return NULL;
    if (!picture.uploaded) {
        s_port_image_info info = {};
        if (message->jpeg_size > PORT_MOTD_JPEG_MAX ||
            !port_image_get_info(message->jpeg, message->jpeg_size, &info) ||
            info.file != k_port_image_file_jpeg || info.channels != 3 ||
            !((info.width == 476 && info.height == 190) || (info.width == 320 && info.height == 480))) {
            picture.invalid = true;
            return NULL;
        }
        is_portrait = info.width == 320;
    }
    portrait = is_portrait;
    IDirect3DTexture9 *texture = guide_picture_texture(&picture, message->jpeg, message->jpeg_size);
    if (!texture)
        picture.invalid = true; // stay text-only rather than retrying an unsuccessful upload every frame
    return texture;
}

static void draw_startup_motd(s_frame *frame, const guide_view *view, bool interactive)
{
    // Keep the transmission in the authored safe area. Only the backdrop extends
    // into letterboxing or the extra width of an ultrawide display.
    const float left = -frame->x / frame->scale, right = (frame->width - frame->x) / frame->scale;
    const float top = -frame->y / frame->scale, bottom = (frame->height - frame->y) / frame->scale;
    const float pixel = 1.0f / frame->scale;
    const float edge = k_authored_width - 48, inset = edge - 32;
    const unsigned long cyan = 0xff9fdcf3;
    fill_vertical(frame, left, top, right, bottom, 0xbc020916, 0xe0030811);
    fill_horizontal(frame, 48, 36, edge, 36 + pixel, 0xff6cbbe8, 0x955d9bce);
    fill_horizontal(frame, 48, 608, edge, 608 + pixel, 0x955d9bce, 0xff6cbbe8);
    text_line(frame, "NEW TRANSMISSION", k_font_title, 96, 43, inset, 44, cyan, _text_justification_left, true);

    // The portrait runs the full height of the blue band, beneath the leading
    // edge of the translucent copy panel. Keep older Service Record banners
    // intact and clear of the overlap, including any lettering at their edges.
    fill_corners(frame, 48, 88, edge, 568, 0xed00579d, 0xdd007db8, 0xe2003e76, 0xe204366a);
    bool portrait = false;
    IDirect3DTexture9 *art = startup_motd_art(portrait);
    if (art && portrait)
        draw_guide_picture(frame, art, 256, 328, 320, 480, 0xffffffff);
    else if (art)
        draw_guide_picture(frame, art, 232, 328, 320, 320 * (190.0f / 476.0f), 0xffffffff);

    const float panel = art && !portrait ? 408.0f : 368.0f;
    const float x = panel + 20, room = inset - x - 8;
    fill_vertical(frame, panel, 112, inset + 8, 568, 0xd100315f, 0x80005994);
    fill_horizontal(frame, panel, 112, edge, 152, 0xdc062039, 0xb000254c);
    fill_horizontal(frame, panel, 152, edge, 152 + pixel, 0xbf5ec4e4, 0x405ec4e4);

    wchar_t title[GUIDE_LABEL * 2], body[GUIDE_TEXT];
    to_wide(view->panes[0].title, title, GUIDE_LABEL * 2, true);
    to_wide(view->panes[0].body, body, GUIDE_TEXT, false);
    s_frame heading = *frame;
    const float title_width = text_width(frame, title, k_font_heading);
    if (title_width > room)
        heading.text_scale *= room / title_width;
    text(&heading, title, k_font_heading, x, 116, inset, 152, cyan, _text_justification_left, false);

    // Fit the whole message using the game's wrapping metrics, keeping the
    // portrait, title strip and footer fixed even for the longest publication.
    s_frame content = *frame;
    long font = k_font_body;
    const float body_top = 164, body_bottom = 552, available = body_bottom - body_top - 8;
    float width, height;
    measure(&content, body, font, room, &width, &height);
    if (width > room || height > available) {
        font = k_font_small;
        measure(&content, body, font, room, &width, &height);
        if (width > room || height > available) {
            const float sx = width > room ? room / width : 1.0f;
            const float sy = height > available ? available / height : 1.0f;
            content.text_scale *= sx < sy ? sx : sy;
        }
    }
    text(&content, body, font, x, body_top, inset, body_bottom, 0xffbbe5f6, _text_justification_left, true);

    wchar_t prompt[] = L"  Continue";
    prompt[0] = guide_prompt_character(port_input_last_source_is_kbm() != 0, _ui_character_a_button);
    const wchar_t *label = prompt[0] ? prompt : prompt + 2;
    const float start = inset - text_width(frame, label, k_font_body);
    text(frame, label, k_font_body, start - 8, 575, inset, 607, cyan, _text_justification_right, false);
    if (interactive)
        add_hit(frame, start - 16, 568, inset + 16, 608, GUIDE_TARGET_ACCEPT, -1, -1);
}
