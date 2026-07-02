//
// >>>> malloc challenge! <<<<
//
// Your task is to improve utilization and speed of the following malloc
// implementation.
// Initial implementation is the same as the one implemented in simple_malloc.c.
// For the detailed explanation, please refer to simple_malloc.c.

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//
// Interfaces to get memory pages from OS
//

void *mmap_from_system(size_t size);
void munmap_to_system(void *ptr, size_t size);

//
// Struct definitions
//
#define BIN_COUNT 10

typedef struct my_metadata_t {
  size_t size;
  struct my_metadata_t *next;
} my_metadata_t;

typedef struct my_heap_t {
  /*
  my_metadata_t *free_head;
  my_metadata_t dummy;
  */
  my_metadata_t *bins[BIN_COUNT];
} my_heap_t;

//
// Static variables (DO NOT ADD ANOTHER STATIC VARIABLES!)
//
my_heap_t my_heap;

//
// Helper functions (feel free to add/remove/edit!)
//
int get_bin_index(size_t size){
  if (size <= 64)   return 0;
  if (size <= 128)  return 1;
  if (size <= 256)  return 2;
  if (size <= 384)  return 3;
  if (size <= 512)  return 4;
  if (size <= 1024) return 5;
  if (size <= 1536) return 6;
  if (size <= 2048) return 7;
  if (size <= 3072) return 8;
  return 9;
}

void my_add_to_free_list(my_metadata_t *metadata) {
  assert(!metadata->next);
  int index = get_bin_index(metadata->size);
  metadata->next = my_heap.bins[index];
  my_heap.bins[index] = metadata;
}

void my_remove_from_free_list(my_metadata_t *metadata, my_metadata_t *prev) {
  if (prev) {
    prev->next = metadata->next;
  } else {
    int index = get_bin_index(metadata->size);
    my_heap.bins[index] = metadata->next;
  }
  metadata->next = NULL;
}

my_metadata_t *try_merge_right(my_metadata_t *metadata) {
  // 自分の右終わりのアドレスを計算
  char *my_end = (char *)metadata + sizeof(my_metadata_t) + metadata->size;

  my_metadata_t *target = NULL;
  my_metadata_t *target_prev = NULL;

  // すべてのBinの中から、自分の右隣にぴったり位置する空き領域を探す
  for (int b = 0; b < BIN_COUNT; b++) {
    my_metadata_t *curr = my_heap.bins[b];
    my_metadata_t *prev = NULL;
    
    while (curr) {
      if ((char *)curr == my_end) {
        target = curr;
        target_prev = prev;
        break; // 見つかった！
      }
      prev = curr;
      curr = curr->next;
    }
    if (target) break; // 見つかったらBinを回るループも抜ける
  }

  // もし右隣に空き領域が見つかったら合体させる
  if (target) {
    // 右隣の領域を、それが現在所属しているBinから一旦切り離す
    my_remove_from_free_list(target, target_prev);

    // 自分のサイズを「右隣の管理領域分 ＋ データ中身分」だけ拡大する
    metadata->size += sizeof(my_metadata_t) + target->size;
  }

  return metadata; // 合体した（あるいは元のままの）メタデータを返す
}
//
// Interfaces of malloc (DO NOT RENAME FOLLOWING FUNCTIONS!)
//

// This is called at the beginning of each challenge.
void my_initialize(){
  for (int i = 0; i < BIN_COUNT; i++) {
    my_heap.bins[i] = NULL;
}
}

