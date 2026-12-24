#!/usr/bin/env python3
"""Coda OS hooks in the pinned Rockbox tree (~/rockbox, 7d090f24b9). Idempotent: every edit
is guarded by a marker, so re-running is a no-op. Everything is #ifdef CODA_OS, so the same
tree still builds stock Rockbox + the coda.rock plugin.

  python3 firmware/rockbox/os/patch_core.py [~/rockbox]

  apps/plugin.c     plugin_get_api(): the core's own API table, for Coda's rb pointer
  apps/main.c       Coda's first boot frame instead of the Rockbox logo; no clear after init
  apps/root_menu.c  boot into Coda; Rockbox's menus only after the hidden way out, and Back
                    at their root returns to Coda
  apps/apps.make    build Coda into the firmware (apps/coda/coda_os.make)
"""
import sys
from pathlib import Path

SRC = Path(sys.argv[1] if len(sys.argv) > 1 else Path.home() / "rockbox")
MARK = "CODA_OS"


def edit(rel, anchor, new, after=True, count=1):
    p = SRC / rel
    s = p.read_text()
    if (anchor + new if after else new + anchor) in s:
        return False
    assert s.count(anchor) == count, f"{rel}: anchor found {s.count(anchor)}x: {anchor[:60]!r}"
    s = s.replace(anchor, anchor + new if after else new + anchor)
    p.write_text(s)
    return True


def wrap(rel, old, new, marker, count=1):
    """Replace every `old` with `new` (which carries `marker`) once; a no-op afterwards."""
    p = SRC / rel
    s = p.read_text()
    if marker in s:
        return False
    assert s.count(old) == count, f"{rel}: found {s.count(old)}x: {old[:60]!r}"
    p.write_text(s.replace(old, new))
    return True


changed = []

# --- plugin.c: hand out the API table
p = SRC / "apps/plugin.c"
s = p.read_text()
if "plugin_get_api" not in s:
    s = s.replace("int plugin_load(const char* plugin, const void* parameter)\n{",
                  "/* Coda OS: Coda is linked into the firmware and calls the core through this */\n"
                  "const struct plugin_api *plugin_get_api(void)\n{\n    return &rockbox_api;\n}\n\n"
                  "int plugin_load(const char* plugin, const void* parameter)\n{", 1)
    p.write_text(s)
    changed.append(True)

# --- main.c: our first frame instead of the Rockbox logo; keep it on screen after init
changed.append(wrap("apps/main.c", "\n    show_logo_boot();\n",
    "\n#ifdef CODA_OS /* coda: boot frame */\n"
    "    {   /* Coda's boot animation, frame 0: shows while Rockbox starts up */\n"
    "        extern const struct plugin_api *plugin_get_api(void);\n"
    "        extern void coda_os_logo(const struct plugin_api *api);\n"
    "        coda_os_logo(plugin_get_api());\n"
    "    }\n"
    "#else\n    show_logo_boot();\n#endif\n", "coda: boot frame", count=2))   # native + hosted init()
p = SRC / "apps/main.c"
s = p.read_text()
old = ("    CHART(\"<init\");\n    FOR_NB_SCREENS(i)\n    {\n        screens[i].clear_display();\n"
       "        screens[i].update();\n    }\n")
if "#ifndef CODA_OS /* keep Coda's boot frame */" not in s:
    assert s.count(old) == 1
    s = s.replace(old, "    CHART(\"<init\");\n#ifndef CODA_OS /* keep Coda's boot frame */\n"
                       "    FOR_NB_SCREENS(i)\n    {\n        screens[i].clear_display();\n"
                       "        screens[i].update();\n    }\n#endif\n")
    p.write_text(s)
    changed.append(True)

# --- main.c: Coda's boot frame again before the backlight comes on, after the card mounts
# (now in the theme off the card) and after settings_apply's lcd_update. The screen is lit
# well before the boot animation starts; a frame that went wrong in between (the panel
# showed TV static on the H2) is replaced at each step instead of staying up until then.
LOGO_AGAIN = ("#ifdef CODA_OS /* coda: frame again */\n"
              "    {\n        extern const struct plugin_api *plugin_get_api(void);\n"
              "        extern void coda_os_logo(const struct plugin_api *api);\n"
              "        coda_os_logo(plugin_get_api());\n    }\n#endif\n")
changed.append(wrap("apps/main.c", "\n    backlight_init();\n",
                    "\n    backlight_init();\n" + LOGO_AGAIN.replace("frame again", "frame before the light"),
                    "coda: frame before the light", count=2))
changed.append(wrap("apps/main.c", "\n    settings_apply(true);\n",
                    "\n    settings_apply(true);\n" + LOGO_AGAIN.replace("frame again", "frame after settings"),
                    "coda: frame after settings", count=2))
changed.append(wrap("apps/main.c", "        CHART(\"<disk_mount_all\");\n",
                    "        CHART(\"<disk_mount_all\");\n" +
                    LOGO_AGAIN.replace("frame again", "frame once mounted").replace("\n    ", "\n        "),
                    "coda: frame once mounted"))

# --- lcd-x1000.c: the first DMA frame (lcd_dma_start's dummy) reads the shadow framebuffer
# from RAM; its zeroes from boot may still sit in the data cache, so write them back first
changed.append(wrap("firmware/target/mips/ingenic_x1000/lcd-x1000.c",
    "    lcd_tgt_enable(true);\n\n    lcd_dma_start();\n}\n",
    "    lcd_tgt_enable(true);\n\n"
    "#ifdef CODA_OS /* coda: clean first frame */\n    commit_dcache();\n#endif\n"
    "    lcd_dma_start();\n}\n", "coda: clean first frame"))

# --- panic.c: Coda's crash screen, then a restart (stock waits forever on this player)
changed.append(wrap("firmware/panic.c", "    va_end( ap );\n\n    lcd_set_viewport(NULL);\n",
    "    va_end( ap );\n\n"
    "#ifdef CODA_OS /* coda: crash screen */\n"
    "    {   /* Coda OS: say it in Coda's colours and restart; never returns on the device */\n"
    "        extern void coda_os_panic(const char *msg);\n"
    "        coda_os_panic(panic_buf);\n"
    "    }\n"
    "#endif\n"
    "    lcd_set_viewport(NULL);\n", "coda: crash screen"))

# --- misc.c: Coda's power-off animation instead of the "Shutting down" splash (and Coda's
# own low/empty battery note). Only the message changes: the battery checks, the order of
# the shutdown and the power-off itself are Rockbox's, untouched.
changed.append(wrap("apps/misc.c",
    "                if (global_settings.show_shutdown_message)\n"
    "                    splash(0, str(LANG_SHUTTINGDOWN));\n",
    "#ifdef CODA_OS /* coda: power-off animation */\n"
    "                {\n                    extern void coda_os_shutdown(int why);\n"
    "                    coda_os_shutdown(0);\n                }\n#else\n"
    "                if (global_settings.show_shutdown_message)\n"
    "                    splash(0, str(LANG_SHUTTINGDOWN));\n#endif\n",
    "coda: power-off animation"))
