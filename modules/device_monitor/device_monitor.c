#include "device_monitor.h"
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <libudev.h>
#include <string.h>

struct CallbackEntry
{
    DeviceEventCallbackFunc cb;
    void *user_data;
};

struct DeviceMonitor
{
    int fd;
    int max_event_len;
    struct epoll_event *events;
    struct udev *udev;
    struct udev_monitor *mon;

    struct CallbackEntry callbacks[DEV_TYPE_MAX];
};

static int device_open(const char *name, int oflag);
static void device_close(struct Device **device);

static enum DeviceType identify_device_type(struct udev_device *udev);
static void scan_existing_device(DeviceMonitor_t *monitor);
static bool add_device(DeviceMonitor_t *monitor, struct Device *device);
static bool del_device(DeviceMonitor_t *monitor, struct Device *device);
static void handle_udev_hotplug(DeviceMonitor_t *monitor);

DeviceMonitor_t *device_monitor_new(int max_event_len)
{
    if (max_event_len <= 0)
    {
        return NULL;
    }

    DeviceMonitor_t *monitor = (DeviceMonitor_t *)calloc(1, sizeof(DeviceMonitor_t));
    if (!monitor)
    {
        return NULL;
    }

    monitor->fd = epoll_create1(EPOLL_CLOEXEC);
    if (monitor->fd < 0)
    {
        free(monitor);
        return NULL;
    }

    monitor->max_event_len = max_event_len;
    monitor->events = (struct epoll_event *)calloc(max_event_len, sizeof(struct epoll_event));
    if (!monitor->events)
    {
        close(monitor->fd);
        free(monitor);
        return NULL;
    }

    //
    monitor->udev = udev_new();
    if (!monitor->udev)
    {
        perror("[DeviceMonitor_t] Failed to create udev context");
        device_monitor_cleanup(&monitor);
        return NULL;
    }

    const char *source = "udev";
    monitor->mon = udev_monitor_new_from_netlink(monitor->udev, source);
    if (!monitor->mon)
    {
        perror("[DeviceMonitor_t] Failed to create udev monitor from source");
        device_monitor_cleanup(&monitor);
        return NULL;
    }

    if (udev_monitor_filter_add_match_subsystem_devtype(monitor->mon, "input", NULL) < 0)
    {
        perror("[DeviceMonitor_t] Failed to add udev filter");
        device_monitor_cleanup(&monitor);
        return NULL;
    }

    if (udev_monitor_enable_receiving(monitor->mon) < 0)
    {
        perror("[DeviceMonitor_t] Failed to enable udev receiving");
        device_monitor_cleanup(&monitor);
        return NULL;
    }

    int udev_fd = udev_monitor_get_fd(monitor->mon);

    struct epoll_event ev = {0};
    ev.events = EPOLLIN;
    ev.data.ptr = monitor;

    if (epoll_ctl(monitor->fd, EPOLL_CTL_ADD, udev_fd, &ev) < 0)
    {
        perror("epoll_ctl: EPOLL_CTL_ADD failed");
        device_monitor_cleanup(&monitor);
        return NULL;
    }

    memset(monitor->callbacks, 0, sizeof(monitor->callbacks));

    scan_existing_device(monitor);
    return monitor;
}

void device_monitor_register_callback(DeviceMonitor_t *monitor, enum DeviceType type, DeviceEventCallbackFunc cb, void *user_data)
{
    if (!monitor || !cb || type < DEV_TYPE_UNKNOWN || type >= DEV_TYPE_MAX)
    {
        return;
    }

    monitor->callbacks[type].cb = cb;
    monitor->callbacks[type].user_data = user_data;
}

void device_monitor_loop(DeviceMonitor_t *monitor, long timeout_ns)
{
    if (!monitor || monitor->fd < 0 || !monitor->events)
    {
        return;
    }

    struct timespec ts;
    struct timespec *ts_ptr = NULL;

    if (timeout_ns >= 0)
    {
        ts.tv_sec = timeout_ns / 1000000000L;
        ts.tv_nsec = timeout_ns % 1000000000L;
        ts_ptr = &ts;
    }

    while (true)
    {
        int n_events = 0;

        while (true)
        {
            n_events = epoll_pwait2(monitor->fd, monitor->events, monitor->max_event_len, ts_ptr, NULL);

            if (n_events < 0)
            {
                if (errno == EINTR)
                {
                    perror("epoll_pwait2 failed EINTR");
                }
                perror("epoll_pwait2 failed");
                continue;
            }
            break;
        }

        for (int i = 0; i < n_events; i++)
        {

            void *ptr = monitor->events[i].data.ptr;
            uint32_t revents = monitor->events[i].events;

            if (ptr == monitor)
            {
                handle_udev_hotplug(monitor);
                continue;
            }

            struct Device *dev = (struct Device *)monitor->events[i].data.ptr;

            if (revents & (EPOLLHUP | EPOLLERR | EPOLLRDHUP))
            {
                printf("[DeviceMonitor_t] 裝置已移除: %s\n", dev->devnode);

                del_device(monitor, dev);
                continue;
            }

            enum DeviceType type = dev->type;
            if (monitor->callbacks[type].cb)
            {
                monitor->callbacks[type].cb(dev, type, dev->devnode, revents, monitor->callbacks[type].user_data);
            }
        }
    }
}

void device_monitor_cleanup(DeviceMonitor_t **ctx)
{
    if (!ctx || !*ctx)
    {
        return;
    }

    DeviceMonitor_t *self = *ctx;

    if (self->fd >= 0)
    {
        close(self->fd);
        self->fd = -1;
    }

    if (self->mon)
    {
        udev_monitor_unref(self->mon);
        self->mon = NULL;
    }

    if (self->udev)
    {
        udev_unref(self->udev);
        self->udev = NULL;
    }

    if (self->events)
    {
        free(self->events);
        self->events = NULL;
    }

    free(self);
    *ctx = NULL;
}

