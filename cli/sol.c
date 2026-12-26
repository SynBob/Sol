// Sol in the terminal: where the planets are right now, or at any time you like.
// It shares its astronomy with the menu bar app. Nothing is downloaded or sent.
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <limits.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "sky.h"

#ifndef CITIES
#define CITIES "../cities.txt"
#endif

static const char *const kName[SKY_POINTS] = { "Sun", "Moon", "Mercury", "Venus", "Mars", "Jupiter", "Saturn", "Uranus", "Neptune",
    "Pluto", "Rahu", "Ketu", "Ascendant", "Midheaven", "Lilith" };
static const char *const kSymbol[SKY_POINTS] = { "☉", "☽", "☿", "♀", "♂", "♃", "♄", "♅", "♆", "♇", "☊", "☋", "", "", "⚸" };
static const int kOrder[SKY_POINTS] = { SUN, MOON, MERCURY, VENUS, MARS, JUPITER, SATURN, URANUS, NEPTUNE, PLUTO, RAHU, KETU, LILITH, ASC, MC };
static const char *const kSign[12] = { "Aries", "Taurus", "Gemini", "Cancer", "Leo", "Virgo", "Libra", "Scorpio", "Sagittarius",
    "Capricorn", "Aquarius", "Pisces" };
static const char *const kNakshatra[27] = { "Ashwini", "Bharani", "Krittika", "Rohini", "Mrigashira", "Ardra", "Punarvasu", "Pushya",
    "Ashlesha", "Magha", "P. Phalguni", "U. Phalguni", "Hasta", "Chitra", "Swati", "Vishakha", "Anuradha", "Jyeshtha", "Mula",
    "P. Ashadha", "U. Ashadha", "Shravana", "Dhanishtha", "Shatabhisha", "P. Bhadrapada", "U. Bhadrapada", "Revati" };
static const char *const kZodiac[SKY_ZODIACS] = { "Sidereal (Lahiri)", "Sidereal (Krishnamurti)", "Sidereal (Fagan-Bradley)",
    "Sidereal (Raman)", "Tropical" };
static const char *const kZodiacWord[SKY_ZODIACS] = { "lahiri", "krishnamurti", "fagan-bradley", "raman", "tropical" };
static const char *const kHouses[SKY_HOUSES] = { "Placidus", "Whole Sign", "Equal" };
static const char *const kHousesWord[SKY_HOUSES] = { "placidus", "whole", "equal" };
static const char *const kNodesWord[2] = { "mean", "true" };

typedef struct {
    int zodiac, houses, nodes;
    int placed;                                            // whether we know where: no place, no houses
    double latitude, longitude;
    char city[256];
    char zone[64];                                         // such as Asia/Kolkata
} Setup;

static int gColour;
static FILE *gOut;                                         // the screen, or the file being written
static volatile sig_atomic_t gStop;
static int gAsking;                                        // a mistake gets asked again instead of ending the program
static jmp_buf gAgain;

static void leave(void) __attribute__((noreturn));
static void leave(void) {
    if (gAsking) longjmp(gAgain, 1);
    exit(2);
}

static void fail(const char *format, ...) __attribute__((noreturn, format(printf, 1, 2)));
static void fail(const char *format, ...) {
    va_list list;
    va_start(list, format);
    fputs("sol: ", stderr);
    vfprintf(stderr, format, list);
    fputc('\n', stderr);
    va_end(list);
    leave();
}

static int western(int zodiac) { return zodiac == TROPICAL || zodiac == FAGAN_BRADLEY; }
static const char *nameOf(int point, int zodiac) {
    return western(zodiac) && point == RAHU ? "North Node" : western(zodiac) && point == KETU ? "South Node" : kName[point];
}

// MARK: Choices

// Any beginning will do, such as "trop" or "w".
static int pick(const char *word, const char *const *words, int count, const char *what) {
    size_t n = strlen(word);
    if (n) for (int i = 0; i < count; i++) if (!strncasecmp(word, words[i], n)) return i;
    fprintf(stderr, "sol: there's no %s called \"%s\". Choose from", what, word);
    for (int i = 0; i < count; i++) fprintf(stderr, "%s %s", i ? "," : "", words[i]);
    fputs(".\n", stderr);
    leave();
}

static const char *citiesPath(void) {
    const char *own = getenv("SOL_CITIES");
    return own && *own ? own : access(CITIES, R_OK) ? "../cities.txt" : CITIES;
}