# ...and no blank frame before it: stock clears the screen and shows that before its splash,
# which flashed between Coda's last frame and its animation
changed.append(wrap("apps/misc.c",
    "        clear_screen_buffer(false);\n"
    "        FOR_NB_SCREENS(i)\n        {\n            screens[i].update();\n"
    "            screens[i].scroll_stop();\n        }\n",
    "#ifndef CODA_OS /* coda: no blank before the power-off */\n"
    "        clear_screen_buffer(false);\n#endif\n"
    "        FOR_NB_SCREENS(i)\n        {\n#ifndef CODA_OS\n            screens[i].update();\n#endif\n"
    "            screens[i].scroll_stop();\n        }\n",
    "coda: no blank before the power-off"))
changed.append(wrap("apps/misc.c",
    "                msg_id = LANG_WARNING_BATTERY_LOW;\n"
    "                splashf(0, \"%s %s\", str(LANG_WARNING_BATTERY_LOW),\n"
    "                                    str(LANG_SHUTTINGDOWN));\n",
    "                msg_id = LANG_WARNING_BATTERY_LOW;\n#ifdef CODA_OS /* coda: battery low note */\n"
    "                {\n                    extern void coda_os_shutdown(int why);\n"
    "                    coda_os_shutdown(1);\n                }\n#else\n"
    "                splashf(0, \"%s %s\", str(LANG_WARNING_BATTERY_LOW),\n"
    "                                    str(LANG_SHUTTINGDOWN));\n#endif\n",
    "coda: battery low note"))
changed.append(wrap("apps/misc.c",
    "            msg_id = LANG_WARNING_BATTERY_EMPTY;\n"
    "            splashf(0, \"%s %s\", str(LANG_WARNING_BATTERY_EMPTY),\n"
    "                                str(LANG_SHUTTINGDOWN));\n",
    "            msg_id = LANG_WARNING_BATTERY_EMPTY;\n#ifdef CODA_OS /* coda: battery empty note */\n"
    "            {\n                extern void coda_os_shutdown(int why);\n"
    "                coda_os_shutdown(2);\n            }\n#else\n"
    "            splashf(0, \"%s %s\", str(LANG_WARNING_BATTERY_EMPTY),\n"
    "                                str(LANG_SHUTTINGDOWN));\n#endif\n",
    "coda: battery empty note"))

# --- root_menu.c: Coda is the root; Rockbox's menus are the escape hatch
p = SRC / "apps/root_menu.c"
s = p.read_text()
if MARK not in s:
    old = "    push_current_activity(ACTIVITY_MAINMENU);\n    next_screen = root_menu_setup_screens();\n"
    assert s.count(old) == 1
    s = s.replace(old, old +
        "#ifdef CODA_OS\n"
        "    /* Coda OS: Coda is the root app. Its hidden way out (Menu + Back held) lands in\n"
        "     * Rockbox's main menu; Back at that menu's root goes back to Coda. */\n"
        "    extern const struct plugin_api *plugin_get_api(void);\n"
        "    extern void coda_os_run(const struct plugin_api *api);\n"
        "    coda_os_run(plugin_get_api());\n"
        "    next_screen = GO_TO_ROOT;\n"
        "#endif\n")
    old = ("                next_screen = do_menu(&root_menu_, &selected, NULL, false);\n\n"
           "                ignore_back_button_stub(false);\n")
    assert s.count(old) == 1
    s = s.replace(old, old +
        "#ifdef CODA_OS\n"
        "                if (next_screen == GO_TO_PREVIOUS || next_screen == GO_TO_WPS)\n"
        "                {   /* Back (or the music key) at Rockbox's root: home to Coda */\n"
        "                    coda_os_run(plugin_get_api());\n"
        "                    next_screen = GO_TO_ROOT;\n"
        "                    break;\n"
        "                }\n"
        "#endif\n")
    p.write_text(s)
    changed.append(True)

# --- menu.c: Back at Rockbox's root menu returns (to Coda) instead of doing nothing
changed.append(edit("apps/menu.c",
    "            else if (menu != &root_menu_)\n            {\n                ret = GO_TO_PREVIOUS;\n"
    "                done = true;\n            }\n",
    "#ifdef CODA_OS\n            else\n            {   /* Coda OS: Back at the root goes home to Coda */\n"
    "                ret = GO_TO_PREVIOUS;\n                done = true;\n            }\n#endif\n"))

# --- root_menu.c: a "Coda" item on top of Rockbox's menu; no Plugins entry
p = SRC / "apps/root_menu.c"
s = p.read_text()
if "coda_home" not in s:
    old = "struct menu_item_ex root_menu_;\n"
    assert s.count(old) == 1
    s = s.replace(old,
        "#ifdef CODA_OS\nMENUITEM_RETURNVALUE(coda_home, \"Coda\", GO_TO_PREVIOUS, NULL, Icon_Audio);\n#endif\n"
        + old, 1)
    old = "    /* Order here represents the default ordering */\n"
    assert s.count(old) == 1
    s = s.replace(old, old + "#ifdef CODA_OS\n    { \"coda\", &coda_home },\n#endif\n", 1)
    old = "    { \"plugins\", &rocks_browser },\n"
    assert s.count(old) == 1
    s = s.replace(old, "#ifndef CODA_OS /* Coda OS: no plugin menus */\n" + old + "#endif\n", 1)
    p.write_text(s)
    changed.append(True)

# ===================================================================== strip build
# -DCODA_OS_STRIP on top of -DCODA_OS: no Rockbox UI at all. Coda is the only screen.

# --- plugin.c: the API table with only Coda's entries (generated: gen_api_table.py)
p = SRC / "apps/plugin.c"
s = p.read_text()
if "coda_api_init.h" not in s:
    head = "static const struct plugin_api rockbox_api = {\n"
    assert s.count(head) == 1
    i = s.index(head) + len(head)
    j = s.index("\n};\n", i)
    s = (s[:i] + "#if defined(CODA_OS_STRIP) && !defined(CODA_API_GEN)\n"
         "#include \"coda_api_init.h\"   /* Coda OS strip: only what Coda calls */\n#else\n"
         + s[i:j + 1] + "#endif\n" + s[j + 1:])
    p.write_text(s)
    changed.append(True)

# --- main.c: Coda forever instead of root_menu(); no file-browser / list setup
changed.append(wrap("apps/main.c", "\n    CHART(\">root_menu\");\n    root_menu();\n",
    "\n#ifdef CODA_OS_STRIP /* coda: only UI */\n"
    "    {   /* Coda OS strip: Coda is the only UI; there is no Rockbox menu to go back to */\n"
    "        extern const struct plugin_api *plugin_get_api(void);\n"
    "        extern void coda_os_run(const struct plugin_api *api);\n"
    "        for (;;)\n            coda_os_run(plugin_get_api());\n"
    "    }\n#else\n    CHART(\">root_menu\");\n    root_menu();\n#endif\n", "coda: only UI"))
changed.append(wrap("apps/main.c", "\n    list_init();\n    tree_init();\n",
    "\n#ifndef CODA_OS_STRIP /* coda: no browser */\n    list_init();\n    tree_init();\n#endif\n",
    "coda: no browser"))

# --- main.c: no database scan at boot (Coda keeps its own library index)
changed.append(wrap("apps/main.c", "\n    init_tagcache();\n",
    "\n#ifndef CODA_OS_STRIP /* coda: no database */\n    init_tagcache();\n#endif\n",
    "coda: no database", count=2))

