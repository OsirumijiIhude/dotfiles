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
- `.local/share/game-mode`, `.local/share/hotspot`: the network modes and the hotspot below.

## The bar

Waybar with two small native parts, `.local/share/waybar-island/{island,bar}.c` (`waybar-start` builds them when they changed),
and panels under it, `bar-panels`. `session-helpers` keeps the background programs running.

- **Left**: the machine, the connection, the time. **Middle**: three workspace slots that never move. **Right**: the song, the session.
- **Graphs** behind processor, graphics and memory: the last hour. Every minute is kept for 30 days in `~/.local/share/bar-stats`.
- **Song panel** (hover): cover, lyrics, album, release date, track, label. Read from the Spotify app's own cache and downloads first, then
  `~/Music`, then the internet. The heart needs your own app on developer.spotify.com, and connects with `spotify-like connect`.
  Blocked songs and artists are skipped as soon as they start; the list is `~/.config/waybar-island/blocked.json`.
- **Wi-Fi panel** (click): networks, hotspot, Bluetooth, safe mode, game modes, ping, data used.
- **Sound panel** (hover): volume, microphone, output and the alert sounds: silent, soft (KDE's Ocean) or Minecraft. The last
  set is made from the game installed on the machine; its sounds are not in this repo.
- **Screen panel** (hover): brightness, and light or dark for the whole desktop, by the clock or fixed (`hypr/scripts/theme`). The light look has four palettes: Nord, Rosé Pine Dawn, Tokyo Night Day and Catppuccin Latte.
- **Bell** (click): the latest notifications. Every notification leaves by itself, and those of web pages go only here. A click goes to the program. **Battery** (hover): power modes.
- The Claude and OpenAI percentages need a script called `ai-usage`, which is not in this repo.
- The icons are [Lucide](https://lucide.dev) in a small font, built by `.local/share/bar-icons/build.py`.

## Hotspot

Shares the internet while the laptop stays on Wi-Fi, on the same channel, if the card can do both. It switches itself off when
the Wi-Fi connection drops right after it was started. Name and password are in the Wi-Fi panel. Install its system half once:

    sudo bash ~/.local/share/hotspot/install.sh             # add "remove" to take it out

While it is on, the panel lists the connected devices by name. You can rename one, kick it (out until the hotspot is switched off) or
block it for good. Phones may come back under a made-up new address, so changing the password is the sure way to keep someone out.

## Network modes

In the Wi-Fi panel on the bar. Safe mode puts a lock on the Wi-Fi sign; a game mode shows its own icon beside it.

- **Safe mode** (green): blocks ads, trackers, adult and scam sites in every app, with a local DNS filter and the
  [HaGeZi lists](https://github.com/hagezi/dns-blocklists). The panel can unblock a site and show what was blocked.
- **Game modes** (amber): only Chess.com, only Lichess, or only one app you pick may use the internet. Coding agents named
  in `src/etc/agents.conf` stay connected. It stays on until you end it (or restart).

Each mode is a systemd service whose firewall and DNS changes sit in one nftables table, removed however the service ends.
They need a system half, installed once (and again after changing anything in `src/`):

    sudo bash ~/.local/share/game-mode/install.sh           # add "remove" to take it out

It lets your user start and stop just these services without a password. `game-mode --help` lists the commands.

## Keys worth knowing

| Key | Does |
| --- | --- |
| Super + / | List every key binding |
| Super + 1 … 0 | Desktops 1 to 10 (Super + Ctrl for 11 to 20, add Shift to take the window along) |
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
power-profiles-daemon imagemagick jq dnsmasq nftables curl gtk3 gtk-layer-shell python-gobject json-glib ffmpeg qrencode
ocean-sound-theme dolphin breeze plasma-integration`. To build the bar's native parts: `gcc pkgconf`.

If the lock screen ever refuses to unlock: Ctrl+Alt+F3, log in, run `pkill -USR1 hyprlock`.

## Credits and licence

The bar's base style sheet started from [HyDE](https://github.com/HyDE-Project/HyDE) (GPL v3). This repo is under the
GNU GPL v3, see `LICENSE`. The Lucide icons are under the ISC licence (`.local/share/bar-icons/LICENSE-lucide`).
The Chess.com, Lichess, OpenAI and Claude marks belong to their owners and are not covered by it.
