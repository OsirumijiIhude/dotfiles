-- Hyprland config, native Lua (Hyprland 0.57 and later). Own dotfiles: nothing here depends on HyDE.
--
-- This file only sets a few shared names, binds three safety keys, and loads the parts in conf/.
-- Each part is loaded on its own, so a mistake in one part shows a red notification and the
-- other parts still work. After editing, check with:  ~/.config/hypr/scripts/check

local home = os.getenv("HOME")

cfg = {
    dir     = home .. "/.config/hypr/",
    scripts = home .. "/.config/hypr/scripts/",
    mod     = "SUPER",
    term    = "kitty",
    files   = "dolphin",
    browser = "google-chrome-stable",
}

-- Safety keys. Bound before anything else is read, so they exist even if a part below is broken.
hl.bind("SUPER + T", hl.dsp.exec_cmd(cfg.term), { description = "Terminal" })
hl.bind("SUPER + CTRL + R", hl.dsp.reload_config(), { description = "Reload the Hyprland config" })
hl.bind("SUPER + Delete", hl.dsp.exit(), { description = "Log out (end the Hyprland session)" })

local failed = {}
for _, part in ipairs({ "env", "monitors", "input", "look", "rules", "binds", "extras", "autostart" }) do
    local ok, err = pcall(dofile, cfg.dir .. "conf/" .. part .. ".lua")
    if not ok then failed[#failed + 1] = part .. ".lua: " .. tostring(err) end
end

if #failed > 0 then
    local text = "Hyprland config problem in " .. table.concat(failed, "  |  ")
    print(text)
    pcall(function() hl.notification.create({ text = text, timeout = 30000, color = "rgba(ff5555ff)" }) end)
end
