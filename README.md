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
| `QUSwitchButton` | `QUSwitch` | `paintEvent` 自绘（复用 `paintSwitch` 画开关 + 自绘标题） | 开关固定 52×30，宽度随标题自适应 | 160ms 滑块滑动 | `qu_switch_button.h` |
| `QUSegmentControl` | `QWidget` | `paintEvent` 自绘 | 默认高 32，宽度等分；高度可调、圆角按比例缩放 | 180ms 滑块滑动 | `qu_segment_control.h` |
| `QSSwitch` | `QCheckBox` | QSS + SVG 滑块 | 固定 46×26 | 无 | `qsswitch.h` |
| `QUDialog` | `QDialog` | 无边框自绘（圆角白卡 + 1px 细边框、自绘标题栏与按钮） | 固定宽 400（< 480），最小高 200（长高比 2:1） | 无 | `qu_dialog.h` |
| `QUNoticeDialog` | `QUDialog` | 标题 + 内容标签 + 底部按钮（Alert 单按钮 / Confirm 双按钮） | 400×200 起，随换行文本自适应增高 | 无 | `qu_notice_dialog.h` |
| `QUInputDialog` | `QUDialog` | 说明 + 输入框（普通 / 登录密码 / 确认密码） | 400×221（密码 400×267） | 无 | `qu_input_dialog.h` |

## 截图

| 开关：`QUSwitch`（自绘）与 `QSSwitch`（QSS） | 带标题开关：`QUSwitchButton` | 分段控件：`QUSegmentControl` |
| --- | --- | --- |
| ![switch](docs/images/switch.png) | ![switch button](docs/images/switch_button.png) | ![segment](docs/images/segment.png) |

| 通知弹窗：`QUNoticeDialog`（Confirm） | 多行内容左对齐 | HTML 富文本内容 |
| --- | --- | --- |
| ![confirm](docs/images/dialog_confirm.png) | ![multiline left](docs/images/dialog_alert_multiline_left.png) | ![rich](docs/images/dialog_alert_rich.png) |

| 输入弹窗：`QUInputDialog`（普通输入） | 登录密码（输入框收窄居中） | 确认密码（二次确认） |
| --- | --- | --- |
| ![input](docs/images/dialog_input_normal.png) | ![password](docs/images/dialog_password.png) | ![confirm password](docs/images/dialog_confirm_password.png) |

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
- `QUSwitchButton`：`QUControl/qu_switch_button.h` + `qu_switch_button.cpp`（依赖 `qu_switch.h` / `qu_switch.cpp`）
- `QUSegmentControl`：`QUControl/qu_segment_control.h` + `qu_segment_control.cpp`
- `QSSwitch`：`QssWidgets/qsswitch.h` + `qsswitch.cpp` + `qsswitch.qrc` + `assets/`（需要开启 `CMAKE_AUTORCC`，静态库场景下资源初始化已在构造函数内处理）
- 弹窗系列 `QUDialog` / `QUNoticeDialog` / `QUInputDialog`：`QUControl/qu_dialog.h/.cpp` + `qu_notice_dialog.h/.cpp` + `qu_input_dialog.h/.cpp`（**纯代码实现，无 `.qrc`、无 `assets/`、无任何外部资源依赖**；标题图标由使用方通过 `setIcon()` 提供，密码框小眼睛图标由代码自绘）

头文件可直接平铺包含：

