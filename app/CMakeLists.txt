include_directories(include ../hal/include)
file(GLOB MY_SOURCES "src/*.c")
add_executable(sleep_clock ${MY_SOURCES})

target_link_libraries(sleep_clock PRIVATE hal)

add_custom_command(TARGET sleep_clock POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$ENV{HOME}/ensc351/public/myApps"
    COMMAND "${CMAKE_COMMAND}" -E copy
        "$<TARGET_FILE:sleep_clock>"
        "$ENV{HOME}/ensc351/public/myApps/sleep_clock"
    COMMENT "Copying executable to ~/ensc351/public/myApps/sleep_clock"
)
