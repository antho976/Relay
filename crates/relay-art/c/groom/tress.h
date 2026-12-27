// Hair as a picture takes it: what groom_lines made, as c/render has it. By itself, for render's headers cannot stand beside rig's.
#pragma once
#include "groom/look.h"
#include "render/hair.h"

HairLook groom_hair_look(const RLook *l);
Tress groom_tress(const GroomLines *l);     // shares the lists
