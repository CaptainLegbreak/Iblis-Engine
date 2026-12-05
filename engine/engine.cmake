# Iblis Engine's own build pieces, included by the top-level CMakeLists.txt (Iblis-64's) when this file exists.

# The platform layer itself (SDL 3 video, settings) is Iblis-64's (its CMakeLists.txt builds IblisPlatform from
# engine/platform/SdlVideo.cpp and Settings.cpp); the engine adds its mod support to it.
target_sources(IblisPlatform PRIVATE ${CMAKE_SOURCE_DIR}/engine/platform/Mods.cpp)
# The engine's own crash log (docs/ENGINE_CRASHLOG.md): a static object that installs itself, so it goes into the exe
# directly (in a library nothing would pull it in).
target_sources(Game PRIVATE ${CMAKE_SOURCE_DIR}/engine/platform/CrashLog.cpp)
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/platform/CrashLog.cpp PROPERTIES COMPILE_OPTIONS "/O2;/EHsc;/W3")
