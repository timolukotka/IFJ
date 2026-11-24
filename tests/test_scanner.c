/**
 * @file test_scanner.c
 * @brief Comprehensive unit test suite for dynamic_string and scanner modules
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../src/dynamic_string.h"
#include "../src/scanner.h"

#define TEST_TMP_FILE "/tmp/ifj26_scanner_test_input.txt"

/**
 * @brief Redirects stdin to read from the given C-string and initializes the scanner.
 */
static void setup_scanner_input(const char *input)
{
    FILE *f = fopen(TEST_TMP_FILE, "wb");
    assert(f != NULL);
    fputs(input, f);
    fclose(f);

    FILE *reopened = freopen(TEST_TMP_FILE, "rb", stdin);
    assert(reopened != NULL);
    scanner_init();
}

static void test_dynamic_string(void)
{
    DynamicString ds;
    assert(ds_init(&ds) == DS_SUCCESS);
    assert(ds.length == 0);
    assert(strcmp(ds.data, "") == 0);

    // Append single chars beyond initial capacity (32 bytes)
    for (int i = 0; i < 50; i++) {
        assert(ds_append_char(&ds, 'a') == DS_SUCCESS);
    }
    assert(ds.length == 50);
    assert(ds.capacity >= 51);

    // Clear and append C-string
    ds_clear(&ds);
    assert(ds.length == 0);
    assert(ds_append_cstr(&ds, "ifj26_test") == DS_SUCCESS);
    assert(strcmp(ds.data, "ifj26_test") == 0);

    // Transfer ownership via ds_take and free via token_free
    Token tok;
    tok.type = TOKEN_IDENTIFIER;
    tok.value.str_val = ds_take(&ds);
    assert(ds.data == NULL);
    assert(strcmp(tok.value.str_val, "ifj26_test") == 0);
    token_free(&tok);
    assert(tok.type == TOKEN_NONE);

    printf("[PASS] test_dynamic_string\n");
}

static void test_operators_and_delimiters(void)
{
    setup_scanner_input("+ - * / = == != < <= > >= ( ) : , . ;");

    TokenType expected[] = {
        TOKEN_PLUS,   TOKEN_MINUS,  TOKEN_MUL,   TOKEN_DIV,
        TOKEN_ASSIGN, TOKEN_EQ,     TOKEN_NEQ,   TOKEN_LT,
        TOKEN_LTE,    TOKEN_GT,     TOKEN_GTE,   TOKEN_LPAREN,
        TOKEN_RPAREN, TOKEN_COLON,  TOKEN_COMMA, TOKEN_DOT,
        TOKEN_SEMICOLON,
        TOKEN_EOF
    };

    Token tok;
    size_t count = sizeof(expected) / sizeof(expected[0]);
    for (size_t i = 0; i < count; i++) {
        int rc = get_next_token(&tok);
        assert(rc == 0);
        assert(tok.type == expected[i]);
        token_free(&tok);
    }

    printf("[PASS] test_operators_and_delimiters\n");
}

static void test_newlines_and_parens(void)
{
    // Newline and indentation inside (...) must be ignored; () is always two tokens
    setup_scanner_input("+\n(\n    -\n)\n()");

    TokenType expected[] = {
        TOKEN_PLUS,
        TOKEN_NEWLINE,
        TOKEN_LPAREN,
        TOKEN_MINUS,
        TOKEN_RPAREN,
        TOKEN_NEWLINE,
        TOKEN_LPAREN,
        TOKEN_RPAREN,
        TOKEN_EOF
    };

    Token tok;
    size_t count = sizeof(expected) / sizeof(expected[0]);
    for (size_t i = 0; i < count; i++) {
        int rc = get_next_token(&tok);
        assert(rc == 0);
        assert(tok.type == expected[i]);
        token_free(&tok);
    }

    // Indented logical line with multiline parens, blank/comment line, and aligned ')'
    setup_scanner_input("+\n  (\n    // comment\n\n    -\n  )\n");
    TokenType indented_expected[] = {
        TOKEN_PLUS, TOKEN_NEWLINE,
        TOKEN_INDENT, TOKEN_LPAREN, TOKEN_MINUS, TOKEN_RPAREN, TOKEN_NEWLINE,
        TOKEN_DEDENT, TOKEN_EOF
    };
    size_t ind_count = sizeof(indented_expected) / sizeof(indented_expected[0]);
    for (size_t i = 0; i < ind_count; i++) {
        assert(get_next_token(&tok) == 0);
        assert(tok.type == indented_expected[i]);
        token_free(&tok);
    }

    // Continuation line inside (...) not indented more than logical line start -> lexical error (1)
    setup_scanner_input("(\n-\n)");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LPAREN);
    assert(get_next_token(&tok) == 1);

    // Indented logical line with continuation at same indent -> lexical error (1)
    setup_scanner_input("+\n  (\n  -\n  )");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_PLUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_NEWLINE);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_INDENT);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LPAREN);
    assert(get_next_token(&tok) == 1);

    // Leading tab on continuation line inside (...) -> lexical error (1)
    setup_scanner_input("(\n\t-\n)");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LPAREN);
    assert(get_next_token(&tok) == 1);

    // Closing ')' indented less than logical line start -> lexical error (1)
    setup_scanner_input("+\n  (\n    -\n )");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_PLUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_NEWLINE);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_INDENT);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LPAREN);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_MINUS);
    assert(get_next_token(&tok) == 1);

    printf("[PASS] test_newlines_and_parens\n");
}

