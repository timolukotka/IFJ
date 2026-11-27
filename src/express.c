/**
 * @file express.c
 * @brief Operator-precedence expression parser implementation for IFJ26 compiler
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#include "express.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "codegen.h"

#define EXPR_SUCCESS        0
#define EXPR_ERR_LEXICAL    1
#define EXPR_ERR_SYNTAX     2
#define EXPR_ERR_UNDEFINED  3
#define EXPR_ERR_TYPE       6
#define EXPR_ERR_INTERNAL   99
#define EXPR_STACK_INIT_CAP 32

#define EXPR_VAR_FRAME "LF"

/**
 * @brief Terminal symbol categories used to index the precedence table
 */
typedef enum {
    PREC_UNARY_MINUS = 0, // Unary '-'
    PREC_MUL_DIV,         // '*', '/'
    PREC_ADD_SUB,         // '+', binary '-'
    PREC_REL,             // '<', '<=', '>', '>='
    PREC_EQ,              // '==', '!='
    PREC_LPAREN,          // '('
    PREC_RPAREN,          // ')'
    PREC_OPERAND,         // Identifier or literal (Int, Double, String)
    PREC_DOLLAR,          // Expression start/end delimiter '$'
    PREC_COUNT
} PrecSymbol;

/**
 * @brief Actions in the operator-precedence table
 */
typedef enum {
    ACT_SHIFT,  // '<' : shift incoming token onto the stack
    ACT_REDUCE, // '>' : reduce handle on top of the stack
    ACT_EQUAL,  // '=' : matching parentheses or operand pair
    ACT_DONE,   // '$' vs '$' : parsing complete
    ACT_ERR     // Syntax error in expression
} PrecAction;

/**
 * @brief Operator-precedence table indexed as prec_table[stack_top][input]
 *
 * Rows/columns match PrecSymbol order:
 *   u-, * /, + -, rel, eq, (, ), i, $
 */
