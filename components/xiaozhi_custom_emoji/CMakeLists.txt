# Xiaozhi Custom Emoji Component
# 
# This component provides custom animated GIF emojis for Xiaozhi robot

# Collect all source files
file(GLOB CUSTOM_EMOJI_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")

# Check if source files were found
list(LENGTH CUSTOM_EMOJI_SOURCES SOURCE_COUNT)
if(SOURCE_COUNT EQUAL 0)
    message(WARNING "No source files found in xiaozhi_custom_emoji/src")
endif()

# Register component
idf_component_register(
    SRCS ${CUSTOM_EMOJI_SOURCES}
    INCLUDE_DIRS "include"
    REQUIRES "lvgl"
)

# Output debug information
message(STATUS "Xiaozhi Custom Emoji Component:")
message(STATUS "  Found ${SOURCE_COUNT} source files")
message(STATUS "  Include directory: ${CMAKE_CURRENT_SOURCE_DIR}/include")
