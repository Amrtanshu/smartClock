#!/usr/bin/env python3
"""Create or verify the Vocal Companion V1 backlog using Chloe's OAuth grant."""

import argparse
import fcntl
import json
import os
import stat
import sys
from contextlib import nullcontext
from pathlib import Path
from urllib.parse import quote

from google.auth.exceptions import GoogleAuthError
from google.auth.transport.requests import AuthorizedSession
from google.oauth2.credentials import Credentials
from requests import RequestException

NAME = "Vocal Companion — V1"
BASE = "https://tasks.googleapis.com/tasks/v1"
SCOPE = "https://www.googleapis.com/auth/tasks"
TOKEN_ENDPOINT = "https://oauth2.googleapis.com/token"

BACKLOG = """A — Audio Interface|Connect microphone and earphone devices and manage audio timing and latency.
A01 — Audio device manager|Discover and select input/output devices.
A02 — Audio capture|Capture live microphone samples.
A03 — Audio playback|Deliver generated audio to earphones.
A04 — Audio buffer manager|Manage continuous audio buffers.
A05 — Audio clock|Maintain accurate audio timestamps.
A06 — Latency monitor|Measure latency, overruns and underruns.
B — Audio Preprocessing|Condition incoming microphone audio and prepare it for analysis.
B01 — DC removal|Remove unwanted signal offsets.
B02 — Audio filtering|Suppress unwanted frequencies.
B03 — Noise suppression|Reduce background noise.
B04 — Gain management|Handle variations in microphone levels while preserving vocal energy information.
B05 — Frame generator|Divide continuous audio into analysis windows.
C — Vocal Perception|Extract pitch, timing and energy cues from the live vocal signal.
C01 — Pitch detector|Estimate fundamental vocal frequency.
C02 — Pitch confidence|Determine the reliability of pitch observations.
C03 — Onset detector|Detect note and syllable onsets.
C04 — Energy estimator|Measure vocal intensity.
C05 — Voice activity detector|Identify singing and silence.
C06 — Note tracker|Convert continuous pitch into musical notes.
C07 — Pitch smoothing|Handle vibrato, slides and unstable notes.
C08 — Note history|Maintain timestamped recent vocal observations.
D — Musical State Estimation|Estimate the singer’s tuning, tonality, rhythm and phrasing with confidence measures.
D01 — Tuning estimator|Estimate the singer's tuning reference.
D02 — Key estimator|Determine the probable musical key.
D03 — Scale estimator|Determine major/minor tonality.
D04 — Tempo estimator|Estimate singing tempo.
D05 — Beat tracker|Track individual beat positions.
D06 — Downbeat tracker|Estimate the beginning of each bar.
D07 — Musical clock|Maintain an adaptive rhythmic reference.
D08 — Phrase detector|Identify musical phrases and pauses.
D09 — Confidence estimator|Maintain uncertainty estimates for the musical state.
E — Harmonic Intelligence|Choose original supportive harmony that complements the voice and flows naturally.
E01 — Music theory model|Represent notes, intervals, scales and chords.
E02 — Chord vocabulary|Define available chords for each musical key.
E03 — Melody compatibility|Score how well candidate chords complement vocal notes.
E04 — Chord transition model|Ensure natural and coherent chord transitions.
E05 — Chord selection|Select pleasant, supportive chords without reconstructing the original song.
E06 — Harmonic rhythm|Determine when chord changes should occur.
E07 — Voice leading|Ensure smooth transitions between chord voicings.
E08 — Variation generator|Introduce musically constrained variation.
E09 — Dissonance management|Avoid or recover from unpleasant harmonies.
F — Musical Director|Adapt the arrangement, style and energy to the singer and the current session state.
F01 — Session state machine|Manage the stages of a singing session.
F02 — Calibration manager|Determine when sufficient musical information is available.
F03 — Arrangement manager|Decide which instruments should be active.
F04 — Energy manager|Adapt accompaniment intensity to vocal energy.
F05 — Style manager|Control the musical character of accompaniment.
F06 — Transition manager|Smoothly introduce and remove instruments.
F07 — Silence handler|Maintain or gradually fade accompaniment during vocal pauses.
F08 — Recovery manager|Handle loss of tempo, pitch or key confidence.
G — Instrument Engines|Generate adaptive drum, guitar and bass parts with restrained variation.
G01 — Drum pattern generator|Generate supportive percussion patterns.
G02 — Groove and subdivision manager|Manage rhythmic subdivisions and groove.
G03 — Drum pattern variation|Introduce controlled rhythmic variety.
G04 — Drum fills|Generate restrained transitions between musical phrases.
G05 — Drum humanization|Introduce controlled velocity and timing variation.
G06 — Guitar chord voicing|Generate playable and musically appropriate guitar voicings.
G07 — Strumming pattern generator|Generate adaptive guitar strumming patterns.
G08 — Fingerpicking pattern generator|Generate gentle picking patterns.
G09 — Guitar articulation|Manage note durations and articulations.
G10 — Guitar humanization|Introduce natural strum timing and velocity variation.
G11 — Bass root note generator|Reinforce the harmonic foundation.
G12 — Bass rhythm generator|Generate bass rhythms synchronized with the musical clock.
G13 — Bass passing notes|Add musically compatible melodic movement.
G14 — Bass transition manager|Ensure smooth transitions between chords.
H — Musical Event Scheduling|Translate musical timing into sample-accurate instrument events.
H01 — Beat-to-time conversion|Translate musical positions into physical timestamps.
H02 — Event scheduler|Schedule upcoming instrumental events.
H03 — Event queue|Transfer events safely between processing and rendering components.
H04 — Note lifecycle manager|Manage note-on and note-off events.
H05 — Tempo synchronization|Adjust upcoming events when tempo changes.
H06 — Sample-accurate execution|Execute events at the appropriate audio sample.
I — Audio Synthesis and Mixing|Render instrument audio and balance and protect the final accompaniment mix.
I01 — Instrument synthesizer|Render instrumental audio.
I02 — Instrument sound library|Select suitable instrument sounds and soundfonts.
I03 — Audio mixer|Combine individual instruments.
I04 — Volume and panning|Balance individual instruments.
I05 — Audio effects|Implement appropriate reverb and other effects.
I06 — Output limiter|Prevent clipping and excessive output levels.
I07 — Master output|Deliver the final mixed accompaniment.
J — Application, Testing and Deployment|Build, test and package the local C++20 application for Ubuntu 24.04.
J01 — Configuration manager|Manage engine parameters and user settings.
J02 — Logging framework|Record system behaviour and diagnostic information.
J03 — Diagnostic interface|Display internal musical state and confidence.
J04 — Audio recorder|Record microphone input and generated accompaniment.
J05 — Offline playback|Replay recorded vocal inputs for repeatable testing.
J06 — Performance profiler|Measure latency, CPU usage and real-time performance.
J07 — Unit testing|Validate individual algorithms and components.
J08 — Integration testing|Validate the complete accompaniment pipeline.
J09 — Build system|Manage compilation and dependencies.
J10 — Application interface|Start, stop and configure singing sessions.
J11 — Deployment packaging|Package and distribute the application."""


