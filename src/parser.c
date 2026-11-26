/* Project IFJ26, Author: Matus Heldi (xheldim00) */

#include <stdio.h>
#include  <stdlib.h>
#include <string.h>
#include "parser.h"
#include "scanner.h"
#include "semantics.h"
#include "express.h"
#include "codegen.h"

typedef struct {
  Token *items;
  size_t count;
  size_t cap;
  size_t pos;
} TokenStream;

typedef enum {
  MODE_SYNTAX = 0,
  MODE_INFER,
  MODE_CODEGEN
} PassMode;

static TokenStream ts = { NULL, 0, 0, 0 };
static Token current_token;

static int ts_append(Token tok) {
  if (ts.count >= ts.cap) {
    size_t new_cap = ts.cap == 0 ? 128 : ts.cap * 2;
    Token *new_items = realloc(ts.items, sizeof(Token) * new_cap);
    if (new_items == NULL) {
      return ERR_INTERNAL;
    }
    ts.items = new_items;
    ts.cap = new_cap;
  }
  ts.items[ts.count++] = tok;
  return ERR_OK;
}

static void ts_free(void) {
  for (size_t i = 0; i < ts.count; i++) {
    token_free(&ts.items[i]);
  }
  free(ts.items);
  ts.items = NULL;
  ts.count = 0;
  ts.cap = 0;
  ts.pos = 0;
  current_token.type = TOKEN_NONE;
  current_token.value.str_val = NULL;
}

static const Token *ts_cur(void) {
  if (ts.pos < ts.count) {
    return &ts.items[ts.pos];
  }
  return &ts.items[ts.count - 1];
}

static const Token *ts_peek(size_t offset) {
  if (ts.pos + offset < ts.count) {
    return &ts.items[ts.pos + offset];
  }
  return &ts.items[ts.count - 1];
}

static void ts_adv(void) {
  if (ts.pos + 1 < ts.count) {
    ts.pos++;
  }
  current_token = *ts_cur();
}

static int ts_tokenize_all(void) {
  scanner_init();
  for (;;) {
    Token tok;
    tok.type = TOKEN_NONE;
    tok.value.str_val = NULL;
    int rc = get_next_token(&tok);
    if (rc != 0) {
      token_free(&tok);
      return rc;
    }
    int app_rc = ts_append(tok);
    if (app_rc != ERR_OK) {
      token_free(&tok);
      return app_rc;
    }
    if (tok.type == TOKEN_EOF) {
      break;
    }
  }
  ts.pos = 0;
  current_token = *ts_cur();
  return ERR_OK;
}

/*
 * Advances TokenStream cursor and updates current_token
 */
static int next_token(void) {
  ts_adv();
  return 0;
}

static int get_cg_var_alloc(const char *name, char **out_cg_name) {
  size_t need = strlen(name) + 32;
  char *buf = malloc(need);
  if (buf == NULL) {
    return ERR_INTERNAL;
  }
  int rc = sem_get_var_cg_name(name, buf, need);
  if (rc != ERR_OK) {
    free(buf);
    return rc;
  }
  *out_cg_name = buf;
  return ERR_OK;
}

/*
 * Wrapper over express.h parse_expression_tokens()
 */
static int parse_expr(PassMode mode, ExprResult *out) {
  sym_table_t *st = (mode == MODE_SYNTAX) ? NULL : sem_get_symtable();
  bool emit = (mode == MODE_CODEGEN);
  int rc = parse_expression_tokens(ts.items, ts.count, &ts.pos, st, emit, out);
  current_token = *ts_cur();
  return rc;
}

static int parse_statement(void);
static int parse_and_check_call(PassMode mode, const char *func_name, sym_data_type_t *out_ret);

/*
 *Checks if the given token represents a valid IFJ26 data type
 */
static int is_type(TokenType type) {
  return (type == TOKEN_TYPE_INT || type == TOKEN_TYPE_DOUBLE || type == TOKEN_TYPE_STRING || type == TOKEN_TYPE_UNIT);
}

/*
 *Checks if the given token represents a literal value
 */
static int is_literal(TokenType type) {
  return (type == TOKEN_LIT_INT || type == TOKEN_LIT_DOUBLE || type == TOKEN_LIT_STRING);
}

/*
 *Checks if the given token represents an arithmetic operator
 */
