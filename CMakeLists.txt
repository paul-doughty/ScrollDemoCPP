cmake_minimum_required(VERSION 3.16)

project(ScrollDemoCPP VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(SDL2 CONFIG QUIET)
if(TARGET SDL2::SDL2)
    set(SCROLLDEMO_SDL_TARGET SDL2::SDL2)
else()
    find_package(SDL2 QUIET)
    if(NOT SDL2_FOUND)
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(SDL2 REQUIRED sdl2)
        add_library(scrolldemo_sdl INTERFACE)
        target_include_directories(scrolldemo_sdl INTERFACE ${SDL2_INCLUDE_DIRS})
        target_link_directories(scrolldemo_sdl INTERFACE ${SDL2_LIBRARY_DIRS})
        target_link_libraries(scrolldemo_sdl INTERFACE ${SDL2_LIBRARIES})
        set(SCROLLDEMO_SDL_TARGET scrolldemo_sdl)
    else()
        add_library(scrolldemo_sdl INTERFACE)
        target_include_directories(scrolldemo_sdl INTERFACE ${SDL2_INCLUDE_DIRS})
        target_link_libraries(scrolldemo_sdl INTERFACE ${SDL2_LIBRARIES})
        set(SCROLLDEMO_SDL_TARGET scrolldemo_sdl)
    endif()
endif()

add_executable(scrolldemo
    src/main.cpp
    src/demo.cpp
    src/audio.cpp
    src/pt3_bridge.c
)

target_link_libraries(scrolldemo PRIVATE ${SCROLLDEMO_SDL_TARGET})
if(TARGET SDL2::SDL2main)
    target_link_libraries(scrolldemo PRIVATE SDL2::SDL2main)
endif()

add_custom_command(TARGET scrolldemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:scrolldemo>/assets"
)

install(TARGETS scrolldemo RUNTIME DESTINATION bin)
install(DIRECTORY assets/ DESTINATION share/scrolldemocpp/assets)

