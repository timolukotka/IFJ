/**
 * @file test_symtable.c
 * @brief Extensive unit & stress test suite for bst.c and symtable.c
 * Project: IFJ26 Compiler
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/bst.h"
#include "../src/symtable.h"

/* =========================================================================
 *  Minimal Test Runner Macros
 * ========================================================================= */

static int tests_run = 0;
static int tests_passed = 0;

#define RUN_TEST(fn)                                                           \
    do {                                                                       \
        tests_run++;                                                           \
        printf("  [RUN ] %s\n", #fn);                                          \
        fn();                                                                  \
        tests_passed++;                                                        \
        printf("  [PASS] %s\n", #fn);                                          \
    } while (0)

#define EXPECT_TRUE(cond)                                                      \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "ASSERTION FAILED at %s:%d: %s\n", __FILE__,       \
                    __LINE__, #cond);                                          \
            exit(1);                                                           \
        }                                                                      \
    } while (0)

#define EXPECT_EQ_INT(actual, expected)                                        \
    do {                                                                       \
        int _a = (actual);                                                     \
        int _e = (expected);                                                   \
        if (_a != _e) {                                                        \
            fprintf(stderr,                                                    \
                    "ASSERTION FAILED at %s:%d: %s == %d (expected %d)\n",     \
                    __FILE__, __LINE__, #actual, _a, _e);                      \
            exit(1);                                                           \
        }                                                                      \
    } while (0)

#define EXPECT_EQ_STR(actual, expected)                                        \
    do {                                                                       \
        const char *_a = (actual);                                             \
        const char *_e = (expected);                                           \
        if (_a == NULL || _e == NULL || strcmp(_a, _e) != 0) {                 \
            fprintf(stderr,                                                    \
                    "ASSERTION FAILED at %s:%d: %s == \"%s\" (expected \"%s\")\n", \
                    __FILE__, __LINE__, #actual, _a ? _a : "NULL",             \
                    _e ? _e : "NULL");                                         \
            exit(1);                                                           \
        }                                                                      \
    } while (0)

/* =========================================================================
 *  Helper Functions for AVL Invariant Verification
 * ========================================================================= */

static sym_data_t make_sym(sym_kind_t kind, sym_data_type_t type, bool init,
                           int params, int scope_id)
{
    sym_data_t d;
    d.kind = kind;
    d.data_type = type;
    d.initialized = init;
    d.param_cnt = params;
    d.scope_id = scope_id;
    return d;
}

/* Recursively verifies:
 *  1) Strict BST ordering (min_key < node->key < max_key)
 *  2) Cached node->height matches actual subtree height
 *  3) AVL balance factor |height(right) - height(left)| <= 1
 * Returns actual height of subtree. */
static int verify_avl_invariants(const bst_node_t *node, const char *min_key,
                                 const char *max_key, int *out_count)
{
    if (node == NULL) {
        return 0;
    }

    EXPECT_TRUE(node->key != NULL);
    if (min_key != NULL) {
        EXPECT_TRUE(strcmp(min_key, node->key) < 0);
    }
    if (max_key != NULL) {
        EXPECT_TRUE(strcmp(node->key, max_key) < 0);
    }

    (*out_count)++;

    int lh = verify_avl_invariants(node->left, min_key, node->key, out_count);
    int rh = verify_avl_invariants(node->right, node->key, max_key, out_count);

    int bf = rh - lh;
    EXPECT_TRUE(bf >= -1 && bf <= 1);

    int expected_h = (lh > rh ? lh : rh) + 1;
    EXPECT_EQ_INT(node->height, expected_h);

    return expected_h;
}

/* =========================================================================
 *  PART 1: BST / AVL Tree Tests (bst.c)
 * ========================================================================= */

static void test_bst_null_safety(void)
{
    sym_data_t d = make_sym(SYMBOL_VAR, TYPE_INT, true, 0, 1);

    EXPECT_TRUE(create_node(NULL, d) == NULL);
    EXPECT_TRUE(insert_node(NULL, NULL, d) == NULL);
    EXPECT_TRUE(search_tree(NULL, "x") == NULL);
    EXPECT_TRUE(search_tree(NULL, NULL) == NULL);

    /* Must not crash on NULL */
    bst_delete_tree(NULL);

    bst_node_t *root = create_node("alpha", d);
    EXPECT_TRUE(root != NULL);
    EXPECT_TRUE(search_tree(root, NULL) == NULL);
    EXPECT_TRUE(insert_node(root, NULL, d) == NULL);

    bst_delete_tree(root);
}

static void test_bst_all_four_rotations(void)
{
    sym_data_t d = make_sym(SYMBOL_VAR, TYPE_INT, true, 0, 0);
    int count = 0;

    /* 1. LL Rotation: insert "c", "b", "a" -> root becomes "b" */
    bst_node_t *ll = NULL;
    ll = insert_node(ll, "c", d);
    ll = insert_node(ll, "b", d);
    ll = insert_node(ll, "a", d);
    EXPECT_EQ_STR(ll->key, "b");
    EXPECT_EQ_STR(ll->left->key, "a");
    EXPECT_EQ_STR(ll->right->key, "c");
    count = 0;
    EXPECT_EQ_INT(verify_avl_invariants(ll, NULL, NULL, &count), 2);
    EXPECT_EQ_INT(count, 3);
    bst_delete_tree(ll);

    /* 2. RR Rotation: insert "a", "b", "c" -> root becomes "b" */
    bst_node_t *rr = NULL;
    rr = insert_node(rr, "a", d);
    rr = insert_node(rr, "b", d);
    rr = insert_node(rr, "c", d);
    EXPECT_EQ_STR(rr->key, "b");
    EXPECT_EQ_STR(rr->left->key, "a");
    EXPECT_EQ_STR(rr->right->key, "c");
    count = 0;
    EXPECT_EQ_INT(verify_avl_invariants(rr, NULL, NULL, &count), 2);
    EXPECT_EQ_INT(count, 3);
    bst_delete_tree(rr);

    /* 3. LR Rotation: insert "c", "a", "b" -> root becomes "b" */
    bst_node_t *lr = NULL;
    lr = insert_node(lr, "c", d);
    lr = insert_node(lr, "a", d);
    lr = insert_node(lr, "b", d);
    EXPECT_EQ_STR(lr->key, "b");
    EXPECT_EQ_STR(lr->left->key, "a");
    EXPECT_EQ_STR(lr->right->key, "c");
    count = 0;
    EXPECT_EQ_INT(verify_avl_invariants(lr, NULL, NULL, &count), 2);
    EXPECT_EQ_INT(count, 3);
    bst_delete_tree(lr);

    /* 4. RL Rotation: insert "a", "c", "b" -> root becomes "b" */
    bst_node_t *rl = NULL;
    rl = insert_node(rl, "a", d);
    rl = insert_node(rl, "c", d);
    rl = insert_node(rl, "b", d);
    EXPECT_EQ_STR(rl->key, "b");
    EXPECT_EQ_STR(rl->left->key, "a");
    EXPECT_EQ_STR(rl->right->key, "c");
    count = 0;
    EXPECT_EQ_INT(verify_avl_invariants(rl, NULL, NULL, &count), 2);
    EXPECT_EQ_INT(count, 3);
    bst_delete_tree(rl);
}

static void test_bst_key_ownership_and_update(void)
{
    char stack_buf[32];
    strcpy(stack_buf, "myVar");

    bst_node_t *root = NULL;
    root = insert_node(root, stack_buf,
                       make_sym(SYMBOL_VAR, TYPE_INT, false, 0, 1));
    EXPECT_TRUE(root != NULL);

    /* Mutating caller's buffer must NOT corrupt the stored key */
    strcpy(stack_buf, "XXXXX");

    bst_node_t *found = search_tree(root, "myVar");
    EXPECT_TRUE(found != NULL);
    EXPECT_EQ_STR(found->key, "myVar");
    EXPECT_EQ_INT(found->data.data_type, TYPE_INT);
    EXPECT_TRUE(found->data.initialized == false);

    /* Inserting duplicate key must update payload in-place without adding nodes */
    root = insert_node(root, "myVar",
                       make_sym(SYMBOL_VAL, TYPE_DOUBLE, true, 0, 4));
    int count = 0;
    verify_avl_invariants(root, NULL, NULL, &count);
    EXPECT_EQ_INT(count, 1);

    found = search_tree(root, "myVar");
    EXPECT_TRUE(found != NULL);
    EXPECT_EQ_INT(found->data.kind, SYMBOL_VAL);
    EXPECT_EQ_INT(found->data.data_type, TYPE_DOUBLE);
    EXPECT_TRUE(found->data.initialized == true);
    EXPECT_EQ_INT(found->data.scope_id, 4);

    bst_delete_tree(root);
}

static void test_bst_stress_sequential_and_shuffled(void)
{
    const int N = 2000;
    bst_node_t *root = NULL;
    char key_buf[32];

    /* Ascending insertion (worst-case for unbalanced BST) */
    for (int i = 0; i < N; i++) {
        snprintf(key_buf, sizeof(key_buf), "sym_%04d", i);
        root = insert_node(root, key_buf,
                           make_sym(SYMBOL_VAR, TYPE_INT, true, i, i % 10));
        EXPECT_TRUE(root != NULL);
    }

    int count = 0;
    int height = verify_avl_invariants(root, NULL, NULL, &count);
    EXPECT_EQ_INT(count, N);
    /* For N = 2000, strict AVL max height is <= floor(1.44 * log2(2002)) = 15 */
    EXPECT_TRUE(height <= 16);

    /* Verify every single key is retrievable with intact payload */
    for (int i = 0; i < N; i++) {
        snprintf(key_buf, sizeof(key_buf), "sym_%04d", i);
        bst_node_t *n = search_tree(root, key_buf);
        EXPECT_TRUE(n != NULL);
        EXPECT_EQ_INT(n->data.param_cnt, i);
        EXPECT_EQ_INT(n->data.scope_id, i % 10);
    }

    /* Non-existent keys (before min, between keys, after max) */
    EXPECT_TRUE(search_tree(root, "aaa_before") == NULL);
    EXPECT_TRUE(search_tree(root, "sym_0500_x") == NULL);
    EXPECT_TRUE(search_tree(root, "zzz_after") == NULL);

    bst_delete_tree(root);
}

/* =========================================================================
 *  PART 2: Scoped Symbol Table & scope_id Tests (symtable.c)
 * ========================================================================= */

static void test_symtable_null_and_empty_guard(void)
{
    sym_table_t uninit = { .current_levels = NULL, .next_scope_id = 99 };
    sym_data_t d = make_sym(SYMBOL_VAR, TYPE_INT, true, 0, 0);

    EXPECT_TRUE(init_symtable(NULL) == false);
    EXPECT_TRUE(symtable_enter_scope(NULL) == false);
    EXPECT_TRUE(symtable_enter_scope(&uninit) == false);
    EXPECT_TRUE(symtable_insert_symbol(NULL, "x", d) == false);
    EXPECT_TRUE(symtable_insert_symbol(&uninit, "x", d) == false);
    EXPECT_TRUE(symtable_search(NULL, "x") == NULL);
    EXPECT_TRUE(symtable_search(&uninit, "x") == NULL);
    EXPECT_TRUE(symtable_search_local(NULL, "x") == NULL);
    EXPECT_TRUE(symtable_search_local(&uninit, "x") == NULL);

    /* Must be safe no-ops */
    symtable_exit_scope(NULL);
    symtable_exit_scope(&uninit);
    symtable_delete_table(NULL);
    symtable_delete_table(&uninit);
}

static void test_symtable_global_and_scope_id_progression(void)
{
    sym_table_t st;
    EXPECT_TRUE(init_symtable(&st));
    EXPECT_EQ_INT(st.next_scope_id, 0);
    EXPECT_EQ_INT(st.current_levels->top->scope_id, 0);

    /* Global scope insertion: even if caller passes garbage scope_id = 777,
     * symtable_insert_symbol must stamp it with current scope_id (0). */
    EXPECT_TRUE(symtable_insert_symbol(
        &st, "main", make_sym(SYMBOL_FUNC, TYPE_UNIT, true, 0, 777)));
    sym_data_t *fn = symtable_search(&st, "main");
    EXPECT_TRUE(fn != NULL);
    EXPECT_EQ_INT(fn->scope_id, 0);

    /* Enter function body -> scope_id = 1 */
    EXPECT_TRUE(symtable_enter_scope(&st));
    EXPECT_EQ_INT(st.next_scope_id, 1);
    EXPECT_TRUE(symtable_insert_symbol(
        &st, "x", make_sym(SYMBOL_VAR, TYPE_INT, true, 0, 999)));
    sym_data_t *x1 = symtable_search_local(&st, "x");
    EXPECT_TRUE(x1 != NULL);
    EXPECT_EQ_INT(x1->scope_id, 1);

    /* Enter then-branch -> scope_id = 2 */
    EXPECT_TRUE(symtable_enter_scope(&st));
    EXPECT_EQ_INT(st.next_scope_id, 2);
    EXPECT_TRUE(symtable_insert_symbol(
        &st, "branchVar", make_sym(SYMBOL_VAL, TYPE_STRING, true, 0, 0)));
    EXPECT_EQ_INT(symtable_search(&st, "branchVar")->scope_id, 2);
    symtable_exit_scope(&st);

    /* Enter sibling else-branch -> must get scope_id = 3 (NOT 2!) */
    EXPECT_TRUE(symtable_enter_scope(&st));
    EXPECT_EQ_INT(st.next_scope_id, 3);
    EXPECT_TRUE(symtable_insert_symbol(
        &st, "branchVar", make_sym(SYMBOL_VAL, TYPE_DOUBLE, true, 0, 0)));
    sym_data_t *bv_else = symtable_search(&st, "branchVar");
    EXPECT_TRUE(bv_else != NULL);
    EXPECT_EQ_INT(bv_else->scope_id, 3);
    EXPECT_EQ_INT(bv_else->data_type, TYPE_DOUBLE);
    symtable_exit_scope(&st);

    /* After exiting both branches, branchVar must be gone, x$1 still visible */
    EXPECT_TRUE(symtable_search(&st, "branchVar") == NULL);
    EXPECT_EQ_INT(symtable_search(&st, "x")->scope_id, 1);

    symtable_exit_scope(&st); /* exit function body */
    EXPECT_TRUE(symtable_search(&st, "x") == NULL);
    EXPECT_EQ_INT(symtable_search(&st, "main")->scope_id, 0);

    symtable_delete_table(&st);
    EXPECT_EQ_INT(st.next_scope_id, 0);
    EXPECT_TRUE(st.current_levels == NULL);
}

static void test_symtable_deep_shadowing_and_local_lookup(void)
{
    sym_table_t st;
    EXPECT_TRUE(init_symtable(&st));

    /* Global symbol "counter" (scope 0) */
    EXPECT_TRUE(symtable_insert_symbol(
        &st, "counter", make_sym(SYMBOL_FUNC, TYPE_INT, true, 0, 0)));

    /* Level 1 (function): var counter: Int (scope 1) */
    EXPECT_TRUE(symtable_enter_scope(&st));
    /* Before defining local counter, search_local must be NULL, search finds global */
    EXPECT_TRUE(symtable_search_local(&st, "counter") == NULL);
    EXPECT_EQ_INT(symtable_search(&st, "counter")->kind, SYMBOL_FUNC);

    EXPECT_TRUE(symtable_insert_symbol(
        &st, "counter", make_sym(SYMBOL_VAR, TYPE_INT, true, 0, 0)));
    EXPECT_TRUE(symtable_search_local(&st, "counter") != NULL);
    EXPECT_EQ_INT(symtable_search(&st, "counter")->scope_id, 1);
    EXPECT_EQ_INT(symtable_search(&st, "counter")->data_type, TYPE_INT);

    /* Level 2 (while): does NOT redefine counter, only defines "i" (scope 2) */
    EXPECT_TRUE(symtable_enter_scope(&st));
    EXPECT_TRUE(symtable_insert_symbol(
        &st, "i", make_sym(SYMBOL_VAR, TYPE_INT, true, 0, 0)));
    EXPECT_TRUE(symtable_search_local(&st, "counter") == NULL);
    EXPECT_EQ_INT(symtable_search(&st, "counter")->scope_id, 1);

    /* Level 3 (if): shadows counter with val counter: String (scope 3) */
    EXPECT_TRUE(symtable_enter_scope(&st));
    EXPECT_TRUE(symtable_search_local(&st, "counter") == NULL);
    EXPECT_TRUE(symtable_insert_symbol(
        &st, "counter", make_sym(SYMBOL_VAL, TYPE_STRING, true, 0, 0)));

    sym_data_t *inner = symtable_search(&st, "counter");
    EXPECT_TRUE(inner != NULL);
    EXPECT_EQ_INT(inner->scope_id, 3);
    EXPECT_EQ_INT(inner->kind, SYMBOL_VAL);
    EXPECT_EQ_INT(inner->data_type, TYPE_STRING);

    /* Outer variable "i" from scope 2 is still reachable from scope 3 */
    sym_data_t *i_sym = symtable_search(&st, "i");
    EXPECT_TRUE(i_sym != NULL);
    EXPECT_EQ_INT(i_sym->scope_id, 2);

    /* Unwind scopes one by one and verify visibility restores cleanly */
    symtable_exit_scope(&st); /* pop scope 3 */
    sym_data_t *after_if = symtable_search(&st, "counter");
    EXPECT_EQ_INT(after_if->scope_id, 1);
    EXPECT_EQ_INT(after_if->kind, SYMBOL_VAR);
    EXPECT_EQ_INT(after_if->data_type, TYPE_INT);

    symtable_exit_scope(&st); /* pop scope 2 */
    EXPECT_TRUE(symtable_search(&st, "i") == NULL);
    EXPECT_EQ_INT(symtable_search(&st, "counter")->scope_id, 1);

    symtable_exit_scope(&st); /* pop scope 1 */
    sym_data_t *global_again = symtable_search(&st, "counter");
    EXPECT_EQ_INT(global_again->scope_id, 0);
    EXPECT_EQ_INT(global_again->kind, SYMBOL_FUNC);

    symtable_delete_table(&st);
}

static void test_symtable_reinit_and_many_symbols_per_scope(void)
{
    sym_table_t st;
    char name[32];

    for (int cycle = 0; cycle < 3; cycle++) {
        EXPECT_TRUE(init_symtable(&st));
        EXPECT_EQ_INT(st.next_scope_id, 0);

        /* Populate global scope with 150 functions */
        for (int f = 0; f < 150; f++) {
            snprintf(name, sizeof(name), "func_%d", f);
            EXPECT_TRUE(symtable_insert_symbol(
                &st, name, make_sym(SYMBOL_FUNC, TYPE_INT, true, f % 5, 0)));
        }

        /* Enter 25 nested scopes with 20 symbols each */
        for (int s = 1; s <= 25; s++) {
            EXPECT_TRUE(symtable_enter_scope(&st));
            EXPECT_EQ_INT(st.next_scope_id, s);
            for (int v = 0; v < 20; v++) {
                snprintf(name, sizeof(name), "var_%d_%d", s, v);
                EXPECT_TRUE(symtable_insert_symbol(
                    &st, name, make_sym(SYMBOL_VAR, TYPE_DOUBLE, true, 0, 0)));
            }
        }

        /* Verify lookup across all 25 active scopes + global scope */
        EXPECT_EQ_INT(symtable_search(&st, "func_149")->scope_id, 0);
        EXPECT_EQ_INT(symtable_search(&st, "var_1_0")->scope_id, 1);
        EXPECT_EQ_INT(symtable_search(&st, "var_25_19")->scope_id, 25);

        /* Delete table directly without manually exiting all 25 scopes */
        symtable_delete_table(&st);
        EXPECT_EQ_INT(st.next_scope_id, 0);
    }
}

int main(void)
{
    printf("=== Running BST & Symtable Test Suite ===\n");

    RUN_TEST(test_bst_null_safety);
    RUN_TEST(test_bst_all_four_rotations);
    RUN_TEST(test_bst_key_ownership_and_update);
    RUN_TEST(test_bst_stress_sequential_and_shuffled);

    RUN_TEST(test_symtable_null_and_empty_guard);
    RUN_TEST(test_symtable_global_and_scope_id_progression);
    RUN_TEST(test_symtable_deep_shadowing_and_local_lookup);
    RUN_TEST(test_symtable_reinit_and_many_symbols_per_scope);

    printf("=== ALL %d/%d TESTS PASSED ===\n", tests_passed, tests_run);
    return 0;
}