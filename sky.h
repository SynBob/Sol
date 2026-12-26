// Where the planets are, in the zodiac and houses of your choice.
// Plain C with no macOS calls, so it can be tested anywhere.
#ifndef SKY_H
#define SKY_H
#include <math.h>
#include "astronomy.h"

enum { SUN, MOON, MERCURY, VENUS, MARS, JUPITER, SATURN, URANUS, NEPTUNE, PLUTO, RAHU, KETU, ASC, MC,
       LILITH, SKY_POINTS };                                // pins are saved by number, so add new ones at the end
enum { LAHIRI, KRISHNAMURTI, FAGAN_BRADLEY, RAMAN, TROPICAL, SKY_ZODIACS };
enum { PLACIDUS, WHOLE_SIGN, EQUAL_HOUSE, SKY_HOUSES };
enum { NO_DIGNITY, EXALTED, DEBILITATED, OWN_SIGN };

typedef struct {
    double lon[SKY_POINTS];          // degrees from 0 Aries in the chosen zodiac
    int house[SKY_POINTS];           // 1 to 12
    int retrograde[SKY_POINTS];
    double cusp[13];                 // 1 to 12
    double ayanamsa;                 // how far the sidereal zodiac is from the tropical one
    double moonAngle;                // 0 new, 90 first quarter, 180 full, 270 last quarter
    int houses;                      // the system used: Placidus has no answer near the poles
} Sky;

static inline double sky_wrap(double d) { d = fmod(d, 360); return d < 0 ? d + 360 : d; }
static inline double sky_diff(double a, double b) { return sky_wrap(a - b + 180) - 180; }
#define SKY_RAD (3.14159265358979323846 / 180)

static inline double sky_centuries(double ut) { return (ut + 69.0 / 86400) / 36525; }   // from J2000

// The Earth's small wobble, in degrees: along the ecliptic, and in the tilt.
static inline void sky_nutation(double T, double *dpsi, double *deps) {
    double node = (125.04452 - 1934.136261 * T) * SKY_RAD, sun = (280.4665 + 36000.7698 * T) * SKY_RAD,
           moon = (218.3165 + 481267.8813 * T) * SKY_RAD;
    *dpsi = (-17.20 * sin(node) - 1.32 * sin(2 * sun) - 0.23 * sin(2 * moon) + 0.21 * sin(2 * node)) / 3600;
    *deps = (9.20 * cos(node) + 0.57 * cos(2 * sun) + 0.10 * cos(2 * moon) - 0.09 * cos(2 * node)) / 3600;
}

// The value at J2000, carried forward by precession.
static inline double sky_ayanamsa(int zodiac, double T) {
    static const double at2000[SKY_ZODIACS] = { 23.857092, 23.760240, 24.740300, 22.410791, 0 };
    return zodiac == TROPICAL ? 0 : at2000[zodiac] + (5028.796195 * T + 1.1054348 * T * T) / 3600;
}

static inline double sky_mean_node(double T) { return 125.0445479 - 1934.1362891 * T + 0.0020754 * T * T + T * T * T / 467441; }

// Where the plane of the Moon's orbit at this moment crosses the ecliptic, going north.
static inline double sky_true_node(astro_time_t t) {
    astro_state_vector_t m = Astronomy_GeoMoonState(t);
    astro_vector_t h = { m.status, m.y * m.vz - m.z * m.vy, m.z * m.vx - m.x * m.vz, m.x * m.vy - m.y * m.vx, t };
    h = Astronomy_RotateVector(Astronomy_Rotation_EQJ_ECT(&t), h);
    return atan2(h.x, -h.y) / SKY_RAD;
}

// Black Moon Lilith: the far point of the Moon's average orbit, brought down onto the ecliptic.
static inline double sky_lilith(double T) {
    double far = 83.3532465 + 4069.0137287 * T - 0.0103200 * T * T - T * T * T / 80053 + 180, node = sky_mean_node(T);
    double u = (far - node) * SKY_RAD;
    return node + atan2(sin(u) * cos(5.145396 * SKY_RAD), cos(u)) / SKY_RAD;
}

