#ifndef __ARENA_ALLOCATOR_H__
#define __ARENA_ALLOCATOR_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(ARENA32)
    typedef uint32_t Arena_Size;
#else
    typedef uint64_t Arena_Size;
#endif

// General purpose memory allocation function signature.
typedef void  *Arena_User_Malloc(Arena_Size block_size);
// General purpose memory free function signature.
typedef void   Arena_User_Free(void *block);

// Arena allocator's node data type.
typedef struct Arena_Node {
    struct Arena_Node  *next;       // Pointer to next arena's node.
    Arena_Size          size;       // Allocated data block size of this node (except the node size).
    Arena_Size          used;       // Number of used bytes in node.
} Arena_Node;

// Arena allocator data type.
typedef struct {
    Arena_Node          *head;      // Pointer to first node in the list of allocated nodes.
    Arena_User_Malloc   *gpalloc;   // General purpose memory allocation function pointer.
    Arena_User_Free     *gpfree;    // General purpose memory free function pointer.
    Arena_Size           node_size; // Common node size in this arena.

// Special debug metrics.
#ifdef ARENA_DEBUG_METRICS
    Arena_Size nallocs;   // Count of allocations made.
    Arena_Size ngpallocs; // Count of general-purpose allocations made.   
#endif
} Arena_Allocator;

// Initializes arena allocator with it's node minimal size assigned to 'node_size'.
void  arena_init(Arena_Allocator *allocator, Arena_Size node_size);

// Customizes general purpose allocation functions for arena allocator.
void  arena_gpa(Arena_Allocator *allocator, Arena_User_Malloc *user_malloc, Arena_User_Free *user_free);

// Allocates memory from arena.
void *arena_alloc(Arena_Allocator *allocator, Arena_Size block_size);

// Clears arena allocations (which means they are free to be allocated again,
// but not free in terms of an operating system).
void  arena_clear(Arena_Allocator *allocator);

// Frees all the memory allocated by the arena (kinda destroys the arena).
void  arena_free(Arena_Allocator *allocator);

#ifdef __cplusplus
}
#endif

#ifdef ARENA_IMPLEMENTATION

#include <assert.h>
#include <stdlib.h>

void arena_init(Arena_Allocator *allocator, Arena_Size node_size) {
    assert(node_size > 0);

    allocator->head      = NULL;
    allocator->node_size = node_size;
    allocator->gpalloc   = &malloc;
    allocator->gpfree    = &free;

#ifdef ARENA_DEBUG_METRICS
    allocator->nallocs      = 0;
    allocator->ngpallocs    = 0;
#endif
}

void arena_gpa(Arena_Allocator *allocator, Arena_User_Malloc *user_malloc, Arena_User_Free *user_free) {
    assert(allocator->head == NULL);
    assert(user_malloc != NULL && user_free != NULL);

    allocator->gpalloc = user_malloc;
    allocator->gpfree  = user_free;
}

void *arena_alloc(Arena_Allocator *allocator, Arena_Size block_size) {
    assert(block_size > 0);
#ifdef ARENA_DEBUG_METRICS
    ++allocator->nallocs;
#endif

    Arena_Node *node = allocator->head;
    while (node != NULL && node->used + block_size > node->size) {
        node = node->next;
    }

    if (node == NULL) {
        Arena_Size node_size = allocator->node_size;
        if (block_size > node_size) {
            node_size = block_size;
        }

        node            = (Arena_Node *)allocator->gpalloc(sizeof(*node) + node_size);
        node->size      = node_size;
        node->next      = allocator->head; 
        allocator->head = node;

#ifdef ARENA_DEBUG_METRICS
        ++allocator->ngpallocs;
#endif
    }

    void *block = (uint8_t*)(node) + sizeof(*node) + node->used;
    node->used += block_size;
    return block;
}

void arena_clear(Arena_Allocator *allocator) {
    for (Arena_Node *node = allocator->head; node != NULL; node = node->next) {
        node->used = 0;
    }
}

void arena_free(Arena_Allocator *allocator) {
    while (allocator->head != NULL) {
        Arena_Node *next = allocator->head->next;
        allocator->gpfree(allocator->head);
        allocator->head = next;
    }
}

#endif

#endif //!__ARENA_ALLOCATOR_H__
