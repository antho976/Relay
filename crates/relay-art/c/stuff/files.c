// The pictures built into the program, in a file of their own: nothing else is read again when they are.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "stuff/files.h"

static const unsigned char ground[] = {
#embed "../../assets/ground/ground.bin"
};
static const unsigned char leaves[] = {
#embed "../../assets/ground/leaves.bin"
};
static const unsigned char shoots[] = {
#embed "../../assets/ground/shoots.bin"
};
const StuffFile stuff_ground = {ground, sizeof ground}, stuff_leaves = {leaves, sizeof leaves}, stuff_shoots = {shoots, sizeof shoots};