// The plain letter under an accented one, for U+00C0 to U+024F and U+1E00 to U+1EFF. Letters with none are question marks.
static const char kLatin[] =
    "aaaaaaaceeeeiiiidnooooo?ouuuuytsaaaaaaaceeeeiiiidnooooo?ouuuuytyaaaaaaccccccccddddeeeeeeeeeegggggggg"
    "hhhhiiiiiiiiii?\?jjkk?llllll?\?llnnnnnn?nnoooooooorrrrrrsssssssstttt?\?uuuuuuuuuuuuwwyyyzzzzzz?\??\??\??\??"
    "?\??\??\??\??\??\??\??\??\??\??\??\?oo?\??\??\??\??\??\??uu?\??\??\??\??\??\??\??\??\??\??\??\??\??\?aaiioouuuuuuuuuu?aaaa?\??\?ggkkoo"
    "oo?\?j?\??gg?\?nnaa?\??\?aaaaeeeeiiiioooorrrruuuusstt?\?hh?\??\??\?aaeeooooooooyy?\??\??\??\??\??\??\??\??\??\??\??\??\??\?";
static const char kLatinMore[] =
    "aabbbbbbccddddddddddeeeeeeeeeeffgghhhhhhhhhhiiiikkkkkkllllllllmmmmmmnnnnnnnnoooooooopppprrrrrrrrssss"
    "ssssssttttttttuuuuuuuuuuvvvvwwwwwwwwwwxxxxyyzzzzzzhtwy?\??\??\?aaaaaaaaaaaaaaaaaaaaaaaaeeeeeeeeeeeeeeee"
    "iiiioooooooooooooooooooooooouuuuuuuuuuuuuuyyyyyyyy?\??\??\?";

// The next letter of some UTF-8 text in lower case with no accent. Apostrophes and loose accents are passed over.
static unsigned letter(const char **text) {
    for (;;) {
        const unsigned char *c = (const unsigned char *)*text;
        unsigned u = *c;
        if (!u) return 0;
        int more = u >= 0xF0 ? 3 : u >= 0xE0 ? 2 : u >= 0xC0 ? 1 : 0;
        if (more) u &= 0x3F >> more;
        c++;
        for (; more && (*c & 0xC0) == 0x80; more--) u = u << 6 | (*c++ & 0x3F);
        *text = (const char *)c;
        if (u >= 0xC0 && u < 0x250 && kLatin[u - 0xC0] != '?') u = (unsigned char)kLatin[u - 0xC0];
        if (u >= 0x1E00 && u < 0x1F00 && kLatinMore[u - 0x1E00] != '?') u = (unsigned char)kLatinMore[u - 0x1E00];
        if (u == '\'' || u == '`' || (u >= 0x2B0 && u < 0x370) || u == 0x2018 || u == 0x2019) continue;
        return u < 128 ? (unsigned)tolower((int)u) : u;
    }
}

static int begins(const char *name, const char *start) {
    for (unsigned want; (want = letter(&start));) if (letter(&name) != want) return 0;
    return 1;
}

// Splits "Ranchi, JH, India|23.343|85.310|Asia/Kolkata" and returns how many parts there were.
static int split(char *line, char *part[4]) {
    int n = 0;
    line[strcspn(line, "\r\n")] = 0;
    for (char *c = line; c && n < 4; n++) {
        part[n] = c;
        if ((c = strchr(c, '|'))) *c++ = 0;
    }
    return n;
}

// For a latitude and longitude, the time zone of the nearest city in the list.
static void nearestZone(Setup *s) {
    FILE *f = fopen(citiesPath(), "r");
    char line[256], *part[4];
    double best = 1e9, lat = s->latitude * SKY_RAD;
    while (f && fgets(line, sizeof line, f)) {
        if (split(line, part) < 4) continue;
        double a = atof(part[1]) * SKY_RAD, apart = 1 - (sin(a) * sin(lat) + cos(a) * cos(lat) * cos((atof(part[2]) - s->longitude) * SKY_RAD));
        if (apart < best) { best = apart; snprintf(s->zone, sizeof s->zone, "%s", part[3]); }
    }
    if (f) fclose(f);
}

// The clock used for reading and showing times. "+5:30" works as well as a name.
static void useZone(const char *zone) {
    char sign, extra, text[64];
    int h = 0, m = 0, got = sscanf(zone, "%c%d:%d%c", &sign, &h, &m, &extra);
    if ((sign == '+' || sign == '-') && *zone) {
        if ((got != 2 && got != 3) || h < 0 || h > 14 || m < 0 || m > 59) fail("write an offset like +5:30 or -7");
        // The system counts these the other way round, as hours behind Greenwich.
        snprintf(text, sizeof text, "<%c%02d%02d>%c%d:%02d", sign, h, m, sign == '+' ? '-' : '+', h, m);
        zone = text;
    } else if (strcasecmp(zone, "UTC") && strcasecmp(zone, "GMT")) {
        char path[128];
        snprintf(path, sizeof path, "/usr/share/zoneinfo/%s", zone);
        struct stat st;
        if (strstr(zone, "..") || !strchr(zone, '/') || (!stat("/usr/share/zoneinfo", &st) && (stat(path, &st) || !S_ISREG(st.st_mode))))
            fail("there's no time zone called \"%s\". Use a name such as Asia/Kolkata, or an offset such as +5:30", zone);
    }
    setenv("TZ", zone, 1);
    tzset();
}

