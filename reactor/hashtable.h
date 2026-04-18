#ifndef __HASHTABLE_H__
#define __HASHTABLE_H__

#include <stdint.h>

#include "list.h"


typedef struct hashtbl_t {
    int             bucket_size;
    uint32_t        bucket_mask;
    list_st         *buckets;
} hashtbl_st;

typedef int (*hashtbl_iterate_fn)(void *item, void *data);


hashtbl_st* hashtbl_create(int bucket_nr);

void hashtbl_destroy(hashtbl_st *htbl);

void* hashtbl_item_find(hashtbl_st *htbl, uint32_t key);

int hashtbl_item_insert(hashtbl_st *htbl, uint32_t key, void *item);

int hashtbl_item_delete(hashtbl_st *htbl, uint32_t key);

void hashtbl_item_iterate(hashtbl_st *htbl, hashtbl_iterate_fn iterate, void *data);

#endif  /* __HASHTABLE_H__ */
