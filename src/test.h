//
// Created by Brian Bonafilia on 11/30/26.
//

#ifndef BCC_SRC_TEST_H_
#define BCC_SRC_TEST_H_

#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;
static int current_test_failed = 0;

#define ASSERT_TRUE(cond)                                                     \
  do {                                                                        \
    if (!(cond)) {                                                            \
      fprintf(stderr, " FAIL %s:%d: expected true: %s\n", __FILE__, __LINE__, \
              #cond);                                                         \
      current_test_failed = 1;                                                \
      return;                                                                 \
    }                                                                         \
  } while (0)

#define ASSERT_EQ(actual, expected)                                        \
  do {                                                                     \
    long long _a = (actual);                                               \
    long long _e = (expected);                                             \
    if (_a != _e) {                                                        \
      fprintf(stderr, "FAIL %s:%d: %s == %lld, expected %lld\n", __FILE__, \
              __LINE__, #actual, _a, _e);                                  \
      current_test_failed = 1;                                             \
      return;                                                              \
    }                                                                      \
  } while (0)

#define ASSERT_STR_EQ(actual, expected)                                        \
  do {                                                                         \
    const char* _a = (actual);                                                 \
    const char* _e = (expected);                                               \
    if (_a == NULL || strcmp(_a, _e) != 0) {                                   \
      fprintf(stderr, "FAIL %s:%d: %s == \"%s\", expected \"%s\"\n", __FILE__, \
              __LINE__, #actual, _a ? _a : "(null)", _e);                      \
      current_test_failed = 1;                                                 \
      return;                                                                  \
    }                                                                          \
  } while (0)

#define RUN_TEST(fn)                        \
  do {                                      \
    current_test_failed = 0;                \
    tests_run++;                            \
    fn();                                   \
    if (current_test_failed) {              \
      tests_failed++;                       \
      fprintf(stderr, "FAILED: %s\n", #fn); \
    } else {                                \
      printf("PASS: %s\n", #fn);            \
    }                                       \
  } while (0)

#define TEST_SUMMARY()                                                     \
  do {                                                                     \
    printf("\n%d/%d tests passed\n", tests_run - tests_failed, tests_run); \
    return tests_failed ? 1 : 0;                                           \
  } while (0)

#endif  // BCC_SRC_TEST_H_
