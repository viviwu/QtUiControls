cmake_minimum_required(VERSION 3.16)

project(omc
    VERSION 2.0.0
    DESCRIPTION "CSP-OMC operation & maintenance client rebuilt on the recordframework architecture"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(MSVC)
    # 源码含中文字符串字面量，MSVC 需要 UTF-8 源字符集
    add_compile_options(/utf-8)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql Network)

# ----------------------------------------------------------------------------
# 复用 QtUiControls 的 QUControl 控件库（弹窗 / 开关 / 分段控件）
#   作为子目录引入时默认只构建库本身，不构建示例、测试与安装规则
# ----------------------------------------------------------------------------
set(QTUICONTROLS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(QTUICONTROLS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(QTUICONTROLS_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/.." "${CMAKE_BINARY_DIR}/qt_uicontrols")

option(OMC_FAKE_DATA_MODE "启用 FAKE_DATA_MODE：在 OmcApiClient 响应处注入本地 RecordRepository 模拟数据，不访问网络" OFF)

# ----------------------------------------------------------------------------
# omc_core：配置驱动的记录框架（framework/）+ OMC 配置 / 存储 / 视图
# ----------------------------------------------------------------------------
add_library(omc_core STATIC
    framework/model/field.h
    framework/model/field.cpp
    framework/model/record_schema.h
    framework/model/record_schema.cpp
    framework/model/record_validator.h
    framework/model/record_validator.cpp
    framework/model/record_lifecycle.h
    framework/model/record_lifecycle.cpp
    framework/model/record_search.h
    framework/model/record_search.cpp
    framework/model/record_table_model.h
    framework/model/record_table_model.cpp
    framework/storage/csv_codec.h
    framework/storage/csv_codec.cpp
    framework/storage/record_repository.h
    framework/storage/record_repository.cpp
    framework/storage/sqlite_record_repository.h
    framework/storage/sqlite_record_repository.cpp
    framework/storage/json_record_repository.h
    framework/storage/json_record_repository.cpp
    framework/storage/csv_record_repository.h
    framework/storage/csv_record_repository.cpp
    framework/viewmodel/record_view_model.h
    framework/viewmodel/record_view_model.cpp
    framework/view/record_form_widget.h
    framework/view/record_form_widget.cpp
    framework/view/record_edit_dialog.h
    framework/view/record_edit_dialog.cpp
    framework/view/record_table_delegate.h
    framework/view/record_table_delegate.cpp
    framework/view/record_theme.h
    framework/view/record_theme.cpp
    framework/app/record_config.h
    framework/app/record_config.cpp
    src/app/omc_config.h
    src/app/omc_config.cpp
    src/app/omc_store.h
    src/app/omc_store.cpp
    src/net/omc_api_client.h
    src/net/omc_api_client.cpp
    src/net/omc_remote_repository.h
    src/net/omc_remote_repository.cpp
    src/rbac/rbac_service.h
    src/rbac/rbac_service.cpp
    src/rbac/rbac_change_preview.h
    src/rbac/rbac_change_preview.cpp
    src/rbac/rbac_permission_selector.h
    src/rbac/rbac_permission_selector.cpp
    src/rbac/rbac_role_editor.h
    src/rbac/rbac_role_editor.cpp
    src/rbac/rbac_user_role_editor.h
    src/rbac/rbac_user_role_editor.cpp
    src/view/omc_theme.h
    src/view/omc_theme.cpp
    src/view/login_window.h
    src/view/login_window.cpp
    src/view/site_manager_dialog.h
    src/view/site_manager_dialog.cpp
    src/view/role_permission_dialog.h
    src/view/role_permission_dialog.cpp
    src/view/child_record_picker.h
    src/view/child_record_picker.cpp
    src/view/relation_picker.h
    src/view/relation_picker.cpp
    src/view/omc_dashboard.h
    src/view/omc_dashboard.cpp
    src/view/omc_module_page.h
    src/view/omc_module_page.cpp
    src/view/omc_main_window.h
    src/view/omc_main_window.cpp
    resources/omc_resources.qrc
)
target_include_directories(omc_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/framework
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(omc_core PUBLIC Qt6::Widgets Qt6::Sql Qt6::Network QUControl)
if(OMC_FAKE_DATA_MODE)
    target_sources(omc_core PRIVATE
        src/net/omc_fake_backend.h
        src/net/omc_fake_backend.cpp
    )
    target_compile_definitions(omc_core PUBLIC FAKE_DATA_MODE)
endif()

# ----------------------------------------------------------------------------
# omc 可执行程序
# ----------------------------------------------------------------------------
add_executable(omc
    src/main.cpp
    src/app/omc_app.h
    src/app/omc_app.cpp
    src/app/omc_autotest.cpp
)
target_link_libraries(omc PRIVATE omc_core)
target_compile_definitions(omc PRIVATE
    OMC_DEFAULT_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/config/omc.json"
)

# 将配置复制到可执行文件旁，便于拷贝整个构建目录后直接运行
add_custom_command(TARGET omc POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/config"
        "$<TARGET_FILE_DIR:omc>/config"
)

option(OMC_BUILD_TESTS "Build OMC unit tests" ON)
if(OMC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
