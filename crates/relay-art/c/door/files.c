// The maker's side of the door, built into the program, in a file of its own: nothing else is read again when it is.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "door/door.h"

static const char PY[] = {
#embed "door/relay_art.py"
};
Text door_module(void) { return (Text){PY, sizeof PY}; }
