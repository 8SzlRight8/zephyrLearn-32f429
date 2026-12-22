cmake_minimum_required(VERSION 3.20.0)

# Generate build/compile_commands.json so clangd can resolve Zephyr headers and
# macros (used by the IDE for go-to-definition / macro jump).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(zephy_pro_app LANGUAGES C)

target_sources(app PRIVATE src/main.c)
