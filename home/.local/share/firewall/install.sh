#!/bin/bash
# Firewall for this laptop: other devices on the network can only reach what src/firewall.nft lists.
#   sudo bash ~/.local/share/firewall/install.sh                    install and switch on, or update after a change
#   sudo bash ~/.local/share/firewall/install.sh open 8080          let other devices reach a port (or 8000-8010) until the next restart
#   sudo bash ~/.local/share/firewall/install.sh open 8080 always   for good
#   sudo bash ~/.local/share/firewall/install.sh close 8080         close it again
#   sudo bash ~/.local/share/firewall/install.sh status             is it on, and what is open
#   sudo bash ~/.local/share/firewall/install.sh remove             take it all out again
set -euo pipefail
[ "$(id -u)" = 0 ] || { echo "Run it with sudo."; exit 1; }
src="$(dirname "$(readlink -f "$0")")/src"
lib=/usr/local/lib/firewall unit=/etc/systemd/system/laptop-firewall.service table="inet laptop_firewall"
opened=$lib/opened.nft
on() { nft list table $table > /dev/null 2>&1; }
port() {
    [[ ${1:-} =~ ^([0-9]{1,5})(-([0-9]{1,5}))?$ ]] || { echo "Which port? For example: open 8080"; exit 2; }
    local from=$((10#${BASH_REMATCH[1]})); local to=$((10#${BASH_REMATCH[3]:-$from}))
    [ "$from" -ge 1 ] && [ "$to" -le 65535 ] && [ "$from" -le "$to" ] || { echo "Ports go from 1 to 65535."; exit 2; }
    p=$from; [ "$from" = "$to" ] || p=$from-$to
}
status() {
    on || { echo "The firewall is off."; return 1; }
    local now; now=$(nft list set $table opened | tr '\n\t' '  ' | sed -n 's/.*elements = { *\([^}]*[^ }]\) *}.*/\1/p')
    echo "The firewall is on. Other devices can reach KDE Connect, LocalSend and Spotify${now:+, and port $now}."
}
case "${1:-install}" in
install)
    for c in nft systemctl; do command -v $c > /dev/null || { echo "Install $c first."; exit 1; }; done
    nft -c -f "$src/firewall.nft"                   # check the rules, load nothing
    install -d -m 755 "$lib"
    install -m 644 "$src/firewall.nft" "$lib/firewall.nft"
    install -m 644 "$src/laptop-firewall.service" "$unit"
    [ -e "$opened" ] || install -m 644 /dev/null "$opened"
    systemctl daemon-reload
    if ! on; then                                   # let the kernel get to know the connections that are open now, so none of them stalls
        nft "add table $table; add chain $table input { type filter hook input priority 10; policy accept; }; add rule $table input ct state established accept"
        sleep "${SETTLE:-6}"
    fi
    systemctl enable --quiet laptop-firewall.service
    systemctl reload-or-restart laptop-firewall.service      # swaps the rules in one step
    status ;;
open)
    port "${2:-}"; on || { echo "The firewall is off, so everything is open."; exit 1; }
    nft add element $table opened "{ $p }"
    if [ "${3:-}" = always ]; then grep -qxF "add element $table opened { $p }" "$opened" || echo "add element $table opened { $p }" >> "$opened"; fi
    status ;;
close)
    port "${2:-}"
    ! on || nft delete element $table opened "{ $p }" 2> /dev/null || echo "$p was not open."
    if [ -e "$opened" ]; then grep -vxF "add element $table opened { $p }" "$opened" > "$opened.new" || true; mv "$opened.new" "$opened"; fi
    status ;;
status) status ;;
remove)
    systemctl disable --quiet --now laptop-firewall.service 2> /dev/null || true
    ! on || nft delete table $table
    rm -rf "$lib" "$unit"; systemctl daemon-reload
    echo "Removed. Other devices can reach everything again." ;;
*) sed -n '2,8s/^# \{0,1\}//p' "$0"; exit 2 ;;
esac
