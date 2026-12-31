// The maker's side of the door, built into the program, in a file of its own: nothing else is read again when it is.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "door/door.h"
#include "door/sums.h"

static const char PY[] = {
#embed "relay_art.py"
    ,
#embed "heap.py"
};
Text door_module(void) { return (Text){PY, sizeof PY}; }
DoorSums door_sums = {"", 0};