// The place as the city list spells it, or "51.05, -114.07". The largest cities come first in the list.
static void place(Setup *s, const char *text) {
    double lat, lon;
    char extra;
    if (sscanf(text, " %lf , %lf %c", &lat, &lon, &extra) == 2) {
        if (!(fabs(lat) <= 90 && fabs(lon) <= 180)) fail("latitude goes up to 90 and longitude up to 180");
        snprintf(s->city, sizeof s->city, "%.2f, %.2f", lat, lon);
        s->latitude = lat; s->longitude = lon; s->placed = 1;
        nearestZone(s);
        return;
    }
    FILE *f = fopen(citiesPath(), "r");
    if (!f) fail("can't find the city list, so give a latitude and longitude such as --city \"51.05, -114.07\"");
    char line[256], *part[4];
    const char *start = text;
    int found = 0, any = letter(&start) != 0;
    while (any && !found && fgets(line, sizeof line, f)) {
        int parts = split(line, part);
        if (parts < 3 || !begins(line, text)) continue;
        snprintf(s->city, sizeof s->city, "%s", line);
        snprintf(s->zone, sizeof s->zone, "%s", parts > 3 ? part[3] : "");
        s->latitude = atof(part[1]); s->longitude = atof(part[2]); s->placed = 1;
        found = 1;
    }
    fclose(f);
    if (!found) fail("\"%s\" isn't in the city list. Try a larger one nearby, or a latitude and longitude such as \"51.05, -114.07\"", text);
}

static int configPath(char *path, size_t size, int make) {
    const char *base = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
    char folder[PATH_MAX];
    if (base && *base == '/') snprintf(folder, sizeof folder, "%s", base);
    else if (home && *home) snprintf(folder, sizeof folder, "%s/.config", home);
    else return 0;
    if (make) mkdir(folder, 0755);
    size_t n = strlen(folder);
    snprintf(folder + n, sizeof folder - n, "/sol");
    if (make && mkdir(folder, 0755) && errno != EEXIST) return 0;
    return snprintf(path, size, "%s/config", folder) < (int)size;
}

static void load(Setup *s) {
    char path[PATH_MAX], line[300];
    FILE *f = configPath(path, sizeof path, 0) ? fopen(path, "r") : NULL;
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        char *value = strchr(line, '=');
        if (!value) continue;
        *value++ = 0;
        if (!strcmp(line, "zodiac")) s->zodiac = pick(value, kZodiacWord, SKY_ZODIACS, "zodiac");
        if (!strcmp(line, "houses")) s->houses = pick(value, kHousesWord, SKY_HOUSES, "house system");
        if (!strcmp(line, "nodes")) s->nodes = pick(value, kNodesWord, 2, "kind of node");
        if (!strcmp(line, "place") && sscanf(value, "%lf,%lf", &s->latitude, &s->longitude) == 2)
            s->placed = fabs(s->latitude) <= 90 && fabs(s->longitude) <= 180;
        if (!strcmp(line, "city")) snprintf(s->city, sizeof s->city, "%s", value);
    }
    fclose(f);
}

static void save(const Setup *s) {
    char path[PATH_MAX];
    FILE *f = configPath(path, sizeof path, 1) ? fopen(path, "w") : NULL;
    if (!f) fail("couldn't save your choices: %s", strerror(errno));
    fprintf(f, "zodiac=%s\nhouses=%s\nnodes=%s\n", kZodiacWord[s->zodiac], kHousesWord[s->houses], kNodesWord[s->nodes]);
    if (s->placed) fprintf(f, "place=%.6f,%.6f\ncity=%s\n", s->latitude, s->longitude, s->city);
    if (fclose(f)) fail("couldn't save your choices: %s", strerror(errno));
}

// "2027-01-03", "2027-01-03 21:30", "2027-01-03 9:30 pm" or the first two with a T, by the clock chosen in useZone.
static time_t parseTime(const char *text) {
    int y, mo, d, h = 0, mi = 0;
    char sep = ' ', half[4] = "", extra;
    int got = sscanf(text, "%d-%d-%d%c%d:%d %3s %c", &y, &mo, &d, &sep, &h, &mi, half, &extra);
    if (got == 7) {
        int pm = !strcasecmp(half, "pm");
        if ((!pm && strcasecmp(half, "am")) || h < 1 || h > 12) fail("write the time like 21:30 or 9:30 pm");
        h = h % 12 + 12 * pm;
        got = 6;
    }
    if ((got != 3 && got != 6) || (sep != ' ' && sep != 'T') || mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59)
        fail(gAsking ? "write the date like 2027-01-03, and the time like 21:30 or 9:30 pm" : "write the time like \"2027-01-03 21:30\"");
    if (y < 1900 || y > 2100) fail("Sol is checked for 1900 to 2100 only");
    struct tm t = { .tm_year = y - 1900, .tm_mon = mo - 1, .tm_mday = d, .tm_hour = h, .tm_min = mi, .tm_isdst = -1 };
    time_t when = mktime(&t);
    if (t.tm_mday != d) fail("there's no such date as %04d-%02d-%02d", y, mo, d);
    return when;
}

