# Modules Overview

Each module fulfills a specific responsibility and can be built independently or integrated into other applications.

## Modules

- **device_monitor** 

## Environment

- **OS**: Linux

### Build

```bash
# build all module
bash ./build.sh all

# build single module
bash ./build.sh <module_name>
```

### Execute

```bash
./bin/<module_name>
```

## Device Monitor

The `device_monitor` module intercepts raw Linux Input Subsystem events directly from `/dev/input/event*` devices. You can verify and cross-reference device inputs using the standard Linux utility `sudo evtest`.

Privilege Requirement: Intercepting raw hardware events from /dev/input/event* requires root/administrator privileges. Please execute with sudo.

### Inspection with `evtest`

When monitoring device activity, `evtest` outputs structured event logs reflecting hardware movements or state changes:

#### Sample `evtest` Output

```text
Event: time 1786714503.559472, type 3 (EV_ABS), code 0 (ABS_X), value 18407
Event: time 1786714503.559472, -------------- SYN_REPORT ------------
Event: time 1786714503.571818, type 3 (EV_ABS), code 1 (ABS_Y), value 61208
Event: time 1786714503.571818, -------------- SYN_REPORT ------------
```
