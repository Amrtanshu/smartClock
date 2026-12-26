# smartClock

Chloe is a native C++17 and Qt Quick 5.15 desk assistant for Linux. It provides a clock, Google Calendar, interactive Google Tasks, and Pomodoro, with local SQLite storage. The Raspberry Pi build runs directly on EGLFS/KMS.

With a C++17 compiler, CMake 3.16 or later, and the Qt 5.15 Quick development and QML runtime modules installed:

```sh
cmake -S . -B build
cmake --build build
./build/chloe
```

For a fullscreen window use `./build/chloe --fullscreen`. On the Raspberry Pi's direct display stack, use:

```sh
QT_QPA_PLATFORM=eglfs QT_QPA_EGLFS_INTEGRATION=eglfs_kms ./build/chloe --fullscreen
```

EGLFS needs exclusive access to the display. For a headless smoke run, set `QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software`.

## Raspberry Pi production

See the [deployment guide](deploy/README.md) for the native Release build,
private XDG runtime paths, the `chloe.service` user unit, and update and rollback
instructions. The production guide records the verified DSI and touch rotation.

## Google Calendar

The clock starts with or without Calendar. For a credential-free demo, run `./build/chloe --mock-calendar`. Run `ctest --test-dir build --output-on-failure` for the automated tests. Qt Network, Qt SQL and its SQLite driver (`libqt5sql5-sqlite` on Ubuntu/Debian) are required. Qt Test is required when building with `BUILD_TESTING=ON` (the default).

Create an owner-only directory outside the checkout and copy the template:

```sh
chloe_config="${XDG_CONFIG_HOME:-$HOME/.config}/chloe"
install -d -m 700 "$chloe_config"
install -m 600 config/default.json "$chloe_config/calendar.json"
```

Set `calendar_id` to `primary` or the existing Calendar ID shown under **Settings → Integrate calendar**. Chloe uses that calendar for Home and event alerts initially. Enable the Google Calendar API for the OAuth client project and authorize an account with read access.

Copy an existing Google Python authorized-user `token.json` into the directory with mode `600`, for example `install -m 600 /path/to/token.json "$chloe_config/token.json"`. It needs a refresh token and the `https://www.googleapis.com/auth/calendar.readonly` authorization. The Python token normally includes its desktop client ID and secret. If those fields are absent, also put the matching desktop OAuth download in the same directory as `credentials.json`, with mode `600`. Keep both files outside the checkout. The application sends Calendar GET requests only, even if an imported token also has the old Tasks grant.

If you need a fresh grant, use Google's desktop OAuth flow with PKCE and offline access on your laptop. For example, with `google-auth-oauthlib` installed and the desktop OAuth download already copied to the private directory as `credentials.json`, run:

```sh
python3 - "$chloe_config" <<'PY'
import os
import sys
from pathlib import Path
from google_auth_oauthlib.flow import InstalledAppFlow

os.umask(0o077)
folder = Path(sys.argv[1])
scopes = ["https://www.googleapis.com/auth/calendar.readonly"]
if os.environ.get("CHLOE_ENABLE_TASKS") == "1":
    scopes.append("https://www.googleapis.com/auth/tasks")
flow = InstalledAppFlow.from_client_secrets_file(
    str(folder / "credentials.json"),
    scopes,
    autogenerate_code_verifier=True,
)
creds = flow.run_local_server(host="127.0.0.1", port=0, prompt="consent")
if not creds.refresh_token:
    raise SystemExit("Google did not issue an offline refresh token.")
with (folder / "token.json").open("x") as token_file:
    token_file.write(creds.to_json())
PY
```

The helper opens a browser for your consent and creates a new file only. Rename an older token outside the checkout before replacing it. Relaunch Chloe after changing the config or token. Chloe handles token refresh but does not open an OAuth consent browser itself.

### Offline calendar cache

Chloe stores calendar events and per-day synchronization timestamps in `chloe.sqlite3`, under Qt's application data directory (typically `${XDG_DATA_HOME:-$HOME/.local/share}/Chloe/` on Linux). The cache contains event titles and times. OAuth credentials stay in the separate config directory.

The rolling sync covers the previous seven local dates, today, and the next 30 dates. Dates outside that window are fetched when browsed and retained on disk. Chloe loads cached data before starting network sync. It replaces exactly the refreshed days in one transaction after the entire Google response has arrived, including days that now have no events. The Calendar screen shows the selected day's last successful sync and marks cached data as stale until refreshed this session, after a sync failure, or when the last refresh is at least 15 minutes old. Timed events use the device time zone. All-day rows retain Google's civil date.

Chloe discovers readable calendars through Google CalendarList and fetches them sequentially. Each calendar has independent cached dates and sync timestamps. In the Calendar page, choose **All Calendars** or a single calendar. Tap the date to open the date picker. Under **Calendars**, choose which calendars contribute to Home and which can show event alerts. New calendars start with both preferences off.

Eligible timed events can display a 60-second alert and play one short four-beep pattern. The SQLite notification ledger distinguishes calendars and recurring event instances, including after restart. User alarms take precedence, and an interrupted calendar alert can reappear within the original one-minute window. A migrated cache remains browseable offline. Entries from the old schema become eligible for alerts after a refresh provides attendee information.

