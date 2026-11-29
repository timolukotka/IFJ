/**
 * @file parser.c
 * @brief Three-pass LL parser, type inference and IFJcode26 codegen driver.
 * Project: IFJ26 Compiler
 * @author Matus Heldi <xheldim00>
 */

#include "parser.h"
#include "codegen.h"
#include "express.h"
#include "scanner.h"
#include "semantics.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * AI prompt: I need to go through the source code multiple times in my C parser.
 * Is it okay to save all tokens from the scanner into a dynamic array first?
 */

/**
 * @brief Buffered token array and read cursor for multi-pass parsing.
 */
typedef struct
{
  Token *items;
  size_t count;
  size_t cap;
  size_t pos;
} TokenStream;

/**
 * @brief Execution pass mode shared across statement and block helpers.
 */
typedef enum
{
  MODE_SYNTAX = 0,
  MODE_INFER,
  MODE_CODEGEN
} PassMode;

/**
 * @brief Formal parameter record parsed during Pass 1.
 */
typedef struct
{
  char *name;
  TokenType type;
} ParamDecl;

/**
 * @brief Function header info and token boundaries of its body.
 */
typedef struct
{
  char *name;
  bool is_main;
  bool has_explicit_ret;
  TokenType ret_tok;
  ParamDecl *params;
  int param_cnt;
  int param_cap;
  bool is_single_line;
  size_t body_start;
  size_t body_end;
} FuncDecl;

/**
 * @brief Return status and trailing expression type of a parsed block.
 */
typedef struct
{
  bool definitely_returns;
  sym_data_type_t implicit_type;
} BlockInfo;

/**
 * @brief Dynamic list of all user functions found in Pass 1.
 */
typedef struct
{
  FuncDecl *items;
  int count;
  int cap;
} FuncList;

/** @brief Token buffer for the whole input program. */
static TokenStream ts = { NULL, 0, 0, 0 };

/** @brief Collected functions used across Pass 1, 2 and 3. */
static FuncList funcs = { NULL, 0, 0 };

/**
 * @brief Appends one token to the TokenStream buffer.
 *
 * @param tok Token to append (ownership moves into ts).
 * @return ERR_OK on success, or ERR_INTERNAL (99) on realloc failure.
 */
static int
ts_append (Token tok)
{
  if (ts.count >= ts.cap)
    {
      size_t new_cap = ts.cap == 0 ? 128 : ts.cap * 2;
      Token *new_items = realloc (ts.items, sizeof (Token) * new_cap);
      if (new_items == NULL)
        {
          return ERR_INTERNAL;
        }
      ts.items = new_items;
      ts.cap = new_cap;
    }
  ts.items[ts.count++] = tok;
  return ERR_OK;
}

/**
 * @brief Frees all buffered tokens and resets the TokenStream.
 */
static void
ts_free (void)
{
  for (size_t i = 0; i < ts.count; i++)
    {
      token_free (&ts.items[i]);
    }
  free (ts.items);
  ts.items = NULL;
  ts.count = 0;
  ts.cap = 0;
  ts.pos = 0;
}

/**
 * @brief Frees the collected function list and all parameter strings.
 */
static void
funcs_free (void)
{
  for (int i = 0; i < funcs.count; i++)
    {
      free (funcs.items[i].name);
      for (int j = 0; j < funcs.items[i].param_cnt; j++)
        {
          free (funcs.items[i].params[j].name);
        }
      free (funcs.items[i].params);
    }
  free (funcs.items);
  funcs.items = NULL;
  funcs.count = 0;
  funcs.cap = 0;
}

/**
 * @brief Finds a parsed function declaration by name.
 *
 * @param name Function identifier.
 * @return Pointer into funcs.items, or NULL if not found.
 */
static FuncDecl *
find_func_decl (const char *name)
{
  for (int i = 0; i < funcs.count; i++)
    {
      if (strcmp (funcs.items[i].name, name) == 0)
        {
          return &funcs.items[i];
        }
    }
  return NULL;
}

/**
 * @brief Adds a completed FuncDecl to the global funcs array.
 *
 * @param decl Function declaration to store by value.
 * @return ERR_OK on success, or ERR_INTERNAL (99) on realloc failure.
 */
static int
add_func_decl (FuncDecl *decl)
{
  if (funcs.count >= funcs.cap)
    {
      int new_cap = funcs.cap == 0 ? 16 : funcs.cap * 2;
      FuncDecl *new_items = realloc (funcs.items, sizeof (FuncDecl) * new_cap);
      if (new_items == NULL)
        {
          return ERR_INTERNAL;
        }
      funcs.items = new_items;
      funcs.cap = new_cap;
    }
  funcs.items[funcs.count++] = *decl;
  return ERR_OK;
}

/**
 * @brief Appends a formal parameter to a temporary FuncDecl.
 *
 * @param f Target function declaration.
 * @param name Parameter name.
 * @param type Parameter type token.
 * @return ERR_OK on success, or ERR_INTERNAL (99) on allocation failure.
 */
static int
func_add_param (FuncDecl *f, const char *name, TokenType type)
{
  if (f->param_cnt >= f->param_cap)
    {
      int new_cap = f->param_cap == 0 ? 8 : f->param_cap * 2;
      ParamDecl *new_arr = realloc (f->params, sizeof (ParamDecl) * new_cap);
      if (new_arr == NULL)
        {
          return ERR_INTERNAL;
        }
      f->params = new_arr;
      f->param_cap = new_cap;
    }
  f->params[f->param_cnt].name = strdup (name);
  if (f->params[f->param_cnt].name == NULL)
    {
      return ERR_INTERNAL;
    }
  f->params[f->param_cnt].type = type;
  f->param_cnt++;
  return ERR_OK;
}

/**
 * @brief Frees a partially built FuncDecl on Pass 1 error paths.
 *
 * @param f Temporary FuncDecl to clean up.
 */
static void
free_func_decl_temp (FuncDecl *f)
{
  free (f->name);
  for (int i = 0; i < f->param_cnt; i++)
    {
      free (f->params[i].name);
    }
  free (f->params);
}

/**
 * @brief Returns the current token without moving the cursor.
 *
 * @return Pointer to current Token (clamped to EOF).
 */
static const Token *
ts_cur (void)
{
  if (ts.pos < ts.count)
    {
      return &ts.items[ts.pos];
    }
  return &ts.items[ts.count - 1];
}

/**
 * @brief Looks ahead by offset tokens without moving the cursor.
 *
 * @param offset Number of tokens ahead of ts.pos.
 * @return Pointer to lookahead Token (clamped to EOF).
 */
