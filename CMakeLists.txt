cmake_minimum_required(VERSION 3.18.1)
project("menu")

add_library(menu SHARED main.cpp)

find_library(log-lib log)
find_library(egl-lib EGL)
find_library(gles-lib GLESv3)

target_link_libraries(menu ${log-lib} ${egl-lib} ${gles-lib})
