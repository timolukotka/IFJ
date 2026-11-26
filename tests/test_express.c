/**
 * @file test_express.c
 * @brief Comprehensive unit test suite for operator-precedence expression parser (express)
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../src/codegen.h"
#include "../src/express.h"
#include "../src/scanner.h"
#include "../src/symtable.h"

#define TEST_EXPR_TMP_FILE "/tmp/ifj26_express_test_input.txt"

/**
 * @brief Redirects stdin to @p input, initializes the scanner, and fetches the first lookahead token.
 */
static void setup_expr_input(const char *input, Token *lookahead)
{
    FILE *f = fopen(TEST_EXPR_TMP_FILE, "wb");
    assert(f != NULL);
    fputs(input, f);
    fclose(f);

    FILE *reopened = freopen(TEST_EXPR_TMP_FILE, "rb", stdin);
    assert(reopened != NULL);

    scanner_init();
    assert(get_next_token(lookahead) == 0);
}

/**
 * @brief Builds a symbol table pre-populated with common typed test variables.
 */
static void setup_test_symtable(sym_table_t *st)
{
    assert(init_symtable(st));

    sym_data_t int_var = { SYMBOL_VAR, TYPE_INT, true, 0 };
    sym_data_t dbl_var = { SYMBOL_VAL, TYPE_DOUBLE, true, 0 };
    sym_data_t str_var = { SYMBOL_VAL, TYPE_STRING, true, 0 };
    sym_data_t unit_var = { SYMBOL_VAL, TYPE_UNIT, true, 0 };

    assert(symtable_insert_symbol(st, "i", int_var));
    assert(symtable_insert_symbol(st, "d", dbl_var));
    assert(symtable_insert_symbol(st, "s", str_var));
    assert(symtable_insert_symbol(st, "u", unit_var));
}

