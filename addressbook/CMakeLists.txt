cmake_minimum_required(VERSION 3.16)

project(addressbook
    VERSION 1.0.0
    DESCRIPTION "Config-driven table + dynamic form + multi-backend persistence demo"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

if(MSVC)
    # 源码含中文字符串字面量，MSVC 需要 UTF-8 源字符集
    add_compile_options(/utf-8)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)

# ----------------------------------------------------------------------------
# recordframework：与业务无关的通用框架（模型 / 校验 / 存储 / ViewModel / 表单 / 窗口 / 应用入口）
#   addressbook 业务只提供 config/addressbook.json、config/addressbook.seed.json 与极简 main.cpp
# ----------------------------------------------------------------------------
add_library(recordframework STATIC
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
    framework/view/record_manager_window.h
    framework/view/record_manager_window.cpp
    framework/app/record_config.h
    framework/app/record_config.cpp
    framework/app/record_app.h
    framework/app/record_app.cpp
    framework/app/record_app_autotest.cpp
)
add_library(RecordFramework::RecordFramework ALIAS recordframework)

target_compile_features(recordframework PUBLIC cxx_std_17)
target_include_directories(recordframework PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/framework>
)
target_link_libraries(recordframework PUBLIC Qt6::Widgets Qt6::Sql)

# ----------------------------------------------------------------------------
# addressbook 可执行程序
# ----------------------------------------------------------------------------
add_executable(addressbook src/main.cpp)
target_link_libraries(addressbook PRIVATE recordframework)
target_compile_definitions(addressbook PRIVATE
    ADDRESSBOOK_DEFAULT_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/config/addressbook.json"
)

# 将配置复制到可执行文件旁，便于拷贝整个构建目录后直接运行
add_custom_command(TARGET addressbook POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/config"
        "$<TARGET_FILE_DIR:addressbook>/config"
)

option(ADDRESSBOOK_BUILD_TESTS "Build addressbook / framework unit tests" ON)
if(ADDRESSBOOK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
