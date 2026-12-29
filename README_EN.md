# QtUiControls

English | [简体中文](README.md)

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Qt 6](https://img.shields.io/badge/Qt-6-41CD52.svg)

A lightweight iOS-style control library for Qt Widgets. Pure C++, zero third-party dependencies (only `Qt6::Widgets`), everything bundled in a single static library `QUControl`.

## Components

| Class | Base | Implementation | Size | Animation | Header |
| --- | --- | --- | --- | --- | --- |
| `QUSwitch` | `QAbstractButton` | Custom `paintEvent` | 52×30 by default, scales proportionally to any size | 160 ms knob slide | `qu_switch.h` |
| `QUSwitchButton` | `QUSwitch` | Custom `paintEvent` (reuses `paintSwitch` for the switch, paints the title itself) | Switch fixed at 52×30, width fits the title | 160 ms knob slide | `qu_switch_button.h` |
| `QUSegmentControl` | `QWidget` | Custom `paintEvent` | 32 px high by default, equal-width segments; adjustable height, corners scale | 180 ms thumb slide | `qu_segment_control.h` |
| `QSSwitch` | `QCheckBox` | QSS + SVG knob | Fixed 46×26 | None | `qsswitch.h` |
| `QUDialog` | `QDialog` | Frameless custom-painted dialog (rounded white card + 1 px border, custom title bar and buttons) | Fixed width 400 (< 480), min height 200 (2:1 aspect) | None | `qu_dialog.h` |
| `QUNoticeDialog` | `QUDialog` | Title + content label + bottom buttons (Alert single button / Confirm two buttons) | 400×200 and up, grows with wrapped text | None | `qu_notice_dialog.h` |
| `QUInputDialog` | `QUDialog` | Label + line edit (Normal / Password / ConfirmPassword) | 400×221 (password 400×267) | None | `qu_input_dialog.h` |

## Screenshots

| Switches: `QUSwitch` (custom-painted) and `QSSwitch` (QSS) | Switch with title: `QUSwitchButton` | Segmented control: `QUSegmentControl` |
| --- | --- | --- |
| ![switch](docs/images/switch.png) | ![switch button](docs/images/switch_button.png) | ![segment](docs/images/segment.png) |

| Notice dialog: `QUNoticeDialog` (Confirm) | Left-aligned multi-line content | HTML rich-text content |
| --- | --- | --- |
| ![confirm](docs/images/dialog_confirm.png) | ![multiline left](docs/images/dialog_alert_multiline_left.png) | ![rich](docs/images/dialog_alert_rich.png) |

| Input dialog: `QUInputDialog` (normal) | Password (narrow centered field) | Confirm password |
| --- | --- | --- |
| ![input](docs/images/dialog_input_normal.png) | ![password](docs/images/dialog_password.png) | ![confirm password](docs/images/dialog_confirm_password.png) |

> Screenshots are rendered offscreen by the example programs in `examples/`.

## Quick Start

Requirements: C++17, CMake 3.16+, Qt 6 (only `Qt6::Widgets`; developed and verified with Qt 6.11 on macOS). Tests additionally require `Qt6::Test`.

### Option 1: Add as a subdirectory (recommended)

```cmake
add_subdirectory(third_party/QtUiControls)
target_link_libraries(myapp PRIVATE QtUiControls::QUControl)
```

> On CMake 3.16 / 3.17 link against `QUControl` directly; on CMake ≥ 3.18 you can use the namespaced alias `QtUiControls::QUControl`.

When included as a subdirectory, only the library itself is built by default — examples, tests and install rules are skipped.

### Option 2: Install and use `find_package`

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/qt
cmake --build build
cmake --install build --prefix /path/to/prefix
```

```cmake
find_package(QtUiControls 0.1 REQUIRED)
target_link_libraries(myapp PRIVATE QtUiControls::QUControl)
```

### Option 3: Copy the sources

Every control is a self-contained pair of files:

- `QUSwitch`: `QUControl/qu_switch.h` + `qu_switch.cpp`
- `QUSwitchButton`: `QUControl/qu_switch_button.h` + `qu_switch_button.cpp` (depends on `qu_switch.h` / `qu_switch.cpp`)
- `QUSegmentControl`: `QUControl/qu_segment_control.h` + `qu_segment_control.cpp`
- `QSSwitch`: `QssWidgets/qsswitch.h` + `qsswitch.cpp` + `qsswitch.qrc` + `assets/` (requires `CMAKE_AUTORCC`; resource initialization for static libraries is handled inside the constructor)
- Dialog family `QUDialog` / `QUNoticeDialog` / `QUInputDialog`: `QUControl/qu_dialog.h/.cpp` + `qu_notice_dialog.h/.cpp` + `qu_input_dialog.h/.cpp` (**pure code — no `.qrc`, no `assets/`, no external resource dependency**; the title icon is supplied by the caller via `setIcon()`, and the password eye toggle is painted in code)

Headers are included directly by name:

```cpp
#include "qu_switch.h"
#include "qu_switch_button.h"
#include "qu_segment_control.h"
#include "qsswitch.h"
#include "qu_dialog.h"
#include "qu_notice_dialog.h"
#include "qu_input_dialog.h"
```

## Usage

### QUSwitch — iOS-style switch

```cpp
auto *sw = new QUSwitch(this);          // off by default, 52×30
auto *on = new QUSwitch(true, this);    // on by default
sw->setFixedSize(68, 38);               // repaints proportionally at any size
sw->setOnColor(QColor("#0a84ff"));      // track color when on, default #34C759
connect(sw, &QAbstractButton::toggled, this, [](bool checked) { /* ... */ });
```

- Inherits `QAbstractButton`: click / Space toggling, `isChecked()`, `toggled(bool)` and `setEnabled()` all keep native Qt behavior.
- `setAnimationDuration(0)` disables the animation; the disabled state is painted at 45% opacity.

### QUSwitchButton — switch with a title

```cpp
auto *sb = new QUSwitchButton("Notifications", this);        // off by default, title on the right
auto *on = new QUSwitchButton("Dark Mode", true, this);      // on by default
sb->setTextPosition(QUSwitchButton::TextLeft);               // title on the left (settings-list style)
sb->setTextSpacing(8);                                       // gap between switch and title, default 10 px
sb->setTextColor(QColor("#1d1d1f"));                         // title color, default #1d1d1f
sb->setText("New title");                                    // inherited from QAbstractButton, relayouts automatically
connect(sb, &QAbstractButton::toggled, this, [](bool on) { /* ... */ });
```

- Inherits `QUSwitch`: click / Space toggling, knob animation and `setOnColor()` / `setOffColor()` / `setAnimationDuration()` all carry over; the whole area including the title is clickable.
- Sizing: the switch is fixed at 52×30 and vertically centered; `sizeHint()` = 52 + spacing + title width, height = `max(30, text height)`; titles that do not fit are elided with `Qt::ElideRight`.
- Disabled state: switch at 45% opacity, title turns grey `#a1a1a6`.
- Limitations: plain-text titles only (no icons / rich text); the switch does not scale with widget height — use `QUSwitch` directly if you need a scaled switch.

### QUSegmentControl — iOS-style segmented control

```cpp
auto *seg = new QUSegmentControl(this);
seg->addSegment("All");
seg->addSegment("Active");
seg->addSegment("Done");
seg->setCurrentIndex(0);                 // -1 (no selection) by default, matching UISegmentedControl
connect(seg, &QUSegmentControl::currentChanged, this, [](int index) { /* ... */ });
```

- Interaction: mouse click, Left/Right arrow keys (no wrap-around at the ends); the selected segment is marked by a white thumb that slides on change; a focus ring appears when focused via Tab.
- Sizing: 32 px high by default, overridable with `setFixedWidth` / `setFixedHeight`; segments always share the width equally and corners, thumb and separators scale with height.
- Dynamic editing: `addSegment` / `insertSegment` / `removeSegment` / `clear` / `setSegmentText`; `currentChanged` is also emitted when insertion/removal shifts the selected index.
- Limitations: text-only segments (no icons); individual segments cannot be disabled.

### QSSwitch — QSS-based switch

```cpp
auto *sw = new QSSwitch(this);          // off by default, 46×26
connect(sw, &QCheckBox::toggled, this, [](bool checked) { /* ... */ });
sw->setOnColor(QColor("#0a84ff"));      // change theme color (regenerates the stylesheet)
```

- How it works: a `QCheckBox` subclass whose `::indicator` is the track and whose `image` overlays an SVG knob (resource prefix `:/QUControl/qsswitch`).
- Differences from `QUSwitch`: no slide animation; track and knob are fixed at 46×26 (QSS `image` does not scale); the widget ships its own stylesheet, which overrides global QSS rules for `::indicator`.

### QUDialog / QUNoticeDialog / QUInputDialog — frameless dialog family

```cpp
// Notice dialog: Alert (single button) / Confirm (two buttons)
QUNoticeDialog dlg(parent);
dlg.setMode(QUNoticeDialog::Mode::Confirm);
dlg.setTitle("Delete project");
dlg.setContent("This cannot be undone. Delete \"Weekly report\"?");
dlg.setAcceptText("Delete");
if (dlg.exec() == QDialog::Accepted) { /* ... */ }

// Blocking convenience helpers
QUNoticeDialog::alert(parent, "Saved", "Your changes have been saved locally.");
bool ok = QUNoticeDialog::confirm(parent, "Delete project", "This cannot be undone.", "Delete");

// Multi-line left-aligned content and HTML rich text
dlg.setContentAlignment(Qt::AlignLeft);      // default Qt::AlignHCenter
dlg.setContentFormat(Qt::AutoText);          // auto-detects HTML; or Qt::RichText / Qt::PlainText
dlg.setContent("<p><b>Sync complete</b>: <span style=\"color:#0A84FF\">128</span> files processed.</p>");
dlg.setIcon(style()->standardIcon(QStyle::SP_MessageBoxInformation)); // optional title icon; none by default

// Input dialog: Normal / Password / ConfirmPassword
QUInputDialog input(parent);
input.setMode(QUInputDialog::Mode::ConfirmPassword);
input.setTitle("Set password");
input.setLabelText("New password, at least 6 characters");
input.setMinimumLength(6);
if (input.exec() == QDialog::Accepted) {
    const QString pwd = input.text();        // plain-text password
}
const QString name = QUInputDialog::getText(parent, "New folder", "Folder name", "Untitled");
const QString pwd  = QUInputDialog::getPassword(parent, "Sign in", "Enter your password");
```

- Look: flat frameless card — the window size equals the 14 px rounded white card (1 px border `rgba(0,0,0,34)`), no drop shadow and no transparent margins; custom-painted title bar (**no icon by default**, centered title by default or `setTitleAlignment(Qt::AlignLeft)`, close button disabled by default).
- Title icon: no bundled icon resources; set one yourself when needed, e.g. `setIcon(style()->standardIcon(QStyle::SP_MessageBoxInformation))` (which also sets `windowIcon()`), and `setIcon(QIcon())` removes it. Use Qt's built-in `QStyle::standardIcon()` or system/theme icons.
- Size rules: fixed width 400 (< 480), minimum height 200 — short Alert / Confirm dialogs are exactly 400×200 = 2:1; height grows with wrapped content (aspect ratio never exceeds 3:1) and multi-line text is vertically centered between title and buttons.
- Buttons: evenly distributed (gap between buttons == gap to the card edges); the primary (blue) button is the default and responds to Enter / Return; with the close button disabled Esc does nothing, once enabled Esc / clicking close rejects; drag the title bar to move the dialog.
- Positioning: centered on the parent window when shown; centered on the screen under the cursor when there is no parent.
- Content: `\n` and automatic word wrap, left / center alignment, HTML rich text (bold, colors, lists) with height adapting immediately.
- Validation: Normal requires non-blank text; Password requires non-empty and at least `setMinimumLength()` characters; ConfirmPassword additionally requires both fields to match. Failures show a red border + red message and focus the offending field without closing. Password fields have an eye toggle to reveal the plain text (`QLineEdit::setEchoMode(Password)` only masks the input; the eye is an extra reveal switch painted in code with `QPainter`, no resource files), Normal fields have a clear button.
- Field width: Normal spans the full content area (352); password modes use a compact 260-wide field centered horizontally (larger symmetric side whitespace, label centered too); customize with `setFieldWidth()`.
- Note: a dialog parented to a widget inherits its stylesheet — use qualified selectors (e.g. `#objectName { ... }`) on parent windows and avoid unqualified `background` rules.

## Building, Tests and Examples

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/qt
cmake --build build
ctest --test-dir build --output-on-failure
```

| Option | Default (top-level) | Description |
| --- | --- | --- |
| `QTUICONTROLS_BUILD_EXAMPLES` | `ON` | Build the example programs in `examples/` |
| `QTUICONTROLS_BUILD_TESTS` | `ON` | Build the unit tests in `tests/` (requires `Qt6::Test`) |
| `QTUICONTROLS_INSTALL` | `ON` | Generate install and CMake package export rules |

Examples live in `build/examples/`:

- `SwitchDemo`: side-by-side comparison of `QUSwitch` and `QSSwitch`
- `SwitchButtonDemo`: `QUSwitchButton` with the default layout, left-side titles, custom spacing/color and dynamic `setText`
- `SegmentControlDemo`: basic usage, sizing, states and dynamic segment editing for `QUSegmentControl`
- `DialogDemo`: all dialog variants of `QUNoticeDialog` / `QUInputDialog` (Alert, Confirm, wrapped long text, left alignment, HTML rich text, normal input, password, confirm password, …)
- `CheckBoxWrapDemo`: research on native `QCheckBox` multi-line text behavior (does not use `QUControl`)

Every example supports:

```bash
QT_QPA_PLATFORM=offscreen ./build/examples/SwitchDemo --shot /tmp/switch.png   # offscreen screenshot
QT_QPA_PLATFORM=offscreen ./build/examples/SwitchDemo --autotest              # scripted click self-test
```

The unit tests (35 cases) cover defaults, mouse/keyboard interaction, signals, end state of animations, dynamic segment editing, size hints and painting results for `QUSwitch`, `QUSwitchButton`, `QSSwitch` and `QUSegmentControl`, plus the dialog family: size rules and even button distribution, centering, wrapping and rich-text height, input validation and password field width.

## Repository Layout

```text
QtUiControls/
├── QUControl/            # custom-painted controls (QU prefix, qu_xxx.h / qu_xxx.cpp; pure code, no resource files)
├── QssWidgets/           # QSS-based controls (xxx.h/.cpp + xxx.qrc + assets/)
├── examples/             # example programs (also used for manual verification)
├── tests/                # Qt Test unit tests
├── cmake/                # CMake package config template
├── docs/
│   ├── images/           # README screenshots
│   └── experiments/      # research programs and findings (not built)
├── CMakeLists.txt
├── LICENSE
└── README.md / README_EN.md
```

## Conventions

- Custom-painted controls use the `QU<Name>` prefix and `qu_xxx.h` / `qu_xxx.cpp` files and ship **no resource files** (icons are painted in code or passed in by the caller via `setIcon()` using Qt built-in / system icons). QSS-based controls live in `QssWidgets/` with their own `.qrc` and `assets/` (`QSSwitch` is a legacy name that does not follow the `QU` prefix).
- Headers use `#pragma once` and document usage, defaults and limitations at the top.
- Only QSS-based controls use `.qrc` with a dedicated resource prefix; static-library resources are initialized in the constructor via `Q_INIT_RESOURCE(<qrc base name>)`.
- To add a control, append its sources to the `QUControl` target in the root `CMakeLists.txt`, and add unit tests plus an example.

## Roadmap

- More common controls (buttons, checkboxes, progress indicators), keeping the library small and polished
- Dark theme support
- English UI examples and more documentation
- Evaluate Qt 5 compatibility based on demand

## Contributing

Issues and pull requests are welcome. Please make sure `ctest` passes and add unit tests and README notes for new controls.

## License

[MIT](LICENSE)