// Tropical longitude of a body as seen from the centre of the Earth.
static inline double sky_body(int point, astro_time_t t, int trueNode) {
    static const astro_body_t body[] = { BODY_SUN, BODY_MOON, BODY_MERCURY, BODY_VENUS, BODY_MARS, BODY_JUPITER,
                                         BODY_SATURN, BODY_URANUS, BODY_NEPTUNE, BODY_PLUTO };
    if (point == RAHU || point == KETU || point == LILITH) {
        double T = t.tt / 36525, dpsi, deps;
        sky_nutation(T, &dpsi, &deps);
        if (point == LILITH) return sky_wrap(sky_lilith(T) + dpsi);
        double node = trueNode ? sky_true_node(t) : sky_mean_node(T) + dpsi;
        return sky_wrap(point == KETU ? node + 180 : node);
    }
    return sky_wrap(Astronomy_Ecliptic(Astronomy_GeoVector(body[point], t, ABERRATION)).elon);
}

static inline double sky_ascendant(double armc, double lat, double eps) {
    return sky_wrap(atan2(cos(armc), -(sin(armc) * cos(eps) + tan(lat) * sin(eps))) / SKY_RAD);
}

// One Placidus cusp: the point that has covered a given share of its time above or below the horizon.
static inline int sky_placidus(double armcDeg, double offset, double share, double lat, double eps, double *out) {
    double ra = armcDeg + offset;
    for (int i = 0; i < 100; i++) {
        double lon = atan2(sin(ra * SKY_RAD), cos(ra * SKY_RAD) * cos(eps));
        double dec = asin(sin(eps) * sin(lon)), x = tan(lat) * tan(dec);
        if (fabs(x) >= 1) return 0;                         // never rises or never sets
        double next = armcDeg + offset + asin(x) / SKY_RAD * share;
        if (fabs(next - ra) < 1e-9) { *out = sky_wrap(lon / SKY_RAD); return 1; }
        ra = next;
    }
    return 0;
}

static inline int sky_house(const Sky *s, double lon) {
    for (int h = 1; h <= 12; h++) {
        double width = sky_wrap(s->cusp[h % 12 + 1] - s->cusp[h]);
        if (sky_wrap(lon - s->cusp[h]) < width) return h;
    }
    return 1;
}

// ut is in days from noon UTC on 1 January 2000. Latitude is north, longitude is east.
static inline Sky sky_at(double ut, double latitude, double longitude, int zodiac, int houses, int trueNode) {
    Sky s;
    astro_time_t t = Astronomy_TimeFromDays(ut), before = Astronomy_TimeFromDays(ut - 0.02), after = Astronomy_TimeFromDays(ut + 0.02);
    double T = sky_centuries(ut), dpsi, deps;
    sky_nutation(T, &dpsi, &deps);
    double eps = (23.4392911 - 0.0130042 * T + deps) * SKY_RAD, lat = latitude * SKY_RAD;
    s.ayanamsa = sky_ayanamsa(zodiac, T);
    double shift = zodiac == TROPICAL ? 0 : s.ayanamsa + dpsi;   // sidereal positions leave the wobble out

    for (int i = SUN; i <= KETU; i++) {
        s.lon[i] = sky_body(i, t, trueNode);
        // The mean nodes always move backwards. The true ones turn forwards for a few days now and then.
        s.retrograde[i] = sky_diff(sky_body(i, after, trueNode), sky_body(i, before, trueNode)) < 0;
    }
    s.lon[LILITH] = sky_body(LILITH, t, 0);
    s.retrograde[LILITH] = 0;
    s.moonAngle = sky_wrap(s.lon[MOON] - s.lon[SUN]);

    double armc = sky_wrap(Astronomy_SiderealTime(&t) * 15 + longitude), a = armc * SKY_RAD;
    s.lon[ASC] = sky_ascendant(a, lat, eps);
    s.lon[MC] = sky_wrap(atan2(sin(a), cos(a) * cos(eps)) / SKY_RAD);
    s.retrograde[ASC] = s.retrograde[MC] = 0;
    for (int i = 0; i < SKY_POINTS; i++) s.lon[i] = sky_wrap(s.lon[i] - shift);

    s.houses = houses;
    if (houses == PLACIDUS) {
        double c11, c12, c2, c3;
        if (fabs(latitude) < 90 - eps / SKY_RAD &&
            sky_placidus(armc, 30, 1.0 / 3, lat, eps, &c11) && sky_placidus(armc, 60, 2.0 / 3, lat, eps, &c12) &&
            sky_placidus(armc, 120, 2.0 / 3, lat, eps, &c2) && sky_placidus(armc, 150, 1.0 / 3, lat, eps, &c3)) {
            s.cusp[1] = s.lon[ASC]; s.cusp[10] = s.lon[MC];
            s.cusp[11] = sky_wrap(c11 - shift); s.cusp[12] = sky_wrap(c12 - shift);
            s.cusp[2] = sky_wrap(c2 - shift); s.cusp[3] = sky_wrap(c3 - shift);
            for (int h = 1; h <= 12; h++) if (h > 3 && h < 10) s.cusp[h] = sky_wrap(s.cusp[h > 6 ? h - 6 : h + 6] + 180);
        } else {
            s.houses = WHOLE_SIGN;
        }
    }
    if (s.houses != PLACIDUS) {
        double first = s.houses == WHOLE_SIGN ? floor(s.lon[ASC] / 30) * 30 : s.lon[ASC];
        for (int h = 1; h <= 12; h++) s.cusp[h] = sky_wrap(first + 30 * (h - 1));
    }
    for (int i = 0; i < SKY_POINTS; i++) s.house[i] = sky_house(&s, s.lon[i]);
    return s;
}

