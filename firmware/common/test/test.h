// Tiny test runner, no dependencies.
#pragma once
#include <stdio.h>

extern int g_checks;
extern int g_failures;

#define CHECK(cond)                                                     \
  do {                                                                  \
    g_checks++;                                                         \
    if (!(cond)) {                                                      \
      g_failures++;                                                     \
      printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
    }                                                                   \
  } while (0)

#define CHECK_EQ(a, b)                                                  \
  do {                                                                  \
    g_checks++;                                                         \
    long long _a = (long long)(a), _b = (long long)(b);                 \
    if (_a != _b) {                                                     \
      g_failures++;                                                     \
      printf("  FAIL %s:%d: %s == %s (%lld != %lld)\n", __FILE__,       \
             __LINE__, #a, #b, _a, _b);                                 \
    }                                                                   \
  } while (0)

typedef void (*TestFn)();
struct TestCase {
  const char* name;
  TestFn fn;
};

#define TEST(name)                                       \
  static void name();                                    \
  static Registrar reg_##name(#name, name);              \
  static void name()

struct Registrar {
  Registrar(const char* name, TestFn fn);
};
