-- Programs started once, when the session starts.

local function start(cmd) hl.exec_cmd(cmd) end

hl.on("hyprland.start", function()
    -- With automatic login (see README), the lock screen is the login screen: lock before anything else shows.
    local autologin = io.open("/etc/sddm.conf.d/10-autologin.conf")
    if autologin then
        autologin:close()
        start("hyprlock --immediate-render --no-fade-in")
    end

    -- Tell systemd and D-Bus services (portals, the keyring) about the session.
    start("dbus-update-activation-environment --systemd WAYLAND_DISPLAY XDG_CURRENT_DESKTOP XDG_SESSION_TYPE XDG_SESSION_DESKTOP HYPRLAND_INSTANCE_SIGNATURE QT_QPA_PLATFORMTHEME")
    start("hyprctl setcursor Bibata-Modern-Ice 24")

    -- Desktop
    start("/usr/lib/polkit-kde-authentication-agent-1")     -- password prompts for admin actions
    -- The bar, launcher and terminal read colour files written by scripts/colors; on a new machine they do not exist yet.
    start("sh -c '[ -f ~/.config/waybar/colors.css ] || " .. cfg.scripts .. "colors; exec waybar-start'")
    start("waybar-watch")                                     -- reloads the bar if it stops repainting
    start("dunst")
    start("awww-daemon")                                      -- wallpaper; shows the last one again
    start("hypridle")                                         -- dim, lock, screen off when idle
    start(cfg.scripts .. "battery-watch")                     -- power mode and low-battery warnings
    start(cfg.scripts .. "hp-f2-playpause")                   -- F2 (the dead privacy-screen key) = play / pause

    -- Clipboard history
    start("wl-paste --type text --watch cliphist store")
    start("wl-paste --type image --watch cliphist store")

    -- Tray
    start("nm-applet --indicator")
    start("blueman-applet")
    start("udiskie --no-automount --smart-tray")

    -- Closing the lid locks; it must not suspend.
    start('systemd-inhibit --what=handle-lid-switch --who=Hyprland --why="Lid locks instead of suspending" --mode=block sleep infinity')

    -- Own scripts (~/.local/bin)
    start("bread-wallgen-watch")
    start("ghost-monitor-guard")
    start("bread-home watch")
end)