static void test_comments(void)
{
    setup_scanner_input(
        "+ // line comment before newline\n"
        "/* simple block comment */ - /* outer /* nested */ comment */ *\n"
        "+ /* multiline\n"
        "comment */\n"
        "-"
    );

    TokenType expected[] = {
        TOKEN_PLUS,
        TOKEN_NEWLINE,
        TOKEN_MINUS,
        TOKEN_MUL,
        TOKEN_NEWLINE,
        TOKEN_PLUS,
        TOKEN_NEWLINE,
        TOKEN_MINUS,
        TOKEN_EOF
    };

    Token tok;
    size_t count = sizeof(expected) / sizeof(expected[0]);
    for (size_t i = 0; i < count; i++) {
        int rc = get_next_token(&tok);
        assert(rc == 0);
        assert(tok.type == expected[i]);
        token_free(&tok);
    }

    // Multiline block comment followed by another token on the same line -> lexical error (1)
    setup_scanner_input("+ /* line 1\nline 2 */ -");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_PLUS);
    assert(get_next_token(&tok) == 1);

    // Multiline block comment at start of line followed by token on closing line -> lexical error (1)
    setup_scanner_input("/* line 1\nline 2 */ -");
    assert(get_next_token(&tok) == 1);

    // Inline block comment acts as a separator between identifiers
    setup_scanner_input("a/*c*/b");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_IDENTIFIER);
    assert(strcmp(tok.value.str_val, "a") == 0);
    token_free(&tok);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_IDENTIFIER);
    assert(strcmp(tok.value.str_val, "b") == 0);
    token_free(&tok);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Multiline block comment on its own line with trailing spaces is ignored like a blank line
    setup_scanner_input("/* line 1\nline 2 */   \n-");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_MINUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Mid-line multiline block comment followed by trailing spaces before newline emits NEWLINE
    setup_scanner_input("+ /* line 1\nline 2 */   \n-");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_PLUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_NEWLINE);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_MINUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Chained multiline block comments at start of line
    setup_scanner_input("/* a\n b */   /* c\n d */\n-");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_MINUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Mid-line chained multiline block comments
    setup_scanner_input("+ /* a\n b */ /* c\n d */\n-");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_PLUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_NEWLINE);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_MINUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Multiline block comment followed by trailing line comment
    setup_scanner_input("+ /* a\n b */ // trailing\n-");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_PLUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_NEWLINE);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_MINUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Chained block comment followed by a token on the same line -> lexical error (1)
    setup_scanner_input("/* a\n b */ /* c */ -");
    assert(get_next_token(&tok) == 1);

    // Unclosed chained block comment -> lexical error (1)
    setup_scanner_input("/* a\n b */ /* unclosed");
    assert(get_next_token(&tok) == 1);

    printf("[PASS] test_comments\n");
}