# --- usb_screen.c: Coda draws the USB screen (Rockbox still does all the USB work)
changed.append(wrap("apps/gui/usb_screen.c", "\n    usb_screens_draw(usb_screen_vps_ar);\n",
    "\n#ifdef CODA_OS /* coda: usb poster */\n"
    "    extern int coda_os_usb_draw(void);\n"
    "    if (!coda_os_usb_draw())\n"
    "#endif\n    usb_screens_draw(usb_screen_vps_ar);\n", "coda: usb poster"))

# --- unicode.c: no Unicode normalization of tags (utf8proc's 333 KB of tables). Rockbox
# normalizes title/artist/album for its own screens; Coda shows its own library's text.
changed.append(wrap("firmware/common/unicode.c",
    "void utf8_normalize(char *string)\n{\n    utf8proc_ssize_t result, orig;\n",
    "void utf8_normalize(char *string)\n{\n"
    "#ifdef CODA_OS_STRIP /* coda: tags as they are */\n"
    "    (void)string;      /* Coda OS strip: no Rockbox screen shows these tags */\n"
    "}\n#else\n"
    "    utf8proc_ssize_t result, orig;\n", "coda: tags as they are"))
changed.append(wrap("firmware/common/unicode.c",
    "    mutex_unlock(&norm_mutex);\n}\n",
    "    mutex_unlock(&norm_mutex);\n}\n#endif /* coda: end tags */\n", "coda: end tags"))

# --- settings_list.c: the settings table without Rockbox's menus. Value formatters and
# voice names exist only for menu screens; the menu-layout settings (context menu,
# hotkeys, root menu order) only for menus. Callbacks that apply a setting stay.
changed.append(wrap("apps/settings_list.c", "#define NODEFAULT INT(0)\n",
    "#define NODEFAULT INT(0)\n"
    "#ifdef CODA_OS_STRIP /* coda: no menu formatters */\n"
    "#define CODA_UI(f) NULL    /* Coda OS strip: no Rockbox screen formats or speaks values */\n"
    "#else\n#define CODA_UI(f) f\n#endif\n", "coda: no menu formatters"))
for old, new, n in (
        ("{cb, unit, step, min, max, formatter, get_talk_id}}}}",
         "{cb, unit, step, min, max, CODA_UI(formatter), CODA_UI(get_talk_id)}}}}", 2),
        ("{cb, formatter, get_talk_id, unit, count,       \\",
         "{cb, CODA_UI(formatter), CODA_UI(get_talk_id), unit, count,       \\", 1),
        ("{cb, formatter, get_talk_id, unit, count, cfg_vals, list}}}}",
         "{cb, CODA_UI(formatter), CODA_UI(get_talk_id), unit, count, cfg_vals, list}}}}", 1)):
    p = SRC / "apps/settings_list.c"
    s = p.read_text()
    if new not in s:
        assert s.count(old) == n, f"settings_list.c: {old!r} x{s.count(old)}"
        p.write_text(s.replace(old, new))
        changed.append(True)
changed.append(wrap("apps/settings_list.c",
    "   CUSTOM_SETTING(0, context_wps,\n",
    "#ifndef CODA_OS_STRIP /* coda: no menu layouts */\n   CUSTOM_SETTING(0, context_wps,\n",
    "coda: no menu layouts"))
changed.append(wrap("apps/settings_list.c",
    "#endif /* HAVE_HOTKEY */\n\n    INT_SETTING(F_TIME_SETTING, resume_rewind,",
    "#endif /* HAVE_HOTKEY */\n#endif /* coda: menu layouts */\n\n"
    "    INT_SETTING(F_TIME_SETTING, resume_rewind,", "coda: menu layouts */"))
changed.append(wrap("apps/settings_list.c",
    "   CUSTOM_SETTING(0, root_menu_customized,\n                  LANG_ROCKBOX_TITLE, /* lang string here is never actually used */\n"
    "                  NULL, \"root menu order\",\n"
    "                  root_menu_load_from_cfg, root_menu_write_to_cfg,\n"
    "                  root_menu_is_changed, root_menu_set_default),\n",
    "#ifndef CODA_OS_STRIP /* coda: no root menu order */\n"
    "   CUSTOM_SETTING(0, root_menu_customized,\n                  LANG_ROCKBOX_TITLE, /* lang string here is never actually used */\n"
    "                  NULL, \"root menu order\",\n"
    "                  root_menu_load_from_cfg, root_menu_write_to_cfg,\n"
    "                  root_menu_is_changed, root_menu_set_default),\n#endif\n",
    "coda: no root menu order"))

# --- main.c: Rockbox's boot logo is never drawn under Coda OS (Coda's boot frame is)
changed.append(wrap("apps/main.c",
    "/* The disk isn't ready at boot, rblogo is stored in bin and erased after boot */\n"
    "int show_logo_boot( void ) INIT_ATTR;\nint show_logo_boot( void )\n{\n",
    "#ifndef CODA_OS /* coda: no rockbox logo */\n"
    "/* The disk isn't ready at boot, rblogo is stored in bin and erased after boot */\n"
    "int show_logo_boot( void ) INIT_ATTR;\nint show_logo_boot( void )\n{\n",
    "coda: no rockbox logo"))
p = SRC / "apps/main.c"
s = p.read_text()
i = s.index("#ifndef CODA_OS /* coda: no rockbox logo */")
j = s.index("\n}\n", i) + 3
CODA_LOGO = ("#else /* coda: logo is Coda's */\n"
             "int show_logo_boot( void )\n{   /* every place Rockbox redraws its logo (after a disk scan, the\n"
             "     * database check) shows Coda's boot frame instead */\n"
             "    extern const struct plugin_api *plugin_get_api(void);\n"
             "    extern void coda_os_logo(const struct plugin_api *api);\n"
             "    coda_os_logo(plugin_get_api());\n    return 0;\n}\n"
             "#endif /* coda: end logo */\n")
if "coda: logo is Coda's" not in s:
    if "#endif /* coda: end logo */\n" in s:
        s = s.replace("#endif /* coda: end logo */\n", CODA_LOGO, 1)
    else:
        s = s[:j] + CODA_LOGO + s[j:]
    p.write_text(s)
    changed.append(True)

# --- main.c (strip): no shortcuts menu (it alone keeps the context menu, playlist viewer,
# settings menus and the debug screen alive) and no voice-file announcement
changed.append(wrap("apps/main.c", "\n    shortcuts_init();\n",
    "\n#ifndef CODA_OS_STRIP /* coda: no shortcuts */\n    shortcuts_init();\n#endif\n",
    "coda: no shortcuts", count=2))
changed.append(wrap("apps/main.c",
    "    talk_announce_voice_invalid(); /* notify user w/ voice prompt if voice file invalid */\n",
    "#ifndef CODA_OS_STRIP /* coda: no voice check */\n"
    "    talk_announce_voice_invalid(); /* notify user w/ voice prompt if voice file invalid */\n"
    "#endif\n", "coda: no voice check", count=2))

# --- settings.c (strip): none of the menu-screen resources (UI font, on-screen keyboard,
# peak meter, list icons, colour theme). Coda draws every pixel with its own fonts.
changed.append(wrap("apps/settings.c",
    "    peak_meter_init_times(\n        global_settings.peak_meter_release, global_settings.peak_meter_hold,\n"
    "        global_settings.peak_meter_clip_hold);\n",
    "#ifndef CODA_OS_STRIP /* coda: no peak meter */\n"
    "    peak_meter_init_times(\n        global_settings.peak_meter_release, global_settings.peak_meter_hold,\n"
    "        global_settings.peak_meter_clip_hold);\n#endif\n", "coda: no peak meter"))
