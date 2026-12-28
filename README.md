# basilAbfahrtsanzeige

A small tram and bus departure board for the stop **Goldbrunnenplatz** in Zürich.
It runs on an ESP32 "Cheap Yellow Display" and copies the look of the amber LED
displays at VBZ stops.

```
 9 Heuried              ▟█▙     arriving now
14 Seebach               3'     live time
32 Holzerhurd            7'
N2 Sihlcity             12ˌ     timetable only (shorter minute sign)
```

*(Illustration with made-up departures.)*

## Features

**Departure board**
- Shows the next 8 departures, earliest first, up to 99 minutes ahead.
- The minutes already include the current delay.
- A vehicle icon replaces the minutes when the tram or bus is arriving.
- A narrower minute sign marks departures for which only the timetable is known.
- If there is nothing to list, it shows the time of the next departure.

**Choosing lines**
- Every line can be switched on or off, or limited to one direction.
- The choice and the screen orientation survive a power cut.

**Wi-Fi setup without a computer**
- The board opens its own network and shows a QR code to join it.
- The setup password is new after every restart.
- No Wi-Fi details are stored in the source code.

**Runs unattended**
- Starts by itself after a power cut.
- Dims the screen from 23:00 to 06:00.
- Reconnects after an outage, and restarts if there is no data for 30 minutes.

## Using it

### First start
1. Tick the lines you want and tap **Start**.
2. Scan the QR code with a phone to join the `Tramli-Setup` network. Its name and
   password are also written on the screen.
3. The setup page should open by itself. If not, scan the second QR code or open
   `http://4.3.2.1`. Stay connected if the phone warns about missing internet.
4. Pick your Wi-Fi and enter its password. The board then connects, gets the time
   and shows the departures.

### Checklist

| Touch | Effect |
|---|---|
| Line field | Switches the line on (both directions) or off |
| Checkbox on the right of the field | Opens the direction menu: both, one direction, or off |
| **Flip** | Turns the picture by 180° |
| **Wi-Fi** | Opens the Wi-Fi setup |
| **Start** | Shows the departures |

A green tick means both directions, an orange arrow only one. After power-on the
board starts by itself after 30 seconds. Touching the screen stops that countdown;
it then continues after 60 seconds without a touch.

### Departure board
- Touch the screen anywhere to return to the checklist.
- At night the first touch only lights up the screen, for 30 seconds.
- "No new data, retrying" or "No Wi-Fi, retrying" appears in the bottom row when
  the data is more than 5 minutes old.

### Reset
Hold the **BOOT** button for 5 seconds while the board is running. This erases the
Wi-Fi, the chosen lines and the orientation, then restarts. Do this before giving
the board to somebody else.

## Lines

| Line | First direction | Second direction | On by default |
|---|---|---|---|
| 9 | Hirzenbach | Heuried | yes |
| 14 | Seebach | Triemli | yes |
| 32 | Holzerhurd | Strassenverkehrsamt | yes |
| 67 | Bahnhof Wiedikon | Dunkelhölzli | no |
| 220 | Bahnhof Wiedikon | Bonstetten-Wettswil | no |
| 235 | Bahnhof Wiedikon | Aeugst a.A. | no |
| 236 | Bahnhof Wiedikon | Hausen a.A. | no |
| 245 | Bahnhof Wiedikon | Muri AG | no |
| N2 | Holzerhurd | Sihlcity | yes |
| N12 | Schwamendingerplatz | Bahnhof Altstetten | yes |
| N14 | Bahnhofplatz/HB | Uitikon | yes |

The directions were checked against the timetable of 18–20 December 2026. If a line
runs to a destination the code does not know, for example during construction work,
it is shown whichever direction is chosen, rather than hidden.

## Hardware

ESP32-2432S028 ("Cheap Yellow Display"), the variant with a micro-USB port: ESP32,
2.8" ILI9341 display with 320×240 pixels, and an XPT2046 touch panel. Nothing needs
to be soldered; it only needs USB power.

| Part | Pins |
|---|---|
| Display (HSPI) | MISO 12, MOSI 13, SCLK 14, CS 15, DC 2, backlight 21 |
| Touch (VSPI) | CLK 25, MISO 39, MOSI 32, CS 33 |
| BOOT button | 0 |

Other variants of this board may need different display settings in
`platformio.ini`. If the colours look like a negative, remove `TFT_INVERSION_ON`.

## Build and install

