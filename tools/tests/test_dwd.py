"""First look at the DWD alert feature (pure Python, no C++ build).

The helpers mirror src/dwd_format.cpp and dwd::parseWorst in src/dwd_parse.cpp.
Keep them in sync when the firmware logic changes.

Offline:  pytest tools/tests/test_dwd.py -s
Live:     DWD_LIVE=1 pytest tools/tests/test_dwd.py -s
          (optional DWD_LAT / DWD_LON, default Muelheim an der Ruhr)
"""
import datetime
import json
import os
import urllib.request

import pytest

MIN_LEVEL = 2  # dwd::MIN_LEVEL
CONTENT_WIDTH = 47  # pixels right of the badge
CHAR_ADVANCE = 6
LEVELS = {"minor": 1, "moderate": 2, "severe": 3, "extreme": 4}
WEEKDAYS = ["Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"]
REQUIRED_FIELDS = ("severity", "event_code", "event_de", "onset", "expires")


def level_of(severity):
    return LEVELS.get(severity or "", 0)


def icon_of(code):
    if 31 <= code <= 49 or 90 <= code <= 96:
        return "thunder"
    if 11 <= code <= 13 or 51 <= code <= 58:
        return "wind"
    if code == 59:
        return "fog"
    if 61 <= code <= 66 or code in (88, 89):
        return "rain"
    if code in (22, 24) or 70 <= code <= 87:
        return "snow"
    if 246 <= code <= 248:
        return "heat"
    return "generic"


def valid(t):
    return bool(t) and len(t) >= 16


def is_expired(expires, now):
    return valid(expires) and valid(now) and expires[:16] <= now[:16]


def has_started(onset, now):
    if not valid(onset) or not valid(now):
        return True
    return onset[:16] <= now[:16]


def format_point(prefix, t, now):
    if t[:10] == now[:10]:
        return f"{prefix} {t[11:16]}"
    weekday = WEEKDAYS[datetime.date.fromisoformat(t[:10]).weekday()]
    return f"{prefix} {weekday} {t[11:16]}"


def format_window(onset, expires, now):
    if not valid(now):
        return ""
    if not has_started(onset, now):
        return format_point("ab", onset, now)
    if valid(expires):
        return format_point("bis", expires, now)
    return ""


def parse_worst(doc, now):
    best_rank, result = -1, None
    for entry in doc.get("alerts", []):
        level = level_of(entry.get("severity"))
        if level < MIN_LEVEL:
            continue
        onset, expires = entry.get("onset") or "", entry.get("expires") or ""
        if is_expired(expires, now):
            continue
        rank = level * 2 + (1 if has_started(onset, now) else 0)
        if rank <= best_rank:
            continue
        best_rank = rank
        result = {
            "level": level,
            "icon": icon_of(entry.get("event_code") or 0),
            "event": entry.get("event_de") or "DWD",
            "window": format_window(onset, expires, now),
        }
    return result


def scrolls(text):
    return len(text) * CHAR_ADVANCE - 1 > CONTENT_WIDTH


def describe(item):
    blink = "blinks" if item["level"] >= 3 else "steady"
    scroll = "scrolls" if scrolls(item["event"]) or scrolls(item["window"]) else "static"
    return f"level {item['level']} [{item['icon']}] {item['event']} | {item['window']} ({blink}, {scroll})"


def alert(severity, code, event, onset, expires):
    return {"severity": severity, "event_code": code, "event_de": event,
            "onset": onset, "expires": expires}


NOW = "2026-11-30T12:00"  # Monday


def test_empty_response_hides_slot():
    assert parse_worst({"alerts": []}, NOW) is None
    assert parse_worst({}, NOW) is None


def test_minor_is_ignored():
    doc = {"alerts": [alert("minor", 22, "FROST", "2026-11-30T19:00:00+01:00",
                            "2026-12-01T11:00:00+01:00")]}
    assert parse_worst(doc, NOW) is None