static int is_arithmetic(TokenType type) {
  return (type == TOKEN_PLUS || type == TOKEN_MINUS || type == TOKEN_MUL || type == TOKEN_DIV);
}

/*
 *Fetches the next token and verifies its type
 *Returns 0 (success), 1 (lexical error), 2 (syntax error)
 */
int check_next_token(TokenType expected_type) {
  if (next_token() != 0) {
      return 1;
    }

  if (current_token.type != expected_type) {
      return 2;
    }
  return 0;
}

/*
 *Parses the mandatory program prolog "import ifj26.*\n"
 */
int parse_prolog(void) {
  int result;

  if (current_token.type != TOKEN_KW_IMPORT)
      return 2;

  result = check_next_token(TOKEN_IDENTIFIER);
  if (result != 0)
    return result;

  if (strcmp(current_token.value.str_val, "ifj26") != 0)
      return 2;

  result = check_next_token(TOKEN_DOT);
  if (result != 0)
    return result;

  result = check_next_token(TOKEN_MUL);
  if (result != 0)
    return result;

  result = check_next_token(TOKEN_NEWLINE);
  if (result != 0)
    return result;

  //Fetch the next token to prepare for further parsing stages
  if (next_token () != 0)
    return 1;

  return 0;
}

/*
 * Parses formal parameters: ( [id : Type (, id : Type)* [,] ] )
 */
static int parse_params(int *param_count) {
  int result;
  *param_count = 0;
  sem_clear_params();

  // Empty parameter list: ()
  if (current_token.type == TOKEN_RPAREN) {
    return 0;
  }

  while (1) {
    // Check parameter identifier
    if (current_token.type != TOKEN_IDENTIFIER)
      return 2;

    char param_name[128];
    strncpy(param_name, current_token.value.str_val, sizeof(param_name) - 1);
    param_name[sizeof(param_name) - 1] = '\0';

    // Check ":"
    result = check_next_token(TOKEN_COLON);
    if (result != 0)
      return result;

    // Check parameter type
    if (next_token() != 0)
      return 1;

    if (!is_type(current_token.type))
      return 2;

    TokenType param_type = current_token.type;
    result = sem_add_param(param_name, param_type);
    if (result != 0)
      return result;

    (*param_count)++;

    // Fetch next token after type
    if (next_token() != 0)
      return 1;

    if (current_token.type == TOKEN_COMMA) {
      int comma_line = current_token.line;
      if (next_token() != 0)
        return 1;

      // Trailing comma valid only across line break
      if (current_token.type == TOKEN_RPAREN) {
        if (comma_line >= current_token.line) {
          return 2;
        }
        return 0;
      }
    } else if (current_token.type == TOKEN_RPAREN) {
      return 0;
    } else {
      return 2;
    }
  }
}

/*
 * Parses conditional expression and verifies TYPE_BOOL result
 */
static int parse_condition(void) {
  ExprResult cond;
  int rc = parse_expr(MODE_CODEGEN, &cond);
  if (rc != ERR_OK) {
    return rc;
  }
  if (cond.type != TYPE_BOOL) {
    return ERR_SEM_TYPE;
  }
  return ERR_OK;
}

/*
 * Parses an indented block delimited by INDENT and DEDENT
 */
static int parse_block(void) {
  int result;

  if (current_token.type != TOKEN_INDENT) {
    return 2;
  }

  if (sem_enter_scope() != 0)
    return ERR_INTERNAL;

  if (sem_push_params_to_scope() != 0)
    return ERR_INTERNAL;

  if (next_token() != 0)
    return 1;

  // Skip empty lines at the start of the block
  while (current_token.type == TOKEN_NEWLINE) {
    if (next_token() != 0)
      return 1;
  }

  // Empty blocks are syntax errors in IFJ26
  if (current_token.type == TOKEN_DEDENT || current_token.type == TOKEN_EOF) {
    sem_exit_scope();
    return 2;
  }

  // Parse statements until DEDENT or EOF
  while (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF) {
    result = parse_statement();
    if (result != 0) {
      sem_exit_scope();
      return result;
    }

    // Skip empty lines between statements
    while (current_token.type == TOKEN_NEWLINE) {
      if (next_token() != 0) {
        sem_exit_scope();
        return 1;
      }
    }
  }

  // Must close with DEDENT
  if (current_token.type != TOKEN_DEDENT) {
    sem_exit_scope();
    return 2;
  }

  // Consume DEDENT and fetch next token
  if (next_token() != 0) {
    sem_exit_scope();
    return 1;
  }

  sem_exit_scope();
  return 0;
}

