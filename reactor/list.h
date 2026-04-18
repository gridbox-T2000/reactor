#ifndef __LIST_H__
#define __LIST_H__

typedef struct list_t list_st;

struct list_t {
    list_st *next;
    list_st *prev;
};

#define LIST_HEAD_INIT(name) { &(name), &(name) }

static inline void list_init(list_st *node)
{
    node->next = node;
    node->prev = node;
}

static inline void
__list_add(list_st *entry, list_st *prev, list_st *next)
{
    next->prev = entry;
    entry->next = next;
    entry->prev = prev;
    prev->next = entry;
}

static inline void
list_add(list_st *entry, list_st *head)
{
    __list_add(entry, head, head->next);
}

static inline void
list_add_tail(list_st *entry, list_st *head)
{
    __list_add(entry, head->prev, head);
}

static inline void
__list_del(list_st *prev, list_st *next)
{
    next->prev = prev;
    prev->next = next;
}

static inline void
list_del(list_st *entry)
{
    __list_del(entry->prev, entry->next);
}

static inline int
list_empty(list_st *head)
{
    return head->next == head;
}

static inline void
__list_splice(const list_st *list, list_st *prev, list_st *next)
{
    list_st *first = list->next;
    list_st *last = list->prev;

    first->prev = prev;
    prev->next = first;

    last->next = next;
    next->prev = last;
}

static inline void list_splice_tail(list_st *list, list_st *head)
{
    if (!list_empty(list)) {
        __list_splice(list, head->prev, head);
        list_init(list);
    }
}

#define container_of(ptr, type, member) \
    (type *)((char *)(ptr) - (char *) &((type *)0)->member)

#define list_entry(ptr, type, member) \
    container_of(ptr, type, member)

#define __container_of(ptr, sample, member)             \
    (void *)container_of((ptr), __typeof__(*(sample)), member)

#define list_for_each_entry_safe(pos, tmp, head, member)        \
    for (pos = __container_of((head)->next, pos, member),       \
     tmp = __container_of(pos->member.next, pos, member);       \
     &pos->member != (head);                    \
     pos = tmp, tmp = __container_of(pos->member.next, tmp, member))


#endif  /* __LIST_H__ */
