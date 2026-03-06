#define ARENA_IMPLEMENTATION
#define ARENA_DEBUG_METRICS
#include "arena_allocator.h"

#include <string.h>
#include <stdio.h>

#define Kilobytes(__BYTES__) (1024 * (__BYTES__))
#define Megabytes(__BYTES__) (1024 * 1024 * (__BYTES__))

int          malloc_counter = 0;
static void *counting_malloc(Arena_Size block_size);
static void *gpalloc(Arena_Size block_size);
static void  gpfree(void *block);

int main(void) {
    // To start using arenas, we must create an allocator data entry.
    Arena_Allocator allocator;

    // Before allocating your first memory, we must tell arena the size
    // of memory node (or portion, or chunk) that is a minimum size requested
    // from OS if arena memory is exceeded.
    arena_init(&allocator, Kilobytes(64));

    // By default, arena allocators allocating the nodes using
    // C runtime 'malloc()' and 'free()' calls.
    // We can override this for a certain allocator.
    arena_gpa(&allocator, &gpalloc, &gpfree);

    // Now we are ready to allocate some memory.
    for (int i = 0; i < 1000; ++i) {
        for (int j = 0; j < 1000; ++j) {
            void *block = arena_alloc(&allocator, Kilobytes(8));
            memset(block, 0xDEADBEEF, Kilobytes(8));
        }

        // We invalidate all used memory. Allocated memory is not 
        // returned to an operating system, so we could use already
        // allocated memory for further user allocations.
        arena_clear(&allocator);
    }

    // After the work is done we can destroy all the memory allocated by arena
    // in one call.
    arena_free(&allocator);

    // Print out some debug metrics.
    printf("Count of arena allocations made: %lld\n", allocator.nallocs);
    printf("Count of GP allocations made:    %lld\n", allocator.ngpallocs); 
    printf("Count of overall malloc calls:   %d\n",   malloc_counter);
}

// Malloc call wrapper to count 'malloc()' calls.
static void *counting_malloc(Arena_Size block_size) {
    ++malloc_counter;
    return malloc(block_size);
}

// Our implementation of general-purpose allocation, that 
// might be used by all remaining arenas in your program.
static void *gpalloc(Arena_Size block_size) {
    // The grandmaster arena with much more bigger node sizes.
    // Not thread-safe solution, use 'thread_local' keyword
    // to make it thread-safe (which is available since C11).
    // That way each thread will have it's own 'grandmaster_allocator'.
    static Arena_Allocator grandmaster_allocator;

    // If grandmaster allocator wasn't initialized yet (first 'gpalloc()' call)
    // then we will.
    if (grandmaster_allocator.gpalloc == NULL) {
        arena_init(&grandmaster_allocator, Megabytes(1));
        arena_gpa(&grandmaster_allocator, &counting_malloc, &free);
    }

    // That's an alright solution for smaller programs, that
    // do not have an event loop or a complex logic.
    //
    // You should consider a much more precise master arena managment
    // for bigger programs. 
    //
    // Imagine using a lot of arenas, which will be freed at some point.
    // That way, we won't be able to use the memory, though it's allocated.
    return arena_alloc(&grandmaster_allocator, block_size);
}

// We do nothing because 'master_allocator' lives the whole 
// program lifetime and this function won't be called.
static void gpfree(void *block) { (void)(block); }