static void test_indentation(void)
{
    // Tests nested INDENT, blank/comment-only lines ignored, multi-DEDENT, and EOF DEDENT flush
    setup_scanner_input(
        "+\n"
        "  -\n"
        "      // comment line with 6 spaces should not change indent\n"
        "   \n"
        "  /* block comment line */\n"
        "    *\n"
        "      /\n"
        "  =\n"
        "    +"
    );

    TokenType expected[] = {
        TOKEN_PLUS,
        TOKEN_NEWLINE,
        TOKEN_INDENT,   // 0 -> 2
        TOKEN_MINUS,
        TOKEN_NEWLINE,
        TOKEN_INDENT,   // 2 -> 4
        TOKEN_MUL,
        TOKEN_NEWLINE,
        TOKEN_INDENT,   // 4 -> 6
        TOKEN_DIV,
        TOKEN_NEWLINE,
        TOKEN_DEDENT,   // 6 -> 4
        TOKEN_DEDENT,   // 4 -> 2
        TOKEN_ASSIGN,
        TOKEN_NEWLINE,
        TOKEN_INDENT,   // 2 -> 4
        TOKEN_PLUS,
        TOKEN_DEDENT,   // EOF flush: 4 -> 2
        TOKEN_DEDENT,   // EOF flush: 2 -> 0
        TOKEN_EOF
    };

    Token tok;
    size_t count = sizeof(expected) / sizeof(expected[0]);
    for (size_t i = 0; i < count; i++) {
        int rc = get_next_token(&tok);
        assert(rc == 0);
        assert(tok.type == expected[i]);
        token_free(&tok);
    }

    // Leading tab on a non-empty line -> lexical error (1)
    setup_scanner_input("\t+");
    assert(get_next_token(&tok) == 1);

    // Dedent to a column level that was never on indent_stack -> lexical error (1)
    setup_scanner_input("+\n    -\n  *");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_PLUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_NEWLINE);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_INDENT);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_MINUS);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_NEWLINE);
    assert(get_next_token(&tok) == 1);

    printf("[PASS] test_indentation\n");
}

static void test_identifiers_and_keywords(void)
{
    setup_scanner_input(
        "@main def if then else while do val var return import "
        "Int Double String Unit "
        "my_var _priv123 x1"
    );

    TokenType expected_kw[] = {
        TOKEN_MAIN_ANNOTATION,
        TOKEN_KW_DEF,    TOKEN_KW_IF,     TOKEN_KW_THEN,   TOKEN_KW_ELSE,
        TOKEN_KW_WHILE,  TOKEN_KW_DO,     TOKEN_KW_VAL,    TOKEN_KW_VAR,
        TOKEN_KW_RETURN, TOKEN_KW_IMPORT, TOKEN_TYPE_INT,  TOKEN_TYPE_DOUBLE,
        TOKEN_TYPE_STRING, TOKEN_TYPE_UNIT
    };

    Token tok;
    size_t kw_count = sizeof(expected_kw) / sizeof(expected_kw[0]);
    for (size_t i = 0; i < kw_count; i++) {
        assert(get_next_token(&tok) == 0);
        assert(tok.type == expected_kw[i]);
        token_free(&tok);
    }

    const char *expected_ids[] = { "my_var", "_priv123", "x1" };
    for (size_t i = 0; i < 3; i++) {
        assert(get_next_token(&tok) == 0);
        assert(tok.type == TOKEN_IDENTIFIER);
        assert(tok.value.str_val != NULL);
        assert(strcmp(tok.value.str_val, expected_ids[i]) == 0);
        token_free(&tok);
    }

    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Standalone '_' is a lexical error (1)
    setup_scanner_input("_ = 5");
    assert(get_next_token(&tok) == 1);

    // Unknown annotation '@foo' is a lexical error (1)
    setup_scanner_input("@foo");
    assert(get_next_token(&tok) == 1);

    // Whitespace between '@' and 'main' is a lexical error (1)
    setup_scanner_input("@ main");
    assert(get_next_token(&tok) == 1);

    // '@main_extra' is not '@main' -> lexical error (1)
    setup_scanner_input("@main_extra");
    assert(get_next_token(&tok) == 1);

    printf("[PASS] test_identifiers_and_keywords\n");
}

