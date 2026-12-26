# Raspberry Pi production deployment

The production checkout is `~/dev/smartClock-cpp`. Use
`production/chloe_v1_cpp` for future Chloe 1.0 deployments. The `v1.0-cpp` tag
identifies the original verified production build. The separate Python fallback
remains in `~/dev/smartClock`. Run these commands over SSH as the account that
owns Chloe.

## Build

On Debian 12 ARM64, install only missing packages. Qt 5.15.8 and CMake 3.25
are supported.

```sh
sudo apt-get install --no-install-recommends g++ cmake qtbase5-dev qtdeclarative5-dev \
    qml-module-qtquick2 qml-module-qtquick-window2 qml-module-qtquick-controls2 \
    qml-module-qtquick-templates2 libqt5sql5-sqlite
cd ~/dev/smartClock-cpp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
git rev-parse HEAD
```

## Runtime state and install

Use the normal XDG directories of the user service manager. On Chloe these
are `~/.config/chloe` for `calendar.json`, `credentials.json`, `token.json`,
and optional `pomodoro.json`, and `~/.local/share/Chloe/chloe.sqlite3` for the
database. Keep each directory private (mode 700) and each data or token file
owner-only (mode 600). Provision the Calendar ID and the shared OAuth token
using the main README. Keep these files out of Git. If migrating from the
preview, stop it before copying JSON settings and use SQLite's backup API or
a closed, consistent database copy. The outbox is part of the database.

The unit starts from the user manager's `default.target`, with no network
ordering or dependency. Linger must be enabled for boot without a login
(`loginctl show-user "$USER" -p Linger`). Check membership in the `video`,
`render`, `input`, and `gpio` groups and confirm GPIO chip 0 is the BCM
controller. Run the cutover once:

```sh
cd ~/dev/smartClock-cpp
./deploy/install-user-service.sh
if systemctl --user is-active --quiet chloe-cpp-preview.service; then
    systemctl --user stop chloe-cpp-preview.service
fi
# The preview was transient. Mask its name to prevent accidental relaunch.
systemctl --user mask chloe-cpp-preview.service
systemctl --user disable --now smartclock.service
systemctl --user enable --now chloe.service
systemctl --user status chloe.service --no-pager
```

If a preview was installed as an ordinary enabled unit, disable it before
masking it. The permanent service conflicts with both old services, starts
fullscreen on EGLFS/KMS, hides the cursor, and opens BCM GPIO 17 through
`/dev/gpiochip0`. SIGTERM exits through Qt so hardware and database cleanup
can run. A failed process is retried after five seconds, with a start-rate limit.

## Verified display setup already on Chloe

Do not rewrite the boot files during an ordinary deployment. Chloe's
`/boot/firmware/cmdline.txt` has the single-line argument
`video=DSI-1:800x480@60,rotate=180`. In `/boot/firmware/config.txt`, the
relevant settings are:

```ini
display_auto_detect=0
dtoverlay=vc4-kms-v3d
dtoverlay=vc4-kms-dsi-7inch,invx,invy
```

On the original panel and this firmware, those two overlay parameters
remove the default FT5x06 inversions, rotating touch relative to its
original mapping. Do not add another libinput or QML inversion.

## Updates and logs

Make a protected SQLite backup before updates that change schema. Fetch and
fast-forward to the approved commit, rebuild and test as above, then run:

```sh
./deploy/install-user-service.sh
systemctl --user restart chloe.service
systemctl --user show chloe.service -p ActiveState,MainPID,NRestarts
journalctl --user -b -u chloe.service --no-pager
```

If the user journal is unavailable, use
`sudo journalctl -b _SYSTEMD_USER_UNIT=chloe.service _UID="$(id -u)" --no-pager`.
Check for the VC4 renderer, DSI modeset, touchscreen registration and any
QML errors. Record `git rev-parse HEAD` from the checkout after each deployment.

## Restore Chloe 1.0

```sh
systemctl --user disable --now chloe.service
systemctl --user enable --now smartclock.service
systemctl --user status smartclock.service --no-pager
```

This preserves both application checkouts and their data. Leave the old
preview masked unless intentionally returning to the preview workflow.