You need [PlatformIO](https://platformio.org/). It downloads the libraries itself.

```sh
pio run                # build
pio run -t upload      # build and install over USB
pio device monitor     # show the log (115200 baud)
```

The log lists screen changes, fetched departures, touches, free memory and Wi-Fi
signal strength. It also contains the current setup password.

## How it works

```
transport.opendata.ch ──HTTPS──> api (own task, core 0)
                                  │  departures, guarded by a mutex
                                  v
touch ──> main (screens) ──> display ──> boardlayout ──> ledfont
            │
            ├── lines      which departures are shown
            ├── settings   flash memory
            ├── net        Wi-Fi and setup network
            ├── clock      time from NTP
            └── backlight  night dimming
```

`main.cpp` moves between five screens: checklist, direction menu, connecting,
Wi-Fi setup and departure board. Fetching runs in a separate task, so a slow
connection does not block the screen.

### Fetching data

| Situation | Behaviour |
|---|---|
| Normal | Every 30 seconds |
| No departure of the chosen lines within 15 minutes | Every 2 minutes |
| No connection | Retry after 4 s, doubling up to 30 s; reconnect the Wi-Fi after every 4 failures |
| Server returns an error | Wait 60 s, doubling up to 10 minutes |

The server's certificate is **not** checked, so that the board keeps working when the
service changes its certificate authority. Only public timetable data is fetched.

### Source files

| File | Task |
|---|---|
| `src/main.cpp` | Screens, touch handling, reset, watchdog |
| `src/api.cpp` | Fetches and sorts departures |
| `src/lines.cpp` | Table of lines, colours and directions |
| `src/display.cpp` | Draws all screens |
| `include/boardlayout.h` | Positions on the LED board |
| `src/ledfont.cpp` | Dot-matrix font |
| `src/net.cpp` | Wi-Fi and setup network |
| `src/settings.cpp` | Saved settings |
| `src/clock.cpp` | Time from NTP, Europe/Zurich |
| `src/backlight.cpp` | Brightness |
| `src/touch.cpp` | Touch panel |
| `lib/DNSServer/` | Replaces the framework's DNS server, which many phones cannot use to find the setup page |

## Function reference

### `api`: departures
| Function | Description |
|---|---|
| `begin()` | Starts the background task |
| `upcoming(out, max, now)` | Copies the next departures of the chosen lines, returns how many |
| `nextDeparture(now)` | Time of the next departure, however far away; 0 if unknown |
| `lastSuccess()` | Time of the last successful fetch; 0 if there was none |
| `Departure::expected()` | Planned time plus delay |

### `lines`: line selection
| Function | Description |
|---|---|
| `shows(number, destination)` | Whether a departure belongs on the board |
| `anyShown()` | Whether at least one line is switched on |

### `display`: screens
| Function | Description |
|---|---|
| `begin()` | Starts the display |
| `applyRotation()` | Applies the saved orientation |
| `drawChecklist(secondsLeft)` | Whole checklist; -1 means no countdown |
| `drawLine(index)` | One line field of the checklist |
| `drawStartButton(secondsLeft)` | Text of the start button |
| `lineCell(index)`, `lineCheckbox(index)` | Touch areas of a line field |
| `drawDirectionMenu(line)` | Direction menu |
| `choiceButton(choice)` | Touch area of a direction button |
| `drawMessage(title, detail, error)` | Connecting and error screens |
| `drawPortalJoin(ssid, password, showBack)` | Setup step 1: join the network |
| `drawPortalOpen(address, showBack)` | Setup step 2: open the page |
| `clearBoard()` | Empties the departure board |
| `numberWidth(line)` | Width of a line number in dots |
| `drawDeparture(row, line, columnWidth, destination, minutes, live)` | One departure |
| `drawEmptyRow(row)`, `drawRowMessage(row, text)` | Empty row, or a message in a row |

### `board`: LED layout
| Function | Description |
|---|---|
| `fit(name, space)` | Shortens a name to the free space, ending in "." |
| `drawDeparture(...)` | Places number, destination and minutes |
| `drawMessage(text, dot)` | Centred text |

### `led`: font
| Function | Description |
|---|---|
| `next(text)` | Returns the next character's glyph and moves on |
| `width(glyph)`, `width(text)` | Width in dots |
| `draw(text, x, y, dot)` | Calls `dot(x, y)` for every lit dot |

`board` and `led` are plain C++ and can also be compiled on a PC.

### `net`: Wi-Fi
| Function | Description |
|---|---|
| `begin()`, `loop()` | Start, and regular work |
| `hasCredentials()`, `connected()`, `ssid()` | Current state |
| `requestReconnect()` | Connects again from scratch; safe to call from another task |
| `startPortal()`, `stopPortal()`, `portalActive()` | Setup network |
| `portalSsid()`, `portalPassword()`, `portalAddress()` | Details shown on the screen |
| `portalHasPhone()` | Whether a phone has joined the setup network |
| `forget()` | Erases the saved Wi-Fi |

### `settings`: saved settings
| Function | Description |
|---|---|
| `begin()` | Loads the settings |
| `flipped()`, `setFlipped(flipped)` | Screen orientation |
| `saveLines()` | Saves the chosen lines and directions |
| `clear()` | Erases everything; takes effect after a restart |

### `clk`, `backlight` and `touch`
| Function | Description |
|---|---|
| `clk::begin()`, `clk::valid()`, `clk::local()` | Starts NTP, whether the time is known, local time |
| `backlight::begin()`, `backlight::update(allowDim)`, `backlight::dimmed()` | Starts, adjusts and reports the dimming |
| `touch::begin()`, `touch::tapped(x, y)` | Starts the touch panel; true once per press |

## Adapting it

- **Another stop:** change the `id` in `kUrl` in `src/api.cpp`. Stop ids can be
  looked up at `https://transport.opendata.ch/v1/locations?query=<name>`. Then
  replace the table in `src/lines.cpp`.
- **Other lines:** edit the table in `src/lines.cpp` and set `kCount` in
  `include/lines.h`. The checklist has room for 12. Lines that are not in the table
  are never shown.
- **Another city:** adjust `displayName()` in `src/api.cpp`, which shortens stop
  names the way VBZ does.
- **Night hours and brightness:** constants at the top of `src/backlight.cpp`.

## Credits

- Timetable data: [transport.opendata.ch](https://transport.opendata.ch/)
- LED font: based on
  [vbz-fahrgastinformation](https://github.com/sschueller/vbz-fahrgastinformation)
  by Stefan Schüller, see [LICENSES.md](LICENSES.md)
- Libraries: TFT_eSPI, XPT2046_Touchscreen, WiFiManager, QRCode, ArduinoJson

This is a private project and not affiliated with VBZ or ZVV.
