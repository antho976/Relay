// A mistake made on purpose, only in a program built to try it (test.c, art/build.sh --trials): an ask with "trial": "<how>@<where>" stops the process that
// has it. Where: read (its line is looked at), start (its work begins), write (half of a file is written), move (it is whole and not in its place), export (an
// export's files are in, its manifest is not), line (of an MCP server). How: crash, abort, place, deep, exit, kill, memory, forever.
#pragma once
#include "service/guard.h"
#include "tree/tree.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static char trial_now[40];                  // of the ask this process has
static int trial_deep(volatile char *over, int n) { volatile char b[4096]; b[0] = over ? over[0] : 0; return n < 0 ? 0 : n + trial_deep(b, n + 1) + b[0]; }
void guard_trial(const char *where, Tree *req) {
    if (req) {
        Text t = {"", 0};
        jot_word(jot_get(req, "trial"), &t);
        snprintf(trial_now, sizeof trial_now, "%.*s", TREE_T(t));
        if (req->kind == JSON_OBJECT) jot_drop(req, "trial");
    }
    const char *at = strchr(trial_now, '@');
    if (!at || strcmp(at + 1, where)) return;
    const size_t n = (size_t)(at - trial_now);
#define HOW(w) (n == strlen(w) && !memcmp(trial_now, w, n))
    if (HOW("crash")) { volatile char *volatile p = (volatile char *)16; *p = 1; }
    if (HOW("abort")) give_up("a mistake made on purpose");
    if (HOW("place")) { struct { char *p; size_t n; } l = {trial_now, 3}; AT(l, 7) = 1; }
    if (HOW("deep")) exit(trial_deep(NULL, 0));
    if (HOW("exit")) _exit(3);
    if (HOW("kill")) raise(SIGKILL);
    if (HOW("forever")) for (;;) usleep(1000);
    if (HOW("memory")) for (;;) { char *p = malloc(1 << 24); if (!p) give_up("out of memory"); for (size_t i = 0; i < 1 << 24; i += 4096) ((volatile char *)p)[i] = 1; }
#undef HOW
}
