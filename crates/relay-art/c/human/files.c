// In a file of their own: nothing else is read again when they are.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "human/files.h"

static const unsigned char body[] = {
#embed "../../assets/body/body.bin"
};
static const unsigned char scan[] = {
#embed "../../assets/scan/head.bin"
};
static const unsigned char face[] = {
#embed "../../assets/scan/face.bin"
};
static const unsigned char cage[] = {
#embed "../../src/rig/human/head.cage"
};
const HumanFile human_body_file = {body, sizeof body}, human_scan_file = {scan, sizeof scan}, human_cage_file = {cage, sizeof cage}, human_face_file = {face, sizeof face};
