/**
* @file bst.h
 * @brief Handler of the AVL tree (Weigth-Balanced Binary Search Tree)
 * Project: IFJ26 Compiler
 * @author <Timotej Vojtas> <xvojtat00>
 */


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

// Enum type for the data type of symbol in IFJ26
typedef enum
{
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_UNIT,
    TYPE_BOOL  // for potential extension BOOLTHEN
} sym_data_type_t;

// Enum type for the kind of symbol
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
    sym_data_type_t data_type;
    bool initialized; // Check for whether variable has value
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


/**
 * @brief Creates a new node (tree).
 *
 * @param key Name/key of the symbol.
 * @param data Data of the symbol.
 * @return Pointer to the new node (tree), or NULL in case malloc fails.
 */
bst_node_t *create_node(bst_key_t key, sym_data_t data);


/**
 * @brief Inserts a new node using key and data to a tree from the root.
 *
 * Updates key data if key already exists in a node in the tree.
 *
 * @param root Root of the tree.
 * @param key Name/key of the symbol.
 * @param data Data of the symbol.
 * @return Pointer to the updated tree root, or NULL in failure.
 */
bst_node_t *insert_node(bst_node_t *root, bst_key_t key, sym_data_t data);


/**
 * @brief Safely searches for a node with the given key as its key.
 *
 * @param root Root of the tree.
 * @param key Key to search for.
 * @return Pointer to the found node, or NULL if key is not found within the tree from the root.
 */
bst_node_t *search_tree(bst_node_t *root, bst_key_t key);


/**
 * @brief Deletes the whole tree from under the root (including the root).
 *
 * @param root Root of the tree to delete.
 */
void bst_delete_tree(bst_node_t *root);

#endif

