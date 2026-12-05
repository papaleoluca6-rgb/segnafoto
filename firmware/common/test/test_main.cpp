#include "test.h"

int g_checks = 0;
int g_failures = 0;

static TestCase g_tests[128];
static int g_count = 0;

Registrar::Registrar(const char* name, TestFn fn) {
  if (g_count < 128) g_tests[g_count++] = TestCase{name, fn};
}

int main() {
  for (int i = 0; i < g_count; i++) {
    int before = g_failures;
    g_tests[i].fn();
    printf("%s %s\n", g_failures == before ? "ok  " : "FAIL", g_tests[i].name);
  }
  printf("\n%d test, %d controlli, %d falliti\n", g_count, g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
