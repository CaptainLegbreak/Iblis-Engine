# Iblis Engine's own pieces of the Linux build (docs/LINUX.md), read by tools/linux_build.sh (Iblis-64's) when this
# file exists, as engine/engine.cmake is by the Windows build: the engine's platform files.
PLATFORM+=("$ROOT/engine/platform/Mods.cpp" "$ROOT/engine/platform/CrossroadsClient.cpp" "$ROOT/engine/platform/GameServer.cpp")
