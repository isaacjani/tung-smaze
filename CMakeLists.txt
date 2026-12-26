cmake_minimum_required(VERSION 3.21)
project(TungsMaze VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Prefer upstream CMake package configs (vcpkg/Homebrew), with pkg-config
# fallbacks for Linux distributions that ship only .pc metadata.
find_package(SDL2 CONFIG QUIET)
find_package(SDL2_ttf CONFIG QUIET)
find_package(SDL2_mixer CONFIG QUIET)

if(TARGET SDL2::SDL2)
    set(TUNGSMAZE_SDL_TARGET SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
    set(TUNGSMAZE_SDL_TARGET SDL2::SDL2-static)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    set(TUNGSMAZE_SDL_TARGET PkgConfig::SDL2)
endif()

if(TARGET SDL2_ttf::SDL2_ttf)
    set(TUNGSMAZE_TTF_TARGET SDL2_ttf::SDL2_ttf)
elseif(TARGET SDL2_ttf::SDL2_ttf-static)
    set(TUNGSMAZE_TTF_TARGET SDL2_ttf::SDL2_ttf-static)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2_TTF REQUIRED IMPORTED_TARGET SDL2_ttf)
    set(TUNGSMAZE_TTF_TARGET PkgConfig::SDL2_TTF)
endif()

if(TARGET SDL2_mixer::SDL2_mixer)
    set(TUNGSMAZE_MIXER_TARGET SDL2_mixer::SDL2_mixer)
elseif(TARGET SDL2_mixer::SDL2_mixer-static)
    set(TUNGSMAZE_MIXER_TARGET SDL2_mixer::SDL2_mixer-static)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2_MIXER REQUIRED IMPORTED_TARGET SDL2_mixer)
    set(TUNGSMAZE_MIXER_TARGET PkgConfig::SDL2_MIXER)
endif()

if(WIN32)
    # SDL2's WinMain shim expects the Windows GUI subsystem.
    add_executable(TungsMaze WIN32 src/main.c)
else()
    add_executable(TungsMaze src/main.c)
endif()

if(APPLE)
    set_target_properties(TungsMaze PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "Tung's Maze"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.tungsmaze.game"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    )
endif()

if(TARGET SDL2::SDL2main)
    target_link_libraries(TungsMaze PRIVATE SDL2::SDL2main)
endif()

target_link_libraries(TungsMaze PRIVATE
    ${TUNGSMAZE_SDL_TARGET}
    ${TUNGSMAZE_TTF_TARGET}
    ${TUNGSMAZE_MIXER_TARGET}
)

if(UNIX AND NOT APPLE)
    target_link_libraries(TungsMaze PRIVATE m)
endif()

if(MSVC)
    target_compile_options(TungsMaze PRIVATE /W4)
else()
    target_compile_options(TungsMaze PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Keep assets next to the executable during local development.
add_custom_command(TARGET TungsMaze POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:TungsMaze>/assets"
    COMMENT "Copying game assets beside TungsMaze"
)

if(WIN32)
    # Copy SDL2/SDL_ttf/SDL_mixer and their discovered DLL dependencies next to the EXE.
    add_custom_command(TARGET TungsMaze POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:TungsMaze>
                "$<TARGET_FILE_DIR:TungsMaze>"
        COMMAND_EXPAND_LISTS
        COMMENT "Copying runtime DLL dependencies"
    )
endif()

if(APPLE)
    install(TARGETS TungsMaze BUNDLE DESTINATION ".")
    install(DIRECTORY assets/ DESTINATION "TungsMaze.app/Contents/Resources/assets")
else()
    install(TARGETS TungsMaze RUNTIME DESTINATION ".")
    install(DIRECTORY assets/ DESTINATION "assets")
    if(WIN32)
        install(FILES $<TARGET_RUNTIME_DLLS:TungsMaze> DESTINATION ".")
    endif()
endif()
