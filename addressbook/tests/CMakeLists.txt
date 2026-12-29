find_package(Qt6 REQUIRED COMPONENTS Test)

function(add_record_test target source)
    add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE recordframework Qt6::Test)
    target_compile_definitions(${target} PRIVATE
        ADDRESSBOOK_CONFIG_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../config"
    )
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endfunction()

add_record_test(tst_recordframework tst_recordframework.cpp)
add_record_test(tst_addressbook tst_addressbook.cpp)
