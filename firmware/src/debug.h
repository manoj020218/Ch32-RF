#ifndef DEBUG_H
#define DEBUG_H

#include "config.h"

#if CONFIG_DEBUG
#include <stdio.h>
#define DEBUG_FRAME(code) \
    printf("RF %06lx\n", (unsigned long)((code) & 0x00ffffffu))
#define DEBUG_EVENT(text) printf("%s\n", (text))
#else
#define DEBUG_FRAME(code) ((void)(code))
#define DEBUG_EVENT(text) ((void)(text))
#endif

#endif
