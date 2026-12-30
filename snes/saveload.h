#pragma once

typedef void SaveLoadFunc(void *ctx, void *data, size_t data_size);

// Everything of a struct after its first member, a pointer. A snapshot looks as if that pointer had 64 bits everywhere,
// with the empty bytes a 64 bit system leaves at the end, so that a browser (32 bits) and a computer can swap them.
static inline void SaveLoadAfterPointer(SaveLoadFunc *func, void *ctx, void *from, size_t used) {
  unsigned char empty[8] = { 0 };
  const size_t all = (used + 7) & ~(size_t)7;
  func(ctx, from, used);
  if (all != used) func(ctx, empty, all - used);
}
#define SAVELOAD_AFTER_POINTER(func, ctx, type, it, first, last) \
  SaveLoadAfterPointer(func, ctx, &(it)->first, offsetof(type, last) + sizeof((it)->last) - offsetof(type, first))

#define SL(x) func(ctx, &x, sizeof(x))