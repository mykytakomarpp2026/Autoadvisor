cmake_minimum_required(VERSION 3.20)
project(AutoAdvisor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/utf-8 /W4 /permissive-)
  # Статичний C++ runtime: exe запускається на чужому ПК без «Visual C++ Redistributable»
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
  add_compile_options(-Wall -Wextra)
endif()

# ── Ядро + інтерфейс: без залежностей від ОС (малює в абстрактний Canvas) ──
add_library(autoadvisor_ui STATIC
  src/ui/app.cpp
  src/ui/screen_home.cpp
  src/ui/screen_select.cpp
  src/ui/screen_compare.cpp
  src/ui/screen_car.cpp
  src/ui/screen_calc.cpp)
target_include_directories(autoadvisor_ui PUBLIC src)

# ── Тести (працюють на будь-якій ОС, вікно не потрібне) ──
option(AUTOADVISOR_BUILD_TESTS "Зібрати тести" ON)
if(AUTOADVISOR_BUILD_TESTS)
  enable_testing()
  add_executable(autoadvisor_tests tests/main.cpp tests/test_core.cpp tests/test_ui.cpp)
  target_link_libraries(autoadvisor_tests PRIVATE autoadvisor_ui)
  add_test(NAME all COMMAND autoadvisor_tests)

  # допоміжний інструмент: «знімок» екрана як список команд малювання
  add_executable(dump_frame tests/dump_frame.cpp)
  target_link_libraries(dump_frame PRIVATE autoadvisor_ui)
endif()

# ── Програма для Windows (нативне вікно, GDI+) ──
if(WIN32)
  add_executable(AutoAdvisor WIN32 src/platform/win32/main.cpp)
  target_compile_definitions(AutoAdvisor PRIVATE UNICODE _UNICODE NOMINMAX)
  target_link_libraries(AutoAdvisor PRIVATE autoadvisor_ui gdiplus user32 gdi32 ole32 wininet)
  # дані й картинки кладемо поруч із exe при КОЖНІЙ збірці (щоб нові картинки не залишались «старими»)
  add_custom_target(copy_runtime_files ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE_DIR:AutoAdvisor>/data
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:AutoAdvisor>/assets)
  add_dependencies(AutoAdvisor copy_runtime_files)
endif()
