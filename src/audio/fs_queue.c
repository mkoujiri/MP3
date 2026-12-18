#include "fs_queue.h"

struct FS_Queue *queue;

struct FS_Queue *make_ordered_queue(struct FS *_fs) {
    // TODO maybe handle single song instance in this function?
    // create copy of fs children
    // single case
    if(_fs->len == 0) {
        struct FS_Queue *new_queue = (struct FS_Queue *)malloc(sizeof(struct FS_Queue));
        new_queue->fs = _fs;
        new_queue->next = nullptr;
        return new_queue;
    }

    // TODO _make_queue() function
    struct FS_Queue *new_queue = malloc(sizeof(struct FS_Queue));
    new_queue->next = nullptr;
    struct FS_Queue *head = new_queue;
    for(size_t i = 0; i < _fs->len; i++) {
        new_queue->fs = _fs->children[i];
        if(i == _fs->len - 1) break;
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
    // TODO free fs_copy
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

void push_queue(struct FS_Queue *new_queue) {
    struct FS_Queue *tail = queue;
    while(tail->next != nullptr) {
        tail = tail->next;
    }
    tail->next = new_queue;
}

void push_queue_head(struct FS_Queue *new_queue) {
    // NOTE: keeps current playback, but adds to second spot
    struct FS_Queue *tail = new_queue;
    while(tail->next != nullptr) {
        tail = tail->next;
    }
    tail->next = queue->next;
    queue->next = new_queue;
}

void _free_queue(struct FS_Queue *queue) {
    if(queue->next != nullptr)
        _free_queue(queue->next);
    free(queue);
}

size_t queue_len(struct FS_Queue *queue) {
    return queue == nullptr ? 0 : 1 + queue_len(queue->next);
}

void pop_queue(size_t idx) {
    struct FS_Queue *prev = nullptr, *queue_head = queue;
    for(size_t i = 0; i < idx && queue_head != nullptr; i++) {
        prev = queue_head;
        queue_head = queue_head->next;
    }
    if(prev != nullptr)
        prev->next = queue_head->next;
    else // case of idx=0
        queue = queue_head->next;
    queue_head->next = nullptr;
    free(queue_head);
}

struct FS_Queue *queue_idx(size_t idx) {
    size_t len = queue_len(queue);
    assert(idx < len);

    struct FS_Queue *walker = queue;
    for(size_t i = 0 ; i < idx; i++) {
        walker = walker->next;
    }
    return walker;
}

// size_t queue_idx(struct FS_Queue *idx) {
//     struct FS_Queue *queue_head = queue;
//     size_t i = 0;
//     while(queue_head != nullptr) {
//         if(strcmp(idx->fs->path, queue_head->fs->path) == 0) {
//             break;
//         }
//         i++;
//         queue_head = queue_head->next;
//     }
//     return i;
// }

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