changed.append(wrap("apps/settings.c",
    "        /* fonts need to be loaded before the WPS */\n",
    "#ifndef CODA_OS_STRIP /* coda: no ui font, no keyboard */\n"
    "        /* fonts need to be loaded before the WPS */\n", "coda: no ui font, no keyboard"))
changed.append(wrap("apps/settings.c",
    "        else\n            load_kbd(NULL);\n",
    "        else\n            load_kbd(NULL);\n#endif /* coda: end ui font */\n", "coda: end ui font"))
changed.append(wrap("apps/settings.c",
    "        /* load the icon set */\n        CHART(\">icons_init\");\n        icons_init();\n"
    "        CHART(\"<icons_init\");\n\n#ifdef HAVE_LCD_COLOR\n"
    "        CHART(\">read_color_theme_file\");\n        read_color_theme_file();\n"
    "        CHART(\"<read_color_theme_file\");\n#endif\n",
    "#ifndef CODA_OS_STRIP /* coda: no icons, no colour theme */\n"
    "        /* load the icon set */\n        CHART(\">icons_init\");\n        icons_init();\n"
    "        CHART(\"<icons_init\");\n\n#ifdef HAVE_LCD_COLOR\n"
    "        CHART(\">read_color_theme_file\");\n        read_color_theme_file();\n"
    "        CHART(\"<read_color_theme_file\");\n#endif\n#endif\n", "coda: no icons, no colour theme"))

# --- misc.c (strip): no automatic bookmarks; a new firmware copied over USB restarts into
# itself instead of asking with Rockbox's yes/no screen
changed.append(wrap("apps/misc.c", "            bookmark_autobookmark(false);\n",
    "#ifndef CODA_OS_STRIP /* coda: no bookmarks */\n            bookmark_autobookmark(false);\n#endif\n",
    "coda: no bookmarks"))
changed.append(wrap("apps/misc.c", "            bookmark_autobookmark(true);\n",
    "#ifndef CODA_OS_STRIP /* coda: no autobookmark */\n            bookmark_autobookmark(true);\n#endif\n",
    "coda: no autobookmark"))
changed.append(wrap("apps/misc.c",
    "                    if(gui_syncyesno_run(&message, NULL, NULL) == YESNO_YES)\n",
    "#ifdef CODA_OS_STRIP /* coda: update restarts */\n"
    "                    (void)message;   /* Coda OS strip: a new firmware -> straight into it */\n"
    "                    splash(HZ, \"Coda OS updated. Restarting.\");\n"
    "                    if (true)\n#else\n"
    "                    if(gui_syncyesno_run(&message, NULL, NULL) == YESNO_YES)\n#endif\n",
    "coda: update restarts"))

# --- playlist.c: resuming the queue after power-on says nothing (Coda OS resumes it behind
# its own screen; Rockbox's "Loading..." splash and progress bar would draw over Coda's)
changed.append(wrap("apps/playlist.c",
    "&pl_cmds_start;\n\n    splash(0, ID2P(LANG_WAIT));\n",
    "&pl_cmds_start;\n\n#ifndef CODA_OS /* coda: resume quietly */\n"
    "    splash(0, ID2P(LANG_WAIT));\n#endif\n", "coda: resume quietly"))
changed.append(wrap("apps/playlist.c",
    "            splash_progress((total_read + count), control_file_size,\n"
    "                         \"%s (%s)\", str(LANG_WAIT), str(LANG_OFF_ABORT));\n",
    "#ifndef CODA_OS /* coda: resume without progress */\n"
    "            splash_progress((total_read + count), control_file_size,\n"
    "                         \"%s (%s)\", str(LANG_WAIT), str(LANG_OFF_ABORT));\n#endif\n",
    "coda: resume without progress"))

# --- playlist.c (strip): no skin progress counter to prime
changed.append(wrap("apps/playlist.c", "\n    wps_playlist_percent_prepare();\n",
    "\n#ifndef CODA_OS_STRIP /* coda: no skin tokens */\n    wps_playlist_percent_prepare();\n#endif\n",
    "coda: no skin tokens"))

# --- settings_list.c (strip): "start in screen" has no menu to open a browser from
changed.append(wrap("apps/settings_list.c", "                   , start_in_callback,\n",
    "                   , CODA_UI(start_in_callback), /* coda: no start browser */\n",
    "coda: no start browser"))
changed.append(wrap("apps/settings_list.c", "static void start_in_callback(int var)\n",
    "static void __attribute__((unused)) /* coda: may be unused */ start_in_callback(int var)\n",
    "coda: may be unused"))

# --- settings.c (strip): no voice prompts (without talk_init Rockbox behaves as with no
# voice file, which Coda OS ships without anyway; the speech codec drops out)
changed.append(wrap("apps/settings.c",
    "        CHART(\">talk_init\");\n        talk_init(); /* use voice of same language */\n"
    "        CHART(\"<talk_init\");\n",
    "#ifndef CODA_OS_STRIP /* coda: no voice */\n"
    "        CHART(\">talk_init\");\n        talk_init(); /* use voice of same language */\n"
    "        CHART(\"<talk_init\");\n#endif\n", "coda: no voice"))

# --- main.c (strip): no database, so no database state file to clear
changed.append(wrap("apps/main.c", "    if (rc < 0)\n        tagcache_remove_statefile();\n",
    "#ifndef CODA_OS_STRIP /* coda: no db state */\n"
    "    if (rc < 0)\n        tagcache_remove_statefile();\n#endif\n", "coda: no db state"))

# --- settings_list.c / settings.c: Coda draws the whole screen, so Rockbox's status bar
# is off by default under Coda OS, and the strip build keeps it off whatever config.cfg says
changed.append(wrap("apps/settings_list.c",
    "                  LANG_STATUS_BAR, STATUSBAR_TOP, \"statusbar\",\"off,top,bottom\",\n",
    "#ifdef CODA_OS /* coda: no status bar */\n"
    "                  LANG_STATUS_BAR, STATUSBAR_OFF, \"statusbar\",\"off,top,bottom\",\n#else\n"
    "                  LANG_STATUS_BAR, STATUSBAR_TOP, \"statusbar\",\"off,top,bottom\",\n#endif\n",
    "coda: no status bar"))
changed.append(wrap("apps/settings.c",
    "void settings_apply(bool read_disk)\n{\n    logf(\"%s\", __func__);\n    int rc;\n",
    "void settings_apply(bool read_disk)\n{\n    logf(\"%s\", __func__);\n    int rc;\n"
    "#ifdef CODA_OS_STRIP /* coda: status bar stays off */\n"
    "    global_settings.statusbar = STATUSBAR_OFF;\n#endif\n", "coda: status bar stays off"))

# --- usb_screen.c (strip): only Coda's USB picture (Rockbox's USB logo is never drawn)
changed.append(wrap("apps/gui/usb_screen.c",
    "    if (!coda_os_usb_draw())\n#endif\n    usb_screens_draw(usb_screen_vps_ar);\n",
    "    if (!coda_os_usb_draw())\n#endif\n#ifndef CODA_OS_STRIP /* coda: no usb logo */\n"
    "    usb_screens_draw(usb_screen_vps_ar);\n#else\n    ;\n#endif\n", "coda: no usb logo"))

