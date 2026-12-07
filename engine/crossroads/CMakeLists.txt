# Crossroads, the lobby server (docs/CROSSROADS.md): a program of its own, with no game source or game files.
# Standalone:  cmake -S engine/crossroads -B build-crossroads && cmake --build build-crossroads
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(Crossroads CXX)
endif()
add_executable(crossroads ${CMAKE_CURRENT_LIST_DIR}/Main.cpp ${CMAKE_CURRENT_LIST_DIR}/Server.cpp ${CMAKE_CURRENT_LIST_DIR}/Crossroads.cpp)
target_compile_features(crossroads PRIVATE cxx_std_17)
if(WIN32)
    target_link_libraries(crossroads PRIVATE ws2_32)
endif()
