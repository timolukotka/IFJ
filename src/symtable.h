/**
* @file symtable.h
 * @brief Handler of the table of symbols
 * Project: IFJ26 Compiler
 * @author <Timotej Vojtas> <xvojtat00>
 */


#ifndef SYMTABLE_H
#define SYMTABLE_H

#include <stdbool.h>
#include "bst.h"

/*
 *==========================================================================
 *  1. DATA TYPES AND STRUCTURES
 *==========================================================================
 */

typedef struct elem
{
    bst_node_t *tree;
    int scope_id;
    struct elem *next;
} elem_t;

typedef struct scope_stack
{
    elem_t *top;
} scope_stack_t;

// structure for the table of symbols
typedef struct
{
    scope_stack_t *current_levels;   // Stack of the BST tree for local scope (bottom = global scope, top = innermost local scope
    int next_scope_id;
} sym_table_t;

/*
 *==========================================================================
 *  2. FUNCTION PROTOTYPES (INTERFACE FOR PARSER)
 *==========================================================================
 */


/**
 * @brief Initialises an empty table of symbols and its stack of scopes.
 *
 * @param symtable Pointer to the symbol table.
 * @return true on success, false if memory allocation fails.
 */
bool init_symtable(sym_table_t *symtable);

//  ========================== SCOPES ==========================


/**
 * @brief Creates a new level of scope (e.g. entering the body of an if block).
 *
 * @param symtable Pointer to the symbol table.
 * @return true on success, false if the memory allocation fails.
 */
bool symtable_enter_scope(sym_table_t *symtable);


/**
 * @brief Leaves the current level of scope.
 *
 * @param symtable Pointer to the symbol table.
 */
void symtable_exit_scope(sym_table_t *symtable);

// ===================== WORK WITH SYMBOLS =====================


/**
 * @brief Inserts a new symbol to the current level of scope.
 *
 * Insert(T, K, Data) ... table, name, data.
 *
 * @param symtable Pointer to the symbol table.
 * @param key Name/key of the symbol.
 * @param data Data of the symbol.
 * @return true on success, false if the memory allocation of a node fails.
 */
bool symtable_insert_symbol(sym_table_t *symtable, const char *key, sym_data_t data);


/**
 * @brief Looks for a key in all the active levels of scope, from the local all the way to the global.
 *
 * Combines searching for a key and returning a pointer to the data from it.
 *
 * @param symtable Pointer to the symbol table.
 * @param key Key to search for.
 * @return Pointer to the symbol data, or NULL if the symbol is not found.
 */
sym_data_t* symtable_search(sym_table_t *symtable, const char *key);


/**
 * @brief Looks for a key in the current block (for redefinition attempts checking and shadowing).
 *
 * @param symtable Pointer to the symbol table.
 * @param key Key to search for.
 * @return Pointer to the symbol data, or NULL if not found in the current scope.
 */
sym_data_t* symtable_search_local(sym_table_t *symtable, const char *key);

// ====================== MEMORY CLEANING ======================


/**
 * @brief Deletes the whole table of symbols, frees all its trees and stacks.
 *
 * @param symtable Pointer to the symbol table.
 */
void symtable_delete_table(sym_table_t *symtable);

#endif