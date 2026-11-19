/**
 * @file scanner.h
 * @brief Lexical analyzer interface for IFJ26 compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#ifndef SCANNER_H
#define SCANNER_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Enumeration of all lexical token types in IFJ26
 */
typedef enum {
    // Internal / Control tokens
    TOKEN_NONE = 0,         // Uninitialized token state 
    TOKEN_EOF,              // End of file / input stream
    TOKEN_NEWLINE,          // Logical end of line (ignored inside parentheses)
    TOKEN_INDENT,           // Indentation level increased
    TOKEN_DEDENT,           // Indentation level decreased
    TOKEN_MAIN_ANNOTATION,  // @main

    // Keywords
    TOKEN_KW_DEF,           // def
    TOKEN_KW_IF,            // if
    TOKEN_KW_THEN,          // then
    TOKEN_KW_ELSE,          // else
    TOKEN_KW_WHILE,         // while
    TOKEN_KW_DO,            // do
    TOKEN_KW_VAL,           // val
    TOKEN_KW_VAR,           // var
    TOKEN_KW_RETURN,        // return
    TOKEN_KW_IMPORT,        // import

    // Built-in Data Types
    TOKEN_TYPE_INT,         // Int
    TOKEN_TYPE_DOUBLE,      // Double
    TOKEN_TYPE_STRING,      // String
    TOKEN_TYPE_UNIT,        // Unit

    // Identifiers and Literals
    TOKEN_IDENTIFIER,       // variable or function name
    TOKEN_LIT_INT,          // Integer literal (e.g., 42, 1_000)
    TOKEN_LIT_DOUBLE,       // Floating-point literal (e.g., 3.14, 1e-5, 2d)
    TOKEN_LIT_STRING,       // String literal ("..." or """...""")

    // Arithmetic & Assignment Operators
    TOKEN_ASSIGN,           // =
    TOKEN_PLUS,             // +
    TOKEN_MINUS,            // -
    TOKEN_MUL,              // *
    TOKEN_DIV,              // /

    // Relational Operators
    TOKEN_EQ,               // ==
    TOKEN_NEQ,              // !=
    TOKEN_LT,               // <
    TOKEN_LTE,              // <=
    TOKEN_GT,               // >
    TOKEN_GTE,              // >=

    // Delimiters & Punctuation
    TOKEN_LPAREN,           // (
    TOKEN_RPAREN,           // )
    TOKEN_COLON,            // :
    TOKEN_COMMA,            // ,
    TOKEN_DOT,              // .
    TOKEN_SEMICOLON         // ;
} TokenType;

/**
 * @brief Token data structure passed from Scanner to Parser
 */
typedef struct {
    TokenType type;
    union {
        int64_t int_val;    // Valid when type == TOKEN_LIT_INT
        double double_val;  // Valid when type == TOKEN_LIT_DOUBLE
        char *str_val;      // Dynamically allocated; valid for IDENTIFIER and LIT_STRING
    } value;
    int line;               // 1-based source line number
    int column;             // 1-based source column number
} Token;

/**
 * @brief Initializes or resets internal scanner state (indent stack, line counters, paren depth).
 * Must be called before starting lexical analysis.
 */
void scanner_init(void);

/**
 * @brief Reads characters from stdin and populates the next valid Token.
 *
 * @param token Pointer to Token structure to populate.
 * @return 0 on success, or 1 (LEXICAL_ERROR) / 99 (INTERNAL_ERROR).
 */
int get_next_token(Token *token);

/**
 * @brief Frees any dynamically allocated memory inside a Token (e.g., str_val)
 * and resets the token to TOKEN_NONE.
 *
 * @param token Pointer to Token to clean up.
 */
void token_free(Token *token);

/**
 * @brief Converts a TokenType enum value to a human-readable string for debugging/error logs.
 *
 * @param type The TokenType value.
 * @return Constant string representation (e.g., "TOKEN_KW_DEF").
 */
const char *token_type_to_string(TokenType type);

#endif // SCANNER_H