static const Token *
ts_peek (size_t offset)
{
  if (ts.pos + offset < ts.count)
    {
      return &ts.items[ts.pos + offset];
    }
  return &ts.items[ts.count - 1];
}

/**
 * @brief Advances the TokenStream cursor by one token.
 */
static void
ts_adv (void)
{
  if (ts.pos + 1 < ts.count)
    {
      ts.pos++;
    }
}

/**
 * @brief Reads all tokens from scanner into ts and resets cursor to start.
 *
 * @return ERR_OK on success, ERR_LEX (1), or ERR_INTERNAL (99).
 */
static int
ts_tokenize_all (void)
{
  scanner_init ();
  for (;;)
    {
      Token tok;
      tok.type = TOKEN_NONE;
      tok.value.str_val = NULL;
      int rc = get_next_token (&tok);
      if (rc != 0)
        {
          token_free (&tok);
          return rc;
        }
      int app_rc = ts_append (tok);
      if (app_rc != ERR_OK)
        {
          token_free (&tok);
          return app_rc;
        }
      if (tok.type == TOKEN_EOF)
        {
          break;
        }
    }
  ts.pos = 0;
  return ERR_OK;
}

/**
 * @brief Allocates and builds the mangled codegen name (e.g. "x$2") for a
 * variable.
 *
 * @param name Source variable name.
 * @param out_cg_name Output heap-allocated codegen name (caller frees).
 * @return ERR_OK, ERR_SEM_UNDEF (3), ERR_SEM_TYPE (6), or ERR_INTERNAL (99).
 */
static int
get_cg_var_alloc (const char *name, char **out_cg_name)
{
  size_t need = strlen (name) + 32;
  char *buf = malloc (need);
  if (buf == NULL)
    {
      return ERR_INTERNAL;
    }
  int rc = sem_get_var_cg_name (name, buf, need);
  if (rc != ERR_OK)
    {
      free (buf);
      return rc;
    }
  *out_cg_name = buf;
  return ERR_OK;
}

/*
 * AI prompt: How can I reuse the same expression parser function for syntax check,
 * type check, and codegen without duplicating code?
 */

/**
 * @brief Parses an expression via express.h according to the current pass
 * mode.
 *
 * @param mode Pass mode (syntax only, infer, or codegen).
 * @param out Populated expression result (type and constness).
 * @return ERR_OK or parser/semantic error code.
 */
static int
parse_expr (PassMode mode, ExprResult *out)
{
  sym_table_t *st = (mode == MODE_SYNTAX) ? NULL : sem_get_symtable ();
  bool emit = (mode == MODE_CODEGEN);
  return parse_expression_tokens (ts.items, ts.count, &ts.pos, st, emit, out);
}

static int infer_function (FuncDecl *f);
static int parse_block (PassMode mode, FuncDecl *cur_fn, bool is_func_body,
                        BlockInfo *out);
static int parse_and_check_call (PassMode mode, const char *func_name,
                                 sym_data_type_t *out_ret);
static int parse_rhs (PassMode mode, sym_data_type_t *out_type);

/**
 * @brief Checks if the token is a valid IFJ26 data type keyword.
 *
 * @param type Token type to test.
 * @return True for Int, Double, String or Unit.
 */
static bool
is_type_tok (TokenType type)
{
  return (type == TOKEN_TYPE_INT || type == TOKEN_TYPE_DOUBLE
          || type == TOKEN_TYPE_STRING || type == TOKEN_TYPE_UNIT);
}

/**
 * @brief Checks whether a token ends a simple statement.
 *
 * @param t Token type to check.
 * @return True for newline, semicolon, dedent or EOF.
 */
static bool
is_stmt_end (TokenType t)
{
  return (t == TOKEN_NEWLINE || t == TOKEN_SEMICOLON || t == TOKEN_DEDENT
          || t == TOKEN_EOF);
}

/*
 * AI prompt: How do I track if else always returns a value, and how should
 * I handle return statements in Unit functions?
 */

/**
 * @brief Parses a single statement (val/var, return, if, while, assign, call
 * or expr).
 *
 * @param mode Current pass mode.
 * @param cur_fn Enclosing function metadata.
 * @param keep_value True if trailing expression value should stay on stack in
 * codegen.
 * @param out_returned Set to true if statement guarantees a return on all
 * paths.
 * @param out_val_type Set to value type for expression statements.
 * @return ERR_OK on success or compiler error code.
 */