class BacklogError(Exception):
    pass


def groups():
    result = []
    for line in BACKLOG.splitlines():
        title, notes = line.split("|", 1)
        code = title.split(" — ", 1)[0]
        if len(code) == 1:
            result.append(((title, notes), []))
        else:
            if not result or not code.startswith(result[-1][0][0][0]):
                raise BacklogError(f"Invalid parent for {code}.")
            result[-1][1].append((title, notes))
    titles = [title for parent, children in result for title, _ in [parent, *children]]
    codes = [title.split(" — ", 1)[0] for title in titles]
    if len(result) != 10 or len(titles) != 93 or len(set(codes)) != 93:
        raise BacklogError("Manifest must have 10 parents and 83 uniquely coded subtasks.")
    return result


def authorize(config):
    path = config / "token.json"
    info = path.lstat()
    if not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or info.st_mode & 0o077:
        raise BacklogError("Chloe's token must be an owner-only regular file.")
    with path.open(encoding="utf-8") as stream:
        token = json.load(stream)
    if SCOPE not in token.get("scopes", ()):
        raise BacklogError("Tasks write scope missing. Reauthorize Chloe using the shared workflow in README.md.")
    if token.get("token_uri") != TOKEN_ENDPOINT:
        raise BacklogError("Chloe's token does not use the expected Google token endpoint.")
    creds = Credentials.from_authorized_user_info(token)
    return AuthorizedSession(creds, max_refresh_attempts=0, refresh_timeout=15)


class TasksApi:
    def __init__(self, session):
        self.session = session

    def request(self, method, endpoint, params=None, body=None):
        response = self.session.request(
            method, BASE + endpoint, params=params, json=body,
            timeout=20, allow_redirects=False,
        )
        if response.status_code not in (200, 201):
            raise BacklogError(f"Google Tasks {method} returned HTTP {response.status_code}.")
        data = response.json()
        if not isinstance(data, dict):
            raise BacklogError("Google Tasks returned an invalid response.")
        return data

    def items(self, endpoint, params):
        seen = set()
        while True:
            page = self.request("GET", endpoint, params)
            items = page.get("items", [])
            if not isinstance(items, list) or any(not item.get("id") for item in items):
                raise BacklogError("Google Tasks returned invalid items.")
            yield from items
            token = page.get("nextPageToken")
            if not token:
                return
            if token in seen:
                raise BacklogError("Google Tasks repeated a page token.")
            seen.add(token)
            params = {**params, "pageToken": token}

    def lists(self):
        return self.items("/users/@me/lists", {"maxResults": 1000})

    def create_list(self):
        return self.request("POST", "/users/@me/lists", body={"title": NAME})

    @staticmethod
    def endpoint(list_id):
        return f"/lists/{quote(list_id, safe='')}/tasks"

    def tasks(self, list_id):
        return self.items(self.endpoint(list_id), {
            "maxResults": 100, "showCompleted": "true", "showHidden": "true",
            "showDeleted": "false", "showAssigned": "false",
        })

    def insert(self, list_id, title, notes, parent=None, previous=None):
        params = {}
        if parent:
            params["parent"] = parent
        if previous:
            params["previous"] = previous
        created = self.request("POST", self.endpoint(list_id), params, {"title": title, "notes": notes})
        if not created.get("id") or created.get("parent") != parent:
            raise BacklogError(f"Google did not confirm the expected parent and ID for {title}.")
        return created