```cpp
#include "qu_switch.h"
#include "qu_switch_button.h"
#include "qu_segment_control.h"
#include "qsswitch.h"
#include "qu_dialog.h"
#include "qu_notice_dialog.h"
#include "qu_input_dialog.h"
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

### QUSwitchButton —— 带标题的开关

```cpp
auto *sb = new QUSwitchButton("开启通知", this);        // 默认关闭，标题在开关右侧
auto *on = new QUSwitchButton("深色模式", true, this);  // 默认开启
sb->setTextPosition(QUSwitchButton::TextLeft);          // 标题移到开关左侧（设置列表排版）
sb->setTextSpacing(8);                                  // 开关与标题间距，默认 10px
sb->setTextColor(QColor("#1d1d1f"));                    // 标题颜色，默认 #1d1d1f
sb->setText("新标题");                                  // 继承自 QAbstractButton，自动重新布局
connect(sb, &QAbstractButton::toggled, this, [](bool on) { /* ... */ });
```

- 继承 `QUSwitch`：点击 / 空格键切换、滑块动画、`setOnColor()` / `setOffColor()` / `setAnimationDuration()` 全部沿用；整块区域（含标题）都可点击。
- 尺寸：开关固定 52×30 垂直居中；`sizeHint()` = 52 + 间距 + 标题宽度，高度取 `max(30, 文字高度)`；宽度不够时标题按 `Qt::ElideRight` 显示省略号。
- 禁用态：开关 45% 透明，标题自动变灰 `#a1a1a6`。
- 局限：仅支持纯文本标题（不支持图标 / 富文本）；开关本身不随控件高度缩放，需要缩放开关请直接用 `QUSwitch`。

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

### QUDialog / QUNoticeDialog / QUInputDialog —— 无边框弹窗系列

```cpp
// 通知弹窗：Alert 单按钮 / Confirm 双按钮
QUNoticeDialog dlg(parent);
dlg.setMode(QUNoticeDialog::Mode::Confirm);
dlg.setTitle("删除项目");
dlg.setContent("删除后无法恢复，确定要删除「项目周报」吗？");
dlg.setAcceptText("删除");
if (dlg.exec() == QDialog::Accepted) { /* ... */ }

// 也可以直接用静态便捷函数（阻塞式）
QUNoticeDialog::alert(parent, "保存成功", "你的更改已保存到本地。");
bool ok = QUNoticeDialog::confirm(parent, "删除项目", "删除后无法恢复，确定要删除吗？", "删除");

// 多行长文本左对齐、HTML 富文本
dlg.setContentAlignment(Qt::AlignLeft);                 // 默认 Qt::AlignHCenter 居中
dlg.setContentFormat(Qt::AutoText);                     // 默认自动识别 HTML；可设 Qt::RichText / Qt::PlainText
dlg.setContent("<p><b>同步完成</b>，共处理 <span style=\"color:#0A84FF\">128</span> 个文件。</p>");
dlg.setIcon(style()->standardIcon(QStyle::SP_MessageBoxInformation)); // 可选标题图标，默认无图标

// 输入弹窗：Normal / Password / ConfirmPassword
QUInputDialog input(parent);
input.setMode(QUInputDialog::Mode::ConfirmPassword);
input.setTitle("设置密码");
input.setLabelText("请设置新密码，长度不少于 6 位");
input.setMinimumLength(6);
if (input.exec() == QDialog::Accepted) {
    const QString pwd = input.text();            // 密码原文
}
const QString name = QUInputDialog::getText(parent, "新建文件夹", "文件夹名称", "未命名文件夹");
const QString pwd  = QUInputDialog::getPassword(parent, "登录验证", "请输入登录密码");
```