# --- button-erosqnative.c: in a pocket the wheel gets nudged. With the screen dark it takes
# two clicks the same way within a second to wake it; one does nothing. The waking click is
# still posted, and Coda swallows turns made in the dark (it also tells Coda a press woke it).
WHEEL = "firmware/target/mips/ingenic_x1000/erosqnative/button-erosqnative.c"
changed.append(wrap(WHEEL, "int button_read_device(void)\n{\n",
    "#ifdef CODA_OS /* coda: two clicks wake */\n"
    "static long wake_tick;\n"
    "static int wake_dir;\n"
    "\n"
    "/* a click of the wheel (tick interrupt): normally a scroll; with the screen dark the\n"
    " * first click is only remembered and a second one the same way within a second wakes it */\n"
    "static void coda_scroll(int dir)\n"
    "{\n"
    "    if (!is_backlight_on(true)) {\n"
    "        if (wake_dir != dir || !TIME_BEFORE(current_tick, wake_tick + HZ)) {\n"
    "            wake_dir = dir;\n"
    "            wake_tick = current_tick;\n"
    "            return;\n"
    "        }\n"
    "    }\n"
    "    wake_dir = 0;\n"
    "    button_queue_post(dir > 0 ? BUTTON_SCROLL_FWD : BUTTON_SCROLL_BACK, 0);\n"
    "    reset_poweroff_timer();\n"
    "    backlight_on();\n"
    "}\n"
    "#endif\n\n"
    "int button_read_device(void)\n{\n", "coda: two clicks wake"))
changed.append(wrap(WHEEL,
    "        button_queue_post(BUTTON_SCROLL_FWD, 0);\n        enc_position = 0;\n"
    "        reset_poweroff_timer();\n        backlight_on();\n",
    "#ifdef CODA_OS /* coda: wheel forward */\n        coda_scroll(1);\n        enc_position = 0;\n#else\n"
    "        button_queue_post(BUTTON_SCROLL_FWD, 0);\n        enc_position = 0;\n"
    "        reset_poweroff_timer();\n        backlight_on();\n#endif\n", "coda: wheel forward"))
changed.append(wrap(WHEEL,
    "        button_queue_post(BUTTON_SCROLL_BACK, 0);\n        enc_position = 0;\n"
    "        reset_poweroff_timer();\n        backlight_on();\n",
    "#ifdef CODA_OS /* coda: wheel back */\n        coda_scroll(-1);\n        enc_position = 0;\n#else\n"
    "        button_queue_post(BUTTON_SCROLL_BACK, 0);\n        enc_position = 0;\n"
    "        reset_poweroff_timer();\n        backlight_on();\n#endif\n", "coda: wheel back"))

# --- system-target.h / kernel-ingenic.c (X1000): where the CPU's time goes, for Coda's battery
# log. The core's own idle stats (debug builds only) measure the time spent in `wait`; Coda
# OS keeps them on and adds running totals, and each kernel tick notes which thread it
# interrupted (or that the CPU was asleep): a sampled profile, read every 5 min.
X1K = "firmware/target/mips/ingenic_x1000/system-target.h"
changed.append(wrap(X1K, "#ifdef DEBUG\n/* Define this to get CPU idle stats, visible in the debug menu. */\n",
    "#if defined(DEBUG) || defined(CODA_OS) /* coda: cpu idle stats */\n"
    "/* Define this to get CPU idle stats, visible in the debug menu. */\n", "coda: cpu idle stats"))
changed.append(wrap(X1K, "extern uint32_t __cpu_idle_reftick;\n#endif\n",
    "extern uint32_t __cpu_idle_reftick;\n"
    "#ifdef CODA_OS /* coda: cpu totals */\n"
    "extern volatile int __cpu_in_wait;\n"
    "#endif\n#endif\n", "coda: cpu totals"))
changed.append(wrap(X1K, "#ifdef X1000_CPUIDLE_STATS\n    uint32_t t1 = __ost_read32();\n#endif\n",
    "#ifdef X1000_CPUIDLE_STATS\n    uint32_t t1 = __ost_read32();\n#endif\n"
    "#ifdef CODA_OS /* coda: asleep */\n    __cpu_in_wait = 1;\n#endif\n", "coda: asleep"))
changed.append(wrap(X1K, "    __cpu_idle_ticks += t2 - t1;\n#endif\n\n    enable_irq();\n",
    "    __cpu_idle_ticks += t2 - t1;\n#endif\n\n    enable_irq();\n"
    "#ifdef CODA_OS /* coda: awake */\n    __cpu_in_wait = 0;    /* the tick that woke us has been and seen it */\n#endif\n",
    "coda: awake"))
KI = "firmware/target/mips/ingenic/kernel-ingenic.c"
changed.append(wrap(KI, "void OST(void)\n{\n",
    "#ifdef CODA_OS /* coda: cpu profile */\n"
    "/* since boot: OST2 ticks in all, and asleep; per tick, the thread it found running */\n"
    "volatile int __cpu_in_wait;\n"
    "uint64_t __cpu_ost_total, __cpu_idle_total;\n"
    "unsigned __cpu_wait_hits;\n"
    "unsigned short __cpu_thread_hits[64];\n"
    "#endif\n\n"
    "void OST(void)\n{\n", "coda: cpu profile"))
changed.append(wrap(KI,
    "        __cpu_idle_cur = __cpu_idle_avg / CPU_IDLE_SAMPLES;\n        __cpu_idle_ticks = 0;\n",
    "        __cpu_idle_cur = __cpu_idle_avg / CPU_IDLE_SAMPLES;\n"
    "#ifdef CODA_OS /* coda: cpu sums */\n"
    "        __cpu_ost_total += div;\n        __cpu_idle_total += __cpu_idle_ticks;\n"
    "#endif\n"
    "        __cpu_idle_ticks = 0;\n", "coda: cpu sums"))
changed.append(wrap(KI, "    /* Call regular kernel tick */\n",
    "#ifdef CODA_OS /* coda: cpu sample */\n"
    "    if (__cpu_in_wait) __cpu_wait_hits++;\n"
    "    else __cpu_thread_hits[thread_self() & 63]++;\n"
    "#endif\n"
    "    /* Call regular kernel tick */\n", "coda: cpu sample"))

# --- settings_list.c: idle power-off after 5 minutes by default (Rockbox: 10), the time
# Coda OS's own idle power-off (paused or stopped, screen dark) goes by
changed.append(wrap("apps/settings_list.c",
    "    INT_SETTING(F_TIME_SETTING, poweroff, LANG_POWEROFF_IDLE, 10,\n",
    "#ifdef CODA_OS /* coda: idle off 5 min */\n"
    "    INT_SETTING(F_TIME_SETTING, poweroff, LANG_POWEROFF_IDLE, 5,\n#else\n"
    "    INT_SETTING(F_TIME_SETTING, poweroff, LANG_POWEROFF_IDLE, 10,\n#endif\n",
    "coda: idle off 5 min"))

