#pragma once

#include <iostream>

#define CHECK(expression)                                                          \
    do {                                                                           \
        if (!(expression)) {                                                       \
            std::cerr << "FAIL " << __FILE__ << ':' << __LINE__ << " : " #expression \
                      << '\n';                                                     \
            return 1;                                                              \
        }                                                                          \
    } while (false)

#define CHECK_MSG(expression, message)                                             \
    do {                                                                           \
        if (!(expression)) {                                                       \
            std::cerr << "FAIL " << __FILE__ << ':' << __LINE__ << " : " #expression \
                      << " (" << (message) << ")\n";                               \
            return 1;                                                              \
        }                                                                          \
    } while (false)
