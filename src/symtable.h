#ifndef SYMTABLE_H
#define SYMTABLE_H

#include <stdbool.h>

typedef enum
{
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_UNIT,
    TYPE_BOOL
} sym_data_type_t;

typedef enum
{
    SYMBOL_VAR,
    SYMBOL_VAL,
    SYMBOL_FUNCTION
} sym_kind_t;

typedef struct
{
    sym_kind_t kind;
    sym_data_type_t data_type;
    bool initialized;
    int param_cnt;
} sym_data_t;

typedef struct
{
    void *tree_root;
    void *current_levels;
} sym_table_t;

void innit_symtable(sym_table_t *symtable);

bool symtable_enter_scope(sym_table_t *symtable);

void symtable_exit_scope(sym_table_t *symtable);

bool symtable_insert_symbol(sym_table_t *symtable, const char *key, sym_data_t data);

sym_data_t* symtable_search(sym_table_t *symtable, const char *key);

sym_data_t* symtable_search_local(sym_table_t *symtable, const char *key);

void symtable_delete_table(sym_table_t *symtable);

#endif