static const PrecAction prec_table[PREC_COUNT][PREC_COUNT] = {
    /*               u-         * /         + -         rel         eq          (          )           i          $         */
    /* u-  */ { ACT_SHIFT, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* * / */ { ACT_SHIFT, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* + - */ { ACT_SHIFT, ACT_SHIFT,  ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* rel */ { ACT_SHIFT, ACT_SHIFT,  ACT_SHIFT,  ACT_ERR,    ACT_ERR,    ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* eq  */ { ACT_SHIFT, ACT_SHIFT,  ACT_SHIFT,  ACT_ERR,    ACT_ERR,    ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* (   */ { ACT_SHIFT, ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT, ACT_EQUAL,  ACT_SHIFT, ACT_ERR    },
    /* )   */ { ACT_ERR,   ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_ERR,   ACT_REDUCE, ACT_ERR,   ACT_REDUCE },
    /* i   */ { ACT_ERR,   ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_ERR,   ACT_REDUCE, ACT_ERR,   ACT_REDUCE },
    /* $   */ { ACT_SHIFT, ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT, ACT_ERR,    ACT_SHIFT, ACT_DONE   }
};

/**
 * @brief Maps a lexical TokenType to its precedence-table symbol category.
 *
 * @param type           Current lookahead TokenType.
 * @param expect_operand True at expression start, after '(', or after an operator.
 * @param open_parens    Number of currently unmatched '(' on the expression stack.
 */
static PrecSymbol token_to_prec_symbol(TokenType type, bool expect_operand, int open_parens)
{
    switch (type) {
        case TOKEN_MINUS:
            return expect_operand ? PREC_UNARY_MINUS : PREC_ADD_SUB;
        case TOKEN_PLUS:
            return PREC_ADD_SUB;
        case TOKEN_MUL:
        case TOKEN_DIV:
            return PREC_MUL_DIV;
        case TOKEN_LT:
        case TOKEN_LTE:
        case TOKEN_GT:
        case TOKEN_GTE:
            return PREC_REL;
        case TOKEN_EQ:
        case TOKEN_NEQ:
            return PREC_EQ;
        case TOKEN_LPAREN:
            return PREC_LPAREN;
        case TOKEN_RPAREN:
            return (open_parens > 0) ? PREC_RPAREN : PREC_DOLLAR;
        case TOKEN_IDENTIFIER:
        case TOKEN_LIT_INT:
        case TOKEN_LIT_DOUBLE:
        case TOKEN_LIT_STRING:
            return PREC_OPERAND;
        default:
            return PREC_DOLLAR;
    }
}

/**
 * @brief Kinds of entries stored on the operator-precedence stack
 */
typedef enum {
    ITEM_TERMINAL, // Terminal symbol (including bottom sentinel '$')
    ITEM_HANDLE,   // '<' shift marker inserted after top-most terminal
    ITEM_EXPR      // Reduced nonterminal E with inferred type metadata
} StackItemKind;

/**
 * @brief Single entry on the expression precedence stack
 */
typedef struct {
    StackItemKind kind;
    PrecSymbol prec;           // Valid when kind == ITEM_TERMINAL
    TokenType tok_type;        // Original token type (distinguishes * vs /, < vs <=, etc.)
    sym_data_type_t data_type; // Inferred type for ITEM_EXPR or resolved operand
    bool is_constant;          // True if value comes purely from literals
} ExprStackItem;

/**
 * @brief Growable stack used during bottom-up expression parsing
 */
typedef struct {
    ExprStackItem *items;
    size_t size;
    size_t capacity;
} ExprStack;

/* AI-assisted. Prompt: "write stack_reserve so ExprStack doubles its capacity with realloc when needed and returns 99 if realloc fails" */
static int stack_reserve(ExprStack *stack, size_t needed)
{
    if (needed <= stack->capacity) {
        return EXPR_SUCCESS;
    }

    size_t new_cap = (stack->capacity == 0) ? EXPR_STACK_INIT_CAP : stack->capacity;
    while (new_cap < needed) {
        new_cap *= 2;
    }

    ExprStackItem *new_items = (ExprStackItem *)realloc(
        stack->items, new_cap * sizeof(ExprStackItem));
    if (new_items == NULL) {
        return EXPR_ERR_INTERNAL;
    }

    stack->items = new_items;
    stack->capacity = new_cap;
    return EXPR_SUCCESS;
}

static int stack_push(ExprStack *stack, ExprStackItem item)
{
    int err = stack_reserve(stack, stack->size + 1);
    if (err != EXPR_SUCCESS) {
        return err;
    }

    stack->items[stack->size++] = item;
    return EXPR_SUCCESS;
}

static int stack_init(ExprStack *stack)
{
    stack->items = (ExprStackItem *)malloc(EXPR_STACK_INIT_CAP * sizeof(ExprStackItem));
    if (stack->items == NULL) {
        stack->size = 0;
        stack->capacity = 0;
        return EXPR_ERR_INTERNAL;
    }

    stack->size = 0;
    stack->capacity = EXPR_STACK_INIT_CAP;

    ExprStackItem sentinel = { ITEM_TERMINAL, PREC_DOLLAR, TOKEN_NONE, TYPE_UNIT, false };
    return stack_push(stack, sentinel);
}

static void stack_free(ExprStack *stack)
{
    free(stack->items);
    stack->items = NULL;
    stack->size = 0;
    stack->capacity = 0;
}

static int stack_top_terminal_index(const ExprStack *stack)
{
    for (int i = (int)stack->size - 1; i >= 0; i--) {
        if (stack->items[i].kind == ITEM_TERMINAL) {
            return i;
        }
    }
    return -1;
}

/* AI-assisted. Prompt: "insert the handle marker right after the top terminal in ExprStack using memmove to shift the items above it" */
static int stack_insert_handle_after_top_terminal(ExprStack *stack)
{
    int top_term = stack_top_terminal_index(stack);
    if (top_term < 0) {
        return EXPR_ERR_INTERNAL;
    }

    int err = stack_reserve(stack, stack->size + 1);
    if (err != EXPR_SUCCESS) {
        return err;
    }

    size_t insert_pos = (size_t)(top_term + 1);
    size_t tail_count = stack->size - insert_pos;
    if (tail_count > 0) {
        memmove(&stack->items[insert_pos + 1],
                &stack->items[insert_pos],
                tail_count * sizeof(ExprStackItem));
    }

    ExprStackItem handle = { ITEM_HANDLE, PREC_DOLLAR, TOKEN_NONE, TYPE_UNIT, false };
    stack->items[insert_pos] = handle;
    stack->size++;
    return EXPR_SUCCESS;
}

static bool is_numeric(sym_data_type_t type)
{
    return type == TYPE_INT || type == TYPE_DOUBLE;
}

/**
 * @brief Resolves a literal or identifier token to its static data type.
 */
/**
 * @brief Unified token source supporting either the scanner stream or a token array.
 */
typedef struct {
    bool is_stream;
    Token *lookahead;
    const Token *tokens;
    size_t token_count;
    size_t *pos;
} ExprSource;

static const Token expr_synthetic_eof = {
    .type = TOKEN_EOF,
    .value = { .int_val = 0 },
    .line = 0,
    .column = 0
};

/**
 * @brief Returns the current lookahead token without advancing the source.
 */
/* AI-assisted. Prompt: "make an ExprSource wrapper so the expression parser can read either from the scanner stream or from a Token array without freeing array tokens" */
static const Token *expr_source_current(const ExprSource *src)
{
    if (src->is_stream) {
        return src->lookahead;
    }
    if (*src->pos >= src->token_count) {
        return &expr_synthetic_eof;
    }
    return &src->tokens[*src->pos];
}

/**
 * @brief Consumes the current lookahead token and advances to the next token.
 */
static int expr_source_advance(ExprSource *src)
{
    if (!src->is_stream) {
        if (*src->pos < src->token_count) {
            (*src->pos)++;
        }
        return EXPR_SUCCESS;
    }
    token_free(src->lookahead);
    return get_next_token(src->lookahead);
}

/**
 * @brief Resolves type, constness, and symbol scope ID for an operand token.
 */
/* AI-assisted. Prompt: "write resolve_operand_token to get type, const flag, and scope_id for literals and variables using symtable_search, returning 3 if undefined or 6 if it's a function" */
static int resolve_operand_token(const Token *tok,
                                 sym_table_t *symtable,
                                 bool check_types,
                                 sym_data_type_t *out_type,
                                 bool *out_is_const,
                                 int *out_scope_id)
{
    *out_scope_id = 0;
    switch (tok->type) {
        case TOKEN_LIT_INT:
            *out_type = TYPE_INT;
            *out_is_const = true;
            return EXPR_SUCCESS;
        case TOKEN_LIT_DOUBLE:
            *out_type = TYPE_DOUBLE;
            *out_is_const = true;
            return EXPR_SUCCESS;
        case TOKEN_LIT_STRING:
            *out_type = TYPE_STRING;
            *out_is_const = true;
            return EXPR_SUCCESS;
        case TOKEN_IDENTIFIER: {
            if (tok->value.str_val == NULL) {
                return EXPR_ERR_INTERNAL;
            }
            if (!check_types) {
                *out_type = TYPE_UNIT;
                *out_is_const = false;
                return EXPR_SUCCESS;
            }
            if (symtable == NULL) {
                return EXPR_ERR_INTERNAL;
            }
            sym_data_t *sym = symtable_search(symtable, tok->value.str_val);
            if (sym == NULL) {
                return EXPR_ERR_UNDEFINED;
            }
            if (sym->kind == SYMBOL_FUNC) {
                return EXPR_ERR_TYPE;
            }
            *out_type = sym->data_type;
            *out_is_const = false;
            *out_scope_id = sym->scope_id;
            return EXPR_SUCCESS;
        }
        default:
            return EXPR_ERR_SYNTAX;
    }
}

/**
 * @brief Validates operand type compatibility for unary operators.
 */
static int check_unary_type(TokenType op,
                            sym_data_type_t operand_type,
                            sym_data_type_t *out_type)
{
    if (op == TOKEN_MINUS) {
        if (!is_numeric(operand_type)) {
            return EXPR_ERR_TYPE;
        }
        *out_type = operand_type;
        return EXPR_SUCCESS;
    }
    return EXPR_ERR_SYNTAX;
}

/**
 * @brief Validates operand type compatibility and determines result type for binary operators.
 */
static int check_binary_type(TokenType op,
                             sym_data_type_t left,
                             sym_data_type_t right,
                             sym_data_type_t *out_type)
{
    switch (op) {
        case TOKEN_PLUS:
            if (left == TYPE_STRING && right == TYPE_STRING) {
                *out_type = TYPE_STRING;
                return EXPR_SUCCESS;
            }
            if (is_numeric(left) && is_numeric(right)) {
                *out_type = (left == TYPE_DOUBLE || right == TYPE_DOUBLE)
                                ? TYPE_DOUBLE
                                : TYPE_INT;
                return EXPR_SUCCESS;
            }
            return EXPR_ERR_TYPE;

        case TOKEN_MINUS:
        case TOKEN_MUL:
        case TOKEN_DIV:
            if (is_numeric(left) && is_numeric(right)) {
                *out_type = (left == TYPE_DOUBLE || right == TYPE_DOUBLE)
                                ? TYPE_DOUBLE
                                : TYPE_INT;
                return EXPR_SUCCESS;
            }
            return EXPR_ERR_TYPE;

        case TOKEN_LT:
        case TOKEN_LTE:
        case TOKEN_GT:
        case TOKEN_GTE:
            if ((is_numeric(left) && is_numeric(right)) ||
                (left == TYPE_STRING && right == TYPE_STRING)) {
                *out_type = TYPE_BOOL;
                return EXPR_SUCCESS;
            }
            return EXPR_ERR_TYPE;

        case TOKEN_EQ:
        case TOKEN_NEQ:
            if (left == TYPE_BOOL || right == TYPE_BOOL) {
                return EXPR_ERR_TYPE;
            }
            if ((is_numeric(left) && is_numeric(right)) || left == right) {
                *out_type = TYPE_BOOL;
                return EXPR_SUCCESS;
            }
            return EXPR_ERR_TYPE;

        default:
            return EXPR_ERR_SYNTAX;
    }
}

/**
 * @brief Emits an IFJcode26 push instruction for an operand token.
 */
/* AI-assisted. Prompt: "emit PUSHS for literals and scoped variables using codegen_var_name with a 256-byte local buffer and malloc fallback if the name is too long" */
static int emit_push_operand(const Token *tok, int scope_id)
{
    switch (tok->type) {
        case TOKEN_LIT_INT:
            gen_pushs_int((long long)tok->value.int_val);
            return EXPR_SUCCESS;
        case TOKEN_LIT_DOUBLE:
            gen_pushs_float(tok->value.double_val);
            return EXPR_SUCCESS;
        case TOKEN_LIT_STRING:
            gen_pushs_string(tok->value.str_val);
            return EXPR_SUCCESS;
        case TOKEN_IDENTIFIER: {
            char stack_buf[256];
            size_t needed = strlen(tok->value.str_val) + 32;
            if (needed <= sizeof(stack_buf)) {
                codegen_var_name(stack_buf, sizeof(stack_buf),
                                 tok->value.str_val, scope_id);
                gen_pushs_var(EXPR_VAR_FRAME, stack_buf);
            } else {
                char *heap_buf = malloc(needed);
                if (heap_buf == NULL) {
                    return EXPR_ERR_INTERNAL;
                }
                codegen_var_name(heap_buf, needed, tok->value.str_val, scope_id);
                gen_pushs_var(EXPR_VAR_FRAME, heap_buf);
                free(heap_buf);
            }
            return EXPR_SUCCESS;
        }
        default:
            return EXPR_SUCCESS;
    }
}

static void emit_unary_op(TokenType op, sym_data_type_t type)
{
    if (op == TOKEN_MINUS) {
        if (type == TYPE_INT) {
            codegen_neg(false);
            codegen_wrap_int();
        } else if (type == TYPE_DOUBLE) {
            codegen_neg(true);
        }
    }
}

/* AI-assisted. Prompt: "write emit_binary_op to generate IFJcode26 stack ops for all binary operators, convert int to double when mixed, concat strings on +, and wrap int results" */
static void emit_binary_op(TokenType op,
                           sym_data_type_t left,
                           sym_data_type_t right,
                           sym_data_type_t result_type)
{
    if (left == TYPE_INT && right == TYPE_DOUBLE) {
        codegen_int2float_second();
    } else if (left == TYPE_DOUBLE && right == TYPE_INT) {
        gen_int2floats();
    }

    switch (op) {
        case TOKEN_PLUS:
            if (result_type == TYPE_STRING) {
                codegen_concat_stack();
            } else {
                gen_adds();
                if (result_type == TYPE_INT) {
                    codegen_wrap_int();
                }
            }
            break;
        case TOKEN_MINUS:
            gen_subs();
            if (result_type == TYPE_INT) {
                codegen_wrap_int();
            }
            break;
        case TOKEN_MUL:
            gen_muls();
            if (result_type == TYPE_INT) {
                codegen_wrap_int();
            }
            break;
        case TOKEN_DIV:
            if (result_type == TYPE_INT) {
                gen_idivs();
                codegen_wrap_int();
            } else {
                gen_divs();
            }
            break;
        case TOKEN_LT:
            gen_lts();
            break;
        case TOKEN_GT:
            gen_gts();
            break;
        case TOKEN_LTE:
            codegen_les();
            break;
        case TOKEN_GTE:
            codegen_ges();
            break;
        case TOKEN_EQ:
            gen_eqs();
            break;
        case TOKEN_NEQ:
            codegen_neqs();
            break;
        default:
            break;
    }
}

/**
 * @brief Reduces the top-most handle (above the nearest ITEM_HANDLE marker)
 * into a single ITEM_EXPR node with checked type metadata.
 */
/**
 * @brief Reduces the top handle on the precedence stack according to expression grammar rules.
 */
static int reduce_handle(ExprStack *stack, bool check_types, bool emit_code)
{
    int handle_idx = -1;
    for (int i = (int)stack->size - 1; i >= 0; i--) {
        if (stack->items[i].kind == ITEM_HANDLE) {
            handle_idx = i;
            break;
        }
    }
    if (handle_idx < 0) {
        return EXPR_ERR_SYNTAX;
    }

    size_t rhs_start = (size_t)(handle_idx + 1);
    size_t rhs_len = stack->size - rhs_start;
    ExprStackItem *rhs = &stack->items[rhs_start];

    ExprStackItem reduced = { ITEM_EXPR, PREC_DOLLAR, TOKEN_NONE, TYPE_UNIT, false };

    if (rhs_len == 1 &&
        rhs[0].kind == ITEM_TERMINAL &&
        rhs[0].prec == PREC_OPERAND) {
        // E -> i
        reduced.data_type = rhs[0].data_type;
        reduced.is_constant = rhs[0].is_constant;
    } else if (rhs_len == 2 &&
               rhs[0].kind == ITEM_TERMINAL && rhs[0].prec == PREC_LPAREN &&
               rhs[1].kind == ITEM_TERMINAL && rhs[1].prec == PREC_RPAREN) {
        // E -> ()
        reduced.data_type = TYPE_UNIT;
        reduced.is_constant = true;
        if (emit_code) {
            codegen_push_unit();
        }
    } else if (rhs_len == 2 &&
               rhs[0].kind == ITEM_TERMINAL && rhs[0].prec == PREC_UNARY_MINUS &&
               rhs[1].kind == ITEM_EXPR) {
        // E -> - E
        if (check_types) {
            int err = check_unary_type(rhs[0].tok_type, rhs[1].data_type, &reduced.data_type);
            if (err != EXPR_SUCCESS) {
                return err;
            }
        } else {
            reduced.data_type = rhs[1].data_type;
        }
        reduced.is_constant = rhs[1].is_constant;
        if (emit_code) {
            emit_unary_op(rhs[0].tok_type, reduced.data_type);
        }
    } else if (rhs_len == 3 &&
               rhs[0].kind == ITEM_TERMINAL && rhs[0].prec == PREC_LPAREN &&
               rhs[1].kind == ITEM_EXPR &&
               rhs[2].kind == ITEM_TERMINAL && rhs[2].prec == PREC_RPAREN) {
        // E -> ( E )
        reduced.data_type = rhs[1].data_type;
        reduced.is_constant = rhs[1].is_constant;
    } else if (rhs_len == 3 &&
               rhs[0].kind == ITEM_EXPR &&
               rhs[1].kind == ITEM_TERMINAL &&
               (rhs[1].prec == PREC_MUL_DIV || rhs[1].prec == PREC_ADD_SUB ||
                rhs[1].prec == PREC_REL || rhs[1].prec == PREC_EQ) &&
               rhs[2].kind == ITEM_EXPR) {
        // E -> E op E
        if (check_types) {
            int err = check_binary_type(rhs[1].tok_type,
                                        rhs[0].data_type,
                                        rhs[2].data_type,
                                        &reduced.data_type);
            if (err != EXPR_SUCCESS) {
                return err;
            }
        } else {
            reduced.data_type = TYPE_UNIT;
        }
        reduced.is_constant = rhs[0].is_constant && rhs[2].is_constant;
        if (emit_code) {
            emit_binary_op(rhs[1].tok_type,
                           rhs[0].data_type,
                           rhs[2].data_type,
                           reduced.data_type);
        }
    } else {
        return EXPR_ERR_SYNTAX;
    }

    stack->size = (size_t)handle_idx;
    return stack_push(stack, reduced);
}

/**
 * @brief Shared operator-precedence parser core over an abstract token source.
 */
static int parse_expression_core(ExprSource *src,
                                 sym_table_t *symtable,
                                 bool check_types,
                                 bool emit_code,
                                 ExprResult *result)
{
    if (src == NULL || result == NULL || (emit_code && !check_types)) {
        return EXPR_ERR_INTERNAL;
    }
    if (src->is_stream && src->lookahead == NULL) {
        return EXPR_ERR_INTERNAL;
    }

    ExprStack stack;
    int err = stack_init(&stack);
    if (err != EXPR_SUCCESS) {
        return err;
    }

    bool expect_operand = true;
    int open_parens = 0;

    for (;;) {
        int top_idx = stack_top_terminal_index(&stack);
        if (top_idx < 0) {
            err = EXPR_ERR_INTERNAL;
            break;
        }

        const Token *cur = expr_source_current(src);
        PrecSymbol top_sym = stack.items[top_idx].prec;
        PrecSymbol in_sym = token_to_prec_symbol(
            cur->type, expect_operand, open_parens);

        // Reject adjacent operands or parenthesized groups without an operator
        if (!expect_operand && (in_sym == PREC_OPERAND || in_sym == PREC_LPAREN)) {
            err = EXPR_ERR_SYNTAX;
            break;
        }

        // Reject binary operators where an operand or unary '-' is expected
        if (expect_operand &&
            (in_sym == PREC_MUL_DIV || in_sym == PREC_ADD_SUB ||
             in_sym == PREC_REL || in_sym == PREC_EQ)) {
            err = EXPR_ERR_SYNTAX;
            break;
        }

        PrecAction action = prec_table[top_sym][in_sym];

        if (action == ACT_DONE) {
            if (stack.size == 2 && stack.items[1].kind == ITEM_EXPR) {
                result->type = stack.items[1].data_type;
                result->is_constant = stack.items[1].is_constant;
                err = EXPR_SUCCESS;
            } else {
                err = EXPR_ERR_SYNTAX;
            }
            break;
        }

        if (action == ACT_ERR) {
            err = EXPR_ERR_SYNTAX;
            break;
        }

        if (action == ACT_REDUCE) {
            err = reduce_handle(&stack, check_types, emit_code);
            if (err != EXPR_SUCCESS) {
                break;
            }
            continue;
        }

        if (action == ACT_SHIFT) {
            err = stack_insert_handle_after_top_terminal(&stack);
            if (err != EXPR_SUCCESS) {
                break;
            }
        }

        sym_data_type_t op_type = TYPE_UNIT;
        bool op_const = false;
        if (in_sym == PREC_OPERAND) {
            int scope_id = 0;
            err = resolve_operand_token(cur, symtable, check_types,
                                        &op_type, &op_const, &scope_id);
            if (err != EXPR_SUCCESS) {
                break;
            }
            if (emit_code) {
                err = emit_push_operand(cur, scope_id);
                if (err != EXPR_SUCCESS) {
                    break;
                }
            }
        }

        ExprStackItem shifted = { ITEM_TERMINAL, in_sym, cur->type, op_type, op_const };
        err = stack_push(&stack, shifted);
        if (err != EXPR_SUCCESS) {
            break;
        }

        if (in_sym == PREC_LPAREN) {
            open_parens++;
            expect_operand = true;
        } else if (in_sym == PREC_RPAREN) {
            open_parens--;
            expect_operand = false;
        } else if (in_sym == PREC_OPERAND) {
            expect_operand = false;
        } else {
            expect_operand = true;
        }

        err = expr_source_advance(src);
        if (err != EXPR_SUCCESS) {
            break;
        }
    }

    stack_free(&stack);
    return err;
}

int parse_expression(Token *lookahead, sym_table_t *symtable, ExprResult *result)
{
    if (lookahead == NULL || result == NULL) {
        return EXPR_ERR_INTERNAL;
    }

    ExprSource src = {
        .is_stream = true,
        .lookahead = lookahead,
        .tokens = NULL,
        .token_count = 0,
        .pos = NULL
    };
    return parse_expression_core(&src, symtable, true, true, result);
}

/* AI-assisted. Prompt: "add parse_expression_tokens over a Token array so parser can run pass 1 syntax-only, pass 2 type inference without codegen, and pass 3 with codegen" */
int parse_expression_tokens(const Token *tokens,
                            size_t token_count,
                            size_t *pos,
                            sym_table_t *symtable,
                            bool emit_code,
                            ExprResult *result)
{
    if (tokens == NULL || pos == NULL || result == NULL) {
        return EXPR_ERR_INTERNAL;
    }

    bool check_types = (symtable != NULL);
    if (emit_code && !check_types) {
        return EXPR_ERR_INTERNAL;
    }

    ExprSource src = {
        .is_stream = false,
        .lookahead = NULL,
        .tokens = tokens,
        .token_count = token_count,
        .pos = pos
    };
    return parse_expression_core(&src, symtable, check_types, emit_code, result);
}

