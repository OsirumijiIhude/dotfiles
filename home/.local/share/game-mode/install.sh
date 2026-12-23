#!/bin/bash
# Install the system half of game mode and safe mode. Neither is switched on by this.
#   sudo bash ~/.local/share/game-mode/install.sh           install, or update after a change
#   sudo bash ~/.local/share/game-mode/install.sh remove    take it all out again
set -euo pipefail
[ "$(id -u)" = 0 ] || { echo "Run it with sudo."; exit 1; }
src="$(dirname "$(readlink -f "$0")")/src"
lib=/usr/local/lib/game-mode units=/etc/systemd/system rule=/etc/polkit-1/rules.d/49-game-mode.rules
systemctl stop 'game-mode@*.service' safe-mode.service 2>/dev/null || true
if [ "${1:-}" = remove ]; then
    systemctl disable safe-mode.service 2>/dev/null || true
    rm -rf "$lib" /etc/game-mode /var/cache/safe-mode /var/lib/safe-mode "$units/game-mode@.service" "$units/safe-mode.service" "$rule"
    systemctl daemon-reload; echo "Removed."; exit 0
fi
for c in nft dnsmasq curl jq rofi python3; do command -v $c >/dev/null || { echo "Install $c first."; exit 1; }; done
user="${SUDO_USER:?Run it with sudo from your own account.}"
home="$(getent passwd "$user" | cut -d: -f6)"
put() { sed "s|@USER@|$user|g; s|@HOME@|$home|g" "$src/$2" | install -m "$1" /dev/stdin "$3"; }
install -d -m 755 "$lib" /etc/game-mode
put 755 net "$lib/net"
put 755 safe "$lib/safe"
install -m 644 "$src"/etc/*.conf /etc/game-mode/
put 644 game-mode@.service "$units/game-mode@.service"
put 644 safe-mode.service "$units/safe-mode.service"
put 644 49-game-mode.rules "$rule"
for m in chesscom lichess; do "$lib/net" show $m | nft -c -f -; done     # check the rules, load nothing
"$lib/safe" rules | nft -c -f -
systemctl daemon-reload
systemctl enable --quiet safe-mode.service      # comes back after a reboot, but only if you left it on
systemctl start safe-mode.service               # does nothing unless it is switched on
echo "Installed. Click the network icon next to Wi-Fi on the bar."
