#include "HidApiLock.h"

// No lock on purpose: enumeration opens every device on Windows and can hang in a driver. The service waits for such a call
// with a time limit; a lock would let one hanging device block all others. Presence checks do not use hidapi here.
std::unique_lock<std::mutex> hidApiLock() { return {}; }
