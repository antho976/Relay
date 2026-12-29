// The texts an agent reads: `spec` by topic, and the tools as MCP lists them (told.c).
#pragma once
#include "star/star.h"

#define TOLD_ENGINE "relay-art 305"             // src/cache.rs, ENGINE_VERSION
#define TOLD_VERSION "4.0.0-dev"                    // of the program
bool told_topic(Text name, Text *out);          // false: there is none of that name
Text told_topics(void);                         // the names, as one reads them
/// The lines of all topics that have a word that is no topic (or all words of several), each with its topic: the best few, and where the rest are. None: n is 0.
Text told_lines(Mem *m, Text words);
Text told_usage(void);                         // of the command line
Text told_tools(void);                          // JSON: a list