- 外观：纯无边框扁平卡片——窗口尺寸 == 14px 圆角白卡尺寸（1px 细边框 `rgba(0,0,0,34)`），没有投影和透明外边距；自绘标题栏（**默认无图标**，标题默认居中可 `setTitleAlignment(Qt::AlignLeft)`、右上角关闭按钮默认禁用）。
- 标题图标：不预置任何图标资源；需要时用 `setIcon(style()->standardIcon(QStyle::SP_MessageBoxInformation))` 等自行设置（同时写入 `windowIcon()`），`setIcon(QIcon())` 恢复无图标。图标可直接用 Qt 内置的 `QStyle::standardIcon()` 或系统/主题图标。
- 尺寸规范：卡片宽固定 400（< 480），最小高 200 → 短文本 Alert / Confirm 正好 400×200 = 2:1；内容换行增多时高度自适应增长（长高比不会超过 3:1），多行文本在标题与按钮之间垂直居中。
- 按钮：底部按钮**等距均分**（按钮间距 == 按钮到左右边缘的间距）；主按钮（蓝色）为默认按钮，Enter / Return 触发；关闭按钮禁用时 Esc 不关闭，启用后 Esc / 点关闭按钮 → `reject()`；按住标题栏可拖动。
- 定位：显示时自动居中于父窗口；无父窗口时居中于光标所在屏幕。
- 内容：支持 `\n` 与自动换行、左对齐 / 居中、HTML 富文本（加粗、颜色、列表等），高度随内容同步自适应。
- 输入校验：普通输入非空（纯空白视为空）；密码非空且满足 `setMinimumLength()`；确认密码还需两次一致。失败时红框 + 红字提示并聚焦出错字段，不关闭弹窗；密码框带小眼睛切换明文（`QLineEdit::setEchoMode(Password)` 只负责圆点回显，小眼睛是额外的明文切换开关，图标由 `QPainter` 代码自绘，不依赖资源文件），普通输入带清除按钮。
- 输入框宽度：普通模式占满内容区 352；密码模式收窄为 260 并水平居中（两侧留白更大，说明文字同步居中），可用 `setFieldWidth()` 自定义。
- 注意：弹窗作为父窗口子对象会继承父窗口样式表，父窗口 QSS 请使用限定选择器（如 `#objectName { ... }`），不要写无选择器的 `background` 规则。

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
- `SwitchButtonDemo`：`QUSwitchButton` 的默认排版、标题在左、自定义间距/颜色与动态改标题
- `SegmentControlDemo`：`QUSegmentControl` 的基本用法、尺寸、状态与动态增删分段
- `DialogDemo`：`QUNoticeDialog` / `QUInputDialog` 全部弹窗变体（Alert、Confirm、长文本换行、左对齐、HTML 富文本、普通输入、登录密码、确认密码等）
- `CheckBoxWrapDemo`：Qt 原生 `QCheckBox` 多行文本行为调研（不依赖 `QUControl` 库）

每个示例都支持：

```bash
QT_QPA_PLATFORM=offscreen ./build/examples/SwitchDemo --shot /tmp/switch.png   # 离屏截图
QT_QPA_PLATFORM=offscreen ./build/examples/SwitchDemo --autotest              # 程序化点击自测
```

单元测试覆盖 `QUSwitch`、`QUSwitchButton`、`QSSwitch`、`QUSegmentControl`、`QUDialog` / `QUNoticeDialog` / `QUInputDialog` 的默认值、点击/键盘交互、信号、动画结束状态、动态增删分段、尺寸计算、绘制结果、弹窗尺寸规范与按钮均分、居中、换行与富文本高度、输入校验与密码框宽度等，共 35 项。

## 目录结构

```text
QtUiControls/
├── QUControl/            # 自绘类组件（QU 前缀，qu_xxx.h / qu_xxx.cpp；纯代码，无资源文件）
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

- 自绘组件统一 `QU<Name>` 命名，文件为 `qu_xxx.h` / `qu_xxx.cpp`，**不携带资源文件**（图标用代码自绘，或由使用方通过 `setIcon()` 传入 Qt 内置 / 系统图标）；QSS 组件放在 `QssWidgets/`，自带 `.qrc` 与 `assets/`（`QSSwitch` 为历史命名，不走 `QU` 前缀）。
- 头文件用 `#pragma once`，顶部注释写清用法、默认值与局限。
- 仅 QSS 组件使用 `.qrc` 与独立资源前缀；静态库资源在控件构造里用 `Q_INIT_RESOURCE(<qrc 基名>)` 初始化。
- 新增组件时把源文件追加到根 `CMakeLists.txt` 的 `QUControl` 目标列表，并补充单元测试与示例。

## 路线图

- 补充更多常用控件（按钮、复选框、进度指示等），保持「少而精」
- 暗色主题支持
- 英文界面示例与更多文档
- 根据需求评估 Qt 5 兼容

## 贡献

欢迎提 Issue 和 Pull Request。提交前请确保 `ctest` 全部通过，并为新组件补充单元测试与 README 说明。

## 许可证

[MIT](LICENSE)
