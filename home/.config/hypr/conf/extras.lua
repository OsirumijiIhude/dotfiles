-- Extras: drop-down terminal, launcher menus, zen / game / battery-saver modes, power profile, screen recording, text capture.

local mod, d, s = cfg.mod, hl.dsp, cfg.scripts
local function bind(keys, action, desc, opts)
    opts = opts or {}
    opts.description = desc
    hl.bind(keys, action, opts)
end
local function run(cmd) return d.exec_cmd(cmd) end

---------------------------------------------------------------- drop-down terminal
-- A kitty that lives on its own hidden workspace. Super+Alt+T shows or hides it; it is started on first use.
hl.window_rule({
    name = "dropterm", match = { class = "^(dropterm)$" },
    workspace = "special:dropterm", float = true, center = true,
    size = { "monitor_w*0.70", "monitor_h*0.60" },
})
bind(mod .. " + ALT + T", function()
    local running = false
    for _, w in ipairs(hl.get_windows()) do
        if w.class == "dropterm" then running = true end
    end
    if not running then hl.exec_cmd(cfg.term .. " --class dropterm") end
    hl.dispatch(d.workspace.toggle_special("dropterm"))
end, "Drop-down terminal")

---------------------------------------------------------------- menus
bind(mod .. " + comma",  run("pkill -x rofi || " .. s .. "menu emoji"), "Emoji picker")
bind(mod .. " + period", run("pkill -x rofi || " .. s .. "menu calc"),  "Calculator")

---------------------------------------------------------------- modes
-- zen:   no bar, no gaps, no transparency          (Super+Alt+Z)
-- game:  zen plus no blur, no animations, notifications paused   (Super+Alt+G)
-- saver: no blur and no animations; switched on by scripts/battery-watch when the battery is low
-- Leaving a mode re-applies conf/look.lua, so the normal look is defined in one place only.
modes = modes or { zen = false, game = false, saver = false, took_bar = false }

function modes.apply()
    dofile(cfg.dir .. "conf/look.lua")
    if modes.game or modes.saver then
        hl.config({ animations = { enabled = false }, decoration = { blur = { enabled = false } } })
    end
    if modes.zen or modes.game then
        hl.config({
            general    = { gaps_in = 0, gaps_out = 0, border_size = 1 },
            decoration = { rounding = 0, active_opacity = 1, inactive_opacity = 1 },
        })
    end
    -- hide the bar for these modes, and bring back only a bar that a mode hid (conf/monitors.lua)
    local clear = modes.zen or modes.game
    if clear and bar.shown then
        bar.show(false); modes.took_bar = true
    elseif not clear and modes.took_bar then
        bar.show(true); modes.took_bar = false
    end
    hl.exec_cmd("dunstctl set-paused " .. (modes.game and "true" or "false"))
end

function modes.toggle(name)
    modes[name] = not modes[name]
    modes.apply()
    if not modes.game then
        hl.exec_cmd("notify-send -a modes -t 1500 '" .. name .. " mode " .. (modes[name] and "on" or "off") .. "'")
    end
end

function modes.set(name, on)
    if modes[name] ~= on then modes[name] = on; modes.apply() end
end

bind(mod .. " + ALT + Z", function() modes.toggle("zen") end,  "Zen mode (no bar, gaps or transparency)")
bind(mod .. " + ALT + G", function() modes.toggle("game") end, "Game mode (effects off, notifications paused)")

---------------------------------------------------------------- power, recording, text capture
bind(mod .. " + SHIFT + B", run(s .. "power cycle"),    "Power mode: saver / balanced / performance")
bind(mod .. " + SHIFT + R", run(s .. "record region"),  "Record an area (press again to stop)")
bind(mod .. " + ALT + R",   run(s .. "record monitor"), "Record this monitor (press again to stop)")
bind(mod .. " + SHIFT + O", run(s .. "ocr"),            "Copy text from an area of the screen")
