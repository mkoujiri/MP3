#include "fs_queue.h"

struct FS_Queue *queue;

struct FS_Queue *make_ordered_queue(struct FS *fs) {
    // TODO maybe handle single song instance in this function?
    // create copy of fs children
    // single case
    if(fs->len == 0) {
        struct FS_Queue *new_queue = (struct FS_Queue *)malloc(sizeof(struct FS_Queue));
        new_queue->fs = fs;
        new_queue->next = nullptr;
        return new_queue;
    }

    // TODO _make_queue() function
    struct FS_Queue *new_queue = malloc(sizeof(struct FS_Queue));
    new_queue->next = nullptr;
    new_queue->fs = nullptr;
    struct FS_Queue *head = new_queue;
    for(size_t i = 0; i < fs->len; i++) {
        new_queue->fs = fs->children[i];
        struct FS_Queue *next = malloc(sizeof(struct FS_Queue));
        new_queue->next = next;
        next->next = nullptr;
        new_queue = next;
    }
    return head;
}

struct FS_Queue *make_shuffled_queue(struct FS *fs) {
    struct FS *fs_copy = copy_fs(fs);
    size_t size = sizeof(fs_copy->children[0]);
    char tmp[size];
    char *arr = (void *)fs_copy->children;
    size_t stride = size * sizeof(char);

    if (fs_copy->len > 1) {
        size_t i;
        for (i = 0; i < fs_copy->len - 1; ++i) {
            size_t rnd = (size_t) rand();
            size_t j = i + rnd / (RAND_MAX / (fs_copy->len - i) + 1);

            memcpy(tmp, arr + j * stride, size);
            memcpy(arr + j * stride, arr + i * stride, size);
            memcpy(arr + i * stride, tmp, size);
        }
    }
    return make_ordered_queue(fs_copy);
}

void set_queue(struct FS_Queue *new_queue) {
    if(queue != nullptr)
        _free_queue(queue);
    queue = new_queue;
}

void set_queue_head(struct FS_Queue *new_head) {
    new_head->next = queue->next;
    queue->next = nullptr;
    _free_queue(queue);
    queue = new_head;
}

void _free_queue(struct FS_Queue *queue) {
    if(queue->next != nullptr)
        _free_queue(queue->next);
    free(queue);
}

// void shuffle_queue(struct FS_Queue *queue) {
//     // inefficient shuffle of queue
//     struct FS_Queue * prev, * current = queue;
//     struct FS_Queue
//     while()
// }

void init_queue(void) {
    queue = (struct FS_Queue *)malloc(sizeof(struct FS_Queue));
    queue = nullptr;
}