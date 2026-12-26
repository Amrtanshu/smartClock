cmake_minimum_required(VERSION 3.16)
project(Chloe LANGUAGES CXX)

find_package(Qt5 5.15 REQUIRED COMPONENTS Quick Network Sql)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CHLOE_STORAGE_SOURCES
    src/infrastructure/storage/Database.cpp
    src/infrastructure/storage/CalendarStore.cpp
)
set(CHLOE_POMODORO_SOURCES
    src/services/PomodoroService.cpp
    src/services/PomodoroService.h
    src/services/SettingsService.cpp
    src/services/SettingsService.h
    src/infrastructure/hardware/BuzzerController.cpp
    src/infrastructure/hardware/BuzzerController.h
)
set(CHLOE_TASK_SOURCES
    src/infrastructure/google/GoogleTasksClient.cpp
    src/infrastructure/google/GoogleTasksClient.h
    src/infrastructure/storage/TaskRepository.cpp
    src/models/TaskListModel.cpp
    src/models/TaskListModel.h
    src/models/TaskModel.cpp
    src/models/TaskModel.h
    src/services/TaskService.cpp
    src/services/TaskService.h
)
set(CHLOE_ALARM_SOURCES
    src/services/AlarmSchedule.cpp
    src/services/AlarmService.cpp
    src/services/AlarmService.h
    src/models/AlarmModel.cpp
    src/models/AlarmModel.h
    src/infrastructure/storage/AlarmRepository.cpp
)
add_executable(chloe
    src/main.cpp
    src/app/Application.cpp
    src/services/ClockService.cpp
    src/services/ClockService.h
    src/services/CalendarService.cpp
    src/services/CalendarService.h
    src/services/EventNotifications.cpp
    src/services/EventNotifications.h
    src/models/CalendarModel.cpp
    src/models/CalendarModel.h
    src/infrastructure/google/GoogleAuth.cpp
    src/infrastructure/google/GoogleAuth.h
    src/infrastructure/google/GoogleCalendarClient.cpp
    src/infrastructure/google/GoogleCalendarClient.h
    ${CHLOE_STORAGE_SOURCES}
    ${CHLOE_POMODORO_SOURCES}
    ${CHLOE_TASK_SOURCES}
    ${CHLOE_ALARM_SOURCES}
    resources/resources.qrc
)
set_target_properties(chloe PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(chloe PRIVATE Qt5::Quick Qt5::Network Qt5::Sql)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt5 5.15 REQUIRED COMPONENTS Test)
    add_executable(calendar_tests
        tests/CalendarTests.cpp
        src/services/EventNotifications.cpp
        src/infrastructure/hardware/BuzzerController.cpp
        ${CHLOE_ALARM_SOURCES}
        src/services/CalendarService.cpp
        ${CHLOE_STORAGE_SOURCES}
        src/models/CalendarModel.cpp
        src/infrastructure/google/GoogleAuth.cpp
        src/infrastructure/google/GoogleCalendarClient.cpp
    )
    target_include_directories(calendar_tests PRIVATE src)
    set_target_properties(calendar_tests PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    target_link_libraries(calendar_tests PRIVATE Qt5::Test Qt5::Network Qt5::Sql)
    add_test(NAME calendar_unit_tests COMMAND calendar_tests)

    add_executable(pomodoro_tests tests/PomodoroTests.cpp ${CHLOE_POMODORO_SOURCES})
    target_include_directories(pomodoro_tests PRIVATE src)
    set_target_properties(pomodoro_tests PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    target_link_libraries(pomodoro_tests PRIVATE Qt5::Test)
    add_test(NAME pomodoro_unit_tests COMMAND pomodoro_tests)

    add_executable(task_tests
        tests/TaskTests.cpp
        src/infrastructure/storage/Database.cpp
        src/infrastructure/google/GoogleAuth.cpp
        ${CHLOE_TASK_SOURCES}
    )
    target_include_directories(task_tests PRIVATE src)
    set_target_properties(task_tests PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    target_link_libraries(task_tests PRIVATE Qt5::Test Qt5::Network Qt5::Sql)
    add_test(NAME task_unit_tests COMMAND task_tests)

    add_executable(alarm_tests
        tests/AlarmTests.cpp
        src/infrastructure/storage/Database.cpp
        src/infrastructure/hardware/BuzzerController.cpp
        ${CHLOE_ALARM_SOURCES}
    )
    target_include_directories(alarm_tests PRIVATE src)
    set_target_properties(alarm_tests PROPERTIES
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
    )
    target_link_libraries(alarm_tests PRIVATE Qt5::Test Qt5::Sql)
    add_test(NAME alarm_unit_tests COMMAND alarm_tests)
endif()
