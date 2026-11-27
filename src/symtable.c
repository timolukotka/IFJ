/**
* @file symtable.c
 * @brief Implementation of the table of symbols
 * Project: IFJ26 Compiler
 * @author <Timotej Vojtas> <xvojtat00>
 */

#include <stdio.h>
#include "bst.h"
#include "symtable.h"

static void init_stack(scope_stack_t *s)
{
    s->top = NULL;
}

static bool is_empty(const scope_stack_t *s)
{
    return (s->top == NULL);
}

static bool push(scope_stack_t *s, bst_node_t *tree)
{
    elem_t *new_elem_ptr = (elem_t *)malloc(sizeof(elem_t));

    if (new_elem_ptr == NULL) return false;

    new_elem_ptr->tree = tree;
    new_elem_ptr->scope_id = 0;
    new_elem_ptr->next = s->top;
    s->top = new_elem_ptr;
    return true;
}

static void pop(scope_stack_t *s)
{
    if (is_empty(s)) return;

    elem_t *old_top = s->top;
    s->top = s->top->next;
    free(old_top);
}

static bst_node_t *top(scope_stack_t *s)
{
    return s->top->tree;
}

bool init_symtable(sym_table_t *table)
{
    if (table == NULL) return false;

    // Allocating stack of the levels of scope
    table->current_levels = (scope_stack_t *)malloc(sizeof(scope_stack_t));
    if (table->current_levels == NULL) return false;

    init_stack(table->current_levels);
    table->next_scope_id = 0;

    // Pushing the empty avl tree to the top of the stack
    if (!push(table->current_levels, NULL))
    {
        free(table->current_levels);
        table->current_levels = NULL;
        return false;
    }

    table->current_levels->top->scope_id = 0;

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

    table->next_scope_id++;
    table->current_levels->top->scope_id = table->next_scope_id;

    return true;
}

void symtable_exit_scope(sym_table_t *table)
{
    if (table == NULL) return;
    if (table->current_levels == NULL) return;
    if (is_empty(table->current_levels)) return;

    bst_delete_tree(top(table->current_levels));
    pop(table->current_levels);
}

bool symtable_insert_symbol(sym_table_t *symtable, const char *key, sym_data_t data)
{
    if (symtable == NULL) return false;
    if (symtable->current_levels == NULL) return false;
    if (is_empty(symtable->current_levels)) return false;

    data.scope_id = symtable->current_levels->top->scope_id;

    bst_node_t *updated_tree = insert_node(top(symtable->current_levels), key, data);
    if (updated_tree == NULL) return false;

    symtable->current_levels->top->tree = updated_tree;
    return true;
}

sym_data_t* symtable_search_local(sym_table_t *symtable, const char *key)
{
    if (symtable == NULL) return NULL;
    if (symtable->current_levels == NULL) return NULL;
    if (is_empty(symtable->current_levels)) return NULL;

    bst_node_t *found = search_tree(top(symtable->current_levels), key);

    if (found == NULL) return NULL;
    return &(found->data);
}

sym_data_t* symtable_search(sym_table_t *symtable, const char *key)
{
    if (symtable == NULL) return NULL;
    if (symtable->current_levels == NULL) return NULL;
    if (is_empty(symtable->current_levels)) return NULL;

    elem_t *current_elem = symtable->current_levels->top;

    while (current_elem != NULL)
    {
        bst_node_t *found = search_tree(current_elem->tree, key);
        if (found != NULL) return &(found->data);

        current_elem = current_elem->next;
    }

    return NULL;
}

void symtable_delete_table(sym_table_t *symtable)
{
    if (symtable == NULL) return;
    if (symtable->current_levels != NULL)
    {
        elem_t *current_elem = symtable->current_levels->top;

        while (current_elem != NULL)
        {
            bst_delete_tree(current_elem->tree);
            pop(symtable->current_levels);
            current_elem = symtable->current_levels->top;
        }

        free(symtable->current_levels);
        symtable->current_levels = NULL;
    }
    symtable->next_scope_id = 0;
}