def test_expired_alert_is_ignored():
    doc = {"alerts": [alert("severe", 52, "STURMBÖEN", "2026-11-30T06:00:00+01:00",
                            "2026-11-30T11:59:00+01:00")]}
    assert parse_worst(doc, NOW) is None


def test_highest_level_wins():
    doc = {"alerts": [
        alert("moderate", 51, "WINDBÖEN", "2026-11-30T08:00:00+01:00", "2026-11-30T18:00:00+01:00"),
        alert("severe", 33, "STARKES GEWITTER", "2026-11-30T11:00:00+01:00", "2026-11-30T16:00:00+01:00"),
    ]}
    item = parse_worst(doc, NOW)
    assert item["event"] == "STARKES GEWITTER"
    assert item["icon"] == "thunder"
    assert item["window"] == "bis 16:00"


def test_active_beats_upcoming_on_same_level():
    doc = {"alerts": [
        alert("moderate", 63, "DAUERREGEN", "2026-12-01T06:00:00+01:00", "2026-12-02T06:00:00+01:00"),
        alert("moderate", 51, "WINDBÖEN", "2026-11-30T08:00:00+01:00", "2026-11-30T18:00:00+01:00"),
    ]}
    assert parse_worst(doc, NOW)["event"] == "WINDBÖEN"


def test_window_texts():
    assert format_window("2026-11-30T19:00:00+01:00", "2026-12-01T11:00:00+01:00", NOW) == "ab 19:00"
    assert format_window("2026-12-01T06:00:00+01:00", "2026-12-02T06:00:00+01:00", NOW) == "ab Di 06:00"
    assert format_window("2026-11-30T08:00:00+01:00", "2026-11-30T18:00:00+01:00", NOW) == "bis 18:00"
    assert format_window("2026-11-30T08:00:00+01:00", "2026-12-01T06:00:00+01:00", NOW) == "bis Di 06:00"
    assert format_window("", "", NOW) == ""


def test_icons():
    assert icon_of(22) == "snow"
    assert icon_of(53) == "wind"
    assert icon_of(59) == "fog"
    assert icon_of(247) == "heat"
    assert icon_of(999) == "generic"


def test_long_extreme_alert_blinks_and_scrolls():
    doc = {"alerts": [alert("extreme", 46, "EXTREM HEFTIGES GEWITTER mit ORKANBÖEN und HAGEL",
                            "2026-11-30T11:00:00+01:00", "2026-11-30T16:00:00+01:00")]}
    text = describe(parse_worst(doc, NOW))
    assert "blinks" in text and "scrolls" in text


@pytest.mark.skipif(os.environ.get("DWD_LIVE") != "1", reason="set DWD_LIVE=1 for the live check")
def test_live_bright_sky():
    lat = os.environ.get("DWD_LAT", "51.43")
    lon = os.environ.get("DWD_LON", "6.88")
    url = f"https://api.brightsky.dev/alerts?lat={lat}&lon={lon}&tz=Europe/Berlin"
    request = urllib.request.Request(url, headers={"User-Agent": "WeatherDisplay-test"})
    with urllib.request.urlopen(request, timeout=20) as response:
        doc = json.load(response)

    location = doc.get("location") or {}
    alerts = doc.get("alerts", [])
    print(f"\n{location.get('name', '?')}: {len(alerts)} alert(s)")
    for entry in alerts:
        missing = [f for f in REQUIRED_FIELDS if f not in entry]
        assert not missing, f"fields missing in real data: {missing}"
        print(f"  {entry['severity']:9} {entry['event_code']:3} {entry['event_de']} "
              f"({entry['onset'][:16]} .. {(entry['expires'] or '')[:16]})")

    now = datetime.datetime.now().strftime("%Y-%m-%dT%H:%M")
    item = parse_worst(doc, now)
    print("panel:", describe(item) if item else f"nothing at or above level {MIN_LEVEL}, slot hidden")
