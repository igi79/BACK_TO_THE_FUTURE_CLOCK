#include <Arduino.h>
#include <TM1637Display.h>
#include <WiFiManager.h>
#include <time.h>
#include "secrets.h" // WiFi credentials (copy secrets.example.h -> secrets.h)

// Module connection pins (Digital Pins)
#define red_CLK 13
#define red1_DIO 14
#define red2_DIO 15
#define red3_DIO 16

#define green_CLK 17
#define green1_DIO 18
#define green2_DIO 19
#define green3_DIO 21

#define orange_CLK 22
#define orange1_DIO 23
#define orange2_DIO 25
#define orange3_DIO 26

#define greenAM 32
#define greenPM 33

bool res;
//========================USEFUL VARIABLES=============================
// Red displays: local time. Green displays: UTC.
// POSIX TZ rule for Europe/Prague: CET (UTC+1) in winter, CEST (UTC+2) from the
// last Sunday of March 02:00 to the last Sunday of October 03:00. DST switches automatically.
const char *TIMEZONE = "CET-1CEST,M3.5.0,M10.5.0/3";
const char *NTP_SERVER = "pool.ntp.org";
int Display_backlight = 255;

// Orange (yellow) displays: time elapsed since this moment, in Prague wall-clock time.
// Shown as: days since last anniversary | full years | HH:MM
const int SINCE_YEAR = 1979;
const int SINCE_MONTH = 6;
const int SINCE_DAY = 15;
const int SINCE_HOUR = 1;
const int SINCE_MINUTE = 0;

//=====================================================================

TM1637Display green1(green_CLK, green1_DIO);
TM1637Display green2(green_CLK, green2_DIO);
TM1637Display green3(green_CLK, green3_DIO);

TM1637Display red1(red_CLK, red1_DIO);
TM1637Display red2(red_CLK, red2_DIO);
TM1637Display red3(red_CLK, red3_DIO);

TM1637Display orange1(orange_CLK, orange1_DIO);
TM1637Display orange2(orange_CLK, orange2_DIO);
TM1637Display orange3(orange_CLK, orange3_DIO);

// Show MM.DD on d1, YYYY on d2, HH:MM on d3
void showDateTime(TM1637Display &d1, TM1637Display &d2, TM1637Display &d3,
                  int month, int day, int year, int hour, int minute)
{
  d1.showNumberDecEx(month, 0b01000000, true, 2, 0);
  d1.showNumberDecEx(day, 0b01000000, true, 2, 2);
  d2.showNumberDecEx(year, 0b00000000, true);
  d3.showNumberDecEx(hour, 0b01000000, true, 2, 0);
  d3.showNumberDecEx(minute, 0b01000000, true, 2, 2);
}

void showDateTime(TM1637Display &d1, TM1637Display &d2, TM1637Display &d3, const struct tm &t)
{
  showDateTime(d1, d2, d3, t.tm_mon + 1, t.tm_mday, t.tm_year + 1900, t.tm_hour, t.tm_min);
}

// Days since 1970-01-01 for a calendar date (Howard Hinnant's days_from_civil)
long daysFromCivil(int y, int m, int d)
{
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const long yoe = y - era * 400;
  const long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097L + doe - 719468L;
}

// Wall-clock minutes since 1970-01-01 00:00 (no DST shifts, so 01:00 is always 01:00)
long wallMinutes(int y, int m, int d, int hour, int minute)
{
  return daysFromCivil(y, m, d) * 1440L + hour * 60L + minute;
}

// Orange displays: days since last anniversary | full years | HH:MM
void showElapsedSince(const struct tm &now)
{
  long nowMin = wallMinutes(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, now.tm_hour, now.tm_min);
  int years = now.tm_year + 1900 - SINCE_YEAR;
  if (nowMin < wallMinutes(SINCE_YEAR + years, SINCE_MONTH, SINCE_DAY, SINCE_HOUR, SINCE_MINUTE))
    years--; // this year's anniversary hasn't happened yet

  long elapsed = 0;
  if (years >= 0)
    elapsed = nowMin - wallMinutes(SINCE_YEAR + years, SINCE_MONTH, SINCE_DAY, SINCE_HOUR, SINCE_MINUTE);
  else
    years = 0; // clock not synced yet (or start date in the future)

  orange1.showNumberDec(elapsed / 1440, false);
  orange2.showNumberDec(years, false);
  orange3.showNumberDecEx(elapsed % 1440 / 60, 0b01000000, true, 2, 0);
  orange3.showNumberDecEx(elapsed % 60, 0b01000000, true, 2, 2);
}

void setup()
{
  pinMode(32, OUTPUT);
  pinMode(33, OUTPUT);
  // Serial.begin(115200);

  // Try the WiFi credentials from secrets.h first
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  // Serial.print("Connecting to ");
  // Serial.println(WIFI_SSID);
  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 15000)
  {
    delay(500);
    // Serial.print(".");
  }
  // Serial.println();
  res = (WiFi.status() == WL_CONNECTED);

  if (!res)
  {
    // Fallback: WiFiManager config portal (access point from secrets.h)
    WiFiManager manager;
    manager.setTimeout(180);
    res = manager.autoConnect(AP_SSID, AP_PASSWORD);
  }

  if (!res)
  {
    // Serial.println("failed to connect and timeout occurred");
    ESP.restart(); // reset and try again
  }

  // Start background NTP sync (re-syncs periodically) with the Prague timezone rule
  configTzTime(TIMEZONE, NTP_SERVER);
  struct tm timeinfo;
  getLocalTime(&timeinfo, 10000); // wait up to 10 s for the first sync

  red1.setBrightness(Display_backlight);
  red2.setBrightness(Display_backlight);
  red3.setBrightness(Display_backlight);

  green1.setBrightness(Display_backlight);
  green2.setBrightness(Display_backlight);
  green3.setBrightness(Display_backlight);

  orange1.setBrightness(Display_backlight);
  orange2.setBrightness(Display_backlight);
  orange3.setBrightness(Display_backlight);
}

void loop()
{
  time_t now = time(nullptr);
  struct tm local, utc;
  localtime_r(&now, &local); // Prague time, DST applied automatically
  gmtime_r(&now, &utc);

  showDateTime(red1, red2, red3, local);
  showDateTime(green1, green2, green3, utc);
  showElapsedSince(local);

  // AM/PM LEDs sit next to the green displays, so they follow UTC
  bool pm = utc.tm_hour >= 12;
  digitalWrite(greenAM, pm ? 0 : 1);
  digitalWrite(greenPM, pm ? 1 : 0);

  delay(20);
}
