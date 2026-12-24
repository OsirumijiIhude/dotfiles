#!/bin/bash
# Install the system half of the hotspot. This does not switch it on.
#   sudo bash ~/.local/share/hotspot/install.sh           install, or update after a change
#   sudo bash ~/.local/share/hotspot/install.sh remove    take it all out again
set -euo pipefail
[ "$(id -u)" = 0 ] || { echo "Run it with sudo."; exit 1; }
src="$(dirname "$(readlink -f "$0")")/src"
lib=/usr/local/lib/hotspot unit=/etc/systemd/system/hotspot.service rule=/etc/polkit-1/rules.d/49-hotspot.rules nm=/etc/NetworkManager/conf.d/90-hotspot.conf
systemctl stop hotspot.service 2>/dev/null || true
if [ "${1:-}" = remove ]; then
    rm -rf "$lib" "$unit" "$rule" "$nm"; systemctl daemon-reload; nmcli general reload conf; echo "Removed."; exit 0
fi
for c in nft dnsmasq wpa_supplicant nmcli python3 stdbuf; do command -v $c >/dev/null || { echo "Install $c first."; exit 1; }; done
user="${SUDO_USER:?Run it with sudo from your own account.}"
home="$(getent passwd "$user" | cut -d: -f6)"
put() { sed "s|@USER@|$user|g; s|@HOME@|$home|g" "$src/$2" | install -m "$1" /dev/stdin "$3"; }
install -d -m 755 "$lib" /etc/NetworkManager/conf.d
put 755 hotspot "$lib/hotspot"
put 644 hotspot.service "$unit"
put 644 49-hotspot.rules "$rule"
put 644 90-hotspot.conf "$nm"
systemctl daemon-reload
nmcli general reload conf                       # reads the new setting; connections stay as they are
echo "Installed. The switch is in the Wi-Fi panel on the bar."
