# dotfiles

My Arch Linux desktop: Hyprland, Waybar, rofi, kitty and dunst.

![The bar](screenshots/bar-dark.png)
![The bar in light mode, Latte palette](screenshots/bar-light.png)

| Music | Screen | Sound |
| --- | --- | --- |
| ![Music panel](screenshots/music.png) | ![Screen panel](screenshots/screen.png) | ![Sound panel](screenshots/sound.png) |

## Install

Needs Hyprland 0.57 or later. The config is written in Lua.

    git clone https://github.com/OsirumijiIhude/dotfiles
    cd dotfiles
    ./install

`./install` links the files into your home folder. Files that are already there are renamed to `*.before-dotfiles`.

`hyprland hyprlock hypridle waybar rofi rofi-emoji rofi-calc kitty dunst awww cliphist wl-clipboard grim slurp
satty hyprpicker wf-recorder tesseract tesseract-data-eng tesseract-data-deu brightnessctl playerctl
power-profiles-daemon imagemagick jq dnsmasq nftables curl gtk3 gtk-layer-shell python-gobject json-glib ffmpeg qrencode python-pillow
ocean-sound-theme dolphin breeze plasma-integration`. To build the bar's native parts: `gcc pkgconf`.

The firewall, the network modes and the hotspot run as system services. Install them once if you want them:

    sudo bash ~/.local/share/firewall/install.sh
    sudo bash ~/.local/share/game-mode/install.sh
    sudo bash ~/.local/share/hotspot/install.sh

Add `remove` to any of them to uninstall it.

## The bar

- Processor, graphics and memory, with a graph of the last hour behind each. Readings are kept for 30 days in `~/.local/share/bar-stats`.
- Wi-Fi: click for networks, Bluetooth, hotspot, network modes, ping and data used.
- Sound: hover for volume, microphone, output and alert sounds.
- Bell: click for recent notifications.
- Screen: hover for brightness, and light or dark mode. Light mode has four palettes.
- Workspaces: the first one, the current one and the last one. Click the outer two to go back or forward.
- Music: click the cover to play or pause, scroll to seek, hover for details and lyrics. The last song stays on the bar, so you can
  always start it again.
- Battery: hover for power modes.

Covers, lyrics and song details are read from this computer first: earlier results, the Spotify app's cache and downloads, and
`~/Music`. Only what is missing is fetched from the internet, once. Liking a song needs your own Spotify developer app; run
`spotify-like connect`.

Spotify takes about a minute to start, so `spotify-ready` keeps it waiting on desktop 10. It does this only on mains power in
performance mode, and closes it when the computer gets hot or short of memory, but never while it plays.

The Claude and OpenAI percentages come from a script called `ai-usage`, which is not in this repo.

## Network modes

- **Safe mode** blocks ads, trackers, adult sites and scams, using the [HaGeZi lists](https://github.com/hagezi/dns-blocklists).
- **Game mode** lets only Chess.com, Lichess or one app use the internet, until you turn it off. Coding agents listed in
  `~/.local/share/game-mode/src/etc/agents.conf` stay connected.
- **Hotspot** shares the connection while the laptop stays on Wi-Fi, if the card supports it. You can rename, kick or block the devices
  on it. A phone can get around a block by changing its address, so change the password to keep someone out.

## Firewall

Other devices on the network can reach only KDE Connect, LocalSend and Spotify on this computer. What the computer asks for itself is
not limited. `sudo bash ~/.local/share/firewall/install.sh open 8080` lets them reach a port until the next restart; add `always` to
keep it open. Ports that Docker publishes are not covered.

## Keys

| Key | Does |
| --- | --- |
| Super + / | List every key binding |
| Super + 1 … 0 | Desktops 1 to 10 (Super + Ctrl for 11 to 20, add Shift to take the window along) |
| Super + T, Super + Ctrl + R, Super + Delete | Terminal, reload config, log out (bound first, always available) |
| Super + Alt + T | Drop-down terminal |
| Super + Alt + Z, Super + Alt + G | Zen mode, game mode |
| Super + Shift + R, Super + Alt + R | Record an area / this monitor (again to stop) |
| Super + Shift + O | Copy text from an area of the screen |

## Files

- `home/`: the files themselves, laid out as in the home folder. `FILES` lists them.
- `home/.config/hypr/conf/`: the Hyprland config in parts. If one has a mistake, the others still load.
- `home/.config/hypr/scripts/check`: checks the config before you reload it.
- `home/.local/share/waybar-island/`: the parts of the bar written in C. They are built when the bar starts.
- `home/.local/bin/bar-panels`: the panels under the bar.
- `sync`: copies the files from this computer into the repo.

If the lock screen refuses to unlock, press Ctrl+Alt+F3, log in and run `pkill -USR1 hyprlock`.

## Licence

GNU GPL v3, see `LICENSE`. The bar's style sheet started from [HyDE](https://github.com/HyDE-Project/HyDE), also GPL v3. The icons are
from [Lucide](https://lucide.dev), under the ISC licence. The Chess.com, Lichess, OpenAI and Claude logos belong to their owners.
