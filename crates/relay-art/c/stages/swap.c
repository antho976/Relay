// The states of one thing as a scene of Godot's: all of them in one place, one of them seen.
#include <stdio.h>
#include "stages/said.h"

static void says(Mem *m, Bytes *to, const char *t) { bytes_put(m, to, t, strlen(t)); }
Bytes stages_scene(Mem *m, const char *name, const char *const *of, size_t n) {
    Bytes b = {0};
    char no[64];
    snprintf(no, sizeof no, "[gd_scene load_steps=%zu format=3]\n\n", n + 2);
    says(m, &b, no);
    for (size_t i = 0; i < n; i++) {
        says(m, &b, "[ext_resource type=\"PackedScene\" path=\"");
        says(m, &b, of[i]);
        snprintf(no, sizeof no, ".glb\" id=\"%zu\"]\n", i + 1);
        says(m, &b, no);
    }
    says(m, &b, "\n[sub_resource type=\"GDScript\" id=\"swap\"]\nscript/source = \"@tool\nextends Node3D\n");
    snprintf(no, sizeof no, "@export_range(0, %zu) var state := 0: set = show_state\n\n", n - 1);
    says(m, &b, no);
    says(m, &b, "func _ready():\n\tshow_state(state)\n\nfunc show_state(to: int):\n\tstate = to\n\tfor i in get_child_count():\n\t\tvar one := get_child(i)\n\t\tone.visible = i == to\n"
        "\t\tfor shape in one.find_children(\\\"*\\\", \\\"CollisionShape3D\\\", true, false):\n\t\t\tshape.set_deferred(\\\"disabled\\\", i != to)\n\"\n\n[node name=\"");
    says(m, &b, name);
    says(m, &b, "\" type=\"Node3D\"]\nscript = SubResource(\"swap\")\n");
    for (size_t i = 0; i < n; i++) {
        says(m, &b, "\n[node name=\"");
        says(m, &b, of[i]);
        snprintf(no, sizeof no, "\" parent=\".\" instance=ExtResource(\"%zu\")]\n", i + 1);
        says(m, &b, no);
        if (i) says(m, &b, "visible = false\n");
    }
    return b;
}