# --- power-erosqnative.c: what Coda OS needs from the H2's power chip (AXP2101, hw rev 4).
# What switched the player on (REG 20H: bit 0 the power key, bit 2 the charger), so a charger
# plugged in shows the charge rather than starting the player. The brightness, kept in the
# chip's data buffer (REG 04H-05H, kept while the battery is in) so the screen comes on at
# it before the card's settings are read: no flash of full brightness at power-on. And the
# status light, left to the charger (REG 69H CHGLED, type A: lit while it charges).
PWR = "firmware/target/mips/ingenic_x1000/erosqnative/power-erosqnative.c"
changed.append(wrap(PWR, "int _battery_level(void)\n{\n",
    "#if defined(CODA_OS) && !defined(BOOTLOADER) /* coda: power helpers */\n"
    "int coda_pwron_source(void)\n"
    "{\n"
    "    if (device_data.hw_rev < 4) return -1;\n"
    "    return i2c_reg_read1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_PWRONSTATUS);\n"
    "}\n"
    "\n"
    "void coda_bright_save(int v)\n"
    "{\n"
    "    if (device_data.hw_rev < 4 || v < 0 || v > 255) return;\n"
    "    i2c_reg_write1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_DATA_BUFFER1, (uint8_t)v);\n"
    "    i2c_reg_write1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_DATA_BUFFER0, 0xc0);\n"
    "}\n"
    "\n"
    "int coda_bright_saved(void)\n"
    "{\n"
    "    if (device_data.hw_rev < 4) return -1;\n"
    "    if (i2c_reg_read1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_DATA_BUFFER0) != 0xc0) return -1;\n"
    "    return i2c_reg_read1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_DATA_BUFFER1);\n"
    "}\n"
    "\n"
    "/* returns what the register held before (-1 not this chip) */\n"
    "int coda_chgled_by_charger(void)\n"
    "{\n"
    "    if (device_data.hw_rev < 4) return -1;\n"
    "    int was = i2c_reg_read1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_CHGLED);\n"
    "    if (was >= 0)\n"
    "        i2c_reg_write1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_CHGLED, (uint8_t)((was & 0xc8) | 0x01));\n"
    "    return was;\n"
    "}\n"
    "\n"
    "int coda_pmu_reg(int reg)\n"
    "{\n"
    "    return device_data.hw_rev < 4 ? -1 : i2c_reg_read1(AXP_PMU_BUS, AXP_PMU_ADDR, (uint8_t)reg);\n"
    "}\n"
    "#endif\n\n"
    "int _battery_level(void)\n{\n", "coda: power helpers"))

# --- power-erosqnative.c: Coda's power test (Settings > Sleep > Power test, plat_rockbox.c).
# The battery's voltage straight from the power chip's ADC (Rockbox's battery_voltage() is
# an average over seconds); a note in the chip's data buffer (REG 06H, kept while the
# battery is in) saying which step is under way, so a test the player didn't survive is
# known at the next power-on; and the regulators' mode: REG 81H bits 2-5 force DCDC1-4 to
# PWM, REG 80H bit 6 to continuous conduction -- cleared, they run automatic (PFM when the
# load is light). No voltage, rail or charging setting is touched.
changed.append(wrap(PWR, "int _battery_level(void)\n{\n",
    "#if defined(CODA_OS) && !defined(BOOTLOADER) /* coda: power test */\n"
    "int coda_vbat_mv(void)\n"
    "{\n"
    "    if (device_data.hw_rev < 4) return -1;\n"
    "    int v = axp2101_adc_read(AXP2101_ADC_VBAT_VOLTAGE);\n"
    "    return v == INT_MIN ? -1 : v;\n"
    "}\n"
    "\n"
    "void coda_ptest_mark(int v)\n"
    "{\n"
    "    if (device_data.hw_rev >= 4)\n"
    "        i2c_reg_write1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_DATA_BUFFER2, (uint8_t)v);\n"
    "}\n"
    "\n"
    "/* 1: the regulators automatic; 0: back as the chip came up. Returns 1 done, 0 nothing was\n"
    " * forced (so nothing to try), -1 not this chip */\n"
    "int coda_dcdc_auto(int on)\n"
    "{\n"
    "    static int boot80 = -1, boot81 = -1;\n"
    "    if (device_data.hw_rev < 4) return -1;\n"
    "    if (boot81 < 0) {\n"
    "        boot80 = i2c_reg_read1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_DCDC_ONOFF);\n"
    "        boot81 = i2c_reg_read1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_DCDC_FORCEPWM);\n"
    "        if (boot80 < 0 || boot81 < 0) { boot80 = boot81 = -1; return -1; }\n"
    "    }\n"
    "    if (!(boot81 & 0x3c) && !(boot80 & 0x40)) return 0;\n"
    "    i2c_reg_modify1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_DCDC_FORCEPWM, 0x3c,\n"
    "                    on ? 0 : (boot81 & 0x3c), NULL);\n"
    "    i2c_reg_modify1(AXP_PMU_BUS, AXP_PMU_ADDR, AXP2101_REG_DCDC_ONOFF, 0x40,\n"
    "                    on ? 0 : (boot80 & 0x40), NULL);\n"
    "    return 1;\n"
    "}\n"
    "#endif\n\n"
    "int _battery_level(void)\n{\n", "coda: power test"))

# --- system-x1000.c: the power test's slower CPU. The CPU and its L2 cache divided down
# (the L2 kept at its boot ratio to the CPU); the buses, the audio, the card and the timers
# have clocks of their own and keep them. Rockbox's set_cpu_frequency is the same register
# write, but it's compiled out on the X1000 (no HAVE_ADJUSTABLE_CPU_FREQ, so no boosting).
SYSX = "firmware/target/mips/ingenic_x1000/system-x1000.c"
changed.append(wrap(SYSX, "void system_reboot(void)\n{\n",
    "#ifdef CODA_OS /* coda: cpu divider */\n"
    "/* div 1 = as at boot; returns the CPU clock set, in kHz (-1 can't) */\n"
    "long coda_cpu_div(int div)\n"
    "{\n"
    "    static int boot_c = -1, boot_l2;\n"
    "    if (boot_c < 0) {\n"
    "        boot_c = jz_readf(CPM_CCR, CDIV) + 1;\n"
    "        boot_l2 = jz_readf(CPM_CCR, L2DIV) + 1;\n"
    "    }\n"
    "    uint32_t in_freq;\n"
    "    switch(jz_readf(CPM_CCR, SEL_CPLL)) {\n"
    "    case 1: in_freq = clk_get(X1000_CLK_SCLK_A); break;\n"
    "    case 2: in_freq = clk_get(X1000_CLK_MPLL); break;\n"
    "    default: return -1;\n"
    "    }\n"
    "    if (div < 1) div = 1;\n"
    "    int c = boot_c * div, l2 = boot_l2 * div;\n"
    "    if (c > 16 || l2 > 16) return -1;\n"
    "    int irq = disable_irq_save();\n"
    "    jz_writef(CPM_CCR, CE_CPU(1), L2DIV(l2 - 1), CDIV(c - 1));\n"
    "    while(jz_readf(CPM_CSR, CDIV_BUSY));\n"
    "    jz_writef(CPM_CCR, CE_CPU(0));\n"
    "    restore_irq(irq);\n"
    "    cpu_frequency = in_freq / c;\n"
    "    return cpu_frequency / 1000;\n"
    "}\n"
    "#endif\n\n"
    "void system_reboot(void)\n{\n", "coda: cpu divider"))

