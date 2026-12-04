# Iblis Engine's own build pieces, included by the top-level CMakeLists.txt (Iblis-64's) when this file exists.

# SDL 3 (zlib licence), built from source as a static library. IBLIS_SDL3_SOURCE_DIR uses a local checkout instead
# of fetching the pinned release.
include(FetchContent)
set(IBLIS_SDL3_SOURCE_DIR "" CACHE PATH "A local SDL 3 source tree (empty: fetch the pinned release)")
if(IBLIS_SDL3_SOURCE_DIR)
  set(FETCHCONTENT_SOURCE_DIR_SDL3 ${IBLIS_SDL3_SOURCE_DIR})
endif()
FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.4.22 GIT_SHALLOW TRUE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(SDL3)

# The platform layer (docs/ENGINE_SDL.md). Modern code with its own options: the game's 2005 options and the link
# lists don't apply to it. The game source reaches it through Source/Include/IblisPlatform.h (engine/patches).
add_library(IblisPlatform STATIC ${CMAKE_SOURCE_DIR}/engine/platform/SdlVideo.cpp ${CMAKE_SOURCE_DIR}/engine/platform/Settings.cpp
    ${CMAKE_SOURCE_DIR}/engine/platform/Mods.cpp)
target_compile_options(IblisPlatform PRIVATE /O2 /EHsc /W3)
target_link_libraries(IblisPlatform PUBLIC SDL3::SDL3-static)

target_link_libraries(Game PRIVATE IblisPlatform)
# The engine's own crash log (docs/ENGINE_CRASHLOG.md): a static object that installs itself, so it goes into the exe
# directly (in a library nothing would pull it in).
target_sources(Game PRIVATE ${CMAKE_SOURCE_DIR}/engine/platform/CrashLog.cpp)
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/platform/CrashLog.cpp PROPERTIES COMPILE_OPTIONS "/O2;/EHsc;/W3")
if(TARGET replay_engine)
  target_link_libraries(replay_engine PRIVATE IblisPlatform)
endif()