// MARK: Showing the sky

static const char *style(const char *code) { return gColour ? code : ""; }
#define BOLD style("\033[1m")
#define DIM style("\033[2m")
#define PLAIN_TEXT style("\033[0m")

static int gGap;                                           // spaces owed before the next column, so that no line ends in them
static void pad(const char *text, int width) {             // counts letters, not bytes
    int n = 0;
    for (const char *c = text; *c; c++) n += (*c & 0xC0) != 0x80;
    fprintf(gOut, "%*s%s", gGap, "", text);
    gGap = width > n ? width - n : 0;
}
static void endLine(void) { gGap = 0; fputc('\n', gOut); }

typedef struct { int deg, min, sign; } Where;
static Where where(double lon) {
    int m = (int)floor(lon * 60) % 21600;
    return (Where){ m % 1800 / 60, m % 60, m / 1800 };
}
static double fromSun(const Sky *k, int i) { return fabs(sky_diff(k->lon[i], k->lon[SUN])); }

static void table(const Setup *s, time_t when, int rulers) {
    Sky k = sky_at((double)when / 86400 - 10957.5, s->latitude, s->longitude, s->zodiac, s->houses, s->nodes);
    int west = western(s->zodiac);
    char date[64], text[96];
    strftime(date, sizeof date, "%a %b %e %Y, %H:%M %Z", localtime(&when));
    fprintf(gOut, "%s%s%s  %s", BOLD, date, PLAIN_TEXT, kZodiac[s->zodiac]);
    if (s->placed) fprintf(gOut, ", %s houses, %s", kHouses[k.houses], s->city);
    fprintf(gOut, "\n\n%s  ", DIM);
    pad("Planet", 12); pad("Position", 21);
    if (!west) pad("Nakshatra", 17);
    if (rulers) pad(west ? "Sign ruler" : "Rulers", 20);
    if (s->placed) pad("House", 7);
    pad("Status", 0);
    fprintf(gOut, "%s\n", PLAIN_TEXT);
    for (int n = 0; n < SKY_POINTS; n++) {
        int i = kOrder[n];
        if ((i == LILITH && !west) || ((i == ASC || i == MC) && !s->placed)) continue;
        if (i == ASC) fputc('\n', gOut);
        Where at = where(k.lon[i]);
        int star = sky_nakshatra(k.lon[i]), pada = sky_pada(k.lon[i]), sun = sky_combust(&k, i, west), dignity = sky_dignity(&k, i);
        pad(kSymbol[i], 2);
        fprintf(gOut, "%s", BOLD); pad(nameOf(i, s->zodiac), 12); fprintf(gOut, "%s", PLAIN_TEXT);
        snprintf(text, sizeof text, "%2d° %02d′ %s", at.deg, at.min, kSign[at.sign]);
        pad(text, 21);
        if (!west) { snprintf(text, sizeof text, "%s %d", kNakshatra[star], pada); pad(text, 17); }
        if (rulers) {                                      // the nakshatra's, then its pada's
            if (west) snprintf(text, sizeof text, "%s", kName[sky_ruler(at.sign)]);
            else snprintf(text, sizeof text, "%s, %s", kName[sky_nakshatra_ruler(star)], kName[sky_ruler(sky_pada_sign(k.lon[i]))]);
            pad(text, 20);
        }
        if (s->placed) { snprintf(text, sizeof text, "%d", k.house[i]); pad(text, 7); }
        const char *comma = "";
        if (k.retrograde[i] || sun || dignity) pad("", 0);
        if (k.retrograde[i]) { fprintf(gOut, "retrograde"); comma = ", "; }
        if (sun) {
            int apart = (int)(fromSun(&k, i) * 60);
            fprintf(gOut, "%s%s %d° %02d′", comma, sun == COMBUST ? "combust" : "cazimi", apart / 60, apart % 60);
            comma = ", ";
        }
        if (dignity) fprintf(gOut, "%s%s", comma, dignity == EXALTED ? "exalted" : dignity == DEBILITATED ? "debilitated" : "own sign");
        endLine();
    }
    fprintf(gOut, "\n%s, %.0f%% lit\n", sky_moon_phase(k.moonAngle), (1 - cos(k.moonAngle * SKY_RAD)) * 50);
    if (s->placed && k.houses != s->houses) fprintf(gOut, "%sThere are no Placidus houses this far north or south, so these are Whole Sign.%s\n", DIM, PLAIN_TEXT);
    if (!s->placed && gOut == stdout) fprintf(gOut, "%sAdd --city to see houses, and --save to remember it.%s\n", DIM, PLAIN_TEXT);
}

