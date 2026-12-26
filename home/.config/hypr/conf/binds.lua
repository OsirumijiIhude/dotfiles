-- Key bindings. Every binding has a description; Super + / shows them all.
-- Terminal (Super+T), reload (Super+Ctrl+R) and log out (Super+Delete) are bound in hyprland.lua.
-- ~/.config/hypr/scripts/check reports any key bound twice.

local mod, d, s = cfg.mod, hl.dsp, cfg.scripts

local function bind(keys, action, desc, opts)
    opts = opts or {}
    opts.description = desc
    hl.bind(keys, action, opts)
end
local function run(cmd) return d.exec_cmd(cmd) end
local held   = { repeating = true }                 -- repeats while held
local locked = { locked = true }                    -- also works on the lock screen
local both   = { locked = true, repeating = true }

---------------------------------------------------------------- windows
bind(mod .. " + Q",          d.window.close(),                        "Close window")
bind("ALT + F4",             d.window.close(),                        "Close window")
-- Float toggle: a window that starts floating gets a sensible size (60 % x 65 % of its monitor) in the middle,
-- instead of keeping its tiled size and place.
bind(mod .. " + SHIFT + W", function()
    local w = hl.get_active_window()
    if not w then return end
    if w.floating then
        hl.dispatch(d.window.float({ action = "unset" }))
        return
    end
    hl.dispatch(d.window.float({ action = "set" }))
    local m = hl.get_active_monitor()
    if m and m.width and m.height then
        local scale = m.scale or 1
        hl.dispatch(d.window.resize({ x = math.floor(m.width / scale * 0.60), y = math.floor(m.height / scale * 0.65) }))
    end
    hl.dispatch(d.window.center())
end, "Toggle floating (sized and centred)")
bind("SHIFT + F11",          d.window.fullscreen({ mode = "fullscreen" }), "Toggle fullscreen")
bind(mod .. " + SHIFT + F",  d.window.pin(),                          "Pin window on all workspaces")
bind(mod .. " + J",          d.layout("togglesplit"),                 "Toggle split direction")
bind("ALT + Tab",            d.window.cycle_next(),                   "Focus next window")

bind(mod .. " + G",          d.group.toggle(),                        "Toggle group")
bind(mod .. " + CTRL + H",   d.group.prev(),                          "Previous window in group")
bind(mod .. " + CTRL + L",   d.group.next(),                          "Next window in group")

for key, dir in pairs({ Left = "left", Right = "right", Up = "up", Down = "down" }) do
    bind(mod .. " + " .. key, d.focus({ direction = dir }), "Focus " .. dir)
end

-- Resize with Super+Shift+arrows.
for key, v in pairs({ Right = { 30, 0 }, Left = { -30, 0 }, Up = { 0, -30 }, Down = { 0, 30 } }) do
    bind(mod .. " + SHIFT + " .. key, d.window.resize({ x = v[1], y = v[2], relative = true }), "Resize window", held)
end

-- Move with Super+Shift+Ctrl+arrows: a floating window moves by 30 px, a tiled one swaps place.
for key, v in pairs({ Left = { -30, 0, "left" }, Right = { 30, 0, "right" }, Up = { 0, -30, "up" }, Down = { 0, 30, "down" } }) do
    bind(mod .. " + SHIFT + CTRL + " .. key, function()
        local w = hl.get_active_window()
        if w and w.floating then
            hl.dispatch(d.window.move({ x = v[1], y = v[2], relative = true }))
        else
            hl.dispatch(d.window.move({ direction = v[3] }))
        end
    end, "Move window " .. v[3], held)
end

-- Mouse: Super + left button drags, Super + right button resizes; Super+Z / Super+X do the same from the keyboard.
bind(mod .. " + mouse:272", d.window.drag(),   "Move window with the mouse",   { mouse = true })
bind(mod .. " + mouse:273", d.window.resize(), "Resize window with the mouse", { mouse = true })
bind(mod .. " + Z",         d.window.drag(),   "Hold to move window",          { mouse = true })
bind(mod .. " + X",         d.window.resize(), "Hold to resize window",        { mouse = true })

---------------------------------------------------------------- session
bind(mod .. " + L",              run("pidof hyprlock || hyprlock"), "Lock screen")
bind("CTRL + ALT + Delete",      run(s .. "powermenu"),             "Power menu")
bind("ALT_R + Control_R",        function() bar.show(not bar.shown) end, "Show / hide the bar")