static int
parse_stmt (PassMode mode, FuncDecl *cur_fn, bool keep_value,
            bool *out_returned, sym_data_type_t *out_val_type)
{
  *out_returned = false;
  *out_val_type = TYPE_UNIT;
  const Token *tok = ts_cur ();

  /*
   * AI prompt: If someone writes 'val x: Double = 5', where should I check the types
   * and convert the Int to Double in my parser?
   */

  if (tok->type == TOKEN_KW_VAL || tok->type == TOKEN_KW_VAR)
    {
      bool is_val = (tok->type == TOKEN_KW_VAL);
      ts_adv ();

      if (ts_cur ()->type != TOKEN_IDENTIFIER)
        {
          return ERR_SYNTAX;
        }
      const char *var_name = ts_cur ()->value.str_val;
      ts_adv ();

      bool has_type = false;
      TokenType var_tok_type = TOKEN_NONE;
      if (ts_cur ()->type == TOKEN_COLON)
        {
          ts_adv ();
          if (!is_type_tok (ts_cur ()->type))
            {
              return ERR_SYNTAX;
            }
          has_type = true;
          var_tok_type = ts_cur ()->type;
          ts_adv ();
        }

      if (ts_cur ()->type != TOKEN_ASSIGN)
        {
          return ERR_SYNTAX;
        }
      ts_adv ();

      sym_data_type_t rhs_type = TYPE_UNIT;
      int rc = parse_rhs (mode, &rhs_type);
      if (rc != ERR_OK)
        {
          return rc;
        }

      if (mode != MODE_SYNTAX)
        {
          if (rhs_type == TYPE_BOOL)
            {
              return ERR_SEM_TYPE;
            }

          sym_data_type_t final_type = rhs_type;
          if (has_type)
            {
              sym_data_type_t explicit_t
                  = sem_token_to_sym_type (var_tok_type);
              rc = sem_check_type_compatibility (explicit_t, rhs_type);
              if (rc != ERR_OK)
                {
                  return rc;
                }
              if (mode == MODE_CODEGEN && explicit_t == TYPE_DOUBLE
                  && rhs_type == TYPE_INT)
                {
                  gen_int2floats ();
                }
              final_type = explicit_t;
            }

          rc = sem_define_var (var_name, is_val, final_type);
          if (rc != ERR_OK)
            {
              return rc;
            }

          if (mode == MODE_CODEGEN)
            {
              char *cg_name = NULL;
              rc = get_cg_var_alloc (var_name, &cg_name);
              if (rc != ERR_OK)
                {
                  return rc;
                }
              codegen_var_define (cg_name);
              free (cg_name);
            }
        }
      return ERR_OK;
    }

  if (tok->type == TOKEN_KW_RETURN)
    {
      ts_adv ();
      bool has_expr = !is_stmt_end (ts_cur ()->type);
      sym_data_type_t rhs_type = TYPE_UNIT;

      if (has_expr)
        {
          int rc = parse_rhs (mode, &rhs_type);
          if (rc != ERR_OK)
            {
              return rc;
            }
        }

      if (mode != MODE_SYNTAX)
        {
          if (!cur_fn->has_explicit_ret)
            {
              return ERR_SEM_TYPE; // return not allowed without explicit
                                   // return type
            }
          sym_data_type_t expected_ret
              = sem_token_to_sym_type (cur_fn->ret_tok);

          if (!has_expr)
            {
              if (expected_ret != TYPE_UNIT)
                {
                  return ERR_SEM_OTHER; // Bare return only valid in : Unit
                                        // functions
                }
              if (mode == MODE_CODEGEN)
                {
                  codegen_return_unit ();
                }
            }
          else
            {
              if (rhs_type == TYPE_BOOL)
                {
                  return ERR_SEM_TYPE;
                }
              if (expected_ret == TYPE_UNIT)
                {
                  // Evaluate expression for side effects, discard, and return
                  // Unit
                  if (mode == MODE_CODEGEN)
                    {
                      codegen_discard ();
                      codegen_return_unit ();
                    }
                }
              else
                {
                  int rc
                      = sem_check_type_compatibility (expected_ret, rhs_type);
                  if (rc != ERR_OK)
                    {
                      return rc;
                    }
                  if (mode == MODE_CODEGEN)
                    {
                      if (expected_ret == TYPE_DOUBLE && rhs_type == TYPE_INT)
                        {
                          gen_int2floats ();
                        }
                      codegen_return_value ();
                    }
                }
            }
        }

      *out_returned = true;
      return ERR_OK;
    }

  if (tok->type == TOKEN_KW_IF)
    {
      ts_adv ();
      ExprResult cond;
      int rc = parse_expr (mode, &cond);
      if (rc != ERR_OK)
        {
          return rc;
        }

      if (mode != MODE_SYNTAX && cond.type != TYPE_BOOL)
        {
          return ERR_SEM_TYPE;
        }

      if (ts_cur ()->type != TOKEN_KW_THEN)
        {
          return ERR_SYNTAX;
        }
      ts_adv ();

      // Must have newline + INDENT after 'then'
      if (ts_cur ()->type != TOKEN_NEWLINE)
        {
          return ERR_SYNTAX;
        }
      while (ts_cur ()->type == TOKEN_NEWLINE)
        {
          ts_adv ();
        }
      if (ts_cur ()->type != TOKEN_INDENT)
        {
          return ERR_SYNTAX;
        }

      int label_id = 0;
      if (mode == MODE_CODEGEN)
        {
          label_id = codegen_next_label_id ();
          codegen_if_start (label_id);
        }

      BlockInfo then_info;
      rc = parse_block (mode, cur_fn, false, &then_info);
      if (rc != ERR_OK)
        {
          return rc;
        }

      while (ts_cur ()->type == TOKEN_NEWLINE)
        {
          ts_adv ();
        }
      if (ts_cur ()->type != TOKEN_KW_ELSE)
        {
          return ERR_SYNTAX;
        }
      ts_adv ();

      if (ts_cur ()->type != TOKEN_NEWLINE)
        {
          return ERR_SYNTAX;
        }
      while (ts_cur ()->type == TOKEN_NEWLINE)
        {
          ts_adv ();
        }
      if (ts_cur ()->type != TOKEN_INDENT)
        {
          return ERR_SYNTAX;
        }

      if (mode == MODE_CODEGEN)
        {
          codegen_if_else (label_id);
        }

      BlockInfo else_info;
      rc = parse_block (mode, cur_fn, false, &else_info);
      if (rc != ERR_OK)
        {
          return rc;
        }

      if (mode == MODE_CODEGEN)
        {
          codegen_if_end (label_id);
        }

      *out_returned
          = then_info.definitely_returns && else_info.definitely_returns;
      *out_val_type = TYPE_UNIT;
      return ERR_OK;
    }

  if (tok->type == TOKEN_KW_WHILE)
    {
      ts_adv ();

      int label_id = 0;
      if (mode == MODE_CODEGEN)
        {
          label_id = codegen_next_label_id ();
          codegen_while_start (label_id);
        }

      ExprResult cond;
      int rc = parse_expr (mode, &cond);
      if (rc != ERR_OK)
        {
          return rc;
        }

      if (mode != MODE_SYNTAX && cond.type != TYPE_BOOL)
        {
          return ERR_SEM_TYPE;
        }

      if (ts_cur ()->type != TOKEN_KW_DO)
        {
          return ERR_SYNTAX;
        }
      ts_adv ();

      if (ts_cur ()->type != TOKEN_NEWLINE)
        {
          return ERR_SYNTAX;
        }
      while (ts_cur ()->type == TOKEN_NEWLINE)
        {
          ts_adv ();
        }
      if (ts_cur ()->type != TOKEN_INDENT)
        {
          return ERR_SYNTAX;
        }

      if (mode == MODE_CODEGEN)
        {
          codegen_while_cond (label_id);
        }

      BlockInfo body_info;
      rc = parse_block (mode, cur_fn, false, &body_info);
      if (rc != ERR_OK)
        {
          return rc;
        }

      if (mode == MODE_CODEGEN)
        {
          codegen_while_end (label_id);
        }

      *out_returned = false;
      *out_val_type = TYPE_UNIT;
      return ERR_OK;
    }

  if (tok->type == TOKEN_IDENTIFIER)
    {
      if (ts_peek (1)->type == TOKEN_ASSIGN)
        {
          const char *var_name = tok->value.str_val;
          ts_adv (); // id
          ts_adv (); // '='

          sym_data_type_t rhs_type = TYPE_UNIT;
          int rc = parse_rhs (mode, &rhs_type);
          if (rc != ERR_OK)
            {
              return rc;
            }

          if (mode != MODE_SYNTAX)
            {
              rc = sem_check_assignment (var_name);
              if (rc != ERR_OK)
                {
                  return rc;
                }
              if (rhs_type == TYPE_BOOL)
                {
                  return ERR_SEM_TYPE;
                }

              sym_data_t *sym
                  = symtable_search (sem_get_symtable (), var_name);
              if (sym == NULL)
                {
                  return ERR_SEM_UNDEF;
                }

              rc = sem_check_type_compatibility (sym->data_type, rhs_type);
              if (rc != ERR_OK)
                {
                  return rc;
                }

              if (mode == MODE_CODEGEN)
                {
                  if (sym->data_type == TYPE_DOUBLE && rhs_type == TYPE_INT)
                    {
                      gen_int2floats ();
                    }
                  char *cg_name = NULL;
                  rc = get_cg_var_alloc (var_name, &cg_name);
                  if (rc != ERR_OK)
                    {
                      return rc;
                    }
                  gen_pops ("LF", cg_name);
                  free (cg_name);
                }
            }
          return ERR_OK;
        }

      if (ts_peek (1)->type == TOKEN_LPAREN)
        {
          const char *fname = tok->value.str_val;
          ts_adv ();
          sym_data_type_t ret_t = TYPE_UNIT;
          int rc = parse_and_check_call (mode, fname, &ret_t);
          if (rc != ERR_OK)
            {
              return rc;
            }
          if (mode == MODE_CODEGEN && !keep_value)
            {
              codegen_discard ();
            }
          *out_val_type = ret_t;
          return ERR_OK;
        }

      // Expression starting with identifier
      ExprResult info;
      int rc = parse_expr (mode, &info);
      if (rc != ERR_OK)
        {
          return rc;
        }
      if (mode != MODE_SYNTAX && info.type == TYPE_BOOL)
        {
          return ERR_SEM_TYPE;
        }
      if (mode == MODE_CODEGEN && !keep_value)
        {
          codegen_discard ();
        }
      *out_val_type = info.type;
      return ERR_OK;
    }

  if (tok->type == TOKEN_LIT_INT || tok->type == TOKEN_LIT_DOUBLE
      || tok->type == TOKEN_LIT_STRING || tok->type == TOKEN_LPAREN)
    {
      ExprResult info;
      int rc = parse_expr (mode, &info);
      if (rc != ERR_OK)
        {
          return rc;
        }
      if (mode != MODE_SYNTAX && info.type == TYPE_BOOL)
        {
          return ERR_SEM_TYPE;
        }
      if (mode == MODE_CODEGEN && !keep_value)
        {
          codegen_discard ();
        }
      *out_val_type = info.type;
      return ERR_OK;
    }

  return ERR_SYNTAX;
}

