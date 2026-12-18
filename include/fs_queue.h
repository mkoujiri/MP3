#ifndef FS_QUEUE_H
#define FS_QUEUE_H

#include "fs.h"

typedef struct FS_Queue {
    struct FS_Queue *next;
    struct FS *fs;
} FS_Queue;

extern struct FS_Queue *queue;

struct FS_Queue *make_ordered_queue(struct FS *fs);
struct FS_Queue *make_shuffled_queue(struct FS *fs);
void set_queue(struct FS_Queue *queue);
void _free_queue(struct FS_Queue *queue);
void set_queue_head(struct FS_Queue *new_head);
void push_queue(struct FS_Queue *queue);
void push_queue_head(struct FS_Queue *queue);
void pop_queue(size_t idx);
struct FS_Queue *queue_idx(size_t idx);
size_t queue_len(struct FS_Queue *queue);
// struct FS_Queue *queue_idx(size_t idx);
// void _queue();

void init_queue(void);


#endif // QUEUE_H