---------------------------------------------------------------- apps
bind(mod .. " + E",              run(cfg.files),                    "File manager")
bind(mod .. " + W",              run(cfg.browser .. " https://web.whatsapp.com"), "WhatsApp Web")
bind(mod .. " + B",              run("brave"),                      "Brave")
bind(mod .. " + F",              run("firefox-developer-edition"),  "Firefox Developer Edition")
bind(mod .. " + R",              run("cursor"),                     "Cursor editor")
bind(mod .. " + V",              run(cfg.term .. " -e vim"),        "Vim")
bind(mod .. " + space",          run("youtube-fullscreen.sh"),      "YouTube video fullscreen")
bind("CTRL + SHIFT + Escape",    run(cfg.term .. " --title btop -e btop"), "System monitor")

---------------------------------------------------------------- menus
bind(mod .. " + A",              run("pkill -x rofi || rofi -show drun"),        "App launcher")
bind(mod .. " + Tab",            run("pkill -x rofi || rofi -show window"),      "Window switcher")
bind(mod .. " + SHIFT + E",      run("pkill -x rofi || rofi -show filebrowser"), "File finder")
bind(mod .. " + C",              run("pkill -x rofi || " .. s .. "clipboard"),   "Clipboard history")
bind(mod .. " + SHIFT + V",      run("pkill -x rofi || " .. s .. "clipboard"),   "Clipboard history")
bind(mod .. " + slash",          run("pkill -x rofi || " .. s .. "keys"),        "Show key bindings")

---------------------------------------------------------------- sound, media, brightness
bind("XF86AudioMute",            run(s .. "volume mute"),     "Mute",                locked)
bind("XF86AudioMicMute",         run(s .. "volume mic-mute"), "Mute microphone",     locked)
-- Volume keys (owner 9 Dec 2026): a tap changes the volume, holding one skips to the previous / next track.
-- (Holding no longer ramps the volume; Super+F11 / Super+F12 below still do.)
bind("XF86AudioLowerVolume",     run(s .. "taphold tap voldn " .. s .. "volume down"),  "Volume down (tap)",                 { release = true, locked = true })
bind("XF86AudioLowerVolume",     run(s .. "taphold hold voldn waybar-island do previous"),     "Previous track (hold volume down)", { long_press = true, locked = true })
bind("XF86AudioRaiseVolume",     run(s .. "taphold tap volup " .. s .. "volume up"),    "Volume up (tap)",                   { release = true, locked = true })
bind("XF86AudioRaiseVolume",     run(s .. "taphold hold volup waybar-island do next"),         "Next track (hold volume up)",       { long_press = true, locked = true })
-- The same on Super+F10/F11/F12, so plain F11 and F12 stay free for apps (fullscreen, dev tools).
bind(mod .. " + F10",            run(s .. "volume mute"),     "Mute",                locked)
bind(mod .. " + F11",            run(s .. "volume down"),     "Volume down",         both)
bind(mod .. " + F12",            run(s .. "volume up"),       "Volume up",           both)

-- Through the bar, so they reach the player that is on it. playerctl would take the first one it finds, often an empty mpd.
bind("XF86AudioPlay",            run("waybar-island do toggle"), "Play / pause",        locked)
bind("XF86AudioPause",           run("waybar-island do toggle"), "Play / pause",        locked)
bind("XF86AudioNext",            run("waybar-island do next"),     "Next track",          locked)
bind("XF86AudioPrev",            run("waybar-island do previous"), "Previous track",      locked)

bind("XF86MonBrightnessUp",      run(s .. "brightness up"),   "Brightness up",       both)
bind("XF86MonBrightnessDown",    run(s .. "brightness down"), "Brightness down",     both)

---------------------------------------------------------------- screenshots
-- F1 is HP's display-switch key; it sends Super+P (XF86Display on some firmware). A tap takes everything, as Print Screen does;
-- holding it opens the area cutter.
for _, k in ipairs({ mod .. " + P", "XF86Display" }) do
    bind(k, run(s .. "taphold tap f1 " .. s .. "screenshot all"),     "Screenshot: everything (tap F1)",      { release = true })
    bind(k, run(s .. "taphold hold f1 " .. s .. "screenshot region"), "Screenshot: select an area (hold F1)", { long_press = true })