bool device_get_input(struct Device *device, struct input_event *out_event)
{

    if (!device || device->fd < 0 || !out_event)
    {
        return false;
    }

    ssize_t bytes = read(device->fd, out_event, sizeof(struct input_event));

    if (bytes != sizeof(struct input_event))
    {
        return false;
    }

    return true;
}

static int device_open(const char *name, int oflag)
{
    if (!name)
    {
        return -1;
    }

    return open(name, oflag);
}

static void device_close(struct Device **device)
{
    if (!device || !*device)
    {
        return;
    }

    struct Device *self = *device;

    if (self->fd)
    {
        close(self->fd);
    }

    if (self->monitor)
    {
        free(self->monitor);
    }

    free(self);
    *device = NULL;
}

static enum DeviceType identify_device_type(struct udev_device *udev)
{
    const char *is_mouse = udev_device_get_property_value(udev, "ID_INPUT_MOUSE");
    const char *is_keyboard = udev_device_get_property_value(udev, "ID_INPUT_KEYBOARD");
    const char *is_joystick = udev_device_get_property_value(udev, "ID_INPUT_JOYSTICK");
    const char *is_touchpad = udev_device_get_property_value(udev, "ID_INPUT_TOUCHPAD");

    if (is_mouse && strcmp(is_mouse, "1") == 0)
    {
        return DEV_TYPE_MOUSE;
    }
    else if (is_keyboard && strcmp(is_keyboard, "1") == 0)
    {
        return DEV_TYPE_KEYBOARD;
    }
    else if (is_joystick && strcmp(is_joystick, "1") == 0)
    {
        return DEV_TYPE_JOYSTICK;
    }
    else if (is_touchpad && strcmp(is_touchpad, "1") == 0)
    {
        return DEV_TYPE_TOUCHPAD;
    }
    return DEV_TYPE_UNKNOWN;
}

static void scan_existing_device(DeviceMonitor_t *monitor)
{
    if (!monitor || !monitor->udev)
    {
        return;
    }

    printf("[Manager] Scan device start...\n");

    struct udev_enumerate *enumerate = udev_enumerate_new(monitor->udev);
    if (!enumerate)
    {
        return;
    }

    udev_enumerate_add_match_subsystem(enumerate, "input");
    udev_enumerate_scan_devices(enumerate);

    struct udev_list_entry *devices = udev_enumerate_get_list_entry(enumerate);
    struct udev_list_entry *entry;

    udev_list_entry_foreach(entry, devices)
    {
        const char *path = udev_list_entry_get_name(entry);

        if (!path)
        {
            continue;
        }

        struct udev_device *dev = udev_device_new_from_syspath(monitor->udev, path);
        if (!dev)
        {
            continue;
        }

        const char *devnode = udev_device_get_devnode(dev);

        if (devnode && strstr(devnode, "/dev/input/event"))
        {
            enum DeviceType type = identify_device_type(dev);

            struct Device *device = (struct Device *)calloc(1, sizeof(struct Device));
            if (!device)
            {
                continue;
            }

            device->fd = device_open(devnode, O_RDONLY | O_NONBLOCK);
            if (device->fd < 0)
            {
                device_close(&device);
                continue;
            }

            device->type = type;
            strncpy(device->devnode, devnode, sizeof(device->devnode) - 1);
            device->monitor = monitor;
            add_device(monitor, device);
        }

        udev_device_unref(dev);
    };

    udev_enumerate_unref(enumerate);
    printf("[Manager] Scan device completed.\n");
}

static bool add_device(DeviceMonitor_t *monitor, struct Device *device)
{
    if (!monitor || !device)
    {
        return false;
    }

    struct epoll_event ev = {
        .events = EPOLLIN | EPOLLHUP | EPOLLERR | EPOLLRDHUP,
        .data.ptr = device,
    };

    if (epoll_ctl(monitor->fd, EPOLL_CTL_ADD, device->fd, &ev) < 0)
    {
        device_close(&device);
        return false;
    }

    return true;
}

static bool del_device(DeviceMonitor_t *monitor, struct Device *device)
{
    if (!monitor || !device)
    {
        return false;
    }

    if (epoll_ctl(monitor->fd, EPOLL_CTL_DEL, device->fd, NULL) < 0)
    {
        device_close(&device);
        return false;
    }
    return true;
}

static void handle_udev_hotplug(DeviceMonitor_t *monitor)
{
    if (!monitor)
    {
        return;
    }

    struct udev_device *dev = udev_monitor_receive_device(monitor->mon);
    if (!dev)
    {
        return;
    }

    const char *action = udev_device_get_action(dev);
    const char *devnode = udev_device_get_devnode(dev);
    // const char *subsystem = udev_device_get_subsystem(dev);

    if (action && devnode && strstr(devnode, "/dev/input/event"))
    {
        if (strcmp(action, "add") == 0)
        {
            enum DeviceType type = identify_device_type(dev);
            struct Device *device = (struct Device *)calloc(1, sizeof(struct Device));
            device->fd = device_open(devnode, O_RDONLY | O_NONBLOCK);
            device->type = type;
            strncpy(device->devnode, devnode, sizeof(device->devnode) - 1);
            device->monitor = monitor;

            if (add_device(monitor, device))
            {
                printf("[DeviceMonitor_t] 成功自動開檔並監聽裝置: %s (Type: %d)\n", devnode, type);
            }
        }
    }
    udev_device_unref(dev);
}