static void test_numbers(void)
{
    setup_scanner_input("0 42 1_000_000 0.5 .5 .5_0 .25e-2 .5d 3.14_15 1.5e-3 2E+2 2d 3.25D");

    Token tok;

    // 0
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_INT && tok.value.int_val == 0);
    // 42
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_INT && tok.value.int_val == 42);
    // 1_000_000
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_INT && tok.value.int_val == 1000000);
    // 0.5
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 0.5) < 1e-9);
    // .5
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 0.5) < 1e-9);
    // .5_0
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 0.5) < 1e-9);
    // .25e-2
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 0.0025) < 1e-9);
    // .5d
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 0.5) < 1e-9);
    // 3.14_15
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 3.1415) < 1e-9);
    // 1.5e-3
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 0.0015) < 1e-9);
    // 2E+2
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 200.0) < 1e-9);
    // 2d
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 2.0) < 1e-9);
    // 3.25D
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 3.25) < 1e-9);

    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Consecutive underscores strictly between digits
    setup_scanner_input("1___2 1.2__3 1e0__3");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_INT && tok.value.int_val == 12);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 1.23) < 1e-9);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_DOUBLE && fabs(tok.value.double_val - 1000.0) < 1e-9);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Invalid number formats -> all must return lexical error (1)
    const char *bad_numbers[] = {
        "05",       // leading zero on non-zero integer
        "0_0",      // leading zero with underscore
        "100_",     // trailing underscore
        "1.",       // dot with no fractional digits
        "1_.0",     // underscore before dot
        "1._0",     // underscore after dot
        "1.5_",     // trailing underscore in fraction
        "1e_5",     // underscore right after exponent
        "1e+_5",    // underscore right after exponent sign
        "1e5_",     // trailing underscore in exponent
        "1.5e",     // missing exponent digits
        "42L",      // unsupported integer suffix
        "1.5f",     // unsupported float suffix
        "1.5F",     // unsupported float suffix
        "12abc",    // number running directly into identifier
        "1.2.3",    // second decimal point
        "2e0.01"    // dot in exponent
    };

    size_t bad_count = sizeof(bad_numbers) / sizeof(bad_numbers[0]);
    for (size_t i = 0; i < bad_count; i++) {
        setup_scanner_input(bad_numbers[i]);
        assert(get_next_token(&tok) == 1);
    }

    printf("[PASS] test_numbers\n");
}

static void test_strings(void)
{
    setup_scanner_input(
        "\"\" "
        "\"hello world\" "
        "\"a\\nb\\tc\\\\d\\\"e\\r\" "
        "\"\"\"line 1\nline \"2\" and \"\"quotes\"\"\"\"\""
    );

    Token tok;

    // Empty string ""
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_STRING);
    assert(strcmp(tok.value.str_val, "") == 0);
    token_free(&tok);

    // "hello world"
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_STRING);
    assert(strcmp(tok.value.str_val, "hello world") == 0);
    token_free(&tok);

    // Escape sequences
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_STRING);
    assert(strcmp(tok.value.str_val, "a\nb\tc\\d\"e\r") == 0);
    token_free(&tok);

    // Multiline """..."""
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_STRING);
    assert(strcmp(tok.value.str_val, "line 1\nline \"2\" and \"\"quotes\"\"") == 0);
    token_free(&tok);

    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Raw multiline string preserves backslashes literally without processing escapes
    setup_scanner_input("\"\"\"a\\nb\\\\c\"\"\"");
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_LIT_STRING);
    assert(strcmp(tok.value.str_val, "a\\nb\\\\c") == 0);
    token_free(&tok);
    assert(get_next_token(&tok) == 0 && tok.type == TOKEN_EOF);

    // Invalid string literals -> all must return lexical error (1)
    const char *bad_strings[] = {
        "\"unclosed",
        "\"unescaped\nnewline\"",
        "\"\\q\"",
        "\"\\0\"",
        "\"\\x41\"",
        "\"\"\"unclosed multiline"
    };

    size_t bad_count = sizeof(bad_strings) / sizeof(bad_strings[0]);
    for (size_t i = 0; i < bad_count; i++) {
        setup_scanner_input(bad_strings[i]);
        assert(get_next_token(&tok) == 1);
    }

    printf("[PASS] test_strings\n");
}

static void test_lexical_errors(void)
{
    Token tok;

    // Standalone '!' is a lexical error (1)
    setup_scanner_input("! +");
    assert(get_next_token(&tok) == 1);

    // Unclosed nested block comment is a lexical error (1)
    setup_scanner_input("/* outer /* inner */ unclosed");
    assert(get_next_token(&tok) == 1);

    printf("[PASS] test_lexical_errors\n");
}

