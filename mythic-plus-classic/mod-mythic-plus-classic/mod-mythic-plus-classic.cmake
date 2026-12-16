# Optional CMake hook. AzerothCore's modules/CMakeLists.txt includes modules/<name>/<name>.cmake if it exists.
# The module's sources (src/*.cpp) are collected automatically; nothing else is needed. Kept so the build log
# shows that the module was picked up.
message(STATUS "  mod-mythic-plus-classic: Mythic+ keystones, affixes, tiered loot and proc bonuses for Classic, Outland and Northrend dungeons and raids")
