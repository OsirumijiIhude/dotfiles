# dotfiles

My Arch Linux desktop: Hyprland (0.57 or later, native Lua config), waybar, rofi, kitty, dunst, hyprlock.
No framework underneath; everything the desktop does is in the files listed in `FILES`.

## Layout

- `home/.config/hypr/hyprland.lua` sets a few shared names, binds three safety keys and loads the parts in `conf/`.
  Each part loads on its own, so a mistake in one shows a notification and the rest still works.
- `conf/`: `env` `monitors` `input` `look` `rules` `binds` `extras` `autostart`.
- `scripts/`: small helpers the key bindings call. `scripts/check` checks the config (Hyprland's parser, failed parts,
  keys bound twice) without touching the running session. Run it before reloading.
- `.local/bin`: wallpaper rotation (`wall-random`, `bread-*`), privacy tools, quotes, and the bar's own helpers:
  `waybar-island` (what is playing), `waybar-watch` (reloads the bar when it stops repainting, Waybar #4998).
- `.local/share/game-mode`: the network modes below.

## Network modes

The button beside the Wi-Fi icon. One click opens the menu; while a game mode is on, one click ends it.

- **Safe mode** (green): blocks ads, trackers, adult and scam sites in every app, with a local DNS filter and the
  [HaGeZi lists](https://github.com/hagezi/dns-blocklists). The menu can unblock a site and show what was blocked.
- **Game modes** (amber): only Chess.com, only Lichess, or only one app you pick may use the internet. Coding agents named
  in `src/etc/agents.conf` stay connected. It ends by itself after 3 hours.

Each mode is a systemd service whose firewall and DNS changes sit in one nftables table, removed however the service ends.
They need a system half, installed once (and again after changing anything in `src/`):

    sudo bash ~/.local/share/game-mode/install.sh           # add "remove" to take it out

It lets your user start and stop just these services without a password. `game-mode --help` lists the commands.

## Keys worth knowing

| Key | Does |
| --- | --- |
| Super + / | List every key binding |
| Super + T, Super + Ctrl + R, Super + Delete | Terminal, reload config, log out (bound first, always available) |
| Super + Alt + T | Drop-down terminal |
| Super + Alt + Z, Super + Alt + G | Zen mode, game mode |
| Super + Shift + R, Super + Alt + R | Record an area / this monitor (again to stop) |
| Super + Shift + O | Copy text from an area of the screen |

## Use

`./sync` copies the tracked files from this machine into the repo. `./install` links them into `$HOME` on a new
machine (existing files are kept as `*.before-dotfiles`).

Packages: `hyprland hyprlock hypridle waybar rofi rofi-emoji rofi-calc kitty dunst awww cliphist wl-clipboard grim slurp
satty hyprpicker wf-recorder tesseract tesseract-data-eng tesseract-data-deu brightnessctl playerctl
power-profiles-daemon imagemagick jq dnsmasq nftables curl`.

If the lock screen ever refuses to unlock: Ctrl+Alt+F3, log in, run `pkill -USR1 hyprlock`.

## Credits and licence

The bar's base style sheet started from [HyDE](https://github.com/HyDE-Project/HyDE) (GPL v3). This repo is under the
GNU GPL v3, see `LICENSE`. The Chess.com and Lichess icons belong to their owners and are not covered by it.
