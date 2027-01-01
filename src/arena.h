#ifndef BCC_SRC_ARENA_H
#define BCC_SRC_ARENA_H

#include <stdlib.h>
#include <string.h>

typedef struct {
  void* to_free_ptr;
  const int size;
  int used;
  void* next_ptr;
} Arena;

Arena allocate_arena(int size_in_bytes);
void* arena_alloc(Arena* arena, int size_in_bytes);
void arena_release(Arena* arena);
void* arena_save(Arena* arena);
void arena_restore(Arena* arena, void* saved_ptr);

#define DECL_LIST(name, type) \
  typedef struct name {       \
    type* items;              \
    int length;               \
    int capacity;             \
  } name

#define LIST_APPEND(arena, list, val)                             \
  do {                                                            \
    if ((list)->length >= (list)->capacity) {                     \
      int new_cap = (list)->capacity ? (list)->capacity * 2 : 8;  \
      void* new_items =                                           \
          arena_alloc((arena), new_cap * sizeof(*(list)->items)); \
      if ((list)->items) {                                        \
        memcpy(new_items, (list)->items,                          \
               (list)->length * sizeof(*(list)->items));          \
      }                                                           \
      (list)->items = new_items;                                  \
      (list)->capacity = new_cap;                                 \
    }                                                             \
    (list)->items[(list)->length++] = (val);                      \
  } while (0)

#endif