/*
 * AI prompt: What if function A calls function B and I don't know B's return type
 * yet? How do I avoid an infinite loop if they call each other?
 */

/**
 * @brief Parses call arguments starting at '(', checks types and emits stack
 * pushes.
 *
 * @param mode Current pass mode.
 * @param func_name Called function identifier.
 * @param out_ret Set to return type of func_name.
 * @return ERR_OK on success or compiler error code.
 */
static int
parse_and_check_call (PassMode mode, const char *func_name,
                      sym_data_type_t *out_ret)
{
  // Assumes ts_cur() is at TOKEN_LPAREN
  ts_adv ();

  sym_data_type_t *arg_types = NULL;
  int arg_cnt = 0;
  int arg_cap = 0;

  if (ts_cur ()->type != TOKEN_RPAREN)
    {
      for (;;)
        {
          sym_data_type_t arg_t = TYPE_INT;

          if (ts_cur ()->type == TOKEN_LIT_INT)
            {
              arg_t = TYPE_INT;
              if (mode == MODE_CODEGEN)
                {
                  gen_pushs_int ((long long)ts_cur ()->value.int_val);
                }
              ts_adv ();
            }
          else if (ts_cur ()->type == TOKEN_LIT_DOUBLE)
            {
              arg_t = TYPE_DOUBLE;
              if (mode == MODE_CODEGEN)
                {
                  gen_pushs_float (ts_cur ()->value.double_val);
                }
              ts_adv ();
            }
          else if (ts_cur ()->type == TOKEN_LIT_STRING)
            {
              arg_t = TYPE_STRING;
              if (mode == MODE_CODEGEN)
                {
                  gen_pushs_string (ts_cur ()->value.str_val);
                }
              ts_adv ();
            }
          else if (ts_cur ()->type == TOKEN_LPAREN)
            {
              ts_adv ();
              if (ts_cur ()->type != TOKEN_RPAREN)
                {
                  free (arg_types);
                  return ERR_SYNTAX;
                }
              ts_adv ();
              arg_t = TYPE_UNIT;
              if (mode == MODE_CODEGEN)
                {
                  codegen_push_unit ();
                }
            }
          else if (ts_cur ()->type == TOKEN_IDENTIFIER)
            {
              const char *var_name = ts_cur ()->value.str_val;
              ts_adv ();
              if (mode != MODE_SYNTAX)
                {
                  int rc = sem_check_var_use (var_name);
                  if (rc != ERR_OK)
                    {
                      free (arg_types);
                      return rc;
                    }
                  sym_data_t *sym
                      = symtable_search (sem_get_symtable (), var_name);
                  if (sym == NULL)
                    {
                      free (arg_types);
                      return ERR_SEM_UNDEF;
                    }
                  arg_t = sym->data_type;
                  if (mode == MODE_CODEGEN)
                    {
                      char *cg_name = NULL;
                      rc = get_cg_var_alloc (var_name, &cg_name);
                      if (rc != ERR_OK)
                        {
                          free (arg_types);
                          return rc;
                        }
                      gen_pushs_var ("LF", cg_name);
                      free (cg_name);
                    }
                }
            }
          else
            {
              free (arg_types);
              return ERR_SYNTAX;
            }

          if (mode == MODE_CODEGEN && sem_func_exists (func_name))
            {
              sym_data_type_t expected_p
                  = sem_get_func_param_type (func_name, arg_cnt);
              if (expected_p == TYPE_DOUBLE && arg_t == TYPE_INT)
                {
                  gen_int2floats ();
                }
            }

          if (arg_cnt >= arg_cap)
            {
              int new_cap = arg_cap == 0 ? 8 : arg_cap * 2;
              sym_data_type_t *new_arr
                  = realloc (arg_types, sizeof (sym_data_type_t) * new_cap);
              if (new_arr == NULL)
                {
                  free (arg_types);
                  return ERR_INTERNAL;
                }
              arg_types = new_arr;
              arg_cap = new_cap;
            }
          arg_types[arg_cnt++] = arg_t;

          if (ts_cur ()->type == TOKEN_COMMA)
            {
              int comma_line = ts_cur ()->line;
              ts_adv ();
              if (ts_cur ()->type == TOKEN_RPAREN)
                {
                  if (comma_line >= ts_cur ()->line)
                    {
                      free (arg_types);
                      return ERR_SYNTAX;
                    }
                  break;
                }
            }
          else if (ts_cur ()->type == TOKEN_RPAREN)
            {
              break;
            }
          else
            {
              free (arg_types);
              return ERR_SYNTAX;
            }
        }
    }

  // Consume ')'
  ts_adv ();

  if (mode == MODE_SYNTAX)
    {
      free (arg_types);
      *out_ret = TYPE_UNIT;
      return ERR_OK;
    }

  int rc = sem_check_call_args (func_name, arg_types, arg_cnt);
  free (arg_types);
  if (rc != ERR_OK)
    {
      return rc;
    }

  if (mode == MODE_INFER && !sem_func_is_builtin (func_name))
    {
      InferState st = sem_get_func_infer_state (func_name);
      if (st == INF_VISITING)
        {
          return ERR_SEM_TYPE; // Recursion without explicit return type
        }
      if (st == INF_UNVISITED)
        {
          FuncDecl *target = find_func_decl (func_name);
          if (target == NULL)
            {
              return ERR_INTERNAL;
            }
          rc = infer_function (target);
          if (rc != ERR_OK)
            {
              return rc;
            }
        }
    }

  *out_ret = sem_get_func_ret_type (func_name);

  if (mode == MODE_CODEGEN)
    {
      codegen_call (func_name, arg_cnt, sem_func_is_builtin (func_name));
    }

  return ERR_OK;
}

