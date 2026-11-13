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
    bst_node_t *root;
    struct elem *next;
} elem_t;

typedef struct stack
{
    elem_t *top;
} stack_t;

// structure for the table of symbols
typedef struct
{
    bst_node_t *tree_root;        // BST tree for functions of the highest level
    stack_t *current_levels;   // Stack of the BST tree for local scope
} sym_table_t;

/*
 *==========================================================================
 *  2. FUNCTION PROTOTYPES (INTERFACE FOR PARSER)
 *==========================================================================
 */


// Initialises an empty table of symbols and its stack of scopes
void innit_symtable(sym_table_t *symtable);

//  ========================== SCOPES ==========================

// Creates a new level of scope
// e.g. entering the body of an if block
// Returns false if the memory allocation fails
bool symtable_enter_scope(sym_table_t *symtable);

// Leaves the current level of scope
void symtable_exit_scope(sym_table_t *symtable);

// ===================== WORK WITH SYMBOLS =====================

// Inserts a new symbol to the current level of scope
// Insert(T, K, Data) ... table, name, data
// Returns false if the memory allocation of a node fails
bool symtable_insert_symbol(sym_table_t *symtable, const char *key, sym_data_t data);

// Looks for a key in all the active levels of scope, from the local all the way to the global
// Combines searching for a key and returning a pointer to the data from it
// Returns NULL if the symbol is not found
sym_data_t* symtable_search(sym_table_t *symtable, const char *key);

// Looks for a key in the current block
// for redefinition attempts checking and shadowing
sym_data_t* symtable_search_local(sym_table_t *symtable, const char *key);

// ====================== MEMORY CLEANING ======================

// Deletes the whole table of symbols, frees all its trees and stacks
void symtable_delete_table(sym_table_t *symtable);

#endif