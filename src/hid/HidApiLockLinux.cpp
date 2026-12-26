#include "HidApiLock.h"

// hidapi 0.14.0 (linux/hid.c, register_global_error) frees and replaces one unprotected string in hid_init, hid_enumerate,
// hid_open and hid_open_path. Without a HID change notification every output enumerates once a second on a thread of its
// own, so two calls could free the same string and crash the program (source review 2026-12-26).
std::unique_lock<std::mutex> hidApiLock()
{
    static auto* mutex = new std::mutex; // Never freed: a detached presence check can outlive the static objects.
    return std::unique_lock<std::mutex>(*mutex);
}