// One line for a prompt or a status bar, like the menu bar: "☽ 7° Can  ♃ 2° Leo ℞"
static void oneLine(const Setup *s, time_t when, const int *points, int count) {
    Sky k = sky_at((double)when / 86400 - 10957.5, s->latitude, s->longitude, s->zodiac, s->houses, s->nodes);
    for (int n = 0; n < count; n++) {
        int i = points[n], sun = sky_combust(&k, i, western(s->zodiac));
        Where at = where(k.lon[i]);
        printf("%s%s %d° %.3s%s%s", n ? "  " : "", i == ASC ? "ASC" : i == MC ? "MC" : kSymbol[i], at.deg, kSign[at.sign],
               k.retrograde[i] ? " ℞" : "", sun == COMBUST ? " combust" : sun == CAZIMI ? " cazimi" : "");
    }
    putchar('\n');
}

static void json(const Setup *s, time_t when) {
    Sky k = sky_at((double)when / 86400 - 10957.5, s->latitude, s->longitude, s->zodiac, s->houses, s->nodes);
    int west = western(s->zodiac), first = 1;
    char date[32];
    strftime(date, sizeof date, "%Y-%m-%dT%H:%M:%SZ", gmtime(&when));
    printf("{\"time\":\"%s\",\"zodiac\":\"%s\",\"ayanamsa\":%.4f,\"nodes\":\"%s\"", date, kZodiacWord[s->zodiac], k.ayanamsa, kNodesWord[s->nodes]);
    if (s->placed) printf(",\"latitude\":%.4f,\"longitude\":%.4f,\"houses\":\"%s\"", s->latitude, s->longitude, kHousesWord[k.houses]);
    printf(",\"moon\":{\"phase\":\"%s\",\"lit\":%.3f},\"points\":[", sky_moon_phase(k.moonAngle), (1 - cos(k.moonAngle * SKY_RAD)) / 2);
    for (int n = 0; n < SKY_POINTS; n++) {
        int i = kOrder[n];
        if ((i == LILITH && !west) || ((i == ASC || i == MC) && !s->placed)) continue;
        Where at = where(k.lon[i]);
        int star = sky_nakshatra(k.lon[i]), sun = sky_combust(&k, i, west), dignity = sky_dignity(&k, i);
        printf("%s{\"name\":\"%s\",\"longitude\":%.4f,\"sign\":\"%s\",\"degree\":%d,\"minute\":%d,\"retrograde\":%s", first ? "" : ",",
               nameOf(i, s->zodiac), k.lon[i], kSign[at.sign], at.deg, at.min, k.retrograde[i] ? "true" : "false");
        first = 0;
        if (s->placed) printf(",\"house\":%d", k.house[i]);
        if (!west) printf(",\"nakshatra\":\"%s\",\"pada\":%d,\"nakshatraRuler\":\"%s\",\"padaRuler\":\"%s\"", kNakshatra[star], sky_pada(k.lon[i]),
                          kName[sky_nakshatra_ruler(star)], kName[sky_ruler(sky_pada_sign(k.lon[i]))]);
        if (sun) printf(",\"sun\":\"%s\",\"fromSun\":%.4f", sun == COMBUST ? "combust" : "cazimi", fromSun(&k, i));
        if (dignity) printf(",\"dignity\":\"%s\"", dignity == EXALTED ? "exalted" : dignity == DEBILITATED ? "debilitated" : "own sign");
        putchar('}');
    }
    puts("]}");
}

// MARK: Writing a file

