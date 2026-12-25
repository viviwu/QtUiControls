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
| `QUSegmentControl` | `QWidget` | Custom `paintEvent` | 32 px high by default, equal-width segments; adjustable height, corners scale | 180 ms thumb slide | `qu_segment_control.h` |
| `QSSwitch` | `QCheckBox` | QSS + SVG knob | Fixed 46×26 | None | `qsswitch.h` |

## Screenshots

| Switches: `QUSwitch` (custom-painted) and `QSSwitch` (QSS) | Segmented control: `QUSegmentControl` |
| --- | --- |
| ![switch](docs/images/switch.png) | ![segment](docs/images/segment.png) |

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
- `QUSegmentControl`: `QUControl/qu_segment_control.h` + `qu_segment_control.cpp`
- `QSSwitch`: `QssWidgets/qsswitch.h` + `qsswitch.cpp` + `qsswitch.qrc` + `assets/` (requires `CMAKE_AUTORCC`; resource initialization for static libraries is handled inside the constructor)

Headers are included directly by name:

```cpp
#include "qu_switch.h"
#include "qu_segment_control.h"
#include "qsswitch.h"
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
- `SegmentControlDemo`: basic usage, sizing, states and dynamic segment editing for `QUSegmentControl`
- `CheckBoxWrapDemo`: research on native `QCheckBox` multi-line text behavior (does not use `QUControl`)

Every example supports:

```bash
QT_QPA_PLATFORM=offscreen ./build/examples/SwitchDemo --shot /tmp/switch.png   # offscreen screenshot
QT_QPA_PLATFORM=offscreen ./build/examples/SwitchDemo --autotest              # scripted click self-test
```

The unit tests (20 cases) cover defaults, mouse/keyboard interaction, signals, end state of animations, dynamic segment editing and size hints for `QUSwitch`, `QSSwitch` and `QUSegmentControl`.

## Repository Layout

```text
QtUiControls/
├── QUControl/            # custom-painted controls (QU prefix, qu_xxx.h / qu_xxx.cpp)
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

- Custom-painted controls use the `QU<Name>` prefix and `qu_xxx.h` / `qu_xxx.cpp` files. QSS-based controls live in `QssWidgets/` with their own `.qrc` and `assets/` (`QSSwitch` is a legacy name that does not follow the `QU` prefix).
- Headers use `#pragma once` and document usage, defaults and limitations at the top.
- Each control has its own `.qrc` with a dedicated resource prefix; static-library resources are initialized in the constructor via `Q_INIT_RESOURCE(<qrc base name>)`.
- To add a control, append its sources (including `.qrc`) to the `QUControl` target in the root `CMakeLists.txt`, and add unit tests plus an example.

## Roadmap

- More common controls (buttons, checkboxes, progress indicators), keeping the library small and polished
- Dark theme support
- English UI examples and more documentation
- Evaluate Qt 5 compatibility based on demand

## Contributing

Issues and pull requests are welcome. Please make sure `ctest` passes and add unit tests and README notes for new controls.

## License

[MIT](LICENSE)