end
bind(mod .. " + CTRL + P",       run(s .. "screenshot freeze"),  "Screenshot: freeze, then select an area")
bind(mod .. " + ALT + P",        run(s .. "screenshot monitor"), "Screenshot: this monitor", locked)
bind("SHIFT + Print",            run(s .. "screenshot all"),     "Screenshot: all monitors", locked)
-- Top-row keys of this keyboard (owner 9 Dec 2026). F2 = play / pause comes from scripts/hp-f2-playpause (the key never reaches
-- Hyprland). Druck: a tap opens the clipboard history, holding it copies text from an area of the screen.
bind("Print",                    run(s .. "taphold tap druck " .. s .. "clipboard"), "Clipboard history (tap Druck)",                   { release = true })
bind("Print",                    run(s .. "taphold hold druck " .. s .. "ocr"),      "Copy text from an area of the screen (hold Druck)", { long_press = true })
-- F12 is HP's programmable key. It arrives through the 'HP WMI hotkeys' device; every key code that device can send is bound,
-- because which one it is has not been seen yet. A tap blurs all screens (as Super+S), holding it blurs only this screen.
for _, code in ipairs({ 156, 157, 146, 149, 366, 234, 161 }) do
    bind("code:" .. code,        run(s .. "taphold tap f12 privacy-blur all"),      "Blur all screens (tap F12)",   { release = true, locked = true })
    bind("code:" .. code,        run(s .. "taphold hold f12 privacy-blur focused"), "Blur this screen (hold F12)",  { long_press = true, locked = true })
end
-- F11, flight mode: the kernel switches the radios itself; this only shows what happened.
bind("XF86RFKill",               run(s .. "airplane-notify"),    "Flight mode (shows the result)", locked)
bind(mod .. " + SHIFT + P",      run("hyprpicker -an"),          "Colour picker (copies the hex code)")

---------------------------------------------------------------- wallpaper and privacy (own scripts in ~/.local/bin)
bind(mod .. " + ALT + Right",    run("wall-random"),      "Random wallpaper")
bind(mod .. " + ALT + Left",     run("wall-random"),      "Random wallpaper")
bind(mod .. " + S",              run("privacy-blur all"),      "Blur all screens (fingerprint to unblur)")
bind(mod .. " + SHIFT + S",      run("privacy-blur focused"),  "Toggle blur on this screen")

---------------------------------------------------------------- workspaces
for i = 1, 10 do
    local key = i % 10            -- workspace 10 is on key 0
    bind(mod .. " + " .. key,           d.focus({ workspace = i }),                       "Go to workspace " .. i)
    bind(mod .. " + SHIFT + " .. key,   d.window.move({ workspace = i }),                 "Move window to workspace " .. i)
    bind(mod .. " + ALT + " .. key,     d.window.move({ workspace = i, follow = false }), "Send window to workspace " .. i .. " (stay here)")
    bind(mod .. " + CTRL + " .. key,         d.focus({ workspace = 10 + i }),              "Go to workspace " .. 10 + i)
    bind(mod .. " + CTRL + SHIFT + " .. key, d.window.move({ workspace = 10 + i }),        "Move window to workspace " .. 10 + i)
end

bind(mod .. " + CTRL + Right",       d.focus({ workspace = "r+1" }),        "Next workspace")
bind(mod .. " + CTRL + Left",        d.focus({ workspace = "r-1" }),        "Previous workspace")
bind(mod .. " + CTRL + Down",        d.focus({ workspace = "empty" }),      "First empty workspace")
bind(mod .. " + CTRL + ALT + Right", d.window.move({ workspace = "r+1" }),  "Move window to the next workspace")
bind(mod .. " + CTRL + ALT + Left",  d.window.move({ workspace = "r-1" }),  "Move window to the previous workspace")
bind(mod .. " + mouse_down",         d.focus({ workspace = "e+1" }),        "Next used workspace")
bind(mod .. " + mouse_up",           d.focus({ workspace = "e-1" }),        "Previous used workspace")

-- Scratchpad (the special workspace)
bind(mod .. " + CTRL + S",           d.workspace.toggle_special("scratch"),                          "Show / hide the scratchpad")
bind(mod .. " + CTRL + SHIFT + S",   d.window.move({ workspace = "special:scratch" }),               "Move window to the scratchpad")
bind(mod .. " + ALT + S",            d.window.move({ workspace = "special:scratch", follow = false }), "Send window to the scratchpad (stay here)")
