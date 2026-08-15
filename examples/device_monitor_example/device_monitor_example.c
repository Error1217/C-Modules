#include "device_monitor.h"

#include <stdio.h>
#include <unistd.h>
#include <errno.h>

void on_js_event(struct Device *device, enum DeviceType type, const char *devnode, uint32_t events, void *user_data);
void on_mouse_event(struct Device *device, enum DeviceType type, const char *devnode, uint32_t events, void *user_data);

int main()
{
    DeviceMonitor_t *monitor = device_monitor_new(1024);
    if (!monitor)
    {
        fprintf(stderr, "[Main] Failed to create device_monitor!\n");
        return -1;
    }
    device_monitor_register_callback(monitor, DEV_TYPE_JOYSTICK, on_js_event, NULL);
    device_monitor_register_callback(monitor, DEV_TYPE_MOUSE, on_mouse_event, NULL);

    device_monitor_loop(monitor, -1);

    return 0;
}

void on_js_event(struct Device *device, enum DeviceType type, const char *devnode, uint32_t events, void *user_data)
{
    if (!device)
    {
        return;
    }
    struct input_event input;
    bool has_input = device_get_input(device, &input);
    if (!has_input)
    {
        return;
    }

    printf("[JOYSTICK] type:%d, code: %d, value: %d, sec: %d, usec: %d\n", input.type, input.code, input.value, input.time.tv_sec, input.time.tv_usec);
}

void on_mouse_event(struct Device *device, enum DeviceType type, const char *devnode, uint32_t events, void *user_data)
{
    if (!device)
    {
        return;
    }
    struct input_event input;
    bool has_input = device_get_input(device, &input);
    if (!has_input)
    {
        return;
    }

    if (input.type == EV_ABS || input.type == EV_REL)
    {
        if (input.code == ABS_X || input.code == REL_X)
        {
            printf("  [MOUSE] HORIZONTAL: %d\n", input.value);
        }
        else if (input.code == ABS_Y || input.code == REL_Y)
        {
            printf("  [MOUSE] VERTICAL: %d\n", input.value);
        }
    }

    if (input.type == EV_KEY)
    {
        if (input.code == BTN_LEFT)
        {
            printf("  [MOUSE] LEFT BUTTON: %d\n", input.value);
        }
        else if (input.code == BTN_RIGHT)
        {
            printf("  [MOUSE] RIGHT BUTTON: %d\n", input.value);
        }
        else if (input.code == BTN_MIDDLE)
        {
            printf("  [MOUSE] MIDDLE BUTTON: %d\n", input.value);
        }
    }

    if (input.type == EV_SYN)
    {
        printf("-------------- SYN_REPORT ------------\n");
    }
}