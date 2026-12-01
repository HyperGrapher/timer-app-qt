find_package(Qt6 REQUIRED COMPONENTS Test)

# The tests compile the C++ classes directly; they need Qt Qml only for the QML
# registration macros in the headers.
function(timertool_add_test name)
    qt_add_executable(${name} ${name}.cpp ${ARGN})
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(${name} PRIVATE Qt6::Core Qt6::Network Qt6::Qml Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

timertool_add_test(tst_appsettings ${PROJECT_SOURCE_DIR}/src/app/AppSettings.cpp)
timertool_add_test(tst_singleinstance ${PROJECT_SOURCE_DIR}/src/app/SingleInstance.cpp)

qt_add_executable(tst_recurrence tst_recurrence.cpp)
target_link_libraries(tst_recurrence PRIVATE timertool_core Qt6::Test)
add_test(NAME tst_recurrence COMMAND tst_recurrence)

qt_add_executable(tst_store tst_store.cpp)
target_link_libraries(tst_store PRIVATE timertool_core Qt6::Test)
add_test(NAME tst_store COMMAND tst_store)

qt_add_executable(tst_scheduler tst_scheduler.cpp)
target_link_libraries(tst_scheduler PRIVATE timertool_core Qt6::Test)
add_test(NAME tst_scheduler COMMAND tst_scheduler)

qt_add_executable(tst_validation tst_validation.cpp)
target_link_libraries(tst_validation PRIVATE timertool_core Qt6::Test)
add_test(NAME tst_validation COMMAND tst_validation)

qt_add_executable(tst_models tst_models.cpp
    ${PROJECT_SOURCE_DIR}/src/app/TimerModel.cpp
    ${PROJECT_SOURCE_DIR}/src/app/AlarmModel.cpp)
target_include_directories(tst_models PRIVATE ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/src/app)
target_link_libraries(tst_models PRIVATE timertool_core Qt6::Qml Qt6::Test)
add_test(NAME tst_models COMMAND tst_models)