For local review with simulated buzzer output and demo calendar data, use separate configuration and data directories.

```sh
review_state="$HOME/.local/state/chloe-v2-review"
XDG_CONFIG_HOME="$review_state/config" XDG_DATA_HOME="$review_state/data" ./build/chloe --mock-calendar
```

## Pomodoro

Open **Menu → Pomodoro**. The timer keeps running when another page is open. A completed focus session increments the count and starts a break. A completed or skipped break starts a new focus session. Extend adds the configured long-break duration to the remaining break time. Reset restarts a focus session from its full duration, or clears the count in Ready mode. Settings are saved in `${XDG_CONFIG_HOME:-$HOME/.config}/chloe/pomodoro.json`. The defaults are 25 minutes of focus, a 5-minute break, and a 15-minute extension. The active timer and count are kept until app exit.

The settings sliders require the Qt Quick Controls 2 QML module (`qml-module-qtquick-controls2` on Ubuntu/Debian). Local runs log simulated buzzer pulses. On the Raspberry Pi, pass `--gpio-buzzer /dev/gpiochip0` after confirming that path is the BCM GPIO controller and that the Chloe user can access it. The GPIO backend requests BCM line 17 as an active-high output. If it cannot acquire the line, it falls back to simulation.

## Google Tasks

Open **Menu → Tasks**. Chloe displays cached lists and tasks immediately and refreshes all lists in the background. Completed tasks stay visible below incomplete tasks. The layout preserves Google’s sibling order and uses indentation for subtasks whose parents are visible.

Enable the Google Tasks API for the same desktop OAuth project used by Calendar. Tasks writes require `https://www.googleapis.com/auth/tasks`. For a Calendar-only token, move the old token to a private backup and repeat the consent command above with `CHLOE_ENABLE_TASKS=1` before `python3` to request both scopes on the same token. For a Tasks read-only grant, browsing and staging offline edits work, but synchronization of writes requires the full Tasks scope.

Every edit is stored in SQLite as a local projection over the last-known Google state. **Save** or **Close** commits the drafts to the delivery queue. **Undo** restores the most recent draft deletion before either action commits it. Committed work is retried on a later Save or on startup. Google Tasks is never modified by the automated tests. Use a separate XDG config and data directory if switching Google accounts.

For conflicts, **Use Google** discards the local changes to that task. **Keep mine** makes the latest local intent a new draft against Google’s current version. Changes to a task that was deleted remotely can be discarded, since Chloe does not recreate tasks. A version check is made immediately before each write and an `If-Match` header is sent when an ETag is available. If a server does not enforce that header, a change between the version check and the write can still race.

## Alarms

Open **Menu → Alarms** to add and manage alarms in 12-hour time. Select
weekdays to repeat, or leave every weekday off for the next occurrence of
that time. Use the alarm row to edit its time and days.
The switch enables or disables the alarm. Save a newly edited alarm to apply
its settings.

Alarms and their occurrence ledger use SQLite schema version 3 in the same
database as Calendar and Tasks. Scheduling follows the device local time zone.
A nonexistent DST time is skipped, and a repeated DST time fires at its
first occurrence. A regular alarm can be recovered up to five minutes late.
Simultaneous alarms are offered oldest first, then by alarm ID. Queued alarms
expire after their recovery window. One-time alarms disable when queued.
Dismissal and timeouts leave recurring schedules enabled.

Ringing and in-process snoozes use monotonic elapsed time. Snoozing creates a
persisted occurrence due after five minutes. A restart uses UTC timestamps
to recover a recent scheduled or snoozed occurrence, or the remaining portion
of an interrupted five-minute ring. Chloe cannot correct an inaccurate system
clock after an offline cold boot. Set the device clock or let it synchronize
before relying on alarms. Long clock corrections during downtime can affect
missed-alarm recovery.

For a local, credential-free review with the simulated buzzer:

```sh
dev_state="${XDG_STATE_HOME:-$HOME/.local/state}/chloe-alarm-dev"
mkdir -p "$dev_state/config" "$dev_state/data"
XDG_CONFIG_HOME="$dev_state/config" XDG_DATA_HOME="$dev_state/data" \
    ./build/chloe --mock-calendar
```

The hour, minute, AM/PM and recurrence selectors work with touch.

## Release baseline

The `v1.0-cpp` tag identifies the exact first production C++ build. It also preserves the legacy source in Git history. The separate Python installation on Chloe remains available as a deployment fallback.

### Calendar wake-up

Open **Alarms → Calendar wake-up**, pick the calendar containing your sleep events,
and enable the feature. The default title is **Sleep**, matched case-insensitively.
Chloe uses the timed event's end, including for overnight and recurring events.
The next wake-up appears separately from manual alarms. A manual alarm in the
same minute takes precedence. Wake-ups use the local calendar cache and the
regular alarm snooze, dismissal and timeout behavior. Cached events from before
attendee information was stored need a successful refresh to become eligible.
