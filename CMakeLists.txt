cmake_minimum_required(VERSION 3.16)
project(Chloe LANGUAGES CXX)

find_package(Qt5 5.15 REQUIRED COMPONENTS Quick)

set(CMAKE_AUTORCC ON)
add_executable(chloe
    src/main.cpp
    src/app/Application.cpp
    resources/resources.qrc
)
target_compile_features(chloe PRIVATE cxx_std_17)
set_target_properties(chloe PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(chloe PRIVATE Qt5::Quick)
