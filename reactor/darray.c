#include <stdlib.h>
#include <errno.h>

#include "darray.h"


darray_st* darray_create(int capacity, int growth)
{
    darray_st   *da = NULL;
    void        **elems = NULL;
    int         size;

    da = malloc(sizeof(darray_st));
    if (da == NULL) {
        goto error;
    }

    size = capacity > 0 ? capacity : growth;
    elems = malloc(sizeof(void *) * size);
    if (elems == NULL) {
        goto error;
    }

    da->capacity = size;
    da->growth = growth;
    da->len = 0;
    da->elems = elems;

    return da;

error:
    if (da != NULL) {
        free(da);
    }

    if (elems != NULL) {
        free(elems);
    }

    return NULL;
}

void darray_destroy(darray_st *da)
{
    da->capacity = 0;
    da->len = 0;

    if (da->elems != NULL) {
        free(da->elems);
        da->elems = NULL;
    }

    free(da);
}

int darray_resize(darray_st *da)
{
    void    **elems;
    int     new_size;
    int     err = 0;

    if (da->growth <= 0) {
        err = -ERANGE;
        goto out;
    }

    new_size = da->capacity + da->growth;
    elems = realloc(da->elems, sizeof(void *) * new_size);
    if (elems == NULL) {
        err = -ENOMEM;
        goto out;
    }

    da->elems = elems;
    da->capacity = new_size;

out:
    return err;
}

int darray_elem_add(darray_st *da, void *elem)
{
    int     err = 0;

    if (da->len == da->capacity) {
        err = darray_resize(da);
        if (err) {
            goto out;
        }
    }

    da->elems[da->len] = elem;
    da->len++;

out:
    return err;
}

int darray_elem_remove(darray_st *da, void *elem)
{
    int     hole_idx = -1;
    int     err = 0;

    for (int i = 0; i < da->len; i++) {
        if (da->elems[i] == elem) {
            da->elems[i] = NULL;
            hole_idx = i;
            break;
        }
    }

    if (hole_idx == -1) {
        err = -EINVAL;
        goto out;
    }

    for (int i = hole_idx; i < da->len - 1; i++) {
        da->elems[i] = da->elems[i+1];
    }

    da->len--;
    da->elems[da->len] = NULL;

out:
    return err;
}

void* darray_elem_find(darray_st *da, darray_iterate_fn cmp, void *data)
{
    for (int i = 0; i < da->len; i++) {
        if (cmp(da->elems[i], data) == 0) {
            return da->elems[i];
        }
    }

    return NULL;
}

void darray_elem_iterate(darray_st *da, darray_iterate_fn iterate, void *data)
{
    for (int i = 0; i < da->len; i++) {
        if (iterate(da->elems[i], data) != 0) {
            break;
        }
    }
}