/*
 * Parses a single-line function body (forbids val, var, return, if, while, assignment)
 */
static int parse_single_line_body(void) {
  if (current_token.type == TOKEN_KW_VAL || current_token.type == TOKEN_KW_VAR ||
      current_token.type == TOKEN_KW_RETURN || current_token.type == TOKEN_KW_IF ||
      current_token.type == TOKEN_KW_WHILE ||
      (current_token.type == TOKEN_IDENTIFIER && ts_peek(1)->type == TOKEN_ASSIGN)) {
    return 2;
  }

  if (sem_enter_scope() != 0)
    return ERR_INTERNAL;
  if (sem_push_params_to_scope() != 0)
    return ERR_INTERNAL;

  int result = parse_statement();
  sem_exit_scope();
  return result;
}

/*
 * Parses while loop: while condition do \n INDENT body
 */
static int parse_while(void) {
  int result;

  if (next_token() != 0)
    return 1;

  result = parse_condition();
  if (result != 0)
    return result;

  if (current_token.type != TOKEN_KW_DO)
    return 2;

  if (next_token() != 0)
    return 1;

  // Mandatory newline before indented body
  if (current_token.type != TOKEN_NEWLINE)
    return 2;

  while (current_token.type == TOKEN_NEWLINE) {
    if (next_token() != 0)
      return 1;
  }

  return parse_block();
}

/*
 * Parses if-then-else statement: if condition then \n INDENT body1 else \n INDENT body2
 */
static int parse_if(void) {
  int result;

  if (next_token() != 0)
    return 1;

  result = parse_condition();
  if (result != 0)
    return result;

  if (current_token.type != TOKEN_KW_THEN)
    return 2;

  if (next_token() != 0)
    return 1;

  // Mandatory newline before indented then-block
  if (current_token.type != TOKEN_NEWLINE)
    return 2;

  while (current_token.type == TOKEN_NEWLINE) {
    if (next_token() != 0)
      return 1;
  }

  result = parse_block();
  if (result != 0)
    return result;

  if (current_token.type != TOKEN_KW_ELSE)
    return 2;

  if (next_token() != 0)
    return 1;

  // Mandatory newline before indented else-block
  if (current_token.type != TOKEN_NEWLINE)
    return 2;

  while (current_token.type == TOKEN_NEWLINE) {
    if (next_token() != 0)
      return 1;
  }

  return parse_block();
}

/*
 *Parses variable definition: (val | var) id [: Type] = (function_call | expression)
 */
