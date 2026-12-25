# QtUiControls

[English](README_EN.md) | 简体中文

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Qt 6](https://img.shields.io/badge/Qt-6-41CD52.svg)

面向 Qt Widgets 的 iOS 风格轻量控件库：纯 C++、零第三方依赖（只需要 `Qt6::Widgets`），一个静态库 `QUControl` 引入全部组件。

## 组件一览

| 类 | 基类 | 实现方式 | 尺寸 | 动画 | 头文件 |
| --- | --- | --- | --- | --- | --- |
| `QUSwitch` | `QAbstractButton` | `paintEvent` 自绘 | 默认 52×30，任意尺寸等比缩放 | 160ms 滑块滑动 | `qu_switch.h` |
| `QUSegmentControl` | `QWidget` | `paintEvent` 自绘 | 默认高 32，宽度等分；高度可调、圆角按比例缩放 | 180ms 滑块滑动 | `qu_segment_control.h` |
| `QSSwitch` | `QCheckBox` | QSS + SVG 滑块 | 固定 46×26 | 无 | `qsswitch.h` |

## 截图

| 开关：`QUSwitch`（自绘）与 `QSSwitch`（QSS） | 分段控件：`QUSegmentControl` |
| --- | --- |
| ![switch](docs/images/switch.png) | ![segment](docs/images/segment.png) |

> 截图由 `examples/` 里的示例程序离屏渲染生成。

## 快速开始

环境要求：C++17、CMake 3.16+、Qt 6（仅 `Qt6::Widgets`；开发与验证环境为 Qt 6.11，macOS）。测试另需 `Qt6::Test`。

### 方式一：作为子目录引入（推荐）

```cmake
add_subdirectory(third_party/QtUiControls)
target_link_libraries(myapp PRIVATE QtUiControls::QUControl)
```

> CMake 3.16 / 3.17 下直接链接目标名 `QUControl`；CMake ≥ 3.18 可使用带命名空间的别名 `QtUiControls::QUControl`。

作为子目录引入时，默认只构建库本身，不会构建示例、测试，也不会生成安装规则。

### 方式二：安装后用 `find_package` 引入

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/qt
cmake --build build
cmake --install build --prefix /path/to/prefix
```

```cmake
find_package(QtUiControls 0.1 REQUIRED)
target_link_libraries(myapp PRIVATE QtUiControls::QUControl)
```

### 方式三：直接拷贝源码

每个组件都是独立的一对文件：

- `QUSwitch`：`QUControl/qu_switch.h` + `qu_switch.cpp`
- `QUSegmentControl`：`QUControl/qu_segment_control.h` + `qu_segment_control.cpp`
- `QSSwitch`：`QssWidgets/qsswitch.h` + `qsswitch.cpp` + `qsswitch.qrc` + `assets/`（需要开启 `CMAKE_AUTORCC`，静态库场景下资源初始化已在构造函数内处理）

头文件可直接平铺包含：

```cpp
#include "qu_switch.h"
#include "qu_segment_control.h"
#include "qsswitch.h"
```

## 用法示例

### QUSwitch —— iOS 风格开关

```cpp
auto *sw = new QUSwitch(this);          // 默认关闭，尺寸 52×30
auto *on = new QUSwitch(true, this);    // 默认开启
sw->setFixedSize(68, 38);               // 任意尺寸按比例重绘
sw->setOnColor(QColor("#0a84ff"));      // 选中轨道颜色，默认 #34C759
connect(sw, &QAbstractButton::toggled, this, [](bool checked) { /* ... */ });
```

- 继承 `QAbstractButton`：点击 / 空格键切换、`isChecked()`、`toggled(bool)`、`setEnabled()` 全部沿用 Qt 原生行为。
- `setAnimationDuration(0)` 可关闭动画；禁用态整体 45% 透明。

### QUSegmentControl —— iOS 风格分段控件

```cpp
auto *seg = new QUSegmentControl(this);
seg->addSegment("全部");
seg->addSegment("进行中");
seg->addSegment("已完成");
seg->setCurrentIndex(0);                 // 默认 -1（不选中），与 UISegmentedControl 一致
connect(seg, &QUSegmentControl::currentChanged, this, [](int index) { /* ... */ });
```

- 交互：鼠标点击、键盘 ←/→ 切换（到两端不循环）；选中项由白色滑块指示，切换时带滑动动画；Tab 聚焦时显示焦点环。
- 尺寸：默认高 32，可用 `setFixedWidth` / `setFixedHeight` 覆盖；分段始终等分可用宽度，圆角、滑块、分隔线按高度等比缩放。
- 动态增删：`addSegment` / `insertSegment` / `removeSegment` / `clear` / `setSegmentText`；增删导致选中项索引偏移时也会发出 `currentChanged`。
- 局限：仅支持纯文本分段（不支持图标）；不支持单独禁用某一段。

### QSSwitch —— QSS 实现的开关

```cpp
auto *sw = new QSSwitch(this);          // 默认关闭，尺寸 46×26
connect(sw, &QCheckBox::toggled, this, [](bool checked) { /* ... */ });
sw->setOnColor(QColor("#0a84ff"));      // 换主题色（内部重新生成样式表）
```

- 原理：继承 `QCheckBox`，把 `::indicator` 当作轨道，用 `image` 叠加 SVG 滑块（资源前缀 `:/QUControl/qsswitch`）。
- 与 `QUSwitch` 的差异：没有滑动动画；轨道与滑块尺寸固定 46×26（QSS 的 `image` 不缩放）；控件自带 stylesheet，对 `::indicator` 的设置会覆盖外部全局 QSS。

## 构建、测试与示例

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/qt
cmake --build build
ctest --test-dir build --output-on-failure
```

| 选项 | 默认值（顶层构建） | 说明 |
| --- | --- | --- |
| `QTUICONTROLS_BUILD_EXAMPLES` | `ON` | 构建 `examples/` 下的示例程序 |
| `QTUICONTROLS_BUILD_TESTS` | `ON` | 构建 `tests/` 下的单元测试（需要 `Qt6::Test`） |
| `QTUICONTROLS_INSTALL` | `ON` | 生成安装与 CMake 包导出规则 |

示例程序位于 `build/examples/`：

- `SwitchDemo`：`QUSwitch` 与 `QSSwitch` 两种开关的用法对比
- `SegmentControlDemo`：`QUSegmentControl` 的基本用法、尺寸、状态与动态增删分段
- `CheckBoxWrapDemo`：Qt 原生 `QCheckBox` 多行文本行为调研（不依赖 `QUControl` 库）

每个示例都支持：

```bash
QT_QPA_PLATFORM=offscreen ./build/examples/SwitchDemo --shot /tmp/switch.png   # 离屏截图
QT_QPA_PLATFORM=offscreen ./build/examples/SwitchDemo --autotest              # 程序化点击自测
```

单元测试覆盖 `QUSwitch`、`QSSwitch`、`QUSegmentControl` 的默认值、点击/键盘交互、信号、动画结束状态、动态增删分段与尺寸计算，共 20 项。

## 目录结构

```text
QtUiControls/
├── QUControl/            # 自绘类组件（QU 前缀，qu_xxx.h / qu_xxx.cpp）
├── QssWidgets/           # QSS 类组件（xxx.h/.cpp + xxx.qrc + assets/）
├── examples/             # 示例程序（同时作为手工验收用例）
├── tests/                # Qt Test 单元测试
├── cmake/                # CMake 包配置模板
├── docs/
│   ├── images/           # README 截图
│   └── experiments/      # 调研性验证程序与结论（不参与构建）
├── CMakeLists.txt
├── LICENSE
└── README.md / README_EN.md
```

## 约定

- 自绘组件统一 `QU<Name>` 命名，文件为 `qu_xxx.h` / `qu_xxx.cpp`；QSS 组件放在 `QssWidgets/`，自带 `.qrc` 与 `assets/`（`QSSwitch` 为历史命名，不走 `QU` 前缀）。
- 头文件用 `#pragma once`，顶部注释写清用法、默认值与局限。
- 每个组件单独 `.qrc`、独立资源前缀；静态库资源在控件构造里用 `Q_INIT_RESOURCE(<qrc 基名>)` 初始化。
- 新增组件时把源文件（含 `.qrc`）追加到根 `CMakeLists.txt` 的 `QUControl` 目标列表，并补充单元测试与示例。

## 路线图

- 补充更多常用控件（按钮、复选框、进度指示等），保持「少而精」
- 暗色主题支持
- 英文界面示例与更多文档
- 根据需求评估 Qt 5 兼容

## 贡献

欢迎提 Issue 和 Pull Request。提交前请确保 `ctest` 全部通过，并为新组件补充单元测试与 README 说明。

## 许可证

[MIT](LICENSE)