// The same facts as the table and no more, laid out as a document.
static void markdown(const Setup *s, time_t when, FILE *f) {
    Sky k = sky_at((double)when / 86400 - 10957.5, s->latitude, s->longitude, s->zodiac, s->houses, s->nodes);
    int west = western(s->zodiac), a = (int)floor(k.ayanamsa * 60);
    char date[64], utc[64], day[32];
    strftime(day, sizeof day, "%A", localtime(&when));
    strftime(date, sizeof date, "%B %Y, %H:%M %Z", localtime(&when));
    int dayOfMonth = localtime(&when)->tm_mday;
    strftime(utc, sizeof utc, "%Y-%m-%d %H:%M", gmtime(&when));
    fprintf(f, "# Planet positions\n\n- **Date:** %s %d %s (%s UTC)\n", day, dayOfMonth, date, utc);
    if (s->placed) fprintf(f, "- **Place:** %s (latitude %.3f, longitude %.3f)\n", s->city, s->latitude, s->longitude);
    fprintf(f, "- **Zodiac:** %s", kZodiac[s->zodiac]);
    if (s->zodiac != TROPICAL) fprintf(f, ", ayanamsa %d° %02d′", a / 60, a % 60);
    if (s->placed) fprintf(f, "\n- **Houses:** %s%s", kHouses[k.houses], k.houses != s->houses ? ", because Placidus has no answer this far north or south" : "");
    fprintf(f, "\n- **Lunar nodes:** %s\n- **Moon:** %s, %.0f%% lit\n\n", kNodesWord[s->nodes], sky_moon_phase(k.moonAngle),
            (1 - cos(k.moonAngle * SKY_RAD)) * 50);
    fprintf(f, "| Planet | Sign | Position | %s |%s Status |\n|---|---|---|---|%s---|\n",
            west ? "Sign ruler" : "Nakshatra | Pada | Nakshatra ruler | Pada ruler", s->placed ? " House |" : "",
            west ? (s->placed ? "---|" : "") : (s->placed ? "---|---|---|---|" : "---|---|---|"));
    for (int n = 0; n < SKY_POINTS; n++) {
        int i = kOrder[n];
        if ((i == LILITH && !west) || ((i == ASC || i == MC) && !s->placed)) continue;
        Where at = where(k.lon[i]);
        int star = sky_nakshatra(k.lon[i]), sun = sky_combust(&k, i, west), dignity = sky_dignity(&k, i);
        fprintf(f, "| %s | %s | %d° %02d′ | ", nameOf(i, s->zodiac), kSign[at.sign], at.deg, at.min);
        if (west) fprintf(f, "%s |", kName[sky_ruler(at.sign)]);
        else fprintf(f, "%s%s | %d | %s | %s |", !strncmp(kNakshatra[star], "P. ", 3) ? "Purva " : !strncmp(kNakshatra[star], "U. ", 3) ? "Uttara " : "",
                     kNakshatra[star] + (kNakshatra[star][1] == '.' ? 3 : 0), sky_pada(k.lon[i]), kName[sky_nakshatra_ruler(star)],
                     kName[sky_ruler(sky_pada_sign(k.lon[i]))]);
        if (s->placed) fprintf(f, " %d |", k.house[i]);
        const char *comma = " ";
        if (k.retrograde[i]) { fprintf(f, " retrograde"); comma = ", "; }
        if (sun) {
            int apart = (int)(fromSun(&k, i) * 60);
            fprintf(f, "%s%s (%d° %02d′ from the Sun)", comma, sun == COMBUST ? "combust" : "cazimi", apart / 60, apart % 60);
            comma = ", ";
        }
        if (dignity) fprintf(f, "%s%s", comma, dignity == EXALTED ? "exalted" : dignity == DEBILITATED ? "debilitated" : "own sign");
        fputs(" |\n", f);
    }
}

static const char *ending(const char *name) {              // ".md", or "" if there's none
    const char *slash = strrchr(name, '/'), *base = slash ? slash + 1 : name, *dot = strrchr(base, '.');
    return dot && dot != base ? dot : "";
}

static void writeFile(const Setup *s, time_t when, const char *name, int replace) {
    int md = !strcasecmp(ending(name), ".md") || !strcasecmp(ending(name), ".markdown");
    FILE *f = fopen(name, replace ? "w" : "wx");           // x: never over a file that's already there
    if (!f && errno == EEXIST) fail("%s is already there, and hasn't been changed", name);
    if (!f) fail("couldn't write %s: %s", name, strerror(errno));
    if (md) markdown(s, when, f);
    else {
        int colour = gColour;
        gColour = 0;
        gOut = f;
        table(s, when, 1);
        gOut = stdout;
        gColour = colour;
    }
    int bad = ferror(f);
    if (fclose(f) || bad) fail("couldn't finish writing %s: %s", name, strerror(errno));
    char *full = realpath(name, NULL);
    printf("Saved to %s\n", full ? full : name);
    free(full);
}

// MARK: Asking

// Puts a question with the usual answer in brackets, for pressing Return.
static const char *ask(const char *question, const char *usual, char *answer, int size) {
    printf("%s [%s]: ", question, usual);
    fflush(stdout);
    if (!fgets(answer, size, stdin)) { putchar('\n'); exit(1); }
    char *start = answer + strspn(answer, " \t"), *end = start + strcspn(start, "\r\n");
    while (end > start && (end[-1] == ' ' || end[-1] == '\t')) end--;
    *end = 0;
    return *start ? start : usual;
}