static int parse_var_def(void) {
  int result;
  bool is_val = (current_token.type == TOKEN_KW_VAL);
  char *var_name = NULL;
  TokenType var_type = TOKEN_NONE;
  //Check variable identifier
  result = check_next_token(TOKEN_IDENTIFIER);
  if (result != 0)
    return result;
  var_name = strdup(current_token.value.str_val);
  if (var_name == NULL)
    return ERR_INTERNAL;
  //Fetch next token to check for optional type or "="
  if (next_token() != 0) {
    free(var_name);
    return 1;
  }
  //Optional type [: Type]
  if (current_token.type == TOKEN_COLON) {
    if (next_token() != 0) {
      free(var_name);
      return 1;
    }
    if (!is_type(current_token.type)) {
      free(var_name);
      return 2;
    }
    var_type = current_token.type;
    if (next_token() != 0) {
      free(var_name);
      return 1;
    }
  }
  //Mandatory "="
  if (current_token.type != TOKEN_ASSIGN) {
    free(var_name);
    return 2;
  }
  //Fetch first token of right-hand side
  if (next_token() != 0) {
    free(var_name);
    return 1;
  }
  sym_data_type_t expr_type;
  sym_data_t *func_sym = NULL;
  if (current_token.type == TOKEN_IDENTIFIER) {
    func_sym = symtable_search(sem_get_symtable(), current_token.value.str_val);
    if (func_sym != NULL && func_sym->kind != SYMBOL_FUNC) {
      func_sym = NULL;
    }
  }
  if (func_sym != NULL) {
    //Right-hand side is a function call: func(args)
    char *func_name = strdup(current_token.value.str_val);
    if (func_name == NULL) {
      free(var_name);
      return ERR_INTERNAL;
    }
    if (next_token() != 0) {
      free(var_name);
      free(func_name);
      return 1;
    }
    if (current_token.type != TOKEN_LPAREN) {
      free(var_name);
      free(func_name);
      return 2;
    }
    result = parse_and_check_call(MODE_CODEGEN, func_name, &expr_type);
    free(func_name);
    if (result != 0) {
      free(var_name);
      return result;
    }
  } else {
    //Right-hand side is an arithmetic/relational expression
    ExprResult expr_res;
    result = parse_expr(MODE_CODEGEN, &expr_res);
    if (result != 0) {
      free(var_name);
      return result;
    }
    expr_type = expr_res.type;
  }
  if (current_token.type != TOKEN_NEWLINE && current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF) {
    free(var_name);
    return 2;
  }
  //Type compatibility check (Error 6) or type inference
  sym_data_type_t final_type = expr_type;
  if (var_type != TOKEN_NONE) {
    sym_data_type_t explicit_type = sem_token_to_sym_type(var_type);
    result = sem_check_type_compatibility(explicit_type, expr_type);
    if (result != 0) {
      free(var_name);
      return result; // Error 6: type mismatch
    }
    final_type = explicit_type;
  }
  //Semantic registration of variable and redefinition check (Error 4)
  result = sem_define_var(var_name, is_val, final_type);
  free(var_name);
  if (result != 0)
    return result;
  //Fetch next token for subsequent statements
  if (next_token() != 0)
    return 1;
  return 0;
}

/*
 *Parses return statement: return [expression | function_call]
 */
static int parse_return(void) {
  int result;
  //Fetch token after "return"
  if (next_token() != 0)
    return 1;
  //If there is an expression/value or function call
  if (current_token.type != TOKEN_NEWLINE) {
    sym_data_t *func_sym = NULL;
    if (current_token.type == TOKEN_IDENTIFIER) {
      func_sym = symtable_search(sem_get_symtable(), current_token.value.str_val);
      if (func_sym != NULL && func_sym->kind != SYMBOL_FUNC) {
        func_sym = NULL;
      }
    }
    if (func_sym != NULL) {
      char *func_name = strdup(current_token.value.str_val);
      if (func_name == NULL)
        return ERR_INTERNAL;
      if (next_token() != 0) {
        free(func_name);
        return 1;
      }
      if (current_token.type != TOKEN_LPAREN) {
        free(func_name);
        return 2;
      }
      sym_data_type_t dummy_ret = TYPE_UNIT;
      result = parse_and_check_call(MODE_CODEGEN, func_name, &dummy_ret);
      free(func_name);
      if (result != 0)
        return result;
    } else {
      ExprResult expr_res;
      result = parse_expr(MODE_CODEGEN, &expr_res);
      if (result != 0)
        return result;
    }
    if (current_token.type != TOKEN_NEWLINE && current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF)
      return 2;
  }
  //Fetch next token for following statements
  if (next_token() != 0)
    return 1;
  return 0;
}

/*
 * Parses call arguments starting at '(', checks count & types, emits stack pushes
 */
