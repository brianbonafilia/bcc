#include "arena.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Arena allocate_arena(int size_in_bytes) {
  Arena arena = {
      .next_ptr = calloc(size_in_bytes, 1), .used = 0, .size = size_in_bytes};
  if (arena.next_ptr == NULL) {
    fprintf(stderr, "failed to allocate memory\n");
    exit(2);
  }
  arena.to_free_ptr = arena.next_ptr;
  return arena;
}

void* arena_alloc(Arena* arena, int size_in_bytes) {
  // align to 16
  uintptr_t ret = ((uintptr_t)arena->next_ptr + 15) & ~(uintptr_t)15;
  arena->next_ptr = (char*)ret + size_in_bytes;
  arena->used = (char*)arena->next_ptr - (char*)arena->to_free_ptr;
  if (arena->used > arena->size) {
    fprintf(stderr, "out of memory in arena\n");
    exit(2);
  }
  return (void*)ret;
}

void* arena_save(Arena* arena) { return arena->next_ptr; }

void arena_restore(Arena* arena, void* saved_ptr) {
  size_t freed = (char*)arena->next_ptr - (char*)saved_ptr;
  memset(saved_ptr, 0, freed);
  arena->next_ptr = saved_ptr;
  arena->used = (char*)arena->next_ptr - (char*)arena->to_free_ptr;
}

void arena_release(Arena* arena) { free(arena->to_free_ptr); }
