# Controller & Input Support

`ps2-native-recomp` supports two input modes configurable at runtime from the **Quick Menu (`F1`)** and persisted in `keys.ini`:

1. **Keyboard + Mouse** (`keyboard_mouse`) — The default. The keyboard, the mouse and a connected controller work together as the DualShock 2 on Port 1.
2. **Controller** (`controller`) — Maps a selected `SDL_GameController` device (DualSense, DualShock 4, Xbox, Switch Pro, etc.) to DualShock 2 Port 1 with full button and trigger rebinding. The keyboard and the mouse stay out of the game (the keyboard still works the Quick Menu).

---

## Quick Menu Controls UI

Open the Quick Menu at any time with **`F1`** and select **Change Keys**.

### Unified 2-Column Binding Table & Device Selector

- **Input mode row**: Cycles between `< Keyboard + Mouse | Controller >` and saves `input_mode` immediately to `keys.ini`.
- **Controller selector row** (shown in `Controller` mode): Displays the active Port 1 device (`< Name (1/N) >`, or `None detected` if no controller is connected). Switching Port 1 updates `controller_port1_guid` and `controller_port1_name` without disturbing controllers assigned to Ports 2–4. Hotplugging (`SDL_CONTROLLERDEVICEADDED` / `SDL_CONTROLLERDEVICEREMOVED`) automatically reconnects the saved GUID when available.
- **2-Column Table** (`Action | Keyboard/Mouse | Controller`): Shown in both `Keyboard + Mouse` and `Controller` modes so you can inspect and rebind either column side by side. The stick directions and Roll show `-` in the Controller column: the controller's own sticks do these, so they take no button.


### Live 3-Second Countdown Capture

Click any cell in the **Keyboard / Mouse** or **Controller** column to start a 3-second live capture:

- The active cell displays `Press input... (3)` → `(2)` → `(1)`.
- Pressing a valid key/mouse button (or controller button/axis/trigger) binds it immediately and persists the change to `keys.ini`.
- **Conflict resolution**: If the chosen input is already bound to another action, the two actions swap bindings automatically.
- **Reserved keys**: Program hotkeys (`F1`, `F2`, `F5`, `F8`, `F9`, `F11`) cannot be bound to game actions, and neither can the controller's Guide / Xbox / PS button, which opens the Quick Menu.
- **Cancel**: Wait for the 3-second countdown to expire, press `Esc`, or click outside the active cell.


### Restore Defaults Confirmation Popup

Clicking **Restore Defaults** opens a centered modal confirmation dialog:

> **Restore default bindings for the current mode? Are you sure?**  
> `[ Yes ]`  `[ Cancel ]`

Confirming puts back the bindings the active mode uses (`Keyboard + Mouse`: the keys and the controller's buttons; `Controller`: the controller's buttons) and writes the updated `keys.ini`.


---

## Steering Wheel

A program started with `PS2_PAD_PROFILE=wheel` has the entry **Steering wheel** in the Quick Menu, also on **`F6`**. The page has a line for each action: steering left and right, accelerator, brake, then the buttons. It shows what each line uses now and how far it is pressed.

- **Ask for all, one after the other** goes through the lines; `Enter` on a line asks for that one. The question stands in the picture. Steering is taken when it is held still for a moment, a pedal also when it went to the floor and came back, a button when it is pressed. Meanwhile the line shows what the game receives. Buttons, the directions of a hat and further pedals (a clutch) count.
- `Space` leaves a line as it is, `Delete` empties it, `Esc` stops.
- The page finds a way on, whatever the devices are like: what is down already (a gear lever, a rotary switch) is left out, every wait has an end, and the furthest place counts. So an axis that never rests, a wheel that does not turn back by itself or a pedal that does not come back all the way do not stop it. When something is plugged in or pulled out, the same line is asked for again.
- The page names the devices it found, and the log lists them with their axes and buttons (`[wheel] found`).
- The page says when something is used twice, refuses the steering as a pedal, and tells when the wheel is not plugged in.

The choices are in `wheel.ini` beside `keys.ini`. A `wheel.ini` of the released versions is read. The file is written in two parts: first what a released version understands (steering, both pedals, L1, R1, Circle, Cross and Start), then everything. So the wheel also works after going back to a released version. If that version saves its own setup, only those nine lines are left.

Without more information the lines have the names of the console's buttons. A game names them in one table, `PS2_WHEEL_ACTIONS`:

```
PS2_WHEEL_ACTIONS=up|Gear up|12;down|Gear down|11;look|Look back|10;accept|Accept (menus)|15|menu
```

Each part is `word|label|button|where`. The numbers of the buttons and what `where` can be are explained at the top of `host/wheel.hpp`. `menu` and places in memory need a profile that knows when the player drives (`wheel::player_drives`).

---

## Sticks and Triggers

F1 has a page "Sticks and triggers" (`host/analog_feel.hpp`). Changes count at once and go into `keys.ini`:

