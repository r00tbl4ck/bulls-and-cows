cmake_minimum_required(VERSION 3.16)
project(BullsAndCows VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(BC_BUILD_TESTS "Build the unit and UI smoke tests" ON)
option(BC_FETCH_DEPS "Download and build SDL2/SDL2_ttf when they are not installed" ON)
option(BC_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# ---------------------------------------------------------------------------
# Dependencies: SDL2 and SDL2_ttf (installed packages first, download as fallback)
# ---------------------------------------------------------------------------
find_package(SDL2 CONFIG QUIET)
find_package(SDL2_ttf CONFIG QUIET)

if(NOT (TARGET SDL2::SDL2 AND TARGET SDL2_ttf::SDL2_ttf))
  if(NOT CMAKE_CROSSCOMPILING)
    find_package(PkgConfig QUIET)
  endif()
  if(PkgConfig_FOUND)
    pkg_check_modules(BC_SDL2 QUIET IMPORTED_TARGET sdl2)
    pkg_check_modules(BC_SDL2_TTF QUIET IMPORTED_TARGET SDL2_ttf)
    if(BC_SDL2_FOUND AND BC_SDL2_TTF_FOUND)
      add_library(SDL2::SDL2 ALIAS PkgConfig::BC_SDL2)
      add_library(SDL2_ttf::SDL2_ttf ALIAS PkgConfig::BC_SDL2_TTF)
    endif()
  endif()
endif()

if(NOT (TARGET SDL2::SDL2 AND TARGET SDL2_ttf::SDL2_ttf))
  if(NOT BC_FETCH_DEPS)
    message(FATAL_ERROR "SDL2 and SDL2_ttf were not found. Install them (see README) or configure with -DBC_FETCH_DEPS=ON.")
  endif()
  message(STATUS "SDL2/SDL2_ttf not found - downloading them with FetchContent")
  include(FetchContent)
  set(CMAKE_POLICY_VERSION_MINIMUM 3.5)  # the vendored freetype still declares an old minimum
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
  set(SDL_TEST OFF CACHE BOOL "" FORCE)
  set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)
  set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
  set(SDL2TTF_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL2 URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz)
  FetchContent_Declare(SDL2_ttf URL https://github.com/libsdl-org/SDL_ttf/releases/download/release-2.22.0/SDL2_ttf-2.22.0.tar.gz)
  FetchContent_MakeAvailable(SDL2 SDL2_ttf)
endif()

# ---------------------------------------------------------------------------
# Embedded fonts (converted to C++ arrays at build time - no asset files needed)
# ---------------------------------------------------------------------------
set(GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${GEN_DIR})
set(FONT_SOURCES "")
foreach(spec "kFontRegular:NotoSans-Regular" "kFontBold:NotoSans-Bold" "kFontMono:Hack-Bold")
  string(REPLACE ":" ";" parts "${spec}")
  list(GET parts 0 sym)
  list(GET parts 1 file)
  set(in ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/${file}.subset.ttf)
  set(out ${GEN_DIR}/${sym}.cpp)
  add_custom_command(
    OUTPUT ${out}
    COMMAND ${CMAKE_COMMAND} -DINPUT=${in} -DOUTPUT=${out} -DSYMBOL=${sym} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedFile.cmake
    DEPENDS ${in} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedFile.cmake
    COMMENT "Embedding ${file}")
  list(APPEND FONT_SOURCES ${out})
endforeach()

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------
function(bc_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    if(BC_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
    if(BC_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

# Pure game logic: no SDL, no GUI.
add_library(bc_core STATIC src/core/Code.cpp src/core/Game.cpp src/core/Settings.cpp)
target_include_directories(bc_core PUBLIC src)
bc_warnings(bc_core)

# GUI + audio + application shell.
add_library(bc_app STATIC
  src/App.cpp
  src/audio/Audio.cpp
  src/ui/Backdrop.cpp
  src/ui/Gfx.cpp
  src/ui/Ui.cpp
  src/ui/Widgets.cpp
  src/ui/screens/GameScreen.cpp
  src/ui/screens/HelpScreen.cpp
  src/ui/screens/MenuScreen.cpp
  src/ui/screens/ResultScreen.cpp
  src/ui/screens/SettingsScreen.cpp
  src/ui/screens/StatsScreen.cpp
  ${FONT_SOURCES})
target_include_directories(bc_app PUBLIC src)
target_link_libraries(bc_app PUBLIC bc_core SDL2::SDL2 SDL2_ttf::SDL2_ttf)
bc_warnings(bc_app)
set_source_files_properties(${FONT_SOURCES} PROPERTIES COMPILE_OPTIONS "")

if(WIN32)
  add_executable(bullscows WIN32 src/main.cpp)
  if(TARGET SDL2::SDL2main)
    target_link_libraries(bullscows PRIVATE SDL2::SDL2main)
  endif()
else()
  add_executable(bullscows src/main.cpp)
endif()
target_link_libraries(bullscows PRIVATE bc_app)
if(MINGW)  # ship a single .exe that does not need the MinGW runtime DLLs
  target_link_options(bullscows PRIVATE -static-libgcc -static-libstdc++ -static)
endif()
bc_warnings(bullscows)

# Copy runtime DLLs next to the executable on Windows (shared SDL builds).
if(WIN32 AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.21)
  add_custom_command(TARGET bullscows POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:bullscows> $<TARGET_FILE_DIR:bullscows>
    COMMAND_EXPAND_LISTS)
endif()

install(TARGETS bullscows RUNTIME DESTINATION bin)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(BC_BUILD_TESTS)
  enable_testing()
  add_executable(core_tests tests/core_tests.cpp)
  target_link_libraries(core_tests PRIVATE bc_core)
  bc_warnings(core_tests)
  add_test(NAME core_logic COMMAND core_tests)

  add_executable(ui_smoke tests/ui_smoke.cpp)
  if(TARGET SDL2::SDL2main)
    target_link_libraries(ui_smoke PRIVATE SDL2::SDL2main)
  endif()
  target_link_libraries(ui_smoke PRIVATE bc_app)
  bc_warnings(ui_smoke)
  add_test(NAME ui_smoke COMMAND ui_smoke ${CMAKE_CURRENT_BINARY_DIR}/screenshots)
  set_tests_properties(ui_smoke PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 600)
endif()
