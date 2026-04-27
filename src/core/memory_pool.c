/*
 * ============================================================================
 * File: memory_pool.c
 * Description: Fixed-size block memory pool allocator implementation.
 * ============================================================================
 */

#include "../../include/core/memory_pool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ========================================================================== */
/*  CREATION / DESTRUCTION                                                     */
/* ========================================================================== */

MemoryPool *pool_create(size_t block_size, size_t block_count)
{
    /* Enforce minimum block size (must fit a free-list pointer) */
    if (block_size < sizeof(FreeBlock)) {
        block_size = sizeof(FreeBlock);
    }

    MemoryPool *pool = (MemoryPool *)malloc(sizeof(MemoryPool));
    if (!pool) return NULL;

    pool->block_size  = block_size;
    pool->block_count = block_count;
    pool->used_count  = 0;
    pool->peak_usage  = 0;
    pool->total_allocs = 0;
    pool->total_frees  = 0;

    /* Allocate contiguous arena */
    pool->arena = malloc(block_size * block_count);
    if (!pool->arena) {
        free(pool);
        return NULL;
    }

    /* Initialise free-list: chain all blocks together */
    pool->free_list = NULL;
    for (size_t i = 0; i < block_count; i++) {
        FreeBlock *block = (FreeBlock *)((char *)pool->arena + i * block_size);
        block->next = pool->free_list;
        pool->free_list = block;
    }

    return pool;
}

void pool_destroy(MemoryPool *pool)
{
    if (!pool) return;
    free(pool->arena);
    free(pool);
}

/* ========================================================================== */
/*  ALLOCATION / DEALLOCATION                                                  */
/* ========================================================================== */

void *pool_alloc(MemoryPool *pool)
{
    if (!pool || !pool->free_list) return NULL;

    /* Pop from free-list head — O(1) */
    FreeBlock *block = pool->free_list;
    pool->free_list = block->next;
    pool->used_count++;
    pool->total_allocs++;

    if (pool->used_count > pool->peak_usage) {
        pool->peak_usage = pool->used_count;
    }

    /* Zero the block for safety */
    memset(block, 0, pool->block_size);
    return (void *)block;
}

void pool_free(MemoryPool *pool, void *ptr)
{
    if (!pool || !ptr) return;

    /* Push onto free-list head — O(1) */
    FreeBlock *block = (FreeBlock *)ptr;
    block->next = pool->free_list;
    pool->free_list = block;
    pool->used_count--;
    pool->total_frees++;
}

void pool_reset(MemoryPool *pool)
{
    if (!pool) return;

    /* Re-chain all blocks into the free list */
    pool->free_list = NULL;
    for (size_t i = 0; i < pool->block_count; i++) {
        FreeBlock *block = (FreeBlock *)((char *)pool->arena + i * pool->block_size);
        block->next = pool->free_list;
        pool->free_list = block;
    }
    pool->used_count = 0;
}

/* ========================================================================== */
/*  STATISTICS                                                                 */
/* ========================================================================== */

PoolStats pool_get_stats(const MemoryPool *pool)
{
    PoolStats stats = {0};
    if (!pool) return stats;

    stats.total_blocks       = pool->block_count;
    stats.used_blocks        = pool->used_count;
    stats.free_blocks        = pool->block_count - pool->used_count;
    stats.block_size         = pool->block_size;
    stats.total_bytes        = pool->block_size * pool->block_count;
    stats.peak_usage         = pool->peak_usage;
    stats.total_allocations  = pool->total_allocs;
    stats.total_deallocations = pool->total_frees;

    return stats;
}

void pool_print_stats(const MemoryPool *pool)
{
    if (!pool) return;

    PoolStats s = pool_get_stats(pool);

    printf("\n");
    printf("  Memory Pool Statistics\n");
    printf("  ──────────────────────────────────────\n");
    printf("  Block Size:        %zu bytes\n", s.block_size);
    printf("  Total Blocks:      %zu\n", s.total_blocks);
    printf("  Used Blocks:       %zu\n", s.used_blocks);
    printf("  Free Blocks:       %zu\n", s.free_blocks);
    printf("  Peak Usage:        %zu (%.1f%%)\n",
           s.peak_usage, (double)s.peak_usage / s.total_blocks * 100.0);
    printf("  Arena Size:        %zu bytes (%.1f KB)\n",
           s.total_bytes, s.total_bytes / 1024.0);
    printf("  Total Allocs:      %zu\n", s.total_allocations);
    printf("  Total Frees:       %zu\n", s.total_deallocations);
    printf("\n");
}
