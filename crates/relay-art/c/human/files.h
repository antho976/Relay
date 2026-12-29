// The skins built into the program: assets/body and assets/scan, packed by their make.py.
#pragma once
#include <stddef.h>

typedef struct { const unsigned char *p; size_t n; } HumanFile;
extern const HumanFile human_body_file, human_scan_file, human_cage_file, human_face_file;
