#pragma once

#ifndef INCBIN_H
#define INCBIN_H

#define INCBIN_STRINGIZE_INNER(value) #value
#define INCBIN_STRINGIZE(value) INCBIN_STRINGIZE_INNER(value)
#define INCBIN_JOIN_INNER(first, second) first##second
#define INCBIN_JOIN(first, second) INCBIN_JOIN_INNER(first, second)
#define INCBIN_SYMBOL(NAME, SUFFIX) INCBIN_JOIN(INCBIN_JOIN(INCBIN_PREFIX, NAME), SUFFIX)
#define INCBIN_TEXT(NAME, SUFFIX) INCBIN_STRINGIZE(INCBIN_SYMBOL(NAME, SUFFIX))

#ifndef INCBIN_PREFIX
#define INCBIN_PREFIX g
#endif

#define INCBIN(NAME, FILENAME)                                                                  \
    __asm__(".section .rodata\n"                                                               \
            ".global " INCBIN_TEXT(NAME, Data) "\n"                                             \
            ".balign 64\n"                                                                      \
            INCBIN_TEXT(NAME, Data) ":\n"                                                       \
            ".incbin \"" FILENAME "\"\n"                                                        \
            ".global " INCBIN_TEXT(NAME, End) "\n"                                              \
            ".balign 64\n"                                                                      \
            INCBIN_TEXT(NAME, End) ":\n"                                                        \
            ".global " INCBIN_TEXT(NAME, Size) "\n"                                             \
            ".balign 8\n"                                                                       \
            INCBIN_TEXT(NAME, Size) ":\n"                                                       \
            ".int " INCBIN_TEXT(NAME, End) " - " INCBIN_TEXT(NAME, Data) "\n"                  \
            ".text\n");                                                                         \
    extern "C" const unsigned char INCBIN_SYMBOL(NAME, Data)[];                                \
    extern "C" const unsigned char* const INCBIN_SYMBOL(NAME, End);                            \
    extern "C" const unsigned int INCBIN_SYMBOL(NAME, Size)

#endif
