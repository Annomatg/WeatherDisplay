"""First look at the E5 fuel price slot (pure Python, no C++ build).

The helpers mirror src/fuel_format.cpp and fuel::parseStation in src/fuel_parse.cpp.
Keep them in sync when the firmware changes.

Tankerkoenig asks to avoid round polling times, so the ESP fetches once per hour at a
random minute and second picked at boot (e.g. xx:17:43). The API allows at most one request
per minute; after a failed request the ESP waits 5 minutes.

Offline:  pytest tools/tests/test_fuel.py -s
Live:     FUEL_LIVE=1 pytest tools/tests/test_fuel.py -s
          Lists the stations around FUEL_LAT / FUEL_LON (default Muelheim an der Ruhr) with
          their IDs and checks prices.php for FUEL_STATION_ID. Without TANKERKOENIG_API_KEY the
          demo key is used: real stations, but no real prices.
"""
import json
import os
import urllib.request

import pytest

DEMO_KEY = "00000000-0000-0000-0000-000000000002"
BASE_URL = "https://creativecommons.tankerkoenig.de/json"
DEFAULT_STATION = "a16d5bfa-0800-c8e6-b21e-268dcd70178c"  # Tramin Tankcenter Hafen, 0.2 km

RETRY_DELAY_S = 5 * 60
MAX_AGE_S = 90 * 60
MIN_TARGET_MINUTE = 3
MAX_TARGET_MINUTE = 56


def target_minute_of(random):
    """Mirror of fuel::targetMinuteOf."""
    minute = MIN_TARGET_MINUTE + random % (MAX_TARGET_MINUTE - MIN_TARGET_MINUTE + 1)
    return minute + 1 if minute % 5 == 0 else minute


def target_second_of(random):
    """Mirror of fuel::targetSecondOf."""
    return 5 + random % 50


def seconds_until_next(minute, second, target_minute, target_second):
    """Mirror of fuel::secondsUntilNext, always 1..3600."""
    delta = (target_minute * 60 + target_second) - (minute * 60 + second)
    return delta + 3600 if delta <= 0 else delta


def to_milli(price):
    """Mirror of fuel::toMilli. The API sends false for fuels the station does not sell."""
    if isinstance(price, bool) or not isinstance(price, (int, float)):
        return 0
    if not 0 < price <= 9.999:
        return 0
    return int(price * 1000 + 0.5)


def format_price(milli):
    """Mirror of fuel::formatPrice: (big digits, superscript tenth)."""
    if milli <= 0:
        return "-,--", ""
    return f"{milli // 1000},{(milli // 10) % 100:02d}", str(milli % 10)


def trend_of(previous, current):
    if previous <= 0 or current <= 0 or previous == current:
        return "same"
    return "up" if current > previous else "down"


def parse_station(doc, station_id):
    """Mirror of fuel::parseStation. Returns (status, price_milli)."""
    if not doc.get("ok"):
        return "error", 0
    station = doc.get("prices", {}).get(station_id, {})
    status = station.get("status", "")
    if status == "closed":
        return "closed", 0
    if status != "open":
        return "no_price", 0
    milli = to_milli(station.get("e5"))
    return ("open", milli) if milli > 0 else ("no_price", 0)


def test_target_minute_avoids_round_times():
    minutes = {target_minute_of(r) for r in range(1000)}
    assert min(minutes) >= MIN_TARGET_MINUTE and max(minutes) <= MAX_TARGET_MINUTE
    assert all(m % 5 != 0 for m in minutes)


def test_target_second_is_never_zero():
    seconds = {target_second_of(r) for r in range(1000)}
    assert min(seconds) == 5 and max(seconds) == 54


def test_seconds_until_next():
    assert seconds_until_next(10, 0, 17, 43) == 7 * 60 + 43
    assert seconds_until_next(17, 43, 17, 43) == 3600  # just fetched: next hour
    assert seconds_until_next(17, 44, 17, 43) == 3599
    assert seconds_until_next(59, 59, 3, 5) == 3 * 60 + 6


def test_price_format():
    assert format_price(to_milli(1.809)) == ("1,80", "9")
    assert format_price(to_milli(2.345)) == ("2,34", "5")
    assert format_price(to_milli(1.067)) == ("1,06", "7")
    assert format_price(0) == ("-,--", "")


def test_invalid_prices():
    assert to_milli(False) == 0
    assert to_milli(None) == 0
    assert to_milli(0) == 0
    assert to_milli(12.5) == 0


def test_trend():
    assert trend_of(0, 1809) == "same"  # first fetch after boot
    assert trend_of(1749, 1809) == "up"
    assert trend_of(1869, 1759) == "down"


def test_parse_station():
    doc = {"ok": True, "prices": {
        "a": {"status": "open", "e5": 1.809, "e10": 1.749, "diesel": 1.969},
        "b": {"status": "closed"},
        "c": {"status": "no prices"},
        "d": {"status": "open", "e5": False, "diesel": 1.9},
    }}
    assert parse_station(doc, "a") == ("open", 1809)
    assert parse_station(doc, "b") == ("closed", 0)
    assert parse_station(doc, "c") == ("no_price", 0)
    assert parse_station(doc, "d") == ("no_price", 0)
    assert parse_station(doc, "unknown") == ("no_price", 0)
    assert parse_station({"ok": False, "message": "parameter error"}, "a") == ("error", 0)


def get_json(url):
    request = urllib.request.Request(url, headers={"User-Agent": "WeatherDisplay"})
    with urllib.request.urlopen(request, timeout=20) as response:
        return json.load(response)


@pytest.mark.skipif(os.environ.get("FUEL_LIVE") != "1", reason="set FUEL_LIVE=1 for the live check")
def test_live_tankerkoenig():
    key = os.environ.get("TANKERKOENIG_API_KEY", DEMO_KEY)
    lat = os.environ.get("FUEL_LAT", "51.431178")
    lon = os.environ.get("FUEL_LON", "6.856780")
    station_id = os.environ.get("FUEL_STATION_ID", DEFAULT_STATION)
    if key == DEMO_KEY:
        print("\n(demo key: real stations, prices are not real)")

    doc = get_json(f"{BASE_URL}/list.php?lat={lat}&lng={lon}&rad=3&sort=dist&type=all&apikey={key}")
    assert doc.get("ok"), doc.get("message")
    print(f"\nstations within 3 km of {lat},{lon}:")
    for s in doc["stations"]:
        print(f"  {s['id']}  {s['dist']:>4} km  E5 {s.get('e5')!s:>6}  "
              f"{(s.get('brand') or '').strip():<12} {s['name']}, {s['street']}")

    # Tankerkoenig allows one request per minute; the second call is the one the ESP makes.
    doc = get_json(f"{BASE_URL}/prices.php?ids={station_id}&apikey={key}")
    status, milli = parse_station(doc, station_id)
    print(f"\nprices.php {station_id}: {doc.get('prices', {}).get(station_id)}")
    assert status != "error", doc.get("message")
    if status == "open":
        main, tenth = format_price(milli)
        print(f"panel: E5 {main} (superscript {tenth})")
    else:
        print(f"panel: {status}, slot keeps the last price grey or stays hidden")