# --- audiohw-erosqnative.c, es9018k2m.c, bluetooth.c (the Bluetooth tree): with audio on
# Bluetooth the DAC and the headphone amp lose their supplies too -- their own load switches
# (DAC_PWR, DAC_ANALOG_PWR, HPAMP_POWER), the ones audiohw_init turns on. Asleep before, with
# clocks off and the amp shut down, they still drew ~20-35 mA, a quarter of the player's draw
# on the earbuds (Coda's power test, 2026-10-28: +5.6 mV on the battery, every pair). Back
# from no power the DAC is at its defaults, full volume among them: waking writes back
# everything audiohw_init and the driver had set, and the jack stays muted unless the DAC
# reads its volume back (Bluetooth then says so). Meanwhile the driver keeps what's set
# (volume, filter) without writing to a DAC that isn't there. The Bluetooth service sets the
# wired volume before it wakes the jack, so the DAC comes back at it.
AHW = "firmware/target/mips/ingenic_x1000/erosqnative/audiohw-erosqnative.c"
WIRED_OLD = (
    "/* Audio on Bluetooth: nothing goes to the jack. The headphone amp sleeps (shutdown pin,\n"
    " * the output muted first) and the DAC gets no clocks; its supplies and registers stay\n"
    " * as they are. Waking is the second half of audiohw_init's pop-free start. The Bluetooth\n"
    " * service calls this with the DAC's own sink switched away (no DMA running). */\n"
    "static bool wired_asleep = false;\n"
    "\n"
    "void audiohw_wired_sleep(bool sleep)\n"
    "{\n"
    "    if (sleep == wired_asleep)\n"
    "        return;\n"
    "    wired_asleep = sleep;\n"
    "    if (sleep) {\n"
    "        gpio_set_level(GPIO_STEREOSW_MUTE, 1);\n"
    "        mdelay(10);\n"
    "        gpio_set_level(GPIO_HPAMP_SHDN, 0);\n"
    "        aic_enable_i2s_bit_clock(false);\n"
    "        aic_enable_i2s_master_clock(false);\n"
    "    } else {\n"
    "        aic_enable_i2s_master_clock(true);\n"
    "        aic_enable_i2s_bit_clock(true);\n"
    "        mdelay(10);\n"
    "        gpio_set_level(GPIO_HPAMP_SHDN, 1);\n"
    "        mdelay(10);\n"
    "        gpio_set_level(GPIO_STEREOSW_MUTE, 0);\n"
    "    }\n"
    "}\n")
if "void audiohw_wired_sleep(bool sleep)" in (SRC / AHW).read_text():
    changed.append(wrap(AHW, WIRED_OLD,
        "#ifdef CODA_OS /* coda: dac off on bluetooth */\n"
        "/* Audio on Bluetooth: nothing goes to the jack. The headphone amp sleeps (shutdown pin,\n"
        " * the output muted first), the DAC gets no clocks, and both lose their supplies. Waking\n"
        " * is audiohw_init's pop-free start again, then the DAC's registers as they were -- back\n"
        " * from no power it would play at full volume -- and the jack stays muted unless the DAC\n"
        " * reads its volume back. The Bluetooth service calls this with the DAC's own sink\n"
        " * switched away (no DMA running) and the wired volume already set. */\n"
        "extern void es9018k2m_powered(bool on);\n"
        "extern int es9018k2m_restore(void);\n"
        "static bool wired_asleep = false, wired_lost = false;\n"
        "\n"
        "/* audiohw_init's FIFO of -1 (the DAC doesn't auto-mute: no first-track click), with a\n"
        " * time limit on the wait */\n"
        "static void dac_prime(void)\n"
        "{\n"
        "    jz_writef(AIC_CCR, ERPL(1));\n"
        "    for (int i = 0; i < 32; i++)\n"
        "        jz_write(AIC_DR, 0xFFFFFF);\n"
        "    for (int t = 0; t < 50 && jz_readf(AIC_SR, TFL) != 0; t++)\n"
        "        mdelay(1);\n"
        "    mdelay(20);\n"
        "    jz_writef(AIC_CCR, ERPL(0));\n"
        "}\n"
        "\n"
        "/* 0: the DAC set as audiohw_init and the driver had it, its volume read back */\n"
        "static int dac_restore(void)\n"
        "{\n"
        "    if (!es9018k2m_present_flag)\n"
        "        return 0;\n"
        "    for (int i = 0; i < 3; i++) {\n"
        "        es9018k2m_write_reg(ES9018K2M_REG10_MASTER_MODE_CTRL, 0x00);   /* as audiohw_init */\n"
        "        es9018k2m_write_reg(ES9018K2M_REG12_DPLL_SETTINGS, 0xda);\n"
        "        if (es9018k2m_restore() == 0)\n"
        "            return 0;\n"
        "        mdelay(10);\n"
        "    }\n"
        "    return -1;\n"
        "}\n"
        "\n"
        "/* the last wake found a DAC that didn't read its volume back: the jack is muted */\n"
        "bool audiohw_wired_lost(void)\n"
        "{\n"
        "    return wired_lost;\n"
        "}\n"
        "\n"
        "void audiohw_wired_sleep(bool sleep)\n"
        "{\n"
        "    if (sleep == wired_asleep)\n"
        "        return;\n"
        "    wired_asleep = sleep;\n"
        "    if (sleep) {\n"
        "        gpio_set_level(GPIO_STEREOSW_MUTE, 1);\n"
        "        mdelay(10);\n"
        "        gpio_set_level(GPIO_HPAMP_SHDN, 0);\n"
        "        gpio_set_level(GPIO_DAC_PWR, 0);                /* audiohw_close's order */\n"
        "        mdelay(10);\n"
        "        gpio_set_level(GPIO_HPAMP_POWER, 0);\n"
        "        gpio_set_level(GPIO_DAC_ANALOG_PWR, 0);\n"
        "        es9018k2m_powered(false);\n"
        "        aic_enable_i2s_bit_clock(false);\n"
        "        aic_enable_i2s_master_clock(false);\n"
        "    } else {\n"
        "        aic_enable_i2s_master_clock(true);              /* audiohw_init's order */\n"
        "        aic_enable_i2s_bit_clock(true);\n"
        "        mdelay(10);\n"
        "        gpio_set_level(GPIO_DAC_ANALOG_PWR, 1);\n"
        "        gpio_set_level(GPIO_HPAMP_POWER, 1);\n"
        "        dac_prime();\n"
        "        gpio_set_level(GPIO_HPAMP_SHDN, 1);\n"
        "        mdelay(10);\n"
        "        gpio_set_level(GPIO_DAC_PWR, 1);\n"
        "        mdelay(10);\n"
        "        es9018k2m_powered(true);\n"
        "        wired_lost = dac_restore() != 0;\n"
        "        if (!wired_lost)\n"
        "            gpio_set_level(GPIO_STEREOSW_MUTE, 0);\n"
        "    }\n"
        "}\n"
        "#else\n" + WIRED_OLD + "#endif\n", "coda: dac off on bluetooth"))

