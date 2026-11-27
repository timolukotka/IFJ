/**
- @file bst.c
- @brief Implementation of the AVL tree (Weigth-Balanced Binary Search Tree)
- Project: IFJ26 Compiler
- @author <Timotej Vojtas> <xvojtat00>
 */

#include "bst.h"
#include <stdlib.h>
#include <string.h>

static int safe_height(const bst_node_t *root) // helper function for easier work with height and possible NULL ptrs
{
    if (root == NULL) return 0;

    return root->height;
}

static void update_height(bst_node_t *root)
{
    if (root == NULL) return;

    int left_height = safe_height(root->left);
    int right_height = safe_height(root->right);

    root->height = left_height > right_height ? left_height + 1 : right_height + 1;
}

static bst_node_t* rotate_left(bst_node_t *root)
{
    bst_node_t *node_b = root->right;
    root->right = node_b->left;
    node_b->left = root;
    root = node_b;

    update_height(root->left);
    update_height(root->right);
    update_height(root);

    return root;
}


static bst_node_t* rotate_right(bst_node_t *root)
{
    bst_node_t *node_b = root->left;
    root->left = node_b->right;
    node_b->right = root;
    root = node_b;

    update_height(root->right);
    update_height(root->left);
    update_height(root);

    return root;
}

static bst_node_t *balance_tree(bst_node_t *root)
{
    if (root == NULL) return NULL;

    int rot_num = safe_height(root->right) - safe_height(root->left);

    if (rot_num == -2)
    {
        if (safe_height(root->left->left) >= safe_height(root->left->right))
        {
            return rotate_right(root);
        }

        root->left = rotate_left(root->left);
        return rotate_right(root);
    }

    else if (rot_num == 2)
    {
        if (safe_height(root->right->right) >= safe_height(root->right->left))
        {
            return rotate_left(root);
        }

        root->right = rotate_right(root->right);
        return rotate_left(root);
    }

    return root;
}

bst_node_t *create_node(bst_key_t key, sym_data_t data)
{
    if (key == NULL) return NULL;

    bst_node_t *new_node = (bst_node_t *)malloc(sizeof(bst_node_t));
    if (new_node == NULL) return NULL;

    char *new_key = (char *)malloc(sizeof(char)*(strlen(key) + 1));
    if (new_key == NULL)
    {
        free(new_node);
        return NULL;
    }

    strcpy(new_key, key);

    new_node->key = new_key;
    new_node->data = data;
    new_node->height = 1;
    new_node->left = NULL;
    new_node->right = NULL;

    return new_node;
}

bst_node_t *insert_node(bst_node_t *root, bst_key_t key, sym_data_t data)
{
    if (key == NULL) return NULL;

    if (root == NULL)
    {
        bst_node_t *new_node = create_node(key, data);

        if (new_node == NULL) return new_node; // Memory allocations fails

        root = new_node; // Newly created node
        return root; // We return to ptr so that it can be added to the tree

    }

    if (strcmp(key, root->key) < 0)
    {
        bst_node_t *new_left_node = insert_node(root->left, key, data);

        if (new_left_node == NULL)
        {
            return NULL;
        }

        root->left = new_left_node; // if the allocation does not fail, we assign a new pointer to the left child of root

    }

    else if (strcmp(key, root->key) > 0)
    {
        bst_node_t *new_right_node = insert_node(root->right, key, data);

        if (new_right_node == NULL)
        {
            return NULL;
        }

        root->right = new_right_node; // if the allocation does not fail, we assign a new pointer to the right child of root

    }

    else
    {
        root->data = data; // if the keys are identical, we update its data
    }

    update_height(root); // updates the height of the current node (root)

    root = balance_tree(root); // balances the tree

    return root;
}

bst_node_t *search_tree(bst_node_t *root, bst_key_t key)
{
    if (key == NULL) return NULL;

    if (root == NULL) return NULL;
    if (root->key == key)
        return root;

    if (strcmp(key, root->key) < 0)
    {
        return search_tree(root->left, key);
    }

    else if (strcmp(key, root->key) > 0)
    {
        return search_tree(root->right, key);
    }

    return root;
}

void bst_delete_tree(bst_node_t *root)
{
    if (root == NULL) return;

    if (root->left != NULL) bst_delete_tree(root->left);
    if (root->right != NULL) bst_delete_tree(root->right);

    free((void *)root->key);
    free(root);
}

