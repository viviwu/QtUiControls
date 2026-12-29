cmake_minimum_required(VERSION 3.16)

project(QtUiControls
    VERSION 0.1.0
    DESCRIPTION "iOS-style lightweight Qt Widgets control library"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

if(MSVC)
    # 源码含中文字符串字面量，MSVC 需要 UTF-8 源字符集
    add_compile_options(/utf-8)
endif()

# 作为子目录被 add_subdirectory 引入时，默认只构建库本身
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(QTUICONTROLS_IS_TOP_LEVEL ON)
else()
    set(QTUICONTROLS_IS_TOP_LEVEL OFF)
endif()

option(QTUICONTROLS_BUILD_EXAMPLES "Build example applications" ${QTUICONTROLS_IS_TOP_LEVEL})
option(QTUICONTROLS_BUILD_TESTS "Build unit tests (requires Qt6::Test)" ${QTUICONTROLS_IS_TOP_LEVEL})
option(QTUICONTROLS_INSTALL "Generate install and CMake package export rules" ${QTUICONTROLS_IS_TOP_LEVEL})

find_package(Qt6 REQUIRED COMPONENTS Widgets)

# ----------------------------------------------------------------------------
# QUControl：自定义 Qt Widgets 控件库（静态库）
#   - QUControl/ ：自绘类组件（QU 前缀，qu_xxx.h / qu_xxx.cpp）
#   - QssWidgets/：QSS 类组件（自带 qss 样式与资源文件，如 qsswitch.h/.cpp + qsswitch.qrc + assets/）
# ----------------------------------------------------------------------------
add_library(QUControl STATIC
    QUControl/qu_switch.h
    QUControl/qu_switch.cpp
    QUControl/qu_switch_button.h
    QUControl/qu_switch_button.cpp
    QUControl/qu_segment_control.h
    QUControl/qu_segment_control.cpp
    QUControl/qu_dialog.h
    QUControl/qu_dialog.cpp
    QUControl/qu_notice_dialog.h
    QUControl/qu_notice_dialog.cpp
    QUControl/qu_input_dialog.h
    QUControl/qu_input_dialog.cpp
    QUControl/qu_control.qrc
    QssWidgets/qsswitch.h
    QssWidgets/qsswitch.cpp
    QssWidgets/qsswitch.qrc
)
add_library(QtUiControls::QUControl ALIAS QUControl)

target_compile_features(QUControl PUBLIC cxx_std_17)
target_include_directories(QUControl PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/QUControl>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/QssWidgets>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/QtUiControls/QUControl>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/QtUiControls/QssWidgets>
)
target_link_libraries(QUControl PUBLIC Qt6::Widgets)
set_target_properties(QUControl PROPERTIES
    EXPORT_NAME QUControl
    POSITION_INDEPENDENT_CODE ON
)

# ----------------------------------------------------------------------------
# 示例与测试（仅顶层构建时默认开启）
# ----------------------------------------------------------------------------
if(QTUICONTROLS_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(QTUICONTROLS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ----------------------------------------------------------------------------
# 安装与 CMake 包导出：find_package(QtUiControls) -> QtUiControls::QUControl
# ----------------------------------------------------------------------------
if(QTUICONTROLS_INSTALL)
    set(QTUICONTROLS_CMAKE_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/QtUiControls")

    install(TARGETS QUControl
        EXPORT QtUiControlsTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
    install(DIRECTORY QUControl/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/QtUiControls/QUControl
        FILES_MATCHING PATTERN "*.h"
    )
    install(DIRECTORY QssWidgets/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/QtUiControls/QssWidgets
        FILES_MATCHING PATTERN "*.h"
    )

    install(EXPORT QtUiControlsTargets
        FILE QtUiControlsTargets.cmake
        NAMESPACE QtUiControls::
        DESTINATION ${QTUICONTROLS_CMAKE_DIR}
    )

    configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/QtUiControlsConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/QtUiControlsConfig.cmake
        INSTALL_DESTINATION ${QTUICONTROLS_CMAKE_DIR}
    )
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/QtUiControlsConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/QtUiControlsConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/QtUiControlsConfigVersion.cmake
        DESTINATION ${QTUICONTROLS_CMAKE_DIR}
    )
endif()