static void test_literals(void)
{
    sym_table_t st;
    setup_test_symtable(&st);

    Token lookahead;
    ExprResult res;

    // Int literal
    setup_expr_input("42\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    assert(lookahead.type == TOKEN_NEWLINE);
    token_free(&lookahead);

    // Double literal
    setup_expr_input("3.14", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_DOUBLE);
    assert(lookahead.type == TOKEN_EOF);
    token_free(&lookahead);

    // Leading-dot Double literal
    setup_expr_input(".5\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_DOUBLE);
    assert(lookahead.type == TOKEN_NEWLINE);
    token_free(&lookahead);

    // String literal
    setup_expr_input("\"hello\"\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_STRING);
    assert(lookahead.type == TOKEN_NEWLINE);
    token_free(&lookahead);

    // Unit literal ()
    setup_expr_input("()\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_UNIT);
    assert(lookahead.type == TOKEN_NEWLINE);
    token_free(&lookahead);

    symtable_delete_table(&st);
    fprintf(stderr, "[PASS] test_literals\n");
}

static void test_variables(void)
{
    sym_table_t st;
    setup_test_symtable(&st);

    Token lookahead;
    ExprResult res;

    // Defined Int variable
    setup_expr_input("i\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    token_free(&lookahead);

    // Defined Double variable
    setup_expr_input("d\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_DOUBLE);
    token_free(&lookahead);

    // Defined String variable
    setup_expr_input("s\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_STRING);
    token_free(&lookahead);

    // Undefined variable -> semantic error 3
    setup_expr_input("unknown_var + 1\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 3);
    token_free(&lookahead);

    symtable_delete_table(&st);
    fprintf(stderr, "[PASS] test_variables\n");
}

static void test_arithmetic_and_precedence(void)
{
    sym_table_t st;
    setup_test_symtable(&st);

    Token lookahead;
    ExprResult res;

    // Basic precedence & nesting: 1 + 2 * 3 -> Int
    setup_expr_input("1 + 2 * 3\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    token_free(&lookahead);

    // Parenthesized expression: (1 + 2) * (i - 3) -> Int
    setup_expr_input("(1 + 2) * (i - 3)\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    token_free(&lookahead);

    // Left associativity chain: 10 - 3 - 2 + 1 -> Int
    setup_expr_input("10 - 3 - 2 + 1\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    token_free(&lookahead);

    // Implicit Int -> Double promotion
    setup_expr_input("i + 2.5\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_DOUBLE);
    token_free(&lookahead);

    setup_expr_input("d * 4\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_DOUBLE);
    token_free(&lookahead);

    setup_expr_input("5.0 / 2\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_DOUBLE);
    token_free(&lookahead);

    // Integer division: Int / Int -> Int
    setup_expr_input("5 / 2\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    token_free(&lookahead);

    // String concatenation: String + String -> String
    setup_expr_input("s + \" world\"\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_STRING);
    token_free(&lookahead);

    symtable_delete_table(&st);
    fprintf(stderr, "[PASS] test_arithmetic_and_precedence\n");
}

static void test_unary_minus(void)
{
    sym_table_t st;
    setup_test_symtable(&st);

    Token lookahead;
    ExprResult res;

    setup_expr_input("-5\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    token_free(&lookahead);

    // Right-associative unary minus
    setup_expr_input("--5\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    token_free(&lookahead);

    setup_expr_input("-d\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_DOUBLE);
    token_free(&lookahead);

    setup_expr_input("-(i + 2)\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    token_free(&lookahead);

    setup_expr_input("1 + -2 * 3\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    token_free(&lookahead);

    setup_expr_input("-2147483648\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    assert(res.is_constant == true);
    token_free(&lookahead);

    // Unary minus on String -> semantic type error 6
    setup_expr_input("-s\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 6);
    token_free(&lookahead);

    symtable_delete_table(&st);
    fprintf(stderr, "[PASS] test_unary_minus\n");
}

static void test_relational_and_equality(void)
{
    sym_table_t st;
    setup_test_symtable(&st);

    Token lookahead;
    ExprResult res;

    // Numeric, lexicographical String, and same-type equality comparisons -> TYPE_BOOL
    const char *rel_cases[] = {
        "1 < 2\n",
        "i <= d\n",
        "3.0 > 2\n",
        "i + 1 >= 4 * 2\n",
        "\"abc\" < \"def\"\n",
        "s >= \"a\"\n",
        "1 == 1\n",
        "i != d\n",
        "s == \"abc\"\n",
        "s != \"xyz\"\n",
        "() == ()\n",
        "u != ()\n"
    };

    size_t count = sizeof(rel_cases) / sizeof(rel_cases[0]);
    for (size_t k = 0; k < count; k++) {
        setup_expr_input(rel_cases[k], &lookahead);
        assert(parse_expression(&lookahead, &st, &res) == 0);
        assert(res.type == TYPE_BOOL);
        token_free(&lookahead);
    }

    symtable_delete_table(&st);
    fprintf(stderr, "[PASS] test_relational_and_equality\n");
}

static void test_stop_delimiters(void)
{
    sym_table_t st;
    setup_test_symtable(&st);

    Token lookahead;
    ExprResult res;

    // Stops cleanly before 'then' (if condition)
    setup_expr_input("i + 1 < 10 then\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_BOOL);
    assert(lookahead.type == TOKEN_KW_THEN);
    token_free(&lookahead);

    // Stops cleanly before 'do' (while condition)
    setup_expr_input("i > 0 do\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_BOOL);
    assert(lookahead.type == TOKEN_KW_DO);
    token_free(&lookahead);

    // Stops cleanly before ';' (same-line statement separator)
    setup_expr_input("i + 1; i + 2\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    assert(lookahead.type == TOKEN_SEMICOLON);
    token_free(&lookahead);

    // Stops cleanly before ',' (argument list)
    setup_expr_input("i * 2, d\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    assert(lookahead.type == TOKEN_COMMA);
    token_free(&lookahead);

    // Stops cleanly before unmatched ')' (closing paren of foo(1 + 2))
    setup_expr_input("(i + 2))\n", &lookahead);
    assert(parse_expression(&lookahead, &st, &res) == 0);
    assert(res.type == TYPE_INT);
    assert(lookahead.type == TOKEN_RPAREN);
    token_free(&lookahead);

    symtable_delete_table(&st);
    fprintf(stderr, "[PASS] test_stop_delimiters\n");
}

static void test_syntax_errors(void)
{
    sym_table_t st;
    setup_test_symtable(&st);

    Token lookahead;
    ExprResult res;

    const char *bad_syntax[] = {
        "\n",              // empty expression
        "1 +\n",           // trailing binary operator
        "* 2\n",           // leading binary operator
        "1 + * 2\n",       // two consecutive binary operators
        "(1 + 2\n",        // unclosed parenthesis
        "1 2\n",           // missing operator between literals
        "(1 + 2) (3)\n",   // missing operator between parenthesized groups
        "1 < 2 < 3\n",     // chained relational operators
        "1 == 2 == 3\n",   // chained equality operators
        "* undef\n",       // leading '*' before undefined identifier -> 2, not 3
        "+ undef\n",       // leading '+' before undefined identifier -> 2, not 3
        "1 + * undef\n",   // consecutive binary operators before undefined identifier -> 2, not 3
        "1 < * undef\n",   // relational followed by binary operator -> 2, not 3
        "(* undef)\n"      // '(' followed by binary operator -> 2, not 3
    };

    size_t count = sizeof(bad_syntax) / sizeof(bad_syntax[0]);
    for (size_t k = 0; k < count; k++) {
        setup_expr_input(bad_syntax[k], &lookahead);
        assert(parse_expression(&lookahead, &st, &res) == 2);
        token_free(&lookahead);
    }

    symtable_delete_table(&st);
    fprintf(stderr, "[PASS] test_syntax_errors\n");
}

static void test_type_errors(void)
{
    sym_table_t st;
    setup_test_symtable(&st);

    Token lookahead;
    ExprResult res;

    const char *bad_types[] = {
        "s + 1\n",         // String + Int
        "1 + s\n",         // Int + String
        "s + d\n",         // String + Double
        "s - \"a\"\n",     // String - String
        "s * 2\n",         // String * Int
        "s / 2\n",         // String / Int
        "s == 1\n",        // String == Int
        "s != 2.5\n",      // String != Double
        "\"a\" < 1\n",     // String < Int
        "u + 1\n",         // Unit + Int
        "-u\n",            // Unary minus on Unit
        "u < u\n",         // Unit < Unit (only == and != allowed on Unit)
        "(1 < 2) + 1\n"    // Bool + Int
    };

    size_t count = sizeof(bad_types) / sizeof(bad_types[0]);
    for (size_t k = 0; k < count; k++) {
        setup_expr_input(bad_types[k], &lookahead);
        assert(parse_expression(&lookahead, &st, &res) == 6);
        token_free(&lookahead);
    }

    symtable_delete_table(&st);
    fprintf(stderr, "[PASS] test_type_errors\n");
}

int main(void)
{
    test_literals();
    test_variables();
    test_arithmetic_and_precedence();
    test_unary_minus();
    test_relational_and_equality();
    test_stop_delimiters();
    test_syntax_errors();
    test_type_errors();

    codegen_abort();
    remove(TEST_EXPR_TMP_FILE);
    fprintf(stderr, "All expression parser tests passed!\n");
    return 0;
}