// Asks where to save. A name can be typed, or a folder dragged in from the Finder and the name added.
static void askFile(const Setup *s, time_t when, int optional) {
    static char answer[PATH_MAX], name[PATH_MAX];
    const char *home = getenv("HOME");
    gAsking = 1;
    setjmp(gAgain);
    const char *text = ask(optional ? "Save as, such as chart.md or chart.txt" : "Name of the file, such as chart.md or chart.txt",
                           optional ? "don't save" : "sol.txt", answer, sizeof answer);
    if (optional && !strcmp(text, "don't save")) { gAsking = 0; return; }
    size_t n = 0;
    if (!strncmp(text, "~/", 2) && home) { n = (size_t)snprintf(name, sizeof name, "%s/", home); text += 2; }
    if (n >= sizeof name) fail("that name is too long");
    char quote = *text == '\'' || *text == '"' ? *text++ : 0;
    for (; *text && *text != quote; text++) {
        if (*text == '\\' && !quote && text[1]) text++;    // Terminal puts these before spaces
        if (n + 6 >= sizeof name) fail("that name is too long");
        name[n++] = *text;
    }
    name[n] = 0;
    struct stat st;
    if (!n || name[n - 1] == '/' || (!stat(name, &st) && S_ISDIR(st.st_mode))) fail("that's a folder, so add a name for the file");
    if (!*ending(name)) {
        static const char *const kinds[] = { "text", "md", "markdown" };
        char kind[32];
        strcat(name, pick(ask("Text or md", "text", kind, sizeof kind), kinds, 3, "kind of file") ? ".md" : ".txt");
    }
    int replace = 0;
    if (!access(name, F_OK)) {
        char yes[32], question[PATH_MAX + 40];
        snprintf(question, sizeof question, "%s is already there. Replace it?", name);
        replace = !strncasecmp(ask(question, "no", yes, sizeof yes), "y", 1);
        if (!replace) longjmp(gAgain, 1);
    }
    writeFile(s, when, name, replace);
    gAsking = 0;
}

static time_t askAll(Setup *s) {
    static char answer[256], day[64], clock[64];
    static time_t when;
    gAsking = 1;
    setjmp(gAgain);
    const char *place_ = ask("City, or latitude and longitude", s->placed ? s->city : "calgary", answer, sizeof answer);
    if (!s->placed || strcmp(place_, s->city)) place(s, place_);
    if (*s->zone) useZone(s->zone);
    time_t now = time(NULL);
    strftime(day, sizeof day, "%Y-%m-%d", localtime(&now));
    strftime(clock, sizeof clock, "%H:%M", localtime(&now));
    setjmp(gAgain);
    char date[64], both[160];
    snprintf(date, sizeof date, "%s", ask("Date there", day, answer, sizeof answer));
    snprintf(both, sizeof both, "%s 12:00", date);
    parseTime(both);                                       // a wrong date is caught before the next question
    snprintf(day, sizeof day, "%s", date);
    setjmp(gAgain);
    snprintf(both, sizeof both, "%s %.60s", day, ask("Time there", clock, answer, sizeof answer));
    when = parseTime(both);
    setjmp(gAgain);
    s->zodiac = pick(ask("Zodiac: lahiri, krishnamurti, raman, fagan-bradley or tropical", kZodiacWord[s->zodiac], answer, sizeof answer),
                     kZodiacWord, SKY_ZODIACS, "zodiac");
    setjmp(gAgain);
    s->houses = pick(ask("Houses: placidus, whole or equal", kHousesWord[s->houses], answer, sizeof answer), kHousesWord, SKY_HOUSES, "house system");
    gAsking = 0;
    putchar('\n');
    return when;
}

// MARK: Command line

static void stop(int signal) { (void)signal; gStop = 1; }

static void help(void) {
    puts("Sol: where the planets are right now, in your terminal.\n"
         "\n"
         "  sol                       the full table\n"
         "  sol moon jupiter          just those, on one line, for a prompt or status bar\n"
         "\n"
         "  -c, --city NAME           where the houses are for, such as calgary or \"51.05, -114.07\"\n"
         "  -z, --zodiac NAME         lahiri, krishnamurti, raman, fagan-bradley or tropical\n"
         "  -H, --houses NAME         placidus, whole or equal\n"
         "  -n, --nodes KIND          mean or true\n"
         "  -t, --time WHEN           another time, such as \"2027-01-03 21:30\", by the clock in that city\n"
         "  -Z, --zone ZONE           use another clock, such as Asia/Kolkata, +5:30 or UTC\n"
         "  -a, --ask                 ask for the city, date, time, zodiac and houses, one at a time, then offer to save\n"         "  -r, --rulers              show the rulers of each nakshatra and pada, or of each sign\n"
         "  -w, --watch               keep the table up to date until you press Control-C\n"
         "  -o, --output [FILE]       save the table as text or Markdown, such as -o chart.md; asks for a name if there's none\n"
         "  -j, --json                everything, for use in other programs\n"
         "  -s, --save                remember the city, zodiac, houses and nodes from now on\n"
         "  -h, --help                this page\n"
         "\n"
         "Names can be shortened, so \"-z trop -H w\" works. Set NO_COLOR for plain text.");
}

static int point(const char *word) {
    size_t n = strlen(word);
    if (!strcasecmp(word, "asc")) return ASC;
    if (!strcasecmp(word, "mc")) return MC;
    if (n > 1) for (int i = 0; i < SKY_POINTS; i++) if (!strncasecmp(word, kName[i], n)) return i;
    fail("there's no planet called \"%s\"", word);
}

