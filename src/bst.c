#include "bst.h"
#include <stdlib.h>
#include <string.h>

static int safe_height(bst_node_t *root) // helper function for easier work with height and possible NULL ptrs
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

static bst_node_t *balance_tree(bst_node_t *root)
{
    if (root == NULL) return NULL;

    int rot_num = safe_height(root->right) - safe_height(root->left);

    //TODO rotation conditions and logic
}

bst_node_t *create_node(bst_key_t key, sym_data_t data)
{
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
    if (root == NULL)
    {
        bst_node_t *new_node = create_node(key, data);

        if (new_node == NULL) // Memory allocations fails
        return new_node;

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
    //TODO rotations if needed (balance_tree(root);)

    return root;
}

bst_node_t *search_tree(bst_node_t *root, bst_key_t key)
{
    if (root == NULL) return NULL;
    if (root->key == key)
        return root;

    if (key < root->key)
    {
        return search_tree(root->left, key);
    }

    return search_tree(root->right, key);
}

void bst_delete_tree(bst_node_t *root)
{
    if (root == NULL) return;

    if (root->left != NULL) bst_delete_tree(root->left);
    if (root->right != NULL) bst_delete_tree(root->right);

    free(root);
}

