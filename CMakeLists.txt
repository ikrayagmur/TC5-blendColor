cmake_minimum_required(VERSION 3.10)
project(tc5_es C)
set(CMAKE_C_STANDARD 99)

add_executable(tc5_es
    src/main.c
)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GLFW3 REQUIRED glfw3)
target_include_directories(tc5_es PRIVATE ${GLFW3_INCLUDE_DIRS})
link_directories(${GLFW3_LIBRARY_DIRS})

target_link_libraries(tc5_es
    ${GLFW3_LIBRARIES}
    GLESv2
    m
    dl
    pthread
)