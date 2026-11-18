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

bool init_symtable(sym_table_t *table)
{
    if (table == NULL) return false;

    // Global scope is set to empty
    table->tree_root = NULL;

    // Allocating stack of the levels of scope
    table->current_levels = (stack_t *)malloc(sizeof(stack_t));
    if (table->current_levels == NULL) return false;

    init_stack(table->current_levels);

    // Pushing the empty avl tree to the top of the stack
    if (!push(table->current_levels, NULL))
    {
        free(table->current_levels);
        return false;
    }

    return true;
}

bool symtable_enter_scope(sym_table_t *table)
{
    if (table == NULL) return false;
    if (table->current_levels == NULL) return false;

    bool success = push(table->current_levels, NULL);
    if (!success)
    {
        return false;
    }

    return true;
}

void symtable_exit_scope(sym_table_t *table)
{
    if (table == NULL) return;
    if (table->current_levels == NULL) return;
    if (table->current_levels->top == NULL)

    bst_delete_tree(table->current_levels->top->tree);
    pop(table->current_levels);
}

bool symtable_insert_symbol(sym_table_t *symtable, const char *key, sym_data_t data)
{
    if (symtable == NULL) return false;
    if (symtable->current_levels == NULL) return false;
    if (symtable->current_levels->top == NULL) return false;

    bst_node_t *updated_tree = insert_node(symtable->current_levels->top->tree, key, data);
    if (updated_tree == NULL) return false;

    symtable->current_levels->top->tree = updated_tree;
    return true;
}

sym_data_t* symtable_search_local(sym_table_t *symtable, const char *key)
{
    if (symtable == NULL) return NULL;
    if (symtable->current_levels == NULL) return NULL;
    if (symtable->current_levels->top == NULL) return NULL;

    bst_node_t *found = search_tree(symtable->current_levels->top->tree, key);

    if (found == NULL) return NULL;
    return &(found->data);
}

sym_data_t* symtable_search(sym_table_t *symtable, const char *key)
{
    if (symtable == NULL) return NULL;
    if (symtable->current_levels == NULL) return NULL;
    if (symtable->current_levels->top == NULL) return NULL;

    elem_t *current_elem = symtable->current_levels->top;

    while (current_elem != NULL)
    {
        bst_node_t *found = search_tree(current_elem->tree, key);
        if (found != NULL) return &(found->data);

        current_elem = current_elem->next;
    }

    return NULL;
}