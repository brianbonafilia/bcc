//
// Created by Brian Bonafilia on 6/3/26.
//
#include "semantic_analysis.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "test.h"

#define RESULT(testPassed) !testPassed;

void test_get_missing_key() {
  VariableMap* map = MakeVariableMap();
  ASSERT_TRUE(VariableMapGet(map, "toot") == NULL);
  FreeMap(map);
}

void test_put_and_get() {
  VariableMap* map = MakeVariableMap();
  VariableMapPut(map, "test", "val");
  VariableKeyVal* got = VariableMapGet(map, "test");
  ASSERT_TRUE(got != NULL);
  ASSERT_STR_EQ(got->val, "val");
  FreeMap(map);
}

int main() {
  RUN_TEST(test_get_missing_key);
  RUN_TEST(test_put_and_get);
  TEST_SUMMARY();
}