int main(int argc, char **argv) {
    static const struct option options[] = {
        { "city", required_argument, 0, 'c' }, { "zodiac", required_argument, 0, 'z' }, { "houses", required_argument, 0, 'H' },
        { "nodes", required_argument, 0, 'n' }, { "time", required_argument, 0, 't' }, { "rulers", no_argument, 0, 'r' },
        { "zone", required_argument, 0, 'Z' }, { "ask", no_argument, 0, 'a' }, { "output", no_argument, 0, 'o' }, { "watch", no_argument, 0, 'w' }, { "json", no_argument, 0, 'j' }, { "save", no_argument, 0, 's' },
        { "help", no_argument, 0, 'h' }, { 0, 0, 0, 0 } };
    gOut = stdout;
    Setup s = { .zodiac = LAHIRI, .houses = WHOLE_SIGN };
    load(&s);
    time_t fixed = 0;
    const char *timeText = NULL, *zone = NULL, *file = NULL;
    int isFixed = 0, output = 0, asking = 0, rulers = 0, watch = 0, asJson = 0, keep = 0, points[SKY_POINTS], count = 0;
    for (int o; (o = getopt_long(argc, argv, "c:z:H:n:t:Z:aorwjsh", options, NULL)) != -1;) {
        switch (o) {
            case 'c': place(&s, optarg); break;
            case 'z': s.zodiac = pick(optarg, kZodiacWord, SKY_ZODIACS, "zodiac"); break;
            case 'H': s.houses = pick(optarg, kHousesWord, SKY_HOUSES, "house system"); break;
            case 'n': s.nodes = pick(optarg, kNodesWord, 2, "kind of node"); break;
            case 't': timeText = optarg; break;             // read once the city, and so the clock, is known
            case 'Z': zone = optarg; break;
            case 'a': asking = 1; break;
            case 'o':                                      // the name is optional, so take the next word only if it looks like one
                output = 1;
                if (optind < argc && *argv[optind] != '-' && strpbrk(argv[optind], "./")) file = argv[optind++];
                break;
            case 'r': rulers = 1; break;
            case 'w': watch = 1; break;
            case 'j': asJson = 1; break;
            case 's': keep = 1; break;
            case 'h': help(); return 0;
            default: fputs("Try sol --help.\n", stderr); return 2;
        }
    }
    for (int i = optind; i < argc; i++) {
        if (count == SKY_POINTS) fail("that's more planets than there are");
        points[count] = point(argv[i]);
        if ((points[count] == ASC || points[count] == MC) && !s.placed) fail("the %s needs a --city", kName[points[count]]);
        count++;
    }
    if (asking) {
        if (timeText || zone) fail("--ask already asks for the time, so leave out --time and --zone");
        fixed = askAll(&s);
        isFixed = 1;
    } else {
        if (s.placed && !*s.zone) nearestZone(&s);
        if (zone) useZone(zone);
        else if (s.placed && *s.zone) useZone(s.zone);
        if (timeText) { fixed = parseTime(timeText); isFixed = 1; }
    }
    if (output && (watch || asJson || count)) fail("--output saves the full table, so leave out --watch, --json and planet names");
    if (watch && (isFixed || asJson || count)) fail("--watch is for the full table of the present moment");
    if (keep) save(&s);
    gColour = isatty(STDOUT_FILENO) && !(getenv("NO_COLOR") && *getenv("NO_COLOR"));

    if (!watch) {
        time_t when = isFixed ? fixed : time(NULL);
        if (asJson) json(&s, when);
        else if (count) oneLine(&s, when, points, count);
        else if (output && file && !asking) {
            if (!*ending(file)) fail("end the name in .txt or .md");
            writeFile(&s, when, file, 0);
        } else {
            table(&s, when, rulers);
            if (output || asking) { putchar('\n'); if (file) writeFile(&s, when, file, 0); else askFile(&s, when, !output); }
        }
        return fflush(stdout) || ferror(stdout);
    }
    if (!isatty(STDOUT_FILENO)) fail("--watch needs a terminal");
    struct sigaction quit = { .sa_handler = stop };        // without SA_RESTART, so that it ends the wait at once
    sigaction(SIGINT, &quit, NULL);
    sigaction(SIGTERM, &quit, NULL);
    sigaction(SIGHUP, &quit, NULL);
    fputs("\033[?1049h\033[?25l", stdout);                 // a clean screen, put back afterwards
    while (!gStop) {
        fputs("\033[H\033[2J", stdout);
        table(&s, time(NULL), rulers);
        fflush(stdout);
        sleep(5);
    }
    fputs("\033[?25h\033[?1049l", stdout);
    fflush(stdout);
    return 0;
}
