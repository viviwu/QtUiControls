find_package(Qt6 REQUIRED COMPONENTS Test)

add_executable(tst_qucontrol tst_qucontrol.cpp)
target_link_libraries(tst_qucontrol PRIVATE QUControl Qt6::Test)

add_test(NAME tst_qucontrol COMMAND tst_qucontrol)
set_tests_properties(tst_qucontrol PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
