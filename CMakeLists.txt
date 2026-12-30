cmake_minimum_required(VERSION 3.21)
project(CabinFever LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra)

add_library(core STATIC
  core/bus.cpp core/protocol.cpp core/cabin_model.cpp
  core/climate_controller.cpp core/rig.cpp core/scenario.cpp
  core/virtual_car.cpp core/crash_test.cpp)
target_include_directories(core PUBLIC core)

if(NOT EMSCRIPTEN)   # the browser only gets the screen
add_executable(climate_node node/main.cpp)
target_link_libraries(climate_node PRIVATE core)
add_executable(crash_tester fuzz/main.cpp)
target_link_libraries(crash_tester PRIVATE core)

enable_testing()
foreach(t test_foundation test_controller)
  add_executable(${t} tests/${t}.cpp)
  target_link_libraries(${t} PRIVATE core)
  add_test(NAME ${t} COMMAND ${t})
endforeach()
endif()

# The screen is skipped if Qt is missing, so the tests still build without it.
find_package(Qt6 QUIET COMPONENTS Quick)
if(Qt6_FOUND)
  set(CMAKE_AUTOMOC ON)
  qt_add_executable(cabin_screen ui/main.cpp ui/climate_client.h ui/climate_client.cpp)
  foreach(f Main CarView PillButton History EngineerView)
    set_source_files_properties(ui/${f}.qml PROPERTIES QT_RESOURCE_ALIAS ${f}.qml)
  endforeach()
  qt_add_qml_module(cabin_screen URI CabinFever VERSION 1.0 RESOURCE_PREFIX "/"
    QML_FILES ui/Main.qml ui/CarView.qml ui/PillButton.qml ui/History.qml ui/EngineerView.qml)
  qt_add_resources(cabin_screen fonts PREFIX "/" BASE ui FILES
    ui/fonts/Inter-Light.otf ui/fonts/Inter-Regular.otf ui/fonts/Inter-Medium.otf)
  target_link_libraries(cabin_screen PRIVATE core Qt6::Quick)
else()
  message(STATUS "Qt 6 not found: building everything except the screen")
endif()
