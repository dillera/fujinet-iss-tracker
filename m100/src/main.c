/**
 * ISS tracker for the Tandy Model 100 / 102 with FujiNet
 *
 * A FujiNet kernel app (github.com/dillera/FujiM100): the launcher streams it
 * in and runs it, and Q or ESC goes back to the launcher. The 240x64 LCD shows
 * a 200x64 world map (the C64 port's, scaled: mkmap.py) with the station as a
 * blinking cross and a dotted trail of where it has been, and on the right
 * its latitude, longitude and the time (UTC) of the fix.
 *
 * @license gpl v. 3, see LICENSE for details
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <fujinet-network.h>

#include "map.h"
#include "font.h"

#define URL "N:https://api.wheretheiss.at/v1/satellites/25544"
#define REFRESH_HALF_SECONDS 30          // a fix every 15 seconds
#define PANEL_X 200                      // the panel: x 200-239, 8 rows of 8 characters

// lcd.asm
extern uint8_t lcd_chip, lcd_addr, lcd_len;
extern uint8_t *lcd_ptr;
void lcd_write(void);
void m100_delay(uint8_t ms);
void m100_cls(void);
void m100_cursor(uint8_t on);

static char buf[512];             // the reply is about 330 bytes
static uint8_t line[40];
static long lat, lon;                    // hundredths of a degree
static unsigned long stamp;
static uint8_t iss_x = 255, iss_y;       // 255: no fix yet

// Write n bytes to the LCD at pixel column x (within one controller), page p
static void lcd_put(uint8_t x, uint8_t p, uint8_t *data, uint8_t n)
{
  lcd_chip = x / 50 + (p >= 4 ? 5 : 0);
  lcd_addr = (uint8_t)((p & 3) << 6) | (uint8_t)(x % 50);
  lcd_ptr = data;
  lcd_len = n;
  lcd_write();
}

static void draw_map(void)
{
  static uint8_t p, x;

  for (p = 0; p < 8; p++)
    for (x = 0; x < MAP_W; x += 50)
      lcd_put(x, p, map + p * MAP_W + x, 50);
}

// One panel row: up to 8 characters, 4x4 glyphs in the middle of the page
static void panel(uint8_t row, const char *s)
{
  static uint8_t i, k, c;
  static const uint8_t *g;

  memset(line, 0, sizeof(line));
  for (i = 0; i < 8 && s[i]; i++)
  {
    c = (uint8_t)s[i];
    if (c >= 'a' && c <= 'z')
      c -= 32;
    if (c < 0x20 || c > 0x5F)
      c = '?';
    g = font + (unsigned)(c - 0x20) * 5;
    for (k = 0; k < 5; k++)
      line[i * 5 + k] = g[k] << 2;
  }
  lcd_put(PANEL_X, row, line, 40);
}

// The station: a 5x5 cross centred on (iss_x, iss_y), or the map under it
static const uint8_t cross[5] = { 0x11, 0x0A, 0x04, 0x0A, 0x11 };

static void draw_iss(uint8_t show)
{
  static uint8_t i, p, x, top, b;
  static int8_t shift;

  if (iss_x == 255)
    return;
  top = iss_y < 2 ? 0 : iss_y - 2;
  for (i = 0; i < 5; i++)
  {
    if (iss_x + i < 2 || iss_x + i - 2 >= MAP_W)
      continue;
    x = iss_x + i - 2;
    for (p = top >> 3; p <= (uint8_t)((top + 4) >> 3) && p < 8; p++)
    {
      b = map[p * MAP_W + x];
      if (show)
      {
        shift = (int8_t)((int)iss_y - 2 - p * 8);
        b |= shift >= 0 ? (uint8_t)(cross[i] << shift) : (uint8_t)(cross[i] >> (uint8_t)(-shift));
      }
      lcd_put(x, p, &b, 1);
    }
  }
}

// "43.7401" -> 4374 (hundredths, truncated)
static long fixed(const char *s)
{
  long v = 0;
  uint8_t neg = 0, frac = 0;

  if (*s == '-')
  {
    neg = 1;
    s++;
  }
  for (; *s; s++)
  {
    if (*s == '.')
      frac = 1;
    else if (*s >= '0' && *s <= '9')
    {
      if (frac > 2)
        break;
      v = v * 10 + (*s - '0');
      if (frac)
        frac++;
    }
    else
      break;
  }
  while (frac && frac < 3)
  {
    v *= 10;
    frac++;
  }
  if (!frac)
    v *= 100;
  return neg ? -v : v;
}

// The value after "key": skips the colon, blanks and quotes
static const char *field(const char *key)
{
  const char *p = strstr(buf, key);

  if (!p)
    return NULL;
  p += strlen(key);
  while (*p && *p != '-' && (*p < '0' || *p > '9'))
    p++;
  return *p ? p : NULL;
}

static uint8_t fetch(void)
{
  int16_t n;
  const char *a, *o, *t;

  if (network_open(URL, OPEN_MODE_HTTP_GET, OPEN_TRANS_NONE) != FN_ERR_OK)
    return 0;
  n = network_read(URL, buf, sizeof(buf) - 1);
  network_close(URL);
  if (n <= 0)
    return 0;
  buf[n] = 0;
  a = field("\"latitude\"");
  o = field("\"longitude\"");
  t = field("\"timestamp\"");
  if (!a || !o || !t)
    return 0;
  lat = fixed(a);
  lon = fixed(o);
  for (stamp = 0; *t >= '0' && *t <= '9'; t++)
    stamp = stamp * 10 + (*t - '0');
  return 1;
}

static void degrees(char *out, long v, char pos, char neg)
{
  char hemi = v < 0 ? neg : pos;

  if (v < 0)
    v = -v;
  sprintf(out, "%u.%02u%c", (unsigned)(v / 100), (unsigned)(v % 100), hemi);
}

static void show_fix(void)
{
  unsigned long day = stamp % 86400UL;
  long x = (lon + 18000L) * MAP_W / 36000L;
  long y = (9000L - lat) * 64L / 18000L;

  // leave a dot on the map where the last fix was
  if (iss_x != 255)
    map[(iss_y >> 3) * MAP_W + iss_x] |= (uint8_t)(1 << (iss_y & 7));
  iss_x = (uint8_t)(x < 0 ? 0 : x >= MAP_W ? MAP_W - 1 : x);
  iss_y = (uint8_t)(y < 0 ? 0 : y > 63 ? 63 : y);

  degrees(buf, lat, 'N', 'S');
  panel(2, buf);
  degrees(buf, lon, 'E', 'W');
  panel(4, buf);
  sprintf(buf, "%02u:%02u:%02u", (unsigned)(day / 3600), (unsigned)(day / 60 % 60), (unsigned)(day % 60));
  panel(6, buf);
}

// Waits about half a second; returns the key pressed, if any
static int half_second(void)
{
  static uint8_t i;
  int k;

  for (i = 0; i < 10; i++)
  {
    m100_delay(50);
    if ((k = getk()) != 0)
      return k;
  }
  return 0;
}

int main(void)
{
  static uint8_t t, blink;
  int k;

  m100_cursor(0);
  m100_cls();
  draw_map();
  panel(0, "ISS");
  panel(1, "LAT");
  panel(3, "LON");
  panel(5, "UTC");
  panel(7, "Q=QUIT");

  for (;;)
  {
    panel(7, "FETCH..");
    if (fetch())
    {
      draw_iss(0);
      draw_map();                    // the trail dot joins the map
      show_fix();
      panel(7, "Q=QUIT");
    }
    else
      panel(7, "NET ERR");

    for (t = 0; t < REFRESH_HALF_SECONDS; t++)
    {
      blink = !blink;
      draw_iss(blink);
      k = half_second();
      if (k == 'q' || k == 'Q' || k == 27 || k == 3)
      {
        m100_cls();
        m100_cursor(1);
        return 0;
      }
      if (k == 'r' || k == 'R')
        break;
    }
  }
}
