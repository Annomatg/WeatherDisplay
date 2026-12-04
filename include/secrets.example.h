#pragma once

#define WIFI_SSID "YOUR_SSID"
#define WIFI_PASSWORD "YOUR_PASSWORD"
#define WEATHER_LATITUDE "YOUR_LATITUDE_FLOAT"
#define WEATHER_LONGITUDE "YOUR_LONGITUDE_FLOAT"

// WebUntis via Apps Script (tools/untis_fetch/apps_script/Code.gs).
// Host, school, user and secret per child live in the script properties.
#define UNTIS_SCRIPT_URL "https://script.google.com/macros/s/YOUR_DEPLOYMENT_ID/exec"
#define UNTIS_TOKEN "YOUR_RANDOM_TOKEN"

// Optional: without this line Madita is not shown
#define UNTIS_MADITA 1

// Optional: Tankerkoenig E5-Preis (Key: https://creativecommons.tankerkoenig.de)
// Tankstellen-ID einmalig ermitteln: FUEL_LIVE=1 pytest tools/tests/test_fuel.py -s
#define TANKERKOENIG_API_KEY "00000000-0000-0000-0000-000000000000"
#define FUEL_STATION_ID "a16d5bfa-0800-c8e6-b21e-268dcd70178c"