static int parse_and_check_call(PassMode mode, const char *func_name, sym_data_type_t *out_ret) {
  // Assumes ts_cur() is at TOKEN_LPAREN
  ts_adv();

  sym_data_type_t *arg_types = NULL;
  int arg_cnt = 0;
  int arg_cap = 0;

  if (ts_cur()->type != TOKEN_RPAREN) {
    for (;;) {
      sym_data_type_t arg_t = TYPE_INT;

      if (ts_cur()->type == TOKEN_LIT_INT) {
        arg_t = TYPE_INT;
        if (mode == MODE_CODEGEN) {
          gen_pushs_int((long long)ts_cur()->value.int_val);
        }
        ts_adv();
      } else if (ts_cur()->type == TOKEN_LIT_DOUBLE) {
        arg_t = TYPE_DOUBLE;
        if (mode == MODE_CODEGEN) {
          gen_pushs_float(ts_cur()->value.double_val);
        }
        ts_adv();
      } else if (ts_cur()->type == TOKEN_LIT_STRING) {
        arg_t = TYPE_STRING;
        if (mode == MODE_CODEGEN) {
          gen_pushs_string(ts_cur()->value.str_val);
        }
        ts_adv();
      } else if (ts_cur()->type == TOKEN_LPAREN) {
        ts_adv();
        if (ts_cur()->type != TOKEN_RPAREN) {
          free(arg_types);
          current_token = *ts_cur();
          return ERR_SYNTAX;
        }
        ts_adv();
        arg_t = TYPE_UNIT;
        if (mode == MODE_CODEGEN) {
          codegen_push_unit();
        }
      } else if (ts_cur()->type == TOKEN_IDENTIFIER) {
        const char *var_name = ts_cur()->value.str_val;
        ts_adv();
        if (mode != MODE_SYNTAX) {
          int rc = sem_check_var_use(var_name);
          if (rc != ERR_OK) {
            free(arg_types);
            current_token = *ts_cur();
            return rc;
          }
          sym_data_t *sym = symtable_search(sem_get_symtable(), var_name);
          if (sym == NULL) {
            free(arg_types);
            current_token = *ts_cur();
            return ERR_SEM_UNDEF;
          }
          arg_t = sym->data_type;
          if (mode == MODE_CODEGEN) {
            char *cg_name = NULL;
            rc = get_cg_var_alloc(var_name, &cg_name);
            if (rc != ERR_OK) {
              free(arg_types);
              current_token = *ts_cur();
              return rc;
            }
            gen_pushs_var("LF", cg_name);
            free(cg_name);
          }
        }
      } else {
        free(arg_types);
        current_token = *ts_cur();
        return ERR_SYNTAX;
      }

      if (mode == MODE_CODEGEN && sem_func_exists(func_name)) {
        sym_data_type_t expected_p = sem_get_func_param_type(func_name, arg_cnt);
        if (expected_p == TYPE_DOUBLE && arg_t == TYPE_INT) {
          gen_int2floats();
        }
      }

      if (arg_cnt >= arg_cap) {
        int new_cap = arg_cap == 0 ? 8 : arg_cap * 2;
        sym_data_type_t *new_arr = realloc(arg_types, sizeof(sym_data_type_t) * new_cap);
        if (new_arr == NULL) {
          free(arg_types);
          current_token = *ts_cur();
          return ERR_INTERNAL;
        }
        arg_types = new_arr;
        arg_cap = new_cap;
      }
      arg_types[arg_cnt++] = arg_t;

      if (ts_cur()->type == TOKEN_COMMA) {
        int comma_line = ts_cur()->line;
        ts_adv();
        if (ts_cur()->type == TOKEN_RPAREN) {
          if (comma_line >= ts_cur()->line) {
            free(arg_types);
            current_token = *ts_cur();
            return ERR_SYNTAX;
          }
          break;
        }
      } else if (ts_cur()->type == TOKEN_RPAREN) {
        break;
      } else {
        free(arg_types);
        current_token = *ts_cur();
        return ERR_SYNTAX;
      }
    }
  }

  // Consume ')'
  ts_adv();
  current_token = *ts_cur();

  if (mode == MODE_SYNTAX) {
    free(arg_types);
    *out_ret = TYPE_UNIT;
    return ERR_OK;
  }

  int rc;
  if (sem_func_exists(func_name)) {
    rc = sem_check_call_args(func_name, arg_types, arg_cnt);
  } else {
    rc = sem_check_func_call(func_name, arg_cnt);
  }
  free(arg_types);
  if (rc != ERR_OK) {
    return rc;
  }

  *out_ret = sem_get_func_ret_type(func_name);
  if (mode == MODE_CODEGEN && sem_func_exists(func_name)) {
    codegen_call(func_name, arg_cnt, sem_func_is_builtin(func_name));
  }

  return ERR_OK;
}

/*
 *Parses statement starting with identifier: assignment or function call or standalone identifier
 */
