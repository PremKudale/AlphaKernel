/*
 * ============================================================================
 * File: memory_pool.h
 * Description: Fixed-size block memory pool allocator for low-latency
 *              order allocation. Eliminates malloc/free overhead in the
 *              critical trading path.
 *
 * Design: Pre-allocates a contiguous arena and manages a free-list of
 *         fixed-size blocks. Allocation and deallocation are O(1).
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#ifndef MEMORY_POOL_H
#define MEMORY_POOL_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* ========================================================================== */
/*  CONSTANTS                                                                  */
/* ========================================================================== */

#define POOL_DEFAULT_BLOCK_COUNT 4096

/* ========================================================================== */
/*  DATA STRUCTURES                                                            */
/* ========================================================================== */

/**
 * Free-list node — overlaid on unused blocks (zero extra memory cost)
 */
typedef struct FreeBlock {
    struct FreeBlock *next;
} FreeBlock;

/**
 * Memory pool statistics
 */
typedef struct {
    size_t  total_blocks;
    size_t  used_blocks;
    size_t  free_blocks;
    size_t  block_size;
    size_t  total_bytes;
    size_t  peak_usage;         /* High-water mark                          */
    size_t  total_allocations;
    size_t  total_deallocations;
} PoolStats;

/**
 * Fixed-size block memory pool
 *
 * Memory layout:
 *   [arena_start] -> [block0][block1][block2]...[blockN-1]
 *   Each block is `block_size` bytes.  Unused blocks are linked via
 *   an intrusive free-list whose node pointer is overlaid at the
 *   start of each free block.
 */
typedef struct {
    void       *arena;          /* Raw memory arena                         */
    FreeBlock  *free_list;      /* Head of free-list                        */
    size_t      block_size;     /* Size of each block (bytes)               */
    size_t      block_count;    /* Total number of blocks                   */
    size_t      used_count;     /* Currently allocated blocks               */
    size_t      peak_usage;     /* Peak allocated blocks                    */
    size_t      total_allocs;   /* Lifetime allocation count                */
    size_t      total_frees;    /* Lifetime deallocation count              */
} MemoryPool;

/* ========================================================================== */
/*  API                                                                        */
/* ========================================================================== */

/**
 * Create a memory pool.
 * @param block_size   Size of each block in bytes (must be >= sizeof(void*))
 * @param block_count  Number of blocks to pre-allocate
 * @return             Pointer to pool, or NULL on failure
 */
MemoryPool *pool_create(size_t block_size, size_t block_count);

/**
 * Destroy a memory pool and release all memory.
 */
void pool_destroy(MemoryPool *pool);

/**
 * Allocate a single block from the pool.  O(1).
 * @return  Pointer to block, or NULL if pool is exhausted
 */
void *pool_alloc(MemoryPool *pool);

/**
 * Return a block to the pool.  O(1).
 * The caller must ensure `ptr` was obtained from this pool.
 */
void pool_free(MemoryPool *pool, void *ptr);

/**
 * Reset the pool: mark all blocks as free without releasing memory.
 */
void pool_reset(MemoryPool *pool);

/**
 * Get pool statistics.
 */
PoolStats pool_get_stats(const MemoryPool *pool);

/**
 * Print pool statistics to stdout.
 */
void pool_print_stats(const MemoryPool *pool);

#endif /* MEMORY_POOL_H */
