# docs/experiments

这里保存的是项目开发过程中的**调研性验证程序**，不是库的一部分，也不参与 CMake 构建。保留它们是为了记录结论、方便日后复查。

## windowstatedemo.cpp

验证：顶层窗口「最大化 / 还原 / 最小化」状态变化时，子控件如何感知。结论：

1. `QEvent::WindowStateChange` 只发给顶层窗口，子控件、孙子控件的 `changeEvent` 收不到；
2. 子控件把 `eventFilter` 装到 `window()`（顶层窗口）上，可以收到 `WindowStateChange`，且收到事件时 `window()->isMaximized()` 已经是新状态；
3. 子控件也可以连接 `window()->windowHandle()` 的 `QWindow::windowStateChanged` 信号。

## windowstatehubdemo.cpp

在上一结论的基础上演示一个可复用的「窗口状态聚合」封装，供多个子控件共享同一个顶层窗口状态监听。

## 手动编译

这两个程序只依赖 `Qt6::Widgets`，可以单独编译运行：

```bash
# 以 macOS + Homebrew Qt 为例，按本机 Qt 路径调整 CMAKE_PREFIX_PATH
c++ -std=c++17 windowstatedemo.cpp -o windowstatedemo \
    $(pkg-config --cflags --libs Qt6Widgets) -fPIC
./windowstatedemo
```