// The 27 nakshatras divide the sidereal zodiac equally, and each has four padas.
static inline int sky_nakshatra(double lon) { return (int)(sky_wrap(lon) * 27 / 360) % 27; }       // 0 to 26
static inline int sky_pada(double lon) { return (int)(sky_wrap(lon) * 108 / 360) % 4 + 1; }        // 1 to 4

// Whether the Sun is too close, by the rules of each tradition. Only the Moon and the planets known
// to the ancients can be combust. Western astrology also has cazimi, at the very heart of the Sun.
enum { CLEAR, COMBUST, CAZIMI };
static inline int sky_combust(const Sky *s, int point, int western) {
    static const double limit[] = { 0, 12, 14, 10, 17, 11, 15 }, retro[] = { 0, 12, 12, 8, 17, 11, 15 };
    if (point < MOON || point > SATURN) return CLEAR;
    double apart = fabs(sky_diff(s->lon[point], s->lon[SUN]));
    if (western) return apart <= 17.0 / 60 ? CAZIMI : apart <= 8.5 ? COMBUST : CLEAR;
    return apart <= (s->retrograde[point] ? retro : limit)[point] ? COMBUST : CLEAR;
}

static inline int sky_ruler(int sign) {
    static const int ruler[] = { MARS, VENUS, MERCURY, MOON, SUN, MERCURY, VENUS, MARS, JUPITER, SATURN, SATURN, JUPITER };
    return ruler[sign];
}

// The planets rule the 27 nakshatras in turn, in the order of the Vimshottari dashas.
static inline int sky_nakshatra_ruler(int nakshatra) {
    static const int ruler[] = { KETU, VENUS, SUN, MOON, MARS, RAHU, JUPITER, SATURN, MERCURY };
    return ruler[nakshatra % 9];
}

// The padas take the signs in turn from Aries, 108 of them in all. This is the sign of the navamsa chart.
static inline int sky_pada_sign(double lon) { return (sky_nakshatra(lon) * 4 + sky_pada(lon) - 1) % 12; }

// Exalted in one sign, debilitated in the opposite one, and at home in the signs it rules. Mercury is both
// exalted and at home in Virgo, and counts as exalted. Every zodiac uses the same signs.
static inline int sky_dignity(const Sky *s, int point) {
    static const int exalted[] = { 0, 1, 5, 11, 9, 3, 6 };         // Sun in Aries, Moon in Taurus, and so on
    if (point < SUN || point > SATURN) return NO_DIGNITY;
    int sign = (int)(s->lon[point] / 30) % 12, past = (sign - exalted[point] + 12) % 12;
    return past == 0 ? EXALTED : past == 6 ? DEBILITATED : sky_ruler(sign) == point ? OWN_SIGN : NO_DIGNITY;
}

static inline const char *sky_moon_phase(double angle) {
    static const char *names[] = { "New Moon", "Waxing Crescent", "First Quarter", "Waxing Gibbous",
                                   "Full Moon", "Waning Gibbous", "Last Quarter", "Waning Crescent" };
    // The four main phases are moments, so each gets about a day.
    for (int q = 0; q < 4; q++) if (fabs(sky_diff(angle, q * 90)) < 6) return names[q * 2];
    return names[(int)(sky_wrap(angle) / 90) * 2 + 1];
}
#endif
