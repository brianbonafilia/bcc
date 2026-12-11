//
// Created by Brian Bonafilia on 6/3/26.
//
#include "semantic_analysis.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "test.h"

void test_idmap_get_missing_key() {
  IdentifierMap* map = MakeIdentifierMap();
  ASSERT_TRUE(IdentifierMapGet(map, "toot") == NULL);
  FreeMap(map);
}

void test_idmap_put_and_get() {
  IdentifierMap* map = MakeIdentifierMap();
  IdentifierMapPut(map, "test", "val", /*from_block=*/true,
                   /*has_ext_linkage=*/true);
  IdentifierKeyVal* got = IdentifierMapGet(map, "test");
  ASSERT_TRUE(got != NULL);
  ASSERT_STR_EQ(got->val, "val");
  FreeMap(map);
}

void test_identifier_map_resize() {
  IdentifierMap* m = MakeIdentifierMap();
  Arena a = allocate_arena(100 * 16);
  for (int i = 0; i < 32; ++i) {
    char* v = arena_alloc(&a, 2);
    v[0] = 'a' + i;
    IdentifierMapPut(m, v, v, false, false);
  }

  for (int i = 0; i < 32; ++i) {
    char* v = arena_alloc(&a, 2);
    v[0] = 'a' + i;
    IdentifierKeyVal* got = IdentifierMapGet(m, v);
    ASSERT_TRUE(got != NULL);
    ASSERT_STR_EQ(got->val, v);
  }
  ASSERT_EQ(m->capacity, 64);
  arena_release(&a);
  FreeMap(m);
}

void test_symbol_table_get_missing_key() {
  SymbolTable* map = MakeSymbolTable();
  ASSERT_TRUE(SymbolTableGet(map, "toot") == NULL);
  FreeSymbolTable(map);
}

void test_symbol_table_put_and_get() {
  SymbolTable* map = MakeSymbolTable();
  SymbolTablePut(map, (SymbolKeyVal){.key = "test", .type = {S_FUN}});
  SymbolKeyVal* got = SymbolTableGet(map, "test");
  ASSERT_TRUE(got != NULL);
  ASSERT_EQ(got->type.s_type, S_FUN);
  FreeSymbolTable(map);
}

void test_symbol_table_map_resize() {
  SymbolTable* m = MakeSymbolTable();
  Arena a = allocate_arena(100 * 16);
  for (int i = 0; i < 32; ++i) {
    char* v = arena_alloc(&a, 2);
    v[0] = 'a' + i;
    SymbolTablePut(m, (SymbolKeyVal){.key = v, .type = {S_FUN}});
  }

  for (int i = 0; i < 32; ++i) {
    char* v = arena_alloc(&a, 2);
    v[0] = 'a' + i;
    SymbolKeyVal* got = SymbolTableGet(m, v);
    ASSERT_TRUE(got != NULL);
    ASSERT_EQ(got->type.s_type, S_FUN);
  }
  ASSERT_EQ(m->capacity, 64);
  FreeSymbolTable(m);
}

int main() {
  RUN_TEST(test_idmap_get_missing_key);
  RUN_TEST(test_idmap_put_and_get);
  RUN_TEST(test_identifier_map_resize);
  RUN_TEST(test_symbol_table_get_missing_key);
  RUN_TEST(test_symbol_table_put_and_get);
  RUN_TEST(test_symbol_table_map_resize);
  TEST_SUMMARY();
}