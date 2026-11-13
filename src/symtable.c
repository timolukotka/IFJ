#include <stdio.h>
#include "bst.c"
#include "symtable.h"

static void init_stack(stack_t *s)
{
    s->top = NULL;
}

static bool push(stack_t *s, bst_node_t *tree)
{
    elem_t *new_elem_ptr = (elem_t *)malloc(sizeof(elem_t));

    if (new_elem_ptr == NULL) return false;

    new_elem_ptr->tree = tree;
    new_elem_ptr->next = s->top;
    s->top = new_elem_ptr;
    return true;
}

static void pop(stack_t *s)
{
    if (s->top == NULL) return;

    elem_t *old_top = s->top;
    s->top = s->top->next;
    free(old_top);
}

static bst_node_t *top(stack_t *s)
{
    return s->top->tree;
}

static bool is_empty(stack_t *s)
{
    return (s->top == NULL);
}

