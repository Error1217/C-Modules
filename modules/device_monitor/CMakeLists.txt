pkg_check_modules(LIBUDEV REQUIRED libudev)

add_library(device_monitor STATIC
    device_monitor.c
)

target_include_directories(device_monitor PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${LIBUDEV_INCLUDE_DIRS}
)

target_link_libraries(device_monitor PUBLIC
    ${LIBUDEV_LIBRARIES}
)