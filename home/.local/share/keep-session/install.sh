#!/bin/bash
# When memory runs out, the kernel kills the program with the highest score. Services of a desktop session get 200 extra
# points, so the message bus (3 MB) goes before a 5 GB render, and takes the bar, notifications and the idle lock with it.
# This turns that round for the few small programs everything else depends on. Nothing is restarted or stopped by it.
#   sudo bash ~/.local/share/keep-session/install.sh           protect them, now and after every login
#   sudo bash ~/.local/share/keep-session/install.sh remove    back to how it was
set -euo pipefail
[ "$(id -u)" = 0 ] || { echo "Run it with sudo."; exit 1; }
user="${SUDO_USER:?Run it with sudo from your own account.}"; uid=$(id -u "$user")
name=50-keep-session.conf
sound="pipewire pipewire-pulse wireplumber"
files=("/etc/systemd/system/user@.service.d/$name" "/etc/systemd/user.conf.d/$name" "/etc/systemd/user/dbus-broker.service.d/$name")
for s in $sound; do files+=("/etc/systemd/user/$s.service.d/$name"); done

mine() { runuser -u "$user" -- env XDG_RUNTIME_DIR="/run/user/$uid" systemctl --user "$@"; }
pids() { cat "/sys/fs/cgroup$(mine show -P ControlGroup "$1.service")/cgroup.procs" 2>/dev/null || true; }
manager() { systemctl show -P MainPID "user@$uid.service"; }
set_now() { for p in $2; do printf '  %-16s %5s -> %s\n' "$(< "/proc/$p/comm")" "$(< "/proc/$p/oom_score_adj")" "$1"; echo "$1" > "/proc/$p/oom_score_adj"; done; }
reload() { systemctl daemon-reload; mine daemon-reload; }

if [ "${1:-}" = remove ]; then
    rm -f "${files[@]}"
    for f in "${files[@]}"; do rmdir --ignore-fail-on-non-empty "$(dirname "$f")" 2>/dev/null || true; done
    reload
    set_now 100 "$(manager)"; for s in dbus-broker $sound; do set_now 200 "$(pids "$s")"; done
    echo "Removed."; exit 0
fi

put() { install -d -m 755 "$(dirname "$1")"; printf '# Written by ~/.local/share/keep-session/install.sh\n%s\n' "$2" > "$1"; }
put "${files[1]}" $'[Manager]\n# Every other service keeps the 200 it has today; without this line they would all become protected too.\nDefaultOOMScoreAdjust=200'
put "${files[0]}" $'[Service]\nOOMScoreAdjust=-900'
put "${files[2]}" $'[Service]\nOOMScoreAdjust=-900'
for s in $sound; do put "/etc/systemd/user/$s.service.d/$name" $'[Service]\nOOMScoreAdjust=-500'; done
reload
echo "Chance of being killed when memory runs out (-1000 never, 1000 first), now:"
set_now -900 "$(manager)"; set_now -900 "$(pids dbus-broker)"; for s in $sound; do set_now -500 "$(pids "$s")"; done
[ "$(mine show -P DefaultOOMScoreAdjust)" = 200 ] && echo "Other services: 200, as before." || echo "Careful: the default for other services is not 200. Undo with: sudo bash $0 remove"
echo "Done. It also applies after every login."