static int parse_id_statement(void) {
  int result;
  char *id_name = strdup(current_token.value.str_val);
  if (id_name == NULL)
    return ERR_INTERNAL;

  //Fetch token after identifier can be "=", "(", EOL (standalone expression)
  if (next_token() != 0) {
    free(id_name);
    return 1;
  }

  if (current_token.type == TOKEN_ASSIGN) {
    //Semantic check: must exist (Error 3) and must be mutable (Error 7)
    result = sem_check_assignment(id_name);
    if (result != 0) {
      free(id_name);
      return result;
    }

    sym_data_t *sym = symtable_search(sem_get_symtable(), id_name);
    sym_data_type_t target_type = sym ? sym->data_type : TYPE_INT;
    free(id_name);

    //Assigment: id = expression (x = 42, x = i + 1, x = readInt())
    if (next_token() != 0)
      return 1;

    ExprResult expr_res;
    result = parse_expr(MODE_CODEGEN, &expr_res);
    if (result != 0)
      return result;

    //Type compatibility check (Error 6)
    result = sem_check_type_compatibility(target_type, expr_res.type);
    if (result != 0)
      return result;

    //Statement must end with EOL
    if (current_token.type != TOKEN_NEWLINE && current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF)
      return 2;

    if (current_token.type == TOKEN_NEWLINE) {
      if (next_token() != 0)
        return 1;
    }

    return 0;
  } else if (current_token.type == TOKEN_LPAREN) {
    sym_data_type_t dummy_ret = TYPE_UNIT;
    result = parse_and_check_call(MODE_CODEGEN, id_name, &dummy_ret);
    free(id_name);
    if (result != 0)
      return result;

    if (current_token.type == TOKEN_NEWLINE) {
      if (next_token() != 0)
        return 1;
    } else if (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF) {
      return 2;
    }

    return 0;
  } else if (current_token.type == TOKEN_NEWLINE) {
    //Check that standalone variable expression is defined (Error 3)
    result = sem_check_var_use(id_name);
    free(id_name);
    if (result != 0)
      return result;

    //Standalone identifier expression (implicit return: result\n)
    if (next_token() != 0)
      return 1;

    return 0;
  } else if (is_arithmetic(current_token.type)) {
    //Check that variable in expression is defined (Error 3)
    result = sem_check_var_use(id_name);
    free(id_name);
    if (result != 0)
      return result;

    while (is_arithmetic(current_token.type)) {
      if (next_token() != 0)
        return 1;

      if (is_literal(current_token.type)) {
        if (next_token() != 0)
          return 1;
      } else if (current_token.type == TOKEN_IDENTIFIER) {
        if (next_token() != 0)
          return 1;

        if (current_token.type == TOKEN_LPAREN) {
          sym_data_type_t dummy_ret = TYPE_UNIT;
          result = parse_and_check_call(MODE_SYNTAX, "", &dummy_ret);
          if (result != 0)
            return result;
        }
      } else {
        return 2;
      }
    }

    if (current_token.type != TOKEN_NEWLINE && current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF)
      return 2;

    if (current_token.type == TOKEN_NEWLINE) {
      if (next_token() != 0)
        return 1;
    }

    return 0;
  }

  free(id_name);
  return 2;
}

/*
 *Parses a single statement in function body
 */
static int parse_statement(void) {
  if (current_token.type == TOKEN_KW_VAL || current_token.type == TOKEN_KW_VAR) {
    return parse_var_def();
  } else if (current_token.type == TOKEN_KW_RETURN) {
    return parse_return();
  } else if (current_token.type == TOKEN_IDENTIFIER) {
    return parse_id_statement();
  } else if (current_token.type == TOKEN_KW_WHILE) {
    return parse_while();
  } else if (current_token.type == TOKEN_KW_IF) {
    return parse_if();
  } else if (is_literal(current_token.type)) {
      //Standalone literal expression (42 or ())
    int result = check_next_token(TOKEN_NEWLINE);
    if (result != 0)
      return result;

    if (next_token() != 0)
      return 1;

    return 0;
    } else if (current_token.type == TOKEN_LPAREN) {
      //Standalone Unit literal written as ()
      int result = check_next_token(TOKEN_RPAREN);
      if (result != 0)
        return result;

      result = check_next_token(TOKEN_NEWLINE);
      if (result != 0)
        return result;

      if (next_token() != 0)
        return 1;

      return 0;
    }
  return 2;
}

/*
 *Parses basic function header def id()
 */
