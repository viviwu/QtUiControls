# 示例程序：既可作为组件用法演示，也支持 --shot（离屏截图）与 --autotest（程序化点击自测）
add_executable(CheckBoxWrapDemo checkboxwrapdemo.cpp)
target_link_libraries(CheckBoxWrapDemo PRIVATE Qt6::Widgets)

add_executable(SwitchDemo switchdemo.cpp)
target_link_libraries(SwitchDemo PRIVATE QUControl)

add_executable(SwitchButtonDemo SwitchButtonDemo.cpp)
target_link_libraries(SwitchButtonDemo PRIVATE QUControl)

add_executable(SegmentControlDemo segmentcontroldemo.cpp)
target_link_libraries(SegmentControlDemo PRIVATE QUControl)

add_executable(DialogDemo dialogdemo.cpp)
target_link_libraries(DialogDemo PRIVATE QUControl)
