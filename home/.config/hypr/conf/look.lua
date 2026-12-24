-- Appearance: gaps, borders, blur, groups, animations.

-- Colours: taken from the wallpaper when ~/.config/hypr/colors.lua exists (written by scripts/colors),
-- otherwise the defaults below.
local ok, c = pcall(dofile, cfg.dir .. "colors.lua")
if not ok or type(c) ~= "table" then c = {} end
local accent, accent2     = c.accent or "ca9ee6", c.accent2 or "f2d5cf"
local inactive, inactive2 = c.inactive or "b4befe", c.inactive2 or "6c7086"

local border_active   = { colors = { "rgba(" .. accent .. "ff)", "rgba(" .. accent2 .. "ff)" }, angle = 45 }
local border_inactive = { colors = { "rgba(" .. inactive .. "cc)", "rgba(" .. inactive2 .. "cc)" }, angle = 45 }

hl.config({
    general = {
        gaps_in          = 3,
        gaps_out         = 8,
        border_size      = 2,
        layout           = "dwindle",
        resize_on_border = true,
        snap = { enabled = true },
        col = {
            active_border   = border_active,
            inactive_border = border_inactive,
        },
    },

    decoration = {
        rounding           = 10,
        active_opacity     = 0.90,
        inactive_opacity   = 0.90,              -- the same as active: text must not fade when another window gets the focus
        fullscreen_opacity = 1,
        dim_special        = 0.3,
        shadow = { enabled = false },
        blur = {
            enabled           = true,
            size              = 6,
            passes            = 3,
            new_optimizations = true,
            ignore_opacity    = true,
            xray              = false,
            special           = true,
        },
    },

    group = {
        col = {
            border_active          = border_active,
            border_inactive        = border_inactive,
            border_locked_active   = border_active,
            border_locked_inactive = border_inactive,
        },
        groupbar = {
            enabled              = true,
            gradients            = true,
            render_titles        = true,
            blur                 = true,
            font_family          = "Cantarell",
            font_size            = 10,
            font_weight_active   = "semibold",
            font_weight_inactive = "normal",
            text_color           = "rgba(" .. (c.bg or "101112") .. "ee)",
            text_color_inactive  = "rgba(" .. (c.fg or "ffffff") .. "ee)",
            col = {
                active          = "rgba(" .. (c.accent or "bd8d6b") .. "ee)",
                inactive        = "rgba(" .. (c.bg_alt or "4f3e41") .. "ee)",
                locked_active   = "rgba(" .. (c.inactive or "856255") .. "ee)",
                locked_inactive = "rgba(" .. (c.accent2 or "edd1af") .. "ee)",
            },
        },
    },

    dwindle = { preserve_split = true, force_split = 2 },      -- a new window comes to the right of (or below) the one in use
    master  = { new_status = "master" },

    misc = {
        vrr                        = 0,
        font_family                = "Cantarell",
        disable_hyprland_logo      = true,
        disable_splash_rendering   = true,
        force_default_wallpaper    = 0,
        anr_missed_pings           = 5,
        allow_session_lock_restore = true,
    },

    xwayland = { force_zero_scaling = true },
    cursor   = { no_hardware_cursors = true },   -- avoids cursor hitches on NVIDIA

    animations = { enabled = true },
})

-- Animations
hl.curve("wind",   { type = "bezier", points = { { 0.05, 0.9 }, { 0.1, 1.05 } } })
hl.curve("winIn",  { type = "bezier", points = { { 0.1, 1.1 },  { 0.1, 1.1 } } })
hl.curve("winOut", { type = "bezier", points = { { 0.3, -0.3 }, { 0, 1 } } })
hl.curve("liner",  { type = "bezier", points = { { 1, 1 },      { 1, 1 } } })

hl.animation({ leaf = "windows",     enabled = true, speed = 6,  bezier = "wind",    style = "slide" })
hl.animation({ leaf = "windowsIn",   enabled = true, speed = 6,  bezier = "winIn",   style = "slide" })
hl.animation({ leaf = "windowsOut",  enabled = true, speed = 5,  bezier = "winOut",  style = "slide" })
hl.animation({ leaf = "windowsMove", enabled = true, speed = 5,  bezier = "wind",    style = "slide" })
hl.animation({ leaf = "border",      enabled = true, speed = 1,  bezier = "liner" })
hl.animation({ leaf = "borderangle", enabled = true, speed = 30, bezier = "liner",   style = "once" })
hl.animation({ leaf = "fade",        enabled = true, speed = 10, bezier = "default" })
hl.curve("roll",   { type = "bezier", points = { { 0.16, 1 },   { 0.3, 1 } } })
hl.animation({ leaf = "layersIn",    enabled = true, speed = 4,  bezier = "roll" })
hl.animation({ leaf = "layersOut",   enabled = true, speed = 3,  bezier = "default" })
hl.animation({ leaf = "workspaces",  enabled = true, speed = 5,  bezier = "wind" })
