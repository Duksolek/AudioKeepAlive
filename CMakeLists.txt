cmake_minimum_required(VERSION 3.20)

project(AudioKeepAlive)

set(CMAKE_CXX_STANDARD 20)

find_package(PkgConfig REQUIRED)
pkg_check_modules(PIPEWIRE REQUIRED libpipewire-0.3)

add_executable(AudioKeepAlive
        src/main.cpp
        src/Logger.cpp
        src/Logger.h
        src/KeepAlive.cpp
        src/KeepAlive.h
)

target_include_directories(AudioKeepAlive PRIVATE ${PIPEWIRE_INCLUDE_DIRS})

target_link_libraries(AudioKeepAlive
        ${PIPEWIRE_LIBRARIES}
)