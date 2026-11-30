#pragma once

#define WIFI_SSID "YOUR_SSID"
#define WIFI_PASSWORD "YOUR_PASSWORD"
#define WEATHER_LATITUDE "YOUR_LATITUDE_FLOAT"
#define WEATHER_LONGITUDE "YOUR_LONGITUDE_FLOAT"

// WebUntis (Untis Mobile App-Zugang: Schule/Benutzer/Schluessel aus dem QR-Code)
// Jedes Kind hat eigenen Host und Schulnamen, weil die Schulen verschieden sind.
#define RONJA_HOST "your-school.webuntis.com"
#define RONJA_SCHOOL "your-school"
#define RONJA_USER "vorname-nachname"
#define RONJA_SECRET "YOUR_16_CHAR_SECRET"

// Optional: ohne diese Zeilen wird Madita nicht angezeigt
#define MADITA_HOST "other-school.webuntis.com"
#define MADITA_SCHOOL "other-school"
#define MADITA_USER "vorname-nachname"
#define MADITA_SECRET "YOUR_16_CHAR_SECRET"

// Optional: Tankerkoenig E5-Preis (Key: https://creativecommons.tankerkoenig.de)
// Tankstellen-ID einmalig ermitteln: FUEL_LIVE=1 pytest tools/tests/test_fuel.py -s
#define TANKERKOENIG_API_KEY "00000000-0000-0000-0000-000000000000"
#define FUEL_STATION_ID "a16d5bfa-0800-c8e6-b21e-268dcd70178c"
