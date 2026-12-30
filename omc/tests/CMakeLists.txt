find_package(Qt6 REQUIRED COMPONENTS Test)

add_executable(tst_omc tst_omc.cpp)
target_link_libraries(tst_omc PRIVATE omc_core Qt6::Test)
target_compile_definitions(tst_omc PRIVATE
    OMC_CONFIG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../config/omc.json"
)
add_test(NAME tst_omc COMMAND tst_omc)
set_tests_properties(tst_omc PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
