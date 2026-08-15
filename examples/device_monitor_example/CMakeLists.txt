add_executable(device_monitor_example_app
    device_monitor_example.c
)

target_link_libraries(device_monitor_example_app PRIVATE
    device_monitor
)