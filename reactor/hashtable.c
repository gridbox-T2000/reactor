#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <assert.h>


#include "hashtable.h"


typedef struct hashtbl_node_t {
    uint32_t    key;
    void        *item;
    list_st     list;
} hashtbl_node_st;


static hashtbl_node_st* hashtbl_node_alloc(void)
{
    return malloc(sizeof(hashtbl_node_st));
}

static void hashtbl_node_free(hashtbl_node_st *node)
{
    if (node != NULL) {
        free(node);
    }
}

hashtbl_st* hashtbl_create(int bucket_nr)
{
    hashtbl_st  *htbl = NULL;
    list_st     *buckets = NULL;

    if (bucket_nr <= 0 || (bucket_nr & (bucket_nr - 1)) != 0) {
        errno = EINVAL;
        return NULL;
    }

    htbl = malloc(sizeof(hashtbl_st));
    if (htbl == NULL) {
        goto error;
    }

    buckets = malloc(sizeof(list_st) * bucket_nr);
    if (buckets == NULL) {
        goto error;
    }

    for (int i = 0; i < bucket_nr; i++) {
        list_init(&buckets[i]);
    }

    htbl->buckets = buckets;
    htbl->bucket_size = bucket_nr;
    htbl->bucket_mask = bucket_nr - 1;

    return htbl;

error:
    if (htbl != NULL) {
        free(htbl);
    }

    if (buckets != NULL) {
        free(buckets);
    }

    return NULL;
}

void hashtbl_destroy(hashtbl_st *htbl)
{
    list_st         *bucket;
    hashtbl_node_st *node, *tmp;

    for (int i = 0; i < htbl->bucket_size; i++) {
        bucket = &htbl->buckets[i];
        if (list_empty(bucket)) {
            continue;
        }

        list_for_each_entry_safe(node, tmp, bucket, list) {
            list_del(&node->list);
            hashtbl_node_free(node);
        }
    }

    if (htbl->buckets != NULL) {
        free(htbl->buckets);
    }

    free(htbl);
}

static inline uint32_t bucket_index_hash(hashtbl_st *htbl, uint32_t key)
{
    uint32_t    hash_val;

    hash_val = key & htbl->bucket_mask;

    return hash_val;
}

void* hashtbl_item_find(hashtbl_st *htbl, uint32_t key)
{
    uint32_t        idx = bucket_index_hash(htbl, key);
    list_st         *bucket = &htbl->buckets[idx];
    hashtbl_node_st *node, *tmp;
    void            *item = NULL;

    if (list_empty(bucket)) {
        goto out;
    }

    list_for_each_entry_safe(node, tmp, bucket, list) {
        if (node->key == key) {
            item = node->item;
            break;
        }
    }

out:
    return item;
}

int hashtbl_item_insert(hashtbl_st *htbl, uint32_t key, void *item)
{
    uint32_t        idx = bucket_index_hash(htbl, key);
    list_st         *bucket = &htbl->buckets[idx];
    hashtbl_node_st *node;
    int             err = 0;

    node = hashtbl_node_alloc();
    if (node == NULL) {
        err = -ENOMEM;
        goto out;
    }

    node->key = key;
    node->item = item;

    list_add_tail(&node->list, bucket);

out:
    return err;
}

int hashtbl_item_delete(hashtbl_st *htbl, uint32_t key)
{
    uint32_t        idx = bucket_index_hash(htbl, key);
    list_st         *bucket = &htbl->buckets[idx];
    hashtbl_node_st *node, *tmp;
    int             err = -ENOENT;

    if (list_empty(bucket)) {
        goto out;
    }

    list_for_each_entry_safe(node, tmp, bucket, list) {
        if (node->key == key) {
            list_del(&node->list);
            hashtbl_node_free(node);
            err = 0;
            break;
        }
    }

out:
    return err;
}

void hashtbl_item_iterate(hashtbl_st *htbl, hashtbl_iterate_fn iterate, void *data)
{
    list_st         *bucket;
    hashtbl_node_st *node, *tmp;

    for (int i = 0; i < htbl->bucket_size; i++) {
        bucket = &htbl->buckets[i];
        if (list_empty(bucket)) {
            continue;
        }

        list_for_each_entry_safe(node, tmp, bucket, list) {
            if (iterate(node->item, data) != 0) {
                return;
            }
        }
    }
}