/**
 * @brief Parses right-hand side of a declaration, assignment or return.
 *
 * @param mode Current pass mode.
 * @param out_type Set to type of the called function or expression.
 * @return ERR_OK on success or compiler error code.
 */
static int
parse_rhs (PassMode mode, sym_data_type_t *out_type)
{
  if (ts_cur ()->type == TOKEN_IDENTIFIER && ts_peek (1)->type == TOKEN_LPAREN)
    {
      const char *fname = ts_cur ()->value.str_val;
      ts_adv ();
      return parse_and_check_call (mode, fname, out_type);
    }
  ExprResult info;
  int rc = parse_expr (mode, &info);
  if (rc != ERR_OK)
    {
      return rc;
    }
  *out_type = info.type;
  return ERR_OK;
}

/**
 * @brief Checks if another statement follows after semicolons on the same
 * line.
 *
 * @return True if at least one more statement follows on this line.
 */
static bool
line_has_more_stmts_in_block (void)
{
  // Look ahead across semicolons to check if another statement follows in this
  // block
  if (ts_cur ()->type != TOKEN_SEMICOLON)
    {
      return false;
    }
  size_t off = 1;
  while (ts_peek (off)->type == TOKEN_SEMICOLON)
    {
      off++;
    }
  TokenType after = ts_peek (off)->type;
  return after != TOKEN_NEWLINE && after != TOKEN_DEDENT && after != TOKEN_EOF;
}

/*
 * AI prompt: How do I delete unused expression results from the stack and
 * keep only the last one to return from the function?
 */

/**
 * @brief Parses an indented block delimited by INDENT and DEDENT.
 *
 * @param mode Current pass mode.
 * @param cur_fn Enclosing function metadata.
 * @param is_func_body True for a top-level function body (scope managed by
 * caller).
 * @param out Populated block summary (return guarantee and last expression
 * type).
 * @return ERR_OK on success or compiler error code.
 */
