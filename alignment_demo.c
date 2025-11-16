#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

// Simulating the original buggy structure
typedef struct {
    uint32_t refcount;  // 4 bytes
} header_buggy_t;

// Fixed version with padding
typedef struct {
    uint32_t refcount;  // 4 bytes
    uint32_t padding;   // 4 bytes
} header_fixed_t;

// The data structure that needs 8-byte alignment (mimicking _z_slice_t)
typedef struct {
    size_t len;
    const uint8_t *start;
    void (*deleter)(void *data, void *context);
    void *context;
} data_t;

// This mimics what _z_slice_clear does - accessing fields through pointer
void clear_data(data_t *d) {
    if (d->start != NULL) {
        if (d->deleter) {
            d->deleter((void*)d->start, d->context);
        }
        d->len = 0;
        d->start = NULL;
    }
}

// Simulate getting value from RC (like _z_simple_rc_value)
data_t* get_buggy_value(void *alloc) {
    return (data_t*)((char*)alloc + sizeof(header_buggy_t));
}

data_t* get_fixed_value(void *alloc) {
    return (data_t*)((char*)alloc + sizeof(header_fixed_t));
}

int main() {
    printf("=== Demonstrating the alignment bug ===\n\n");

    // Buggy version: allocate 4 bytes header + data
    void *buggy_alloc = malloc(sizeof(header_buggy_t) + sizeof(data_t));
    data_t *buggy_data = get_buggy_value(buggy_alloc);

    // Initialize the structure (like _z_simple_rc_init does with memcpy)
    data_t init_val = {.len = 100, .start = (uint8_t*)0x1234, .deleter = NULL, .context = NULL};
    memcpy(buggy_data, &init_val, sizeof(data_t));

    printf("Buggy allocation:\n");
    printf("  Header at:     %p (offset 0)\n", buggy_alloc);
    printf("  Data starts:   %p (offset %zu)\n", (void*)buggy_data, sizeof(header_buggy_t));
    printf("  Data address mod 8: %zu\n", (size_t)buggy_data % 8);
    printf("  Is 8-byte aligned? %s\n",
           ((size_t)buggy_data % 8 == 0) ? "YES" : "NO ❌");

    printf("\n  Trying to access misaligned data_t fields...\n");
    // This is what triggers FILC - accessing struct fields through misaligned pointer
    clear_data(buggy_data);
    printf("  Accessed (FILC should have caught this!)\n\n");

    // Fixed version: allocate 8 bytes header + data
    void *fixed_alloc = malloc(sizeof(header_fixed_t) + sizeof(data_t));
    data_t *fixed_data = get_fixed_value(fixed_alloc);
    memcpy(fixed_data, &init_val, sizeof(data_t));

    printf("Fixed allocation:\n");
    printf("  Header at:     %p (offset 0)\n", fixed_alloc);
    printf("  Data starts:   %p (offset %zu)\n", (void*)fixed_data, sizeof(header_fixed_t));
    printf("  Data address mod 8: %zu\n", (size_t)fixed_data % 8);
    printf("  Is 8-byte aligned? %s\n",
           ((size_t)fixed_data % 8 == 0) ? "YES ✓" : "NO");

    printf("\n  Trying to access properly aligned data_t fields...\n");
    clear_data(fixed_data);
    printf("  Accessed successfully!\n\n");

    printf("=== Why FILC complains ===\n");
    printf("FILC checks alignment when:\n");
    printf("  - Dereferencing struct pointers (like d->start)\n");
    printf("  - Calling functions with struct pointers\n");
    printf("  - Using memcpy on structures\n\n");

    printf("Buggy pointer: %p ends in ...%02lx (mod 8 = %zu)\n",
           (void*)buggy_data, (size_t)buggy_data & 0xFF, (size_t)buggy_data % 8);
    printf("Fixed pointer:  %p ends in ...%02lx (mod 8 = %zu)\n",
           (void*)fixed_data, (size_t)fixed_data & 0xFF, (size_t)fixed_data % 8);

    free(buggy_alloc);
    free(fixed_alloc);

    return 0;
}
