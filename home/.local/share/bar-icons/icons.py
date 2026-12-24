"""Which Lucide icon goes in which Nerd Font slot."""
import pathlib, re
H = pathlib.Path.home(); S = H / ".config/waybar/scripts"
def slot(path, pattern): return ord(re.search(pattern, path.read_text()).group(1))
c, g, p = H / ".local/bin/caffeine", H / ".local/bin/game-mode", H / ".local/bin/privacy-dot"
ICONS = {slot(c, r'"text":"(.)","class":"activated'): "coffee", slot(c, r'"text":"(.)","class":"deactivated'): "coffee",
    slot(g, r"text=(.) class=off"): "globe", slot(g, r"text=(.) class=on"): "gamepad-2", slot(g, r'text=(.); class\+=" safe'): "shield-check",
    slot(p, r'30d158\\">(.)<'): "video", slot(p, r'ff9f0a\\">(.)<'): "mic", slot(S / "net", r'"text": "(.)%s", "class": \["off"'): "wifi-off",
    slot(S / "stopwatch", r'icon="(.)" kind=countdown'): "hourglass", slot(S / "stopwatch", r'icon="(.)" kind=stopwatch'): "timer", slot(S / "updates", r'"text": "(.). ?%s"'): "package",
    0x2193: "arrow-down", 0x2191: "arrow-up", 0xF0EE0: "cpu", 0xF08AE: "gpu", 0xF035B: "memory-stick",
    0xF075F: "volume-x", 0xF057F: "volume", 0xF0580: "volume-1", 0xF057E: "volume-2", 0xF02CB: "headphones", 0xF036C: "mic", 0xF036D: "mic-off",
    0xF00DB: "sun-dim", 0xF00DE: "sun-medium", 0xF00E0: "sun", 0xF02D6: "circle-help", 0xF008E: "battery", 0xF007B: "battery-low", 0xF007E: "battery-medium",
    0xF0079: "battery-full", 0xF0084: "battery-charging", 0xF0425: "power",
    0xF092A: "wifi-lock", 0xF0927: "wifi-lock weak",      # the connection while safe mode is on
    0xF0928: "wifi", 0xF0925: "wifi-high", 0xF0922: "wifi-high", 0xF091F: "wifi-low", 0xF0200: "ethernet-port", 0xF00AF: "bluetooth", 0xF04FE: "focus", 0xF0141: "chevron-left", 0xF0142: "chevron-right", 0xF0415: "plus",
    0xF02D5: "heart", 0xF02D1: "heart filled", 0xF073A: "ban", 0xF0003: "radio-tower", 0xF0432: "qr-code", 0xF0156: "x",
    0xF009A: "bell", 0xF009B: "bell-off",
    0xF06C4: "claude", 0xF02D9: "openai", 0xF0858: "lichess", 0xF0859: "chessdotcom"}
LOGOS = {"claude": 1150, "openai": 1200, "lichess": 1200, "chessdotcom": 1200}      # sizes, for text of 1000
GAPS = {0x2004: 500, 0x2005: 200}      # after an icon, after an arrow
