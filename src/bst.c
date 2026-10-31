#include "bst.h"
#include <stdlib.h>
#include <string.h>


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

        if (new_node == NULL)
        return new_node;

        root = new_node;
        return root;

    }

    if (strcmp(key, root->key) < 0)
    {
        bst_node_t *new_left_node = insert_node(root->left, key, data);

        if (new_left_node == NULL)
        {
            return NULL;
        }

        root->left = new_left_node;

    }

    else if (strcmp(key, root->key) > 0)
    {
        bst_node_t *new_right_node = insert_node(root->right, key, data);

        if (new_right_node == NULL)
        {
            return NULL;
        }

        root->right = new_right_node;

    }

    else
    {
        root->data = data;
    }

    // TODO height change
    //TODO rotations if needed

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

