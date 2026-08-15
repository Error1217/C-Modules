#ifndef DEVICE_MONITOR_H
#define DEVICE_MONITOR_H

#include <stdbool.h>
#include <sys/epoll.h>
#include <fcntl.h>
#include <linux/input.h>

typedef struct DeviceMonitor DeviceMonitor_t;
typedef struct DeviceInput DeviceInput_t;

enum DeviceType
{
    DEV_TYPE_UNKNOWN = 0,
    DEV_TYPE_MOUSE,
    DEV_TYPE_KEYBOARD,
    DEV_TYPE_JOYSTICK,
    DEV_TYPE_TOUCHPAD,
    DEV_TYPE_MAX
};

struct Device
{
    int fd;
    char devnode[64];
    enum DeviceType type;
    DeviceMonitor_t *monitor;
};

typedef void (*DeviceEventCallbackFunc)(struct Device *device, enum DeviceType type, const char *devnode, uint32_t events, void *user_data);

//
DeviceMonitor_t *device_monitor_new(int max_event_len);
void device_monitor_register_callback(DeviceMonitor_t *monitor, enum DeviceType type, DeviceEventCallbackFunc cb, void *user_data);
void device_monitor_loop(DeviceMonitor_t *monitor, long timeout_ns);
void device_monitor_cleanup(DeviceMonitor_t **ctx);

bool device_get_input(struct Device *device, struct input_event *out_event);

#endif // DEVICE_MONITOR_H