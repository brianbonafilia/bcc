//
// Created by Brian Bonafilia on 6/3/26.
//
#include "semantic_analysis.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "test.h"

void test_get_missing_key() {
  IdentifierMap* map = MakeIdentifierMap();
  ASSERT_TRUE(IdentifierMapGet(map, "toot") == NULL);
  FreeMap(map);
}

void test_put_and_get() {
  IdentifierMap* map = MakeIdentifierMap();
  IdentifierMapPut(map, "test", "val", /*from_block=*/true,
                   /*has_ext_linkage=*/true);
  IdentifierKeyVal* got = IdentifierMapGet(map, "test");
  ASSERT_TRUE(got != NULL);
  ASSERT_STR_EQ(got->val, "val");
  FreeMap(map);
}

int main() {
  RUN_TEST(test_get_missing_key);
  RUN_TEST(test_put_and_get);
  TEST_SUMMARY();
}