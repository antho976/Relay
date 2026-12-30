// The texts an agent reads: `spec` by topic, and the tools as MCP lists them (told.c).
#pragma once
#include "base/engine.h"
#include "star/star.h"

#define TOLD_ENGINE ENGINE                      // of what is made
#define TOLD_VERSION "4.0.0-dev"                    // of the program
bool told_topic(Text name, Text *out);          // its first page, or `name more`; false: there is none of that name
Text told_topics(void);                         // the names, as one reads them
/// What `spec` says to anything: a topic, its second page ("clay more"), several topics ("clay photo textures"), else told_lines(). Nothing: n is 0.
Text told_answer(Mem *m, Text said);
const char *told_none(Mem *m);                  // to what gave nothing: the general ways, and the topics
/// How a subject is gone about (ways.txt), all of a call by its whole name, or the lines of all topics that have a word that is no topic (or all words of several), each with its topic: the best few, and where the rest are. None: n is 0.
Text told_lines(Mem *m, Text words);
Text told_usage(void);                         // of the command line
Text told_tools(void);                          // JSON: a list