| Line | Values | What it does |
|---|---|---|
| `trigger_start` | 0 to 50 (percent) | Up to here a trigger does nothing |
| `trigger_end` | 60 to 100 (percent) | From here on it is fully pressed |
| `stick_dead_zone` | `original`, 0 to 30 (percent) | The part of the left stick's way that does nothing when you steer |
| `stick_response` | 0 to 100 (percent) | 0 is the game's own curve, 100 is in proportion to the stick |

Many games ignore the first part of the stick's way and raise the rest to a power. The last two lines need these numbers, because they work against them: `PS2_PAD_STICK_CURVE=34,2` says that a game ignores 34 of 127 steps and squares the rest. Measure them for each game. Without them the menu shows the triggers only, and the stick reaches the game as before. The keyboard, the mouse and the wheel layout are never changed.

`left_stick` (`original`, `small`, `direct`) is the line of Enthusia Professional Racing 1.0.1. It counts where the two stick lines are missing, and F1 keeps it up to date where it can say the same.

## `keys.ini` Schema

All input settings are stored in `keys.ini` alongside existing video and mouse options. Legacy `keys.ini` files without the new keys remain fully compatible and fall back to defaults.

### Mode & Device Keys

| Key | Values | Default | Description |
|---|---|---|---|
| `input_mode` | `keyboard_mouse`, `controller` | `keyboard_mouse` | Active Port 1 input mode |
| `controller_port1_guid` | SDL joystick GUID hex string | *(empty)* | Preferred `SDL_GameController` GUID for Port 1 |
| `controller_port1_name` | Device display name | *(empty)* | Human-readable fallback label for Port 1 |

### Controller Binding Keys (`pad_*`)

Each DualShock 2 action supports a `pad_<action>` entry in `keys.ini`:

- **Buttons**: `a`, `b`, `x`, `y`, `back`, `start`, `leftstick`, `rightstick`, `leftshoulder`, `rightshoulder`, `dpup`, `dpdown`, `dpleft`, `dpright`
- **Axes / Triggers**: `axis:<name>+` or `axis:<name>-` (e.g., `axis:lefttrigger+`, `axis:righttrigger+`, `axis:leftx-`, `axis:lefty+`)
- **Unbound**: `none`

Example snippet:

```ini
input_mode = controller
controller_port1_guid = 030000004c050000e60c000000010000
controller_port1_name = DualSense Wireless Controller

pad_cross = a
pad_circle = b
pad_square = x
pad_triangle = y
pad_l1 = leftshoulder
pad_r1 = rightshoulder
pad_l2 = axis:lefttrigger+
pad_r2 = axis:righttrigger+
pad_l3 = leftstick
pad_r3 = rightstick
pad_start = start
pad_select = back
```

### `pad_buttons` of earlier versions

The first releases of the games had one line for the eight buttons that can be swapped:

```ini
pad_buttons = Circle, Cross, Square, Triangle, L1, R1, L3, R3
```

It says what A, B, X, Y, the left and right shoulder button and the left and right stick button do, in this order. Each of the eight names has to stand there once, else the line is ignored with a message. The engine reads it as the `pad_` lines above, so a player who moves to a newer version keeps the buttons. A `pad_` line of its own wins wherever it stands, and F1 writes those. (R: Racing Evolution's own menu still writes `pad_buttons`; there the later line counts.)

F1 keeps this line up to date beside the `pad_` lines, because the released versions read nothing else (Auto Modellista has always read `pad_` lines). It is written when the file has one already or when the buttons are not the usual ones. A choice that the line cannot say, such as Cross on a trigger, leaves it as it was; a released version then has the buttons of the last order that it could say.

---

## Testing

Test targets in `CMakeLists.txt`:

- `ps2keymaptest` (`tests/keymap_input_mode.cpp`) — `keys.ini` `input_mode`, `controller_port1_*`, and `pad_*` binding tests (requires `PS2_GENERATED` and SDL2).
- `ps2quickmenuinputtest` (`tests/quickmenu_input_test.cpp`) — Quick Menu controls page, 3-second countdown capture, Restore Defaults popup, and K+M vs controller isolation tests (requires `PS2_GENERATED` and SDL2).
- `PS2_PAD_PROFILE=wheel ps2padtest` — the steering wheel page with a virtual wheel and pedals: every line asked for, refusals, a new start, driving and menus, a `wheel.ini` of the released versions, the new file read by the released reader (`tests/released_wheel.hpp`), unplugging.
- `ps2wheelpagetest` (`tests/wheel_page.cpp`) — the steering wheel page with 16 made-up wheels and pedals that do not behave as in a textbook, and which devices count as a wheel. No window and no game.
- `ps2padtest` (`host/pad_test.cpp`) — virtual controllers through the window's code: remapping, both modes, two controllers of the same model unplugged and plugged in again.
