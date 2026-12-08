cmake_minimum_required(VERSION 3.18)
project(sleep_clock VERSION 1.0 DESCRIPTION "Smart Sleep & Alarm System" LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_definitions(-D_POSIX_C_SOURCE=200809L)
add_compile_options(-Wall -Werror -Wpedantic -Wextra -fdiagnostics-color)

# Uncomment to enable AddressSanitizer (requires libasan installed on target)
# add_compile_options(-fsanitize=address)
# add_link_options(-fsanitize=address)

add_compile_options(-pthread)
add_link_options(-pthread)

add_subdirectory(hal)
add_subdirectory(app)
