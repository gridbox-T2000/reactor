#ifndef __DARRAY_H__
#define __DARRAY_H__


typedef struct darray_t {
    int     capacity;
    int     growth;
    int     len;
    void    **elems;
} darray_st;

typedef int (*darray_iterate_fn)(void *elem, void *data);


darray_st* darray_create(int capacity, int growth);
void darray_destroy(darray_st *da);

int darray_elem_add(darray_st *da, void *elem);
int darray_elem_remove(darray_st *da, void *elem);

void* darray_elem_find(darray_st *da, darray_iterate_fn cmp, void *data);
void darray_elem_iterate(darray_st *da, darray_iterate_fn iterate, void *data);

static inline int darray_elem_number_get(darray_st *da)
{
    return da->len;
}

#endif  /* __DARRAY_H__ */