def index_tasks(tasks, manifest):
    expected = {title.split(" — ", 1)[0]: (title, notes)
                for parent, children in manifest for title, notes in [parent, *children]}
    existing = {}
    for task in tasks:
        title = task.get("title", "")
        code, sep, _ = title.partition(" — ")
        if not sep or code not in expected:
            continue
        if code in existing:
            raise BacklogError(f"Duplicate project code {code}. No automatic cleanup performed.")
        if (title, task.get("notes")) != expected[code]:
            raise BacklogError(f"Title or notes differ for existing task {code}. No overwrite attempted.")
        existing[code] = task
    return existing


def validate(existing, manifest, complete=False):
    def check(siblings, parent_id):
        previous_position = None
        for title, _ in siblings:
            code = title.split(" — ", 1)[0]
            task = existing.get(code)
            if task is None:
                if complete:
                    raise BacklogError(f"Verification did not find {code}.")
                continue
            if task.get("parent") != parent_id:
                raise BacklogError(f"{code} has the wrong parent.")
            position = task.get("position")
            if not position or previous_position is not None and position <= previous_position:
                raise BacklogError(f"Unexpected sibling ordering at {code}.")
            if complete and (task.get("due") or task.get("status") != "needsAction"):
                raise BacklogError(f"{code} has a due date or is not open.")
            previous_position = position

    check([parent for parent, _ in manifest], None)
    for (title, _), children in manifest:
        parent = existing.get(title.split(" — ", 1)[0])
        if parent:
            check(children, parent["id"])
        elif any(child.split(" — ", 1)[0] in existing for child, _ in children):
            raise BacklogError(f"Subtasks of {title} exist without their expected parent.")


def execute(api, manifest, dry_run):
    matches = [entry for entry in api.lists() if entry.get("title") == NAME]
    if len(matches) > 1:
        raise BacklogError(f"Multiple lists named {NAME}. Select the intended list before retrying.")
    list_id = matches[0]["id"] if matches else None
    existing = index_tasks(api.tasks(list_id), manifest) if list_id else {}
    validate(existing, manifest)
    parent_codes = {title.split(" — ", 1)[0] for (title, _), _ in manifest}
    parents_present = len(parent_codes.intersection(existing))
    subs_present = len(existing) - parents_present
    print(f"{NAME}: {'reuse' if list_id else 'create'} list; "
          f"{10 - parents_present} parents and {83 - subs_present} subtasks to create; "
          f"{len(existing)} already present.", flush=True)
    if dry_run:
        for parent, children in manifest:
            for title, _ in [parent, *children]:
                action = "skip" if title.split(" — ", 1)[0] in existing else "create"
                indent = "" if title == parent[0] else "  "
                print(f"{indent}{action:6} {title}")
        print("Dry run totals: 10 parents, 83 subtasks, 93 entries.")
        return

    if not list_id:
        list_id = api.create_list().get("id")
        if not list_id:
            raise BacklogError("Google did not confirm the new list ID. Rerun dry-run to check.")
    print(f"List ID: {list_id}", flush=True)

    previous_parent = None
    created_parents = created_subtasks = 0

    def get_or_insert(entry, parent=None, previous=None):
        title, notes = entry
        item = existing.get(title.split(" — ", 1)[0])
        if item:
            return item, False
        return api.insert(list_id, title, notes, parent, previous), True

    for parent, children in manifest:
        item, created = get_or_insert(parent, previous=previous_parent)
        previous_parent = item["id"]
        created_parents += int(created)
        previous_child = None
        for child in children:
            item, created = get_or_insert(child, parent=previous_parent, previous=previous_child)
            previous_child = item["id"]
            created_subtasks += int(created)
        print(f"Processed {parent[0]}", flush=True)

    verified = index_tasks(api.tasks(list_id), manifest)
    validate(verified, manifest, complete=True)
    print(f"Created {created_parents} parents and {created_subtasks} subtasks; "
          f"skipped {len(existing)} existing entries.")
    print("Verified 10 parents and 83 native subtasks in order, with matching notes and no due dates.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dry-run", action="store_true", help="Preview using read-only Tasks API calls.")
    args = parser.parse_args()
    os.umask(0o077)
    config = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config") / "chloe"
    try:
        with authorize(config) as session:
            lock_path = config / "vocal-companion-backlog.lock"
            with (nullcontext() if args.dry_run else lock_path.open("a")) as lock:
                if lock is not None:
                    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                execute(TasksApi(session), groups(), args.dry_run)
    except BacklogError as error:
        print(f"Stopped: {error}", file=sys.stderr)
        return 1
    except (GoogleAuthError, RequestException, OSError, ValueError) as error:
        print(f"Stopped ({type(error).__name__}). Check Chloe authorization and rerun --dry-run "
              "to reconcile any inserts that Google may already have accepted.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
