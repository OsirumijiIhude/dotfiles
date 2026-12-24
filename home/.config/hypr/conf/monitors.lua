-- Two Dell E2220H side by side on top, the laptop panel centred below them.
-- The Dells are matched by description, so it does not matter which port each is on.

local screens = {
    { output = "desc:Dell Inc. DELL E2220H GF7V813", mode = "1920x1080@60", position = "0x0",      scale = 1 },
    { output = "desc:Dell Inc. DELL E2220H DF7V813", mode = "1920x1080@60", position = "1920x0",   scale = 1 },
    { output = "eDP-1",                              mode = "1920x1080@60", position = "960x1080", scale = 1 },
    -- Any other screen: its preferred mode, placed automatically.
    { output = "", mode = "preferred", position = "auto", scale = 1 },
}

-- The bar's strip. Hyprland itself keeps the top 38 px of every screen free, so windows do not move when the bar restarts,
-- reloads or crashes. The bar reserves nothing and sits in the strip (waybar/config.jsonc: "exclusive": false,
-- "height": 38, "margin-top": -38; the three numbers belong together). Without the strip the windows get the space and the
-- bar slides out above the screen, so this one function is also how it is hidden: Right Alt + Right Ctrl, zen and game mode.
bar = bar or { shown = true }
bar.height = 38
function bar.show(want)
    bar.shown = want
    for _, screen in ipairs(screens) do
        screen.reserved_area = { top = want and bar.height or 0 }
        hl.monitor(screen)
    end
end
bar.show(bar.shown)