static int parse_function(bool is_main) {
  int result;
  int param_count = 0;
  TokenType return_type = TOKEN_NONE;
  char *func_name = NULL;

  //Check function identifier
  result = check_next_token(TOKEN_IDENTIFIER);
    if (result != 0)
      return result;

  func_name = strdup(current_token.value.str_val);
  if (func_name == NULL)
    return ERR_INTERNAL;

  //Check "("
  result = check_next_token(TOKEN_LPAREN);
  if (result != 0) {
    free(func_name);
    return result;
  }

  //Fetch first token inside parentheses
  if (next_token() != 0) {
    free(func_name);
    return 1;
  }
  //Parse parameters
  result = parse_params(&param_count);
  if (result != 0) {
    free(func_name);
    return result;
  }

  //Fetch next token to check for optional return type or "="
  if (next_token() != 0) {
    free(func_name);
    return 1;
  }

  //Optional return type [: Type]
  if (current_token.type == TOKEN_COLON) {
      if (next_token() != 0) {
        free(func_name);
        return 1;
      }

      if (!is_type(current_token.type)) {
        free(func_name);
        return 2;
      }

      return_type = current_token.type;

      if (next_token() != 0) {
        free(func_name);
        return 1;
      }
  }

  // Semantic validation for @main function
  if (is_main) {
    result = sem_check_main(param_count, return_type);
    if (result != 0) {
      free(func_name);
      return result;
    }
  }

  // Register every function (including @main) in global scope
  result = sem_define_func_full(func_name, is_main, return_type != TOKEN_NONE, return_type);
  free(func_name);
  if (result != 0)
    return result;

  // Mandatory "="
  if (current_token.type != TOKEN_ASSIGN)
    return 2;

  // Fetch first token of function body
  if (next_token() != 0)
    return 1;

  if (current_token.type == TOKEN_NEWLINE) {
    while (current_token.type == TOKEN_NEWLINE) {
      if (next_token() != 0)
        return 1;
    }
    return parse_block();
  }

  return parse_single_line_body();
}

int parse(void) {
  int result;
  int main_count = 0;

  result = ts_tokenize_all();
  if (result != ERR_OK) {
    ts_free();
    codegen_abort();
    return result;
  }

  if (sem_init() != 0) {
    ts_free();
    codegen_abort();
    return ERR_INTERNAL;
  }

  // Initialize IFJcode26 generation and built-in functions
  codegen_program_start();
  codegen_builtins();

  result = parse_prolog();
  if (result != 0) {
    codegen_abort();
    sem_cleanup();
    ts_free();
    return result;
  }

  // Main parser loop
  while (current_token.type != TOKEN_EOF) {
    if (current_token.type == TOKEN_NEWLINE) {
      // Skip empty lines
      if (next_token() != 0) {
        codegen_abort();
        sem_cleanup();
        ts_free();
        return 1;
      }
    } else if (current_token.type == TOKEN_MAIN_ANNOTATION) {
      // Fetch next token (can be "def" directly or on the next line)
      if (next_token() != 0) {
        codegen_abort();
        sem_cleanup();
        ts_free();
        return 1;
      }

      while (current_token.type == TOKEN_NEWLINE) {
        if (next_token() != 0) {
          codegen_abort();
          sem_cleanup();
          ts_free();
          return 1;
        }
      }

      if (current_token.type != TOKEN_KW_DEF) {
        codegen_abort();
        sem_cleanup();
        ts_free();
        return 2;
      }

      // Semantic error 4: multiple @main definitions (checked after valid @main def syntax)
      if (main_count > 0) {
        codegen_abort();
        sem_cleanup();
        ts_free();
        return 4;
      }
      main_count++;

      result = parse_function(true);
      if (result != 0) {
        codegen_abort();
        sem_cleanup();
        ts_free();
        return result;
      }
    } else if (current_token.type == TOKEN_KW_DEF) {
      result = parse_function(false);
      if (result != 0) {
        codegen_abort();
        sem_cleanup();
        ts_free();
        return result;
      }
    } else {
      codegen_abort();
      sem_cleanup();
      ts_free();
      return 2;
    }
  }

  // Semantic error 3: missing mandatory @main function
  if (main_count == 0) {
    codegen_abort();
    sem_cleanup();
    ts_free();
    return 3;
  }

  // Validate that all called functions exist (Error 3) and have matching param count (Error 5)
  result = sem_validate_pending_calls();
  if (result != 0) {
    codegen_abort();
    sem_cleanup();
    ts_free();
    return result;
  }

  // Clean up semantic analyzer and print the complete generated program to stdout
  sem_cleanup();
  ts_free();
  codegen_program_finish();
  return 0;
}
