#pragma once
#include <mutex>

// Held around every hidapi call that touches hidapi's process-wide error text. One implementation per operating system,
// chosen by CMake: HidApiLockLinux.cpp locks, HidApiLockWindows.cpp does not.
std::unique_lock<std::mutex> hidApiLock();
