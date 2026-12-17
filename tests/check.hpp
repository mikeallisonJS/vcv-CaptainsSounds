// Minimal check macros shared by the kernel tests. Each test binary includes this once.
#pragma once
#include <cmath>
#include <cstdio>

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                                \
    do {                                                                           \
        checks++;                                                                  \
        if (!(cond)) {                                                             \
            failures++;                                                            \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
        }                                                                          \
    } while (0)

// |actual - expected| <= tolerance, printing both values on failure.
#define CHECK_NEAR(actual, expected, tolerance)                                                                 \
    do {                                                                                                        \
        checks++;                                                                                               \
        double a_ = (actual), e_ = (expected);                                                                  \
        if (!(std::fabs(a_ - e_) <= (tolerance))) {                                                             \
            failures++;                                                                                         \
            std::fprintf(stderr, "%s:%d: %s = %.9g, expected %.9g (+/- %g)\n", __FILE__, __LINE__, #actual, a_, \
                         e_, (double)(tolerance));                                                              \
        }                                                                                                       \
    } while (0)

// Relative closeness, for frequencies.
#define CHECK_REL(actual, expected, relTolerance) CHECK_NEAR(actual, expected, std::fabs((double)(expected)) * (relTolerance))

static inline int report() {
    if (failures) {
        std::fprintf(stderr, "%d of %d checks failed\n", failures, checks);
        return 1;
    }
    std::printf("all %d checks passed\n", checks);
    return 0;
}
