#ifndef BST_H
#define BST_H

#include <stdbool.h>
#include <stdlib.h>

/*
 *==========================================================================
 *  1. DATA TYPES AND STRUCTURES
 *==========================================================================
 */

typedef const char *bst_key_t; // for simplification

// Enum type for the data type of a symbol in IFJ26
typedef enum
{
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_UNIT,
    TYPE_BOOL  // for potential extension BOOLTHEN
} sym_data_type_t;

// Enum type for the kind of a symbol
typedef enum
{
    SYMBOL_VAR, // Modifiable variable
    SYMBOL_VAL, // Unmodifiable value
    SYMBOL_FUNC // Function
} sym_kind_t;

// Structure storing information about a symbol
typedef struct
{
    sym_kind_t kind;
    sym_data_type_t data_type;    bool initialized; // Check for whether a variable has a value
    int param_cnt;    // Number of parameters of a function
} sym_data_t;

typedef struct bst_node
{   bst_key_t key;
    sym_data_t data;
    int height; // height of the tree starting from this node
    struct bst_node *left; // pointer to the left child
    struct bst_node *right; // pointer to the right child
} bst_node_t;

/*
 *==========================================================================
 *  2. FUNCTION PROTOTYPES (INTERFACE FOR SYMTABLE)
 *==========================================================================
 */

// Creates a new node (tree) or NULL in case malloc fails
// Takes parameters key (name) and data
bst_node_t *create_node(bst_key_t key, sym_data_t data);

// Inserts a new node using parameters key and data to a tree from the parameter root
// Returns NULL in failure
// Updates key data if key already exists in a node in the tree
bst_node_t *insert_node(bst_node_t *root, bst_key_t key, sym_data_t data);

// Safely searches for a node with the parameter key as its key
// returns NULL if key is not found within the tree from the root (parameter root)
bst_node_t *search_tree(bst_node_t *root, bst_key_t key);

// Deletes the whole tree from under the root (including the root)
void bst_delete_tree(bst_node_t *root);

#endif