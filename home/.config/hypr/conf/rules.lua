-- Window rules and layer rules.

local function rule(name, match, effects)
    effects.name  = name
    effects.match = match
    hl.window_rule(effects)
end

-- Apps may not maximise themselves: many remember that they were maximised, and would cover the windows beside them each time they
-- open. Real fullscreen (Shift+F11, videos) still works.
rule("no-self-maximise", { class = ".*" }, { suppress_event = "maximize" })

-- Floating windows never open larger than most of the screen.
rule("float-max-size", { float = true }, { max_size = { "monitor_w*0.85", "monitor_h*0.95" } })

-- File pickers and other small dialogs: float, at a sensible size.
local popups = "+popup"
rule("popup-by-title", { title = "^(Open|Choose Files|Save As|Confirm to replace files|File Operation Progress|Authentication Required|Add Folder to Workspace)$" }, { tag = popups })
rule("popup-by-title-start", { title = "^(File Upload.*|Choose wallpaper.*|Library)$" }, { tag = popups })
rule("popup-by-title-dialog", { title = "^(.* )?[Dd]ialog$" }, { tag = popups })
rule("popup-by-class", { class = "^([Xx]dg-desktop-portal-gtk|.*dialog.*)$" }, { tag = popups })
rule("popup-open-file", { initial_title = "^(Open File)$" }, { tag = popups })
rule("popup-float", { tag = "popup" }, { float = true, max_size = { "monitor_w*0.60", "monitor_h*0.90" } })

-- Portal dialogs (screen share picker and the like): float, centred.
rule("portal-dialogs", { class = "^(org\\.freedesktop\\.impl\\.portal\\.desktop\\.(hyprland|gtk|kde)|[Xx]dg-desktop-portal-gtk)$" }, { float = true, center = true })

-- Small tools that should float.
rule("float-tools", { class = "^(com\\.gabm\\.satty|vlc|kvantummanager|qt5ct|qt6ct|nwg-look|nwg-displays|org\\.kde\\.ark|org\\.pulseaudio\\.pavucontrol|blueman-manager|nm-applet|nm-connection-editor|org\\.kde\\.polkit-kde-authentication-agent-1)$" }, { float = true })
rule("float-dolphin-progress", { class = "^(org\\.kde\\.dolphin)$", title = "^(Progress Dialog — Dolphin|Copying — Dolphin)$" }, { float = true })
rule("float-about-firefox", { title = "^(About Mozilla Firefox)$" }, { float = true })
rule("float-monitors", { initial_title = "^(top|btop|htop)$" }, { float = true, center = true, size = { 1100, 700 } })

-- Own tools
rule("privacy-report", { class = "^(privacy-report|game-mode-stats)$" }, { float = true, center = true, size = { 1000, 720 } })

-- Opacity: Chrome and Dolphin are always solid.
rule("opacity-chrome",  { class = "^(google-chrome)$" },      { opacity = "1.0 override 1.0 override 1.0 override" })
rule("opacity-dolphin", { class = "^org\\.kde\\.dolphin$" }, { opacity = "1.0 override 1.0 override 1.0 override" })

-- Layers: blur behind the bar, menus and notifications, but not behind their fully transparent parts.
-- Notifications roll in from the right edge and out again.
hl.layer_rule({ name = "roll-notifications", match = { namespace = "notifications" }, animation = "slide right" })
for _, ns in ipairs({ "rofi", "notifications", "waybar", "logout_dialog", "privacy-blur" }) do
    hl.layer_rule({ name = "blur-" .. ns, match = { namespace = ns }, blur = true, ignore_alpha = 0 })
end