static int
parse_block (PassMode mode, FuncDecl *cur_fn, bool is_func_body,
             BlockInfo *out)
{
  out->definitely_returns = false;
  out->implicit_type = TYPE_UNIT;

  if (ts_cur ()->type != TOKEN_INDENT)
    {
      return ERR_SYNTAX;
    }
  ts_adv ();

  while (ts_cur ()->type == TOKEN_NEWLINE)
    {
      ts_adv ();
    }

  // Empty block is illegal
  if (ts_cur ()->type == TOKEN_DEDENT || ts_cur ()->type == TOKEN_EOF)
    {
      return ERR_SYNTAX;
    }

  if (mode != MODE_SYNTAX && !is_func_body)
    {
      if (sem_enter_scope () != ERR_OK)
        {
          return ERR_INTERNAL;
        }
    }

  bool func_keeps_tail = false;
  if (is_func_body && mode == MODE_CODEGEN)
    {
      func_keeps_tail = (!cur_fn->is_main
                         && sem_get_func_ret_type (cur_fn->name) != TYPE_UNIT);
    }

  while (ts_cur ()->type != TOKEN_DEDENT && ts_cur ()->type != TOKEN_EOF)
    {
      if (ts_cur ()->type == TOKEN_SEMICOLON)
        {
          if (mode != MODE_SYNTAX && !is_func_body)
            {
              sem_exit_scope ();
            }
          return ERR_SYNTAX; // Leading ';'
        }

      // Parse logical line: stmt (';' stmt)* [';'] (NEWLINE | DEDENT | EOF)
      for (;;)
        {
          bool is_block_stmt = (ts_cur ()->type == TOKEN_KW_IF
                                || ts_cur ()->type == TOKEN_KW_WHILE);

          bool is_last_in_line = !line_has_more_stmts_in_block ();
          bool is_last_in_block = false;
          if (is_last_in_line)
            {
              // Tail expression discard decision happens cleanly after
              // inspecting following tokens
            }
          (void)is_last_in_block;

          bool stmt_ret = false;
          sym_data_type_t stmt_val = TYPE_UNIT;

          bool might_keep = func_keeps_tail && !out->definitely_returns
                            && (ts_cur ()->type == TOKEN_IDENTIFIER
                                && ts_peek (1)->type != TOKEN_ASSIGN);
          bool might_keep_lit = func_keeps_tail && !out->definitely_returns
                                && (ts_cur ()->type == TOKEN_LIT_INT
                                    || ts_cur ()->type == TOKEN_LIT_DOUBLE
                                    || ts_cur ()->type == TOKEN_LIT_STRING
                                    || ts_cur ()->type == TOKEN_LPAREN);

          int rc = parse_stmt (mode, cur_fn, (might_keep || might_keep_lit),
                               &stmt_ret, &stmt_val);
          if (rc != ERR_OK)
            {
              if (mode != MODE_SYNTAX && !is_func_body)
                {
                  sem_exit_scope ();
                }
              return rc;
            }

          if (!out->definitely_returns)
            {
              if (stmt_ret)
                {
                  out->definitely_returns = true;
                  out->implicit_type = TYPE_UNIT;
                }
              else
                {
                  out->implicit_type = stmt_val;
                }
            }

          // Check if more statements follow in this block
          bool more_in_line = false;
          if (!is_block_stmt && ts_cur ()->type == TOKEN_SEMICOLON)
            {
              ts_adv ();
              if (ts_cur ()->type == TOKEN_SEMICOLON)
                {
                  if (mode != MODE_SYNTAX && !is_func_body)
                    {
                      sem_exit_scope ();
                    }
                  return ERR_SYNTAX; // Consecutive ';;'
                }
              if (ts_cur ()->type != TOKEN_NEWLINE
                  && ts_cur ()->type != TOKEN_DEDENT
                  && ts_cur ()->type != TOKEN_EOF)
                {
                  more_in_line = true;
                }
            }

          bool more_in_block = more_in_line;
          if (!more_in_line)
            {
              if (!is_block_stmt && !is_stmt_end (ts_cur ()->type))
                {
                  if (mode != MODE_SYNTAX && !is_func_body)
                    {
                      sem_exit_scope ();
                    }
                  return ERR_SYNTAX;
                }
              while (ts_cur ()->type == TOKEN_NEWLINE)
                {
                  ts_adv ();
                }
              if (ts_cur ()->type != TOKEN_DEDENT
                  && ts_cur ()->type != TOKEN_EOF)
                {
                  more_in_block = true;
                }
            }

          // Discard expression value if it was not the final statement of the
          // function body
          if (mode == MODE_CODEGEN && (might_keep || might_keep_lit)
              && !stmt_ret)
            {
              if (more_in_block || out->definitely_returns)
                {
                  codegen_discard ();
                }
            }

          if (!more_in_line)
            {
              break;
            }
        }
    }

  if (ts_cur ()->type != TOKEN_DEDENT)
    {
      if (mode != MODE_SYNTAX && !is_func_body)
        {
          sem_exit_scope ();
        }
      return ERR_SYNTAX;
    }
  ts_adv (); // Consume DEDENT

  if (mode != MODE_SYNTAX && !is_func_body)
    {
      sem_exit_scope ();
    }
  return ERR_OK;
}

/*
 * AI prompt: In a one-line function like def foo() = 5 how do I only allow
 * expressions and remove the result if it returns Unit?
 */

/**
 * @brief Parses a single-line function body after '='.
 *
 * @param mode Current pass mode.
 * @param cur_fn Enclosing function metadata.
 * @param out Populated block summary with the body's type.
 * @return ERR_OK on success or compiler error code.
 */
static int
parse_single_line_body (PassMode mode, FuncDecl *cur_fn, BlockInfo *out)
{
  out->definitely_returns = false;
  out->implicit_type = TYPE_UNIT;

  const Token *tok = ts_cur ();
  // Single-line function body CANNOT contain val, var, return, if, while, or
  // assignment
  if (tok->type == TOKEN_KW_VAL || tok->type == TOKEN_KW_VAR
      || tok->type == TOKEN_KW_RETURN || tok->type == TOKEN_KW_IF
      || tok->type == TOKEN_KW_WHILE
      || (tok->type == TOKEN_IDENTIFIER && ts_peek (1)->type == TOKEN_ASSIGN))
    {
      return ERR_SYNTAX;
    }

  sym_data_type_t rhs_type = TYPE_UNIT;
  int rc = parse_rhs (mode, &rhs_type);
  if (rc != ERR_OK)
    {
      return rc;
    }

  if (ts_cur ()->type != TOKEN_NEWLINE && ts_cur ()->type != TOKEN_EOF)
    {
      return ERR_SYNTAX;
    }

  if (mode != MODE_SYNTAX && rhs_type == TYPE_BOOL)
    {
      return ERR_SEM_TYPE;
    }

  if (mode == MODE_CODEGEN)
    {
      bool is_unit_fn
          = cur_fn->is_main
            || (cur_fn->has_explicit_ret
                && sem_token_to_sym_type (cur_fn->ret_tok) == TYPE_UNIT)
            || (!cur_fn->has_explicit_ret
                && sem_get_func_ret_type (cur_fn->name) == TYPE_UNIT);
      if (is_unit_fn)
        {
          codegen_discard ();
        }
    }

  out->implicit_type = rhs_type;
  return ERR_OK;
}

/**
 * @brief Parses the mandatory program prolog "import ifj26.*".
 *
 * @return ERR_OK on success, or ERR_SYNTAX (2) if missing or malformed.
 */
static int
parse_prolog_p1 (void)
{
  while (ts_cur ()->type == TOKEN_NEWLINE)
    {
      ts_adv ();
    }

  if (ts_cur ()->type != TOKEN_KW_IMPORT)
    {
      return ERR_SYNTAX;
    }
  ts_adv ();

  if (ts_cur ()->type != TOKEN_IDENTIFIER
      || strcmp (ts_cur ()->value.str_val, "ifj26") != 0)
    {
      return ERR_SYNTAX;
    }
  ts_adv ();

  if (ts_cur ()->type != TOKEN_DOT)
    {
      return ERR_SYNTAX;
    }
  ts_adv ();

  if (ts_cur ()->type != TOKEN_MUL)
    {
      return ERR_SYNTAX;
    }
  ts_adv ();

  if (ts_cur ()->type != TOKEN_NEWLINE && ts_cur ()->type != TOKEN_EOF)
    {
      return ERR_SYNTAX; // Reject ';' or trailing tokens after prolog
    }

  return ERR_OK;
}

/*
 * AI prompt: How do I save the start and end index of each function body in my
 * token array during pass 1 so I can jump back to it later?
 */

/**
 * @brief Parses a function header and syntax-checks its body during Pass 1.
 *
 * @param is_main True if preceded by @main annotation.
 * @return ERR_OK on success or compiler error code.
 */