static void test_full_program(void)
{
    setup_scanner_input(
        "import ifj26.*\n"
        "\n"
        "def f(n: Int): Int =\n"
        "  var r = 1; var i = n\n"
        "  while i > 1 do\n"
        "    r = r * i\n"
        "    i = i - 1\n"
        "  return r\n"
        "\n"
        "@main def run(): Unit =\n"
        "  if 1 < 2 then\n"
        "    print(f(5))\n"
        "  else\n"
        "    ()\n"
    );

    TokenType expected[] = {
        // import ifj26.*
        TOKEN_KW_IMPORT, TOKEN_IDENTIFIER, TOKEN_DOT, TOKEN_MUL, TOKEN_NEWLINE,
        // def f(n: Int): Int =
        TOKEN_KW_DEF, TOKEN_IDENTIFIER, TOKEN_LPAREN, TOKEN_IDENTIFIER,
        TOKEN_COLON, TOKEN_TYPE_INT, TOKEN_RPAREN, TOKEN_COLON, TOKEN_TYPE_INT,
        TOKEN_ASSIGN, TOKEN_NEWLINE,
        //   var r = 1; var i = n
        TOKEN_INDENT,
        TOKEN_KW_VAR, TOKEN_IDENTIFIER, TOKEN_ASSIGN, TOKEN_LIT_INT, TOKEN_SEMICOLON,
        TOKEN_KW_VAR, TOKEN_IDENTIFIER, TOKEN_ASSIGN, TOKEN_IDENTIFIER, TOKEN_NEWLINE,
        //   while i > 1 do
        TOKEN_KW_WHILE, TOKEN_IDENTIFIER, TOKEN_GT, TOKEN_LIT_INT, TOKEN_KW_DO, TOKEN_NEWLINE,
        //     r = r * i
        TOKEN_INDENT,
        TOKEN_IDENTIFIER, TOKEN_ASSIGN, TOKEN_IDENTIFIER, TOKEN_MUL, TOKEN_IDENTIFIER, TOKEN_NEWLINE,
        //     i = i - 1
        TOKEN_IDENTIFIER, TOKEN_ASSIGN, TOKEN_IDENTIFIER, TOKEN_MINUS, TOKEN_LIT_INT, TOKEN_NEWLINE,
        //   return r
        TOKEN_DEDENT,
        TOKEN_KW_RETURN, TOKEN_IDENTIFIER, TOKEN_NEWLINE,
        // @main def run(): Unit =
        TOKEN_DEDENT,
        TOKEN_MAIN_ANNOTATION, TOKEN_KW_DEF, TOKEN_IDENTIFIER,
        TOKEN_LPAREN, TOKEN_RPAREN, TOKEN_COLON, TOKEN_TYPE_UNIT, TOKEN_ASSIGN, TOKEN_NEWLINE,
        //   if 1 < 2 then
        TOKEN_INDENT,
        TOKEN_KW_IF, TOKEN_LIT_INT, TOKEN_LT, TOKEN_LIT_INT, TOKEN_KW_THEN, TOKEN_NEWLINE,
        //     print(f(5))
        TOKEN_INDENT,
        TOKEN_IDENTIFIER, TOKEN_LPAREN, TOKEN_IDENTIFIER, TOKEN_LPAREN,
        TOKEN_LIT_INT, TOKEN_RPAREN, TOKEN_RPAREN, TOKEN_NEWLINE,
        //   else
        TOKEN_DEDENT,
        TOKEN_KW_ELSE, TOKEN_NEWLINE,
        //     ()
        TOKEN_INDENT,
        TOKEN_LPAREN, TOKEN_RPAREN, TOKEN_NEWLINE,
        // EOF dedent flush
        TOKEN_DEDENT, TOKEN_DEDENT, TOKEN_EOF
    };

    Token tok;
    size_t count = sizeof(expected) / sizeof(expected[0]);
    for (size_t i = 0; i < count; i++) {
        int rc = get_next_token(&tok);
        assert(rc == 0);
        assert(tok.type == expected[i]);
        token_free(&tok);
    }

    printf("[PASS] test_full_program\n");
}

int main(void)
{
    test_dynamic_string();
    test_operators_and_delimiters();
    test_newlines_and_parens();
    test_comments();
    test_lexical_errors();
    test_indentation();
    test_identifiers_and_keywords();
    test_numbers();
    test_strings();
    test_full_program();

    remove(TEST_TMP_FILE);
    printf("All scanner tests passed!\n");
    return 0;
}