ES = "firmware/drivers/audio/es9018k2m.c"
changed.append(wrap(ES, "void es9018k2m_set_volume_async(int vol_l, int vol_r)\n{\n",
    "#if defined(CODA_OS) && defined(HAVE_WIRED_SLEEP) /* coda: dac unpowered */\n"
    "/* the DAC without its supplies (the jack asleep, audio on Bluetooth): what's set meanwhile\n"
    " * is only kept, and es9018k2m_restore() writes it all once they're back */\n"
    "static bool es_unpowered = false;\n"
    "\n"
    "void es9018k2m_powered(bool on)\n"
    "{\n"
    "    es_unpowered = !on;\n"
    "}\n"
    "\n"
    "/* 0: written, and the volume reads back as written */\n"
    "int es9018k2m_restore(void)\n"
    "{\n"
    "    uint8_t l = reg15_vol_l, r = reg16_vol_r;\n"
    "    es9018k2m_write_reg(ES9018K2M_REG7_GENERAL_SETTINGS, reg7_general_settings);\n"
    "    es9018k2m_write_reg(ES9018K2M_REG21_GPIO_INPUT_SELECT, reg21_gpio_input_selection);\n"
    "    es9018k2m_write_reg(ES9018K2M_REG15_VOLUME_L, l);\n"
    "    es9018k2m_write_reg(ES9018K2M_REG16_VOLUME_R, r);\n"
    "    return es9018k2m_read_reg(ES9018K2M_REG15_VOLUME_L) == l &&\n"
    "           es9018k2m_read_reg(ES9018K2M_REG16_VOLUME_R) == r ? 0 : -1;\n"
    "}\n"
    "#endif\n\n"
    "void es9018k2m_set_volume_async(int vol_l, int vol_r)\n{\n", "coda: dac unpowered"))
changed.append(wrap(ES,
    "    reg16_vol_r = vol_tenthdb2hw(vol_r);\n",
    "    reg16_vol_r = vol_tenthdb2hw(vol_r);\n"
    "#if defined(CODA_OS) && defined(HAVE_WIRED_SLEEP) /* coda: volume kept */\n"
    "    if (es_unpowered)\n"
    "        return;\n"
    "#endif\n", "coda: volume kept"))
changed.append(wrap(ES,
    "    }\n    es9018k2m_write_reg(ES9018K2M_REG7_GENERAL_SETTINGS, reg7_general_settings);\n",
    "    }\n"
    "#if defined(CODA_OS) && defined(HAVE_WIRED_SLEEP) /* coda: filter kept */\n"
    "    if (es_unpowered)\n"
    "        return;\n"
    "#endif\n"
    "    es9018k2m_write_reg(ES9018K2M_REG7_GENERAL_SETTINGS, reg7_general_settings);\n",
    "coda: filter kept"))

BTC = "apps/bluetooth/bluetooth.c"
if (SRC / BTC).exists():
    changed.append(wrap(BTC,
        "extern void audiohw_wired_sleep(bool sleep);\n#else\n"
        "static void audiohw_wired_sleep(bool sleep) { (void)sleep; }\n#endif\n",
        "extern void audiohw_wired_sleep(bool sleep);\n"
        "#ifdef CODA_OS /* coda: jack lost */\n"
        "extern bool audiohw_wired_lost(void);\n"
        "#else\n"
        "static bool audiohw_wired_lost(void) { return false; }\n"
        "#endif\n"
        "#else\n"
        "static void audiohw_wired_sleep(bool sleep) { (void)sleep; }\n"
        "static bool audiohw_wired_lost(void) { return false; }\n#endif\n", "coda: jack lost"))
    changed.append(wrap(BTC,
        "    st_sink_active = false;\n"
        "    bt_logf(\"audio: waking the jack\");\n"
        "    audiohw_wired_sleep(false);\n"
        "    bt_logf(\"audio: switching the sink\");\n"
        "    switch_sink(PCM_SINK_BUILTIN);\n"
        "    bt_logf(\"audio: its volume\");\n"
        "    volume_to_wired();\n"
        "    bt_logf(\"audio: back on wired\");\n",
        "    st_sink_active = false;\n"
        "#ifdef CODA_OS /* coda: volume, then the jack */\n"
        "    /* the wired volume first: the DAC, powered off while on Bluetooth, comes back at it */\n"
        "    bt_logf(\"audio: its volume\");\n"
        "    volume_to_wired();\n"
        "    bt_logf(\"audio: waking the jack\");\n"
        "    audiohw_wired_sleep(false);\n"
        "    if (audiohw_wired_lost()) {\n"
        "        bt_logf(\"audio: the DAC didn't read its volume back: the jack stays muted\");\n"
        "        say(\"Headphone jack muted: restart the player\");\n"
        "    }\n"
        "    bt_logf(\"audio: switching the sink\");\n"
        "    switch_sink(PCM_SINK_BUILTIN);\n"
        "#else\n"
        "    bt_logf(\"audio: waking the jack\");\n"
        "    audiohw_wired_sleep(false);\n"
        "    bt_logf(\"audio: switching the sink\");\n"
        "    switch_sink(PCM_SINK_BUILTIN);\n"
        "    bt_logf(\"audio: its volume\");\n"
        "    volume_to_wired();\n"
        "#endif\n"
        "    bt_logf(\"audio: back on wired\");\n", "coda: volume, then the jack"))

# --- backlight-erosqnative.c: the screen comes on at the brightness last set (see above),
# not at full -- it used to light at full and drop to the setting once the card was read
BL = "firmware/target/mips/ingenic_x1000/erosqnative/backlight-erosqnative.c"
changed.append(wrap(BL, "    pwm_enable(BL_LCD_CHN);\n    backlight_hw_brightness(MAX_BRIGHTNESS_SETTING);\n",
    "    pwm_enable(BL_LCD_CHN);\n"
    "#if defined(CODA_OS) && !defined(BOOTLOADER) /* coda: saved brightness */\n"
    "    {\n"
    "        extern int coda_bright_saved(void);\n"
    "        int b = coda_bright_saved();\n"
    "        backlight_hw_brightness(b >= MIN_BRIGHTNESS_SETTING && b <= MAX_BRIGHTNESS_SETTING ?\n"
    "                                b : DEFAULT_BRIGHTNESS_SETTING);\n"
    "    }\n"
    "#else\n"
    "    backlight_hw_brightness(MAX_BRIGHTNESS_SETTING);\n"
    "#endif\n", "coda: saved brightness"))

# --- usb_core.c: on a wall charger (no computer answered within 10 s) charge at the 780 mA
# the original firmware uses, not USB's 500
changed.append(wrap("firmware/usbstack/usb_core.c",
    "    if (usb_charging_mode == USB_CHARGING_FORCE && usb_no_host)\n        return 500;\n",
    "    if (usb_charging_mode == USB_CHARGING_FORCE && usb_no_host)\n"
    "#ifdef CODA_OS /* coda: charger current */\n"
    "        return 780;\n#else\n        return 500;\n#endif\n", "coda: charger current"))

# --- apps.make: build Coda into the firmware when configured with -DCODA_OS
changed.append(edit("apps/apps.make", "SRC += $(call preprocess, $(APPSDIR)/SOURCES)\n",
    "\n# Coda OS (offline-music-player): Coda as the root app, linked into the firmware\n"
    "ifneq (,$(findstring -DCODA_OS,$(EXTRA_DEFINES)))\n"
    "  include $(APPSDIR)/coda/coda_os.make\n"
    "endif\n"))

print("patched" if any(changed) else "already patched", SRC)