static int
parse_func_p1 (bool is_main)
{
  FuncDecl decl;
  memset (&decl, 0, sizeof (decl));
  decl.is_main = is_main;

  if (ts_cur ()->type != TOKEN_IDENTIFIER)
    {
      return ERR_SYNTAX;
    }
  decl.name = strdup (ts_cur ()->value.str_val);
  if (decl.name == NULL)
    {
      return ERR_INTERNAL;
    }
  ts_adv ();

  if (ts_cur ()->type != TOKEN_LPAREN)
    {
      free_func_decl_temp (&decl);
      return ERR_SYNTAX;
    }
  ts_adv ();

  // Parameters
  if (ts_cur ()->type != TOKEN_RPAREN)
    {
      for (;;)
        {
          if (ts_cur ()->type != TOKEN_IDENTIFIER)
            {
              free_func_decl_temp (&decl);
              return ERR_SYNTAX;
            }
          const char *pname = ts_cur ()->value.str_val;
          ts_adv ();

          if (ts_cur ()->type != TOKEN_COLON)
            {
              free_func_decl_temp (&decl);
              return ERR_SYNTAX;
            }
          ts_adv ();

          if (!is_type_tok (ts_cur ()->type))
            {
              free_func_decl_temp (&decl);
              return ERR_SYNTAX;
            }
          TokenType ptype = ts_cur ()->type;
          ts_adv ();

          if (func_add_param (&decl, pname, ptype) != ERR_OK)
            {
              free_func_decl_temp (&decl);
              return ERR_INTERNAL;
            }

          if (ts_cur ()->type == TOKEN_COMMA)
            {
              int comma_line = ts_cur ()->line;
              ts_adv ();
              if (ts_cur ()->type == TOKEN_RPAREN)
                {
                  if (comma_line >= ts_cur ()->line)
                    {
                      free_func_decl_temp (&decl);
                      return ERR_SYNTAX;
                    }
                  break;
                }
            }
          else if (ts_cur ()->type == TOKEN_RPAREN)
            {
              break;
            }
          else
            {
              free_func_decl_temp (&decl);
              return ERR_SYNTAX;
            }
        }
    }
  ts_adv (); // Consume ')'

  // Optional ': Type'
  if (ts_cur ()->type == TOKEN_COLON)
    {
      ts_adv ();
      if (!is_type_tok (ts_cur ()->type))
        {
          free_func_decl_temp (&decl);
          return ERR_SYNTAX;
        }
      decl.has_explicit_ret = true;
      decl.ret_tok = ts_cur ()->type;
      ts_adv ();
    }

  if (ts_cur ()->type != TOKEN_ASSIGN)
    {
      free_func_decl_temp (&decl);
      return ERR_SYNTAX;
    }
  ts_adv ();

  if (ts_cur ()->type == TOKEN_NEWLINE)
    {
      while (ts_cur ()->type == TOKEN_NEWLINE)
        {
          ts_adv ();
        }
      if (ts_cur ()->type != TOKEN_INDENT)
        {
          free_func_decl_temp (&decl);
          return ERR_SYNTAX; // Must indent after newline
        }
      decl.is_single_line = false;
      decl.body_start = ts.pos;

      BlockInfo dummy;
      int rc = parse_block (MODE_SYNTAX, &decl, true, &dummy);
      if (rc != ERR_OK)
        {
          free_func_decl_temp (&decl);
          return rc;
        }
      decl.body_end = ts.pos;
    }
  else
    {
      decl.is_single_line = true;
      decl.body_start = ts.pos;

      BlockInfo dummy;
      int rc = parse_single_line_body (MODE_SYNTAX, &decl, &dummy);
      if (rc != ERR_OK)
        {
          free_func_decl_temp (&decl);
          return rc;
        }
      decl.body_end = ts.pos;
    }

  if (add_func_decl (&decl) != ERR_OK)
    {
      free_func_decl_temp (&decl);
      return ERR_INTERNAL;
    }
  return ERR_OK;
}

/**
 * @brief Runs Pass 1: parses prolog and all function declarations
 * syntactically.
 *
 * @return ERR_OK on success, or syntax/internal error code.
 */
static int
run_pass1_syntax (void)
{
  int rc = parse_prolog_p1 ();
  if (rc != ERR_OK)
    {
      return rc;
    }

  while (ts_cur ()->type != TOKEN_EOF)
    {
      if (ts_cur ()->type == TOKEN_NEWLINE)
        {
          ts_adv ();
          continue;
        }

      if (ts_cur ()->type == TOKEN_MAIN_ANNOTATION)
        {
          ts_adv ();
          while (ts_cur ()->type == TOKEN_NEWLINE)
            {
              ts_adv ();
            }
          if (ts_cur ()->type != TOKEN_KW_DEF)
            {
              return ERR_SYNTAX;
            }
          ts_adv ();
          rc = parse_func_p1 (true);
          if (rc != ERR_OK)
            {
              return rc;
            }
        }
      else if (ts_cur ()->type == TOKEN_KW_DEF)
        {
          ts_adv ();
          rc = parse_func_p1 (false);
          if (rc != ERR_OK)
            {
              return rc;
            }
        }
      else
        {
          return ERR_SYNTAX;
        }
    }

  return ERR_OK;
}

/*
 * AI prompt: My functions can call other functions defined lower in the file.
 * Should I register all function headers into the symtable first before checking
 * their bodies?
 */

/**
 * @brief Registers all collected function signatures into the symbol table.
 *
 * @return ERR_OK on success, or semantic error (3, 4, 5, 6, 99).
 */
static int
register_all_headers (void)
{
  int main_count = 0;

  for (int i = 0; i < funcs.count; i++)
    {
      FuncDecl *f = &funcs.items[i];

      if (f->is_main)
        {
          if (main_count > 0)
            {
              return ERR_SEM_REDEF; // Duplicate @main
            }
          main_count++;
          int rc = sem_check_main (
              f->param_cnt, f->has_explicit_ret ? f->ret_tok : TOKEN_NONE);
          if (rc != ERR_OK)
            {
              return rc;
            }
        }

      sem_clear_params ();
      for (int p = 0; p < f->param_cnt; p++)
        {
          int rc = sem_add_param (f->params[p].name, f->params[p].type);
          if (rc != ERR_OK)
            {
              return rc;
            }
        }

      int rc = sem_define_func_full (f->name, f->is_main, f->has_explicit_ret,
                                     f->has_explicit_ret ? f->ret_tok
                                                         : TOKEN_NONE);
      sem_clear_params ();
      if (rc != ERR_OK)
        {
          return rc;
        }
    }

  if (main_count == 0)
    {
      return ERR_SEM_UNDEF; // Missing @main
    }

  return ERR_OK;
}