// my_malloc() is called every time an object is allocated.
// |size| is guaranteed to be a multiple of 8 bytes and meets 8 <= |size| <=
// 4000. You are not allowed to use any library functions other than
// mmap_from_system() / munmap_to_system().
void *my_malloc(size_t size) {
  //my_metadata_t *metadata = my_heap.free_head;
  //my_metadata_t *prev = NULL;
  // First-fit: Find the first free slot the object fits.
  // TODO: Update this logic to Best-fit!
  my_metadata_t *best_metadata = NULL;
  my_metadata_t *best_prev = NULL;
  size_t min_remaining_size = -1;//余るメモリの最小サイズを記録(最初は-1(ありえない数字をいれくと))
  //y_metadata_t *current_prev = NULL;//whileループ内でチェックしているめもりの一つ目手前の住所をキープ

  // Binの番号を計算(最小)
  int start_bin = get_bin_index(size);

  // 空きがあって格納できる可能性があるBin（start_binから最後のBin[9]まで）を順に探索
  for (int b = start_bin; b < BIN_COUNT; b++) {
    my_metadata_t *metadata = my_heap.bins[b];
    my_metadata_t *current_prev = NULL;

    // 各Binをループして最適を探す
    while (metadata) {
      if (metadata->size >= size) {
        size_t remaining = metadata->size - size;//あまりのメモリ(少ないほどいい)
        if (remaining < min_remaining_size || min_remaining_size == -1) {
          min_remaining_size = remaining;
          best_metadata = metadata;
          best_prev = current_prev;
        }
      }
      current_prev = metadata;
      metadata = metadata->next;
    }

    // もしこのBinの中でピッタリな空きが見つかっていたら、これ以上大きいBinを探す必要はないのでループを抜ける（最適化）
    if (best_metadata && min_remaining_size == 0) {
      break;
    }
  }

  my_metadata_t *metadata = best_metadata;
  my_metadata_t *prev = best_prev;
  // now, metadata points to the first free slot
  // and prev is the previous entry.

  if (!metadata) {
    // There was no free slot available. We need to request a new memory region
    // from the system by calling mmap_from_system().
    //
    //     | metadata | free slot |
    //     ^
    //     metadata
    //     <---------------------->
    //            buffer_size
    size_t buffer_size = 4096;
    my_metadata_t *metadata = (my_metadata_t *)mmap_from_system(buffer_size);
    metadata->size = buffer_size - sizeof(my_metadata_t);
    metadata->next = NULL;
    // Add the memory region to the free list.

    my_add_to_free_list(metadata);
    // Now, try my_malloc() again. This should succeed.

    return my_malloc(size);

  }

  // |ptr| is the beginning of the allocated object.
  //
  // ... | metadata | object | ...
  //     ^          ^
  //     metadata   ptr
  void *ptr = metadata + 1;
  size_t remaining_size = metadata->size - size;
  // Remove the free slot from the free list.
  my_remove_from_free_list(metadata, prev);

  if (remaining_size > sizeof(my_metadata_t)) {
    // Shrink the metadata for the allocated object
    // to separate the rest of the region corresponding to remaining_size.
    // If the remaining_size is not large enough to make a new metadata,
    // this code path will not be taken and the region will be managed
    // as a part of the allocated object.
    metadata->size = size;
    // Create a new metadata for the remaining free slot.
    //
    // ... | metadata | object | metadata | free slot | ...
    //     ^          ^        ^
    //     metadata   ptr      new_metadata
    //                 <------><---------------------->
    //                   size       remaining size
    my_metadata_t *new_metadata = (my_metadata_t *)((char *)ptr + size);
    new_metadata->size = remaining_size - sizeof(my_metadata_t);
    new_metadata->next = NULL;
    // Add the remaining free slot to the free list.
    my_metadata_t *merged_new = try_merge_right(new_metadata);
    my_add_to_free_list(new_metadata);
  }
  return ptr;
}

// This is called every time an object is freed.  You are not allowed to
// use any library functions other than mmap_from_system / munmap_to_system.
void my_free(void *ptr) {
  // Look up the metadata. The metadata is placed just prior to the object.
  //
  // ... | metadata | object | ...
  //     ^          ^
  //     metadata   ptr
  my_metadata_t *metadata = (my_metadata_t *)ptr - 1;
  metadata->next = NULL;

  my_metadata_t *merged_metadata = try_merge_right(metadata);
  // Add the free slot to the free list.
  my_add_to_free_list(metadata);
}

// This is called at the end of each challenge.
void my_finalize() {
  // Nothing is here for now.
  // feel free to add something if you want!
}

void test() {
  // Implement here!
  assert(1 == 1); /* 1 is 1. That's always true! (You can remove this.) */
}
