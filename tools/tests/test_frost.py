"""First look at the garden frost rule (pure Python, no C++ build).

The helpers mirror src/frost_rule.cpp, frost::parseHours in src/frost_parse.cpp and
frost::formatMinimum in src/frost_render.cpp. Keep them in sync when the firmware changes.

Rule: in November and March, warn if every hourly value of the night 20:00 .. 07:00
is strictly below 0 degrees. The month of the evening decides.

Offline:  pytest tools/tests/test_frost.py -s
Live:     FROST_LIVE=1 pytest tools/tests/test_frost.py -s
          (optional FROST_LAT / FROST_LON, default Muelheim an der Ruhr)
"""
import datetime
import json
import math
import os
import urllib.request

import pytest

NIGHT_START_HOUR = 20
NIGHT_END_HOUR = 7
NIGHT_HOURS = 12
FREEZE_LIMIT = 0.0


def is_frost_month(month):
    return month in (11, 3)


def is_night_hour(hour):
    return hour >= NIGHT_START_HOUR or hour <= NIGHT_END_HOUR


def night_start(points, now_index):
    """Index of 20:00 of the night containing now (or the next night), None if missing."""
    start = next((i for i in range(now_index, len(points)) if is_night_hour(points[i][1])), None)
    if start is None:
        return None
    while start > 0 and is_night_hour(points[start - 1][1]):
        start -= 1
    return start if points[start][1] == NIGHT_START_HOUR else None


def full_frost_night(points, now_index, check_month=True):
    """Mirror of frost::isFullFrostNight. points: list of (month, hour, temp). Returns min or None."""
    if now_index is None or not 0 <= now_index < len(points):
        return None
    start = night_start(points, now_index)
    if start is None:
        return None
    if check_month and not is_frost_month(points[start][0]):
        return None
    temps = []
    for _month, hour, temp in points[start:]:
        if not is_night_hour(hour):
            break
        temps.append(temp)
    if len(temps) < NIGHT_HOURS:
        return None
    return min(temps) if max(temps) < FREEZE_LIMIT else None


def parse_hours(doc, now_hour):
    """Mirror of frost::parseHours. Returns (points, now_index), empty points on gaps."""
    hourly = doc.get("hourly", {})
    points, now_index = [], None
    for t, temp in zip(hourly.get("time", []), hourly.get("temperature_2m", [])):
        if len(t) < 13 or temp is None:
            return [], None
        if now_index is None and t[:13] == now_hour[:13]:
            now_index = len(points)
        points.append((int(t[5:7]), int(t[11:13]), float(temp)))
    return points, now_index


def round_half_away(value):
    """Like lroundf in C."""
    return int(math.copysign(math.floor(abs(value) + 0.5), value))


def format_minimum(min_temp):
    """Mirror of frost::formatMinimum (the panel uses the CP437 degree sign)."""
    rounded = round_half_away(min_temp)
    return "bis -0°C" if rounded >= 0 else f"bis {rounded}°C"


def night(month, temps, day_hours=0):
    """Builds points: `day_hours` daytime hours before 20:00, then one night from 20:00."""
    points = [(month, NIGHT_START_HOUR - day_hours + i, 5.0) for i in range(day_hours)]
    points += [(month, (NIGHT_START_HOUR + i) % 24, t) for i, t in enumerate(temps)]
    return points


COLD = [-1, -2, -3, -4, -4, -5, -5, -4, -3, -2, -1, -0.5]


def test_full_frost_night_in_november():
    assert full_frost_night(night(11, COLD), 0) == -5


def test_march_counts_too():
    assert full_frost_night(night(3, COLD), 0) == -5


def test_other_months_never_warn():
    for month in (12, 1, 2, 4, 10):
        assert full_frost_night(night(month, COLD), 0) is None


def test_one_hour_at_zero_breaks_the_rule():
    temps = list(COLD)
    temps[11] = 0.0  # 07:00 exactly 0 is not "below"
    assert full_frost_night(night(11, temps), 0) is None


def test_incomplete_night_gives_no_warning():
    assert full_frost_night(night(11, COLD[:10]), 0) is None


def test_daytime_looks_at_the_coming_night():
    points = night(11, COLD, day_hours=6)  # now = 14:00
    assert full_frost_night(points, 0) == -5


def test_middle_of_night_looks_back_to_20_00():
    assert full_frost_night(night(11, COLD), 7) == -5  # now = 03:00


def test_night_must_start_at_20_00():
    points = night(11, COLD)[4:]  # data starts at 00:00
    assert full_frost_night(points, 0) is None


def test_parse_hours_and_gaps():
    doc = {"hourly": {"time": ["2026-11-30T19:00", "2026-11-30T20:00"],
                      "temperature_2m": [1.0, -1.0]}}
    points, now_index = parse_hours(doc, "2026-11-30T20")
    assert points == [(11, 19, 1.0), (11, 20, -1.0)] and now_index == 1
    doc["hourly"]["temperature_2m"][1] = None
    assert parse_hours(doc, "2026-11-30T20") == ([], None)


def test_panel_text():
    assert format_minimum(-4.4) == "bis -4°C"
    assert format_minimum(-0.3) == "bis -0°C"
    assert format_minimum(-11.6) == "bis -12°C"


@pytest.mark.skipif(os.environ.get("FROST_LIVE") != "1", reason="set FROST_LIVE=1 for the live check")
def test_live_open_meteo():
    lat = os.environ.get("FROST_LAT", "51.43")
    lon = os.environ.get("FROST_LON", "6.88")
    url = (f"https://api.open-meteo.com/v1/forecast?latitude={lat}&longitude={lon}"
           "&hourly=temperature_2m&past_days=1&forecast_days=2&timezone=Europe%2FBerlin")
    with urllib.request.urlopen(url, timeout=20) as response:
        doc = json.load(response)

    now_hour = datetime.datetime.now().strftime("%Y-%m-%dT%H")
    points, now_index = parse_hours(doc, now_hour)
    assert points and now_index is not None, "current hour not found in the data"

    start = night_start(points, now_index)
    assert start is not None, "night not found in the data"
    times = doc["hourly"]["time"]
    temps = [p[2] for p in points[start:start + NIGHT_HOURS]]
    print(f"\nnight {times[start]} .. {times[start + len(temps) - 1]}: {temps}")

    result = full_frost_night(points, now_index)
    print("panel:", format_minimum(result) if result is not None else "no warning, slot hidden")
    ignoring_month = full_frost_night(points, now_index, check_month=False)
    if result is None and ignoring_month is not None:
        print("(would warn in November or March:", format_minimum(ignoring_month) + ")")