/**
 * @brief Enters a function scope and binds its formal parameters as local
 * vals.
 *
 * @param f Function declaration whose parameters are pushed.
 * @return ERR_OK on success or error code on failure.
 */
static int
prepare_func_scope (FuncDecl *f)
{
  if (sem_enter_scope () != ERR_OK)
    {
      return ERR_INTERNAL;
    }
  sem_clear_params ();
  for (int p = 0; p < f->param_cnt; p++)
    {
      int rc = sem_add_param (f->params[p].name, f->params[p].type);
      if (rc != ERR_OK)
        {
          sem_clear_params ();
          return rc;
        }
    }
  int rc = sem_push_params_to_scope ();
  if (rc != ERR_OK)
    {
      sem_exit_scope ();
      return rc;
    }
  return ERR_OK;
}

/*
 * AI prompt: If I jump to another function's body in the token array to find its
 * return type, what do I need to save and restore so I don't break the current
 * parsing position?
 */

/**
 * @brief Infers the return type of a function without explicit annotation
 * (Pass 2).
 *
 * @param f Function declaration to analyze.
 * @return ERR_OK on success or semantic error code.
 */
static int
infer_function (FuncDecl *f)
{
  size_t saved_pos = ts.pos;
  sem_set_func_infer_state (f->name, INF_VISITING, TYPE_UNIT);

  int rc = prepare_func_scope (f);
  if (rc != ERR_OK)
    {
      ts.pos = saved_pos;
      return rc;
    }

  ts.pos = f->body_start;
  BlockInfo info;
  if (f->is_single_line)
    {
      rc = parse_single_line_body (MODE_INFER, f, &info);
    }
  else
    {
      rc = parse_block (MODE_INFER, f, true, &info);
    }

  sem_exit_scope ();
  ts.pos = saved_pos;

  if (rc != ERR_OK)
    {
      return rc;
    }

  if (f->is_main && info.implicit_type != TYPE_UNIT)
    {
      return ERR_SEM_TYPE;
    }

  sem_set_func_infer_state (f->name, INF_RESOLVED, info.implicit_type);
  return ERR_OK;
}

/**
 * @brief Runs Pass 2: infers return types for all unannotated functions.
 *
 * @return ERR_OK on success or semantic error code.
 */
static int
run_pass2_inference (void)
{
  for (int i = 0; i < funcs.count; i++)
    {
      FuncDecl *f = &funcs.items[i];
      if (!f->has_explicit_ret
          && sem_get_func_infer_state (f->name) == INF_UNVISITED)
        {
          int rc = infer_function (f);
          if (rc != ERR_OK)
            {
              return rc;
            }
        }
    }
  return ERR_OK;
}

/**
 * @brief Runs Pass 3: performs final semantic checks and emits IFJcode26
 * output.
 *
 * @return ERR_OK on success or compiler error code.
 */
static int
run_pass3_codegen (void)
{
  codegen_program_start ();
  codegen_builtins ();

  for (int i = 0; i < funcs.count; i++)
    {
      FuncDecl *f = &funcs.items[i];

      codegen_func_start (f->name, f->is_main);

      int rc = prepare_func_scope (f);
      if (rc != ERR_OK)
        {
          return rc;
        }

      // Emit parameter moves from LF@%arg<i> to LF@<mangled_param_name>
      for (int p = 0; p < f->param_cnt; p++)
        {
          char *cg_name = NULL;
          rc = get_cg_var_alloc (f->params[p].name, &cg_name);
          if (rc != ERR_OK)
            {
              sem_exit_scope ();
              return rc;
            }
          codegen_func_param (cg_name, p);
          free (cg_name);
        }

      ts.pos = f->body_start;
      BlockInfo info;
      if (f->is_single_line)
        {
          rc = parse_single_line_body (MODE_CODEGEN, f, &info);
        }
      else
        {
          rc = parse_block (MODE_CODEGEN, f, true, &info);
        }

      sem_exit_scope ();
      if (rc != ERR_OK)
        {
          return rc;
        }

      if (!f->is_main)
        {
          if (f->has_explicit_ret)
            {
              sym_data_type_t expected_ret
                  = sem_token_to_sym_type (f->ret_tok);
              if (expected_ret != TYPE_UNIT && !info.definitely_returns)
                {
                  rc = sem_check_type_compatibility (expected_ret,
                                                     info.implicit_type);
                  if (rc != ERR_OK)
                    {
                      return rc;
                    }
                  if (expected_ret == TYPE_DOUBLE
                      && info.implicit_type == TYPE_INT)
                    {
                      gen_int2floats ();
                    }
                  codegen_return_value ();
                }
            }
          else
            {
              sym_data_type_t inferred_ret = sem_get_func_ret_type (f->name);
              if (inferred_ret != TYPE_UNIT)
                {
                  codegen_return_value ();
                }
            }
        }

      codegen_func_end (f->is_main);
    }

  codegen_program_finish ();
  return ERR_OK;
}

/*
 * AI prompt: In what order should I run syntax check, function header
 * registration, type inference, and codegen in parse() so forward calls and
 * error codes work right?
 */

/**
 * @brief Entry point of the compiler frontend: tokenize, Pass 1-3 and cleanup.
 *
 * @return ERR_OK (0) on success or official compiler exit code.
 */
int
parse (void)
{
  int rc = ts_tokenize_all ();
  if (rc != ERR_OK)
    {
      ts_free ();
      return rc;
    }

  rc = run_pass1_syntax ();
  if (rc != ERR_OK)
    {
      funcs_free ();
      ts_free ();
      return rc;
    }

  if (sem_init () != ERR_OK)
    {
      funcs_free ();
      ts_free ();
      return ERR_INTERNAL;
    }

  rc = register_all_headers ();
  if (rc != ERR_OK)
    {
      sem_cleanup ();
      funcs_free ();
      ts_free ();
      return rc;
    }

  rc = run_pass2_inference ();
  if (rc != ERR_OK)
    {
      sem_cleanup ();
      funcs_free ();
      ts_free ();
      return rc;
    }

  rc = run_pass3_codegen ();
  if (rc != ERR_OK)
    {
      codegen_abort ();
      sem_cleanup ();
      funcs_free ();
      ts_free ();
      return rc;
    }

  sem_cleanup ();
  funcs_free ();
  ts_free ();
  return ERR_OK;
}
