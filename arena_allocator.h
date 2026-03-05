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
    Arena_Node          *head_used; // Pointer to used nodes list head (allocated by user).
    Arena_Node          *head_free; // Pointer to free nodes list head (waiting to be allocated by user).
    Arena_User_Malloc   *gpalloc;   // General purpose memory allocation function pointer.
    Arena_User_Free     *gpfree;    // General purpose memory free function pointer.
    Arena_Size           node_size; // Common node size in this arena.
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

    allocator->head_used = NULL;
    allocator->head_free = NULL;
    allocator->node_size = node_size;
    allocator->gpalloc   = &malloc;
    allocator->gpfree    = &free;
}

void arena_gpa(Arena_Allocator *allocator, Arena_User_Malloc *user_malloc, Arena_User_Free *user_free) {
    assert(allocator->head_used == NULL && allocator->head_free == NULL);
    assert(user_malloc != NULL && user_free != NULL);

    allocator->gpalloc = user_malloc;
    allocator->gpfree  = user_free;
}

inline static Arena_Node *arena_search_node_list(Arena_Node *head, Arena_Size bytes_available, Arena_Node **prev) {
    while (head != NULL && head->used + bytes_available > head->size) {
        if (prev != NULL) (*prev) = head;
        head = head->next;
    } return head;
}

void *arena_alloc(Arena_Allocator *allocator, Arena_Size block_size) {
    Arena_Node *node = arena_search_node_list(allocator->head_used, block_size, NULL);
    if (node == NULL) {
        Arena_Node *prev_free = NULL;

        node = arena_search_node_list(allocator->head_free, block_size, &prev_free);
        if (node != NULL && prev_free != NULL) {
            prev_free->next = node->next; 
        } else if (node != NULL) {
            allocator->head_free = node->next;
        } else {
            Arena_Size node_size = allocator->node_size;
            if (block_size > node_size) {
                node_size = block_size;
            }

            node = (Arena_Node *)allocator->gpalloc(sizeof(*node) + block_size);
        }

        node->next              = allocator->head_used; 
        allocator->head_used    = node;
    }

    void *block = (uint8_t*)(node) + sizeof(*node) + node->used;
    node->used += block_size;
    return block;
}

void arena_clear(Arena_Allocator *allocator) {
    Arena_Node *node = allocator->head_used;
    while (node != NULL) {
        node->used = 0;

        if (node->next == NULL) {
            node->next = allocator->head_free;
        }

        node = node->next;
    }

    allocator->head_free = allocator->head_used;
    allocator->head_used = NULL;
}

inline static void arena_free_node_list(Arena_Allocator *allocator, Arena_Node *head) {
    while (head != NULL) {
        Arena_Node *next = head->next;
        allocator->gpfree(head);
        head = next;
    }
}

void arena_free(Arena_Allocator *allocator) {
    arena_free_node_list(allocator, allocator->head_used);
    arena_free_node_list(allocator, allocator->head_free);
}

#endif

#endif //!__ARENA_ALLOCATOR_H__
