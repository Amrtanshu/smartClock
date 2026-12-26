#!/bin/sh
# Install the unit only. The operator handles display handoff and enablement.
set -eu
umask 077
checkout="$HOME/dev/smartClock-cpp"
test -x "$checkout/build/chloe"
test -r "$checkout/deploy/chloe.service"
unit_dir="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
mkdir -p "$unit_dir"
install -m 644 "$checkout/deploy/chloe.service" "$unit_dir/chloe.service"
systemctl --user daemon-reload
