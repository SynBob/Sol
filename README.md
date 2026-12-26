<img src="docs/icon.png" width="128" alt="Sol app icon">

# Sol

**Where the planets are right now, in your Mac's menu bar.** Sol shows the degree and sign of any planets you pin, updated as they move. Click for the full table: sign, house and retrograde for the Sun, Moon, planets, lunar nodes, Ascendant and Midheaven.

It works in the sidereal zodiac with Placidus houses, or tropical if you prefer. It's calculated on your Mac, so it works offline and sends nothing anywhere.

<img src="docs/menu.png" width="472" alt="Sol in the Mac menu bar, listing each planet’s position, nakshatra, house and status">

## Install

Needs macOS 13 or later and Apple's Command Line Tools (`xcode-select --install`).

    git clone https://github.com/SynBob/Sol.git
    cd Sol
    bash install.sh

It asks whether to install for just you or for all users. Run it again after an update.

## Use

- **Click** the menu bar for the table. Click a row to pin or unpin it. You can pin up to four, and a fifth replaces the oldest. With nothing pinned, Sol shows a sun.
- **City** sets where the houses are worked out for. Type a city, or a latitude and longitude such as `51.05, -114.07`.
- **Zodiac** offers sidereal (Lahiri, Krishnamurti, Fagan-Bradley or Raman) and tropical.
- **Houses** offers Placidus, Whole Sign and Equal.
- **Show** switches the table between signs and nakshatras with padas, in the Lahiri, Krishnamurti and Raman zodiacs. The symbol beside each position is always the sign. P. and U. stand for Purva and Uttara.
- **Rest the pointer** on a sign for its name and ruler, on a nakshatra for the rulers of the nakshatra and its pada, or on a status mark for what it means.
- **Lunar Nodes** offers mean or true. They can be more than a degree apart. The mean nodes are always retrograde, while the true ones sometimes move forwards for a few days.
- **Status** shows how each planet is doing. **℞** means retrograde. A **flame** means combust, or too close to the Sun, and a small **sun** means cazimi, at its very centre. Pinned planets show these marks in the menu bar too. **↑** means exalted, **↓** debilitated, and a **crown** means the planet is in its own sign.
- **Signs in Menu Bar** shows the sign after each degree as text (3° Can) or as a symbol (3° ♋). Hide it to save space.
- **Guide** explains every mark and symbol, and which settings go together in Vedic and Western astrology.
- **Option-click** for some advice.

The Guide explains the marks, and what goes with what:

<img src="docs/guide.png" width="560" alt="Sol Guide window listing the status marks and what each zodiac is for">

Choose the zodiac and the house system:

<img src="docs/zodiac.png" width="400" alt="Zodiac choices: sidereal Lahiri, Krishnamurti, Fagan-Bradley and Raman, or tropical"> <img src="docs/houses.png" width="400" alt="House choices: Placidus, Whole Sign and Equal">

Choose how signs appear in the menu bar. The Status column marks retrograde and combust planets:

<img src="docs/signs.png" width="500" alt="Signs in Menu Bar set to Text, with Symbols and Hidden as the other choices">

Show nakshatras and padas in place of signs, or pin several planets and switch to the true nodes:

<img src="docs/nakshatra.png" width="400" alt="Planets listed with their nakshatra and pada"> <img src="docs/pins-and-nodes.png" width="400" alt="Moon, Jupiter, Saturn and Uranus pinned to the menu bar, with the true lunar nodes chosen">

Start typing and the city fills in:

<img src="docs/city.png" width="400" alt="City box completing San Francisco">

## Questions

**How accurate is it?**
Within about one arcminute of Swiss Ephemeris from 1900 to 2100, for planets, angles and house cusps. That was checked on 6,000 random charts between 60° north and south.

**Why is a planet in a different sign from other apps?**
Most Western apps use the tropical zodiac, about 24° away from the sidereal one. Different sidereal systems also vary by a degree or two.

**Where did Rahu and Ketu go?**
With the tropical or Fagan-Bradley zodiac, they're called North Node and South Node, as Western astrologers know them. Those two also show Lilith, the mean Black Moon.

**Why are the nodes different in another app?**
It may use the true node where Sol uses the mean one. Change it under **Lunar Nodes**.

**When is a planet combust?**
When it's within this distance of the Sun along the zodiac. The rules follow the zodiac you choose, and sources differ on the exact limits.

| | Lahiri, Krishnamurti, Raman | Tropical, Fagan-Bradley |
|---|---|---|
| Moon | 12° | 8° 30′ |
| Mercury | 14°, or 12° when retrograde | 8° 30′ |
| Venus | 10°, or 8° when retrograde | 8° 30′ |
| Mars | 17° | 8° 30′ |
| Jupiter | 11° | 8° 30′ |
| Saturn | 15° | 8° 30′ |

With the tropical and Fagan-Bradley zodiacs, a planet within 17′ is cazimi instead. Uranus, Neptune, Pluto, the nodes and Lilith are never marked.

**When is a planet exalted, debilitated or in its own sign?**
When it's anywhere in one of these signs. They're the same in every zodiac, but a planet's sign can differ between zodiacs.

| | Exalted ↑ | Debilitated ↓ | Own sign (crown) |
|---|---|---|---|
| Sun | Aries | Libra | Leo |
| Moon | Taurus | Scorpio | Cancer |
| Mercury | Virgo | Pisces | Gemini, Virgo |
| Venus | Pisces | Virgo | Taurus, Libra |
| Mars | Capricorn | Cancer | Aries, Scorpio |
| Jupiter | Cancer | Capricorn | Sagittarius, Pisces |
| Saturn | Libra | Aries | Capricorn, Aquarius |

Mercury in Virgo shows ↑, because exaltation ranks higher.

Sources disagree about the nodes, so they're never marked. Neither are Uranus, Neptune, Pluto and Lilith.

**Why does it say Whole Sign when I chose Placidus?**
Placidus can't be calculated near the poles, because some degrees never rise or set there.

## In the terminal

Prefer a command to a menu? The `cli` folder has a version for any Unix shell, on macOS or Linux. It needs only a C compiler and `make`, and it works out everything the same way as the app.

    cd Sol/cli
    sudo make install

    sol --city calgary --save       # the table, and remember the city
    sol moon jupiter                # ☽ 7° Can  ♃ 2° Leo ℞
    sol --zodiac tropical --rulers
    sol --city ranchi --time "2000-01-01 9:30 pm"    # by the clock in Ranchi
    sol --ask                       # asks for the city, date, time and zodiac
    sol --output chart.md           # saves it as Markdown, or as text with .txt
    sol --watch                     # keeps itself up to date
    sol --json                      # for use in other programs

Files hold the figures only, with no interpretation, and Sol never replaces one without asking. `--time` uses the city's own time zone, including past changes to it. For somewhere the list has wrong, or a birth record in another zone, add one with `--zone +5:30`. `sol --help` lists the rest. To install without a password, use `make install PREFIX=$HOME/.local` and have `~/.local/bin` in your `PATH`. The same command with `uninstall` removes it.

## Remove

    bash install.sh uninstall

## Files

`sky.h` works out the positions and houses, `main.m` is the app, `cli` is the terminal version, `cities.txt` is the city list, and `install.sh` builds and installs. `astronomy.c` and `astronomy.h` are from Astronomy Engine by Don Cross.

## Licence

MIT, see `LICENSE`. For the included library and city data, see `THIRD_PARTY_NOTICES.md`.
