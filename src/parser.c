/* Project IFJ26, Author: Matus Heldi (xheldim00) */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "parser.h"
#include "scanner.h"
#include "semantics.h"
#include "express.h"
#include "codegen.h"

/* =========================================================================
 * 1. TokenStream & Metadata Structures
 * ========================================================================= */

typedef struct {
  Token *items;
  size_t count;
  size_t cap;
  size_t pos;
} TokenStream;

typedef struct {
  char *name;
  TokenType type;
} ParamDecl;

typedef struct {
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

typedef struct {
  FuncDecl *items;
  int count;
  int cap;
} FuncList;

typedef enum {
  MODE_SYNTAX = 0,
  MODE_INFER,
  MODE_CODEGEN
} PassMode;

typedef struct {
  sym_data_type_t type;
  bool is_literal_unit;
} ExprInfo;

typedef struct {
  bool definitely_returns;
  sym_data_type_t implicit_type;
} BlockInfo;

static TokenStream ts = { NULL, 0, 0, 0 };
static FuncList funcs = { NULL, 0, 0 };

/* =========================================================================
 * 2. TokenStream & Cleanup Helpers
 * ========================================================================= */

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
}

static void funcs_free(void) {
  for (int i = 0; i < funcs.count; i++) {
    free(funcs.items[i].name);
    for (int j = 0; j < funcs.items[i].param_cnt; j++) {
      free(funcs.items[i].params[j].name);
    }
    free(funcs.items[i].params);
  }
  free(funcs.items);
  funcs.items = NULL;
  funcs.count = 0;
  funcs.cap = 0;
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
  return ERR_OK;
}

static FuncDecl *find_func_decl(const char *name) {
  for (int i = 0; i < funcs.count; i++) {
    if (strcmp(funcs.items[i].name, name) == 0) {
      return &funcs.items[i];
    }
  }
  return NULL;
}

static int add_func_decl(FuncDecl *decl) {
  if (funcs.count >= funcs.cap) {
    int new_cap = funcs.cap == 0 ? 16 : funcs.cap * 2;
    FuncDecl *new_items = realloc(funcs.items, sizeof(FuncDecl) * new_cap);
    if (new_items == NULL) {
      return ERR_INTERNAL;
    }
    funcs.items = new_items;
    funcs.cap = new_cap;
  }
  funcs.items[funcs.count++] = *decl;
  return ERR_OK;
}

static int func_add_param(FuncDecl *f, const char *name, TokenType type) {
  if (f->param_cnt >= f->param_cap) {
    int new_cap = f->param_cap == 0 ? 8 : f->param_cap * 2;
    ParamDecl *new_arr = realloc(f->params, sizeof(ParamDecl) * new_cap);
    if (new_arr == NULL) {
      return ERR_INTERNAL;
    }
    f->params = new_arr;
    f->param_cap = new_cap;
  }
  f->params[f->param_cnt].name = strdup(name);
  if (f->params[f->param_cnt].name == NULL) {
    return ERR_INTERNAL;
  }
  f->params[f->param_cnt].type = type;
  f->param_cnt++;
  return ERR_OK;
}

static void free_func_decl_temp(FuncDecl *f) {
  free(f->name);
  for (int i = 0; i < f->param_cnt; i++) {
    free(f->params[i].name);
  }
  free(f->params);
}

/* =========================================================================
 * 3. Token Classification Helpers
 * ========================================================================= */

static bool is_type_tok(TokenType type) {
  return type == TOKEN_TYPE_INT || type == TOKEN_TYPE_DOUBLE ||
         type == TOKEN_TYPE_STRING || type == TOKEN_TYPE_UNIT;
}

static bool is_relop_tok(TokenType type) {
  return type == TOKEN_LT || type == TOKEN_LTE ||
         type == TOKEN_GT || type == TOKEN_GTE;
}

static bool is_eqop_tok(TokenType type) {
  return type == TOKEN_EQ || type == TOKEN_NEQ;
}

static bool is_stmt_end(TokenType type) {
  return type == TOKEN_NEWLINE || type == TOKEN_SEMICOLON ||
         type == TOKEN_DEDENT || type == TOKEN_EOF;
}

static bool is_numeric_type(sym_data_type_t t) {
  return t == TYPE_INT || t == TYPE_DOUBLE;
}

/* =========================================================================
 * 4. Forward Declarations
 * ========================================================================= */

static int infer_function(FuncDecl *f);
static int parse_block(PassMode mode, FuncDecl *cur_fn, bool is_func_body, BlockInfo *out);

/* =========================================================================
 * 5. In-Memory Expression Parser & Code Generator (3 Modes)
 * ========================================================================= */

static int parse_expr_eq(PassMode mode, ExprInfo *out);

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

static int parse_expr_primary(PassMode mode, ExprInfo *out) {
  const Token *tok = ts_cur();

  if (tok->type == TOKEN_LIT_INT) {
    if (mode == MODE_CODEGEN) {
      gen_pushs_int((long long)tok->value.int_val);
    }
    out->type = TYPE_INT;
    out->is_literal_unit = false;
    ts_adv();
    return ERR_OK;
  }

  if (tok->type == TOKEN_LIT_DOUBLE) {
    if (mode == MODE_CODEGEN) {
      gen_pushs_float(tok->value.double_val);
    }
    out->type = TYPE_DOUBLE;
    out->is_literal_unit = false;
    ts_adv();
    return ERR_OK;
  }

  if (tok->type == TOKEN_LIT_STRING) {
    if (mode == MODE_CODEGEN) {
      gen_pushs_string(tok->value.str_val);
    }
    out->type = TYPE_STRING;
    out->is_literal_unit = false;
    ts_adv();
    return ERR_OK;
  }

  if (tok->type == TOKEN_IDENTIFIER) {
    const char *name = tok->value.str_val;
    ts_adv();
    if (mode == MODE_SYNTAX) {
      out->type = TYPE_INT;
      out->is_literal_unit = false;
      return ERR_OK;
    }

    int rc = sem_check_var_use(name);
    if (rc != ERR_OK) {
      return rc;
    }

    sym_data_t *sym = symtable_search(sem_get_symtable(), name);
    if (sym == NULL) {
      return ERR_SEM_UNDEF;
    }
    out->type = sym->data_type;
    out->is_literal_unit = false;

    if (mode == MODE_CODEGEN) {
      char *cg_name = NULL;
      rc = get_cg_var_alloc(name, &cg_name);
      if (rc != ERR_OK) {
        return rc;
      }
      gen_pushs_var("LF", cg_name);
      free(cg_name);
    }
    return ERR_OK;
  }

  if (tok->type == TOKEN_LPAREN) {
    ts_adv();
    if (ts_cur()->type == TOKEN_RPAREN) {
      ts_adv();
      if (mode == MODE_CODEGEN) {
        codegen_push_unit();
      }
      out->type = TYPE_UNIT;
      out->is_literal_unit = true;
      return ERR_OK;
    }

    int rc = parse_expr_eq(mode, out);
    if (rc != ERR_OK) {
      return rc;
    }
    if (ts_cur()->type != TOKEN_RPAREN) {
      return ERR_SYNTAX;
    }
    ts_adv();
    out->is_literal_unit = false;
    return ERR_OK;
  }

  return ERR_SYNTAX;
}

static int parse_expr_unary(PassMode mode, ExprInfo *out) {
  if (ts_cur()->type == TOKEN_MINUS || ts_cur()->type == TOKEN_PLUS) {
    TokenType op = ts_cur()->type;
    ts_adv();
    int rc = parse_expr_unary(mode, out);
    if (rc != ERR_OK) {
      return rc;
    }
    if (mode != MODE_SYNTAX) {
      if (!is_numeric_type(out->type)) {
        return ERR_SEM_TYPE;
      }
      if (mode == MODE_CODEGEN && op == TOKEN_MINUS) {
        codegen_neg(out->type == TYPE_DOUBLE);
        if (out->type == TYPE_INT) {
          codegen_wrap_int();
        }
      }
    }
    return ERR_OK;
  }
  return parse_expr_primary(mode, out);
}

static int parse_expr_mul(PassMode mode, ExprInfo *out) {
  int rc = parse_expr_unary(mode, out);
  if (rc != ERR_OK) {
    return rc;
  }

  while (ts_cur()->type == TOKEN_MUL || ts_cur()->type == TOKEN_DIV) {
    TokenType op = ts_cur()->type;
    ts_adv();

    ExprInfo rhs;
    rc = parse_expr_unary(mode, &rhs);
    if (rc != ERR_OK) {
      return rc;
    }

    if (mode != MODE_SYNTAX) {
      if (!is_numeric_type(out->type) || !is_numeric_type(rhs.type)) {
        return ERR_SEM_TYPE;
      }

      sym_data_type_t res_type = (out->type == TYPE_DOUBLE || rhs.type == TYPE_DOUBLE)
                                     ? TYPE_DOUBLE
                                     : TYPE_INT;
      if (mode == MODE_CODEGEN) {
        if (out->type == TYPE_INT && rhs.type == TYPE_DOUBLE) {
          codegen_int2float_second();
        } else if (out->type == TYPE_DOUBLE && rhs.type == TYPE_INT) {
          gen_int2floats();
        }

        if (op == TOKEN_MUL) {
          gen_muls();
          if (res_type == TYPE_INT) {
            codegen_wrap_int();
          }
        } else {
          if (res_type == TYPE_INT) {
            gen_idivs();
            codegen_wrap_int();
          } else {
            gen_divs();
          }
        }
      }
      out->type = res_type;
    }
  }
  return ERR_OK;
}

static int parse_expr_add(PassMode mode, ExprInfo *out) {
  int rc = parse_expr_mul(mode, out);
  if (rc != ERR_OK) {
    return rc;
  }

  while (ts_cur()->type == TOKEN_PLUS || ts_cur()->type == TOKEN_MINUS) {
    TokenType op = ts_cur()->type;
    ts_adv();

    ExprInfo rhs;
    rc = parse_expr_mul(mode, &rhs);
    if (rc != ERR_OK) {
      return rc;
    }

    if (mode != MODE_SYNTAX) {
      sym_data_type_t res_type;
      if (op == TOKEN_PLUS && out->type == TYPE_STRING && rhs.type == TYPE_STRING) {
        res_type = TYPE_STRING;
        if (mode == MODE_CODEGEN) {
          codegen_concat_stack();
        }
      } else if (is_numeric_type(out->type) && is_numeric_type(rhs.type)) {
        res_type = (out->type == TYPE_DOUBLE || rhs.type == TYPE_DOUBLE)
                       ? TYPE_DOUBLE
                       : TYPE_INT;
        if (mode == MODE_CODEGEN) {
          if (out->type == TYPE_INT && rhs.type == TYPE_DOUBLE) {
            codegen_int2float_second();
          } else if (out->type == TYPE_DOUBLE && rhs.type == TYPE_INT) {
            gen_int2floats();
          }

          if (op == TOKEN_PLUS) {
            gen_adds();
          } else {
            gen_subs();
          }
          if (res_type == TYPE_INT) {
            codegen_wrap_int();
          }
        }
      } else {
        return ERR_SEM_TYPE;
      }
      out->type = res_type;
    }
  }
  return ERR_OK;
}

static int parse_expr_rel(PassMode mode, ExprInfo *out) {
  int rc = parse_expr_add(mode, out);
  if (rc != ERR_OK) {
    return rc;
  }

  if (is_relop_tok(ts_cur()->type)) {
    TokenType op = ts_cur()->type;
    ts_adv();

    ExprInfo rhs;
    rc = parse_expr_add(mode, &rhs);
    if (rc != ERR_OK) {
      return rc;
    }

    // Relational operators are non-associative
    if (is_relop_tok(ts_cur()->type) || is_eqop_tok(ts_cur()->type)) {
      return ERR_SYNTAX;
    }

    if (mode != MODE_SYNTAX) {
      bool ok = (is_numeric_type(out->type) && is_numeric_type(rhs.type)) ||
                (out->type == TYPE_STRING && rhs.type == TYPE_STRING);
      if (!ok) {
        return ERR_SEM_TYPE;
      }
      if (mode == MODE_CODEGEN) {
        if (out->type == TYPE_INT && rhs.type == TYPE_DOUBLE) {
          codegen_int2float_second();
        } else if (out->type == TYPE_DOUBLE && rhs.type == TYPE_INT) {
          gen_int2floats();
        }
        switch (op) {
          case TOKEN_LT:  gen_lts(); break;
          case TOKEN_GT:  gen_gts(); break;
          case TOKEN_LTE: codegen_les(); break;
          case TOKEN_GTE: codegen_ges(); break;
          default: break;
        }
      }
      out->type = TYPE_BOOL;
    }
  }
  return ERR_OK;
}

static int parse_expr_eq(PassMode mode, ExprInfo *out) {
  int rc = parse_expr_rel(mode, out);
  if (rc != ERR_OK) {
    return rc;
  }

  if (is_eqop_tok(ts_cur()->type)) {
    TokenType op = ts_cur()->type;
    ts_adv();

    ExprInfo rhs;
    rc = parse_expr_rel(mode, &rhs);
    if (rc != ERR_OK) {
      return rc;
    }

    // Equality operators are non-associative
    if (is_relop_tok(ts_cur()->type) || is_eqop_tok(ts_cur()->type)) {
      return ERR_SYNTAX;
    }

    if (mode != MODE_SYNTAX) {
      if (out->type == TYPE_BOOL || rhs.type == TYPE_BOOL) {
        return ERR_SEM_TYPE;
      }
      bool ok = (is_numeric_type(out->type) && is_numeric_type(rhs.type)) ||
                (out->type == rhs.type);
      if (!ok) {
        return ERR_SEM_TYPE;
      }
      if (mode == MODE_CODEGEN) {
        if (out->type == TYPE_INT && rhs.type == TYPE_DOUBLE) {
          codegen_int2float_second();
        } else if (out->type == TYPE_DOUBLE && rhs.type == TYPE_INT) {
          gen_int2floats();
        }
        if (op == TOKEN_EQ) {
          gen_eqs();
        } else {
          codegen_neqs();
        }
      }
      out->type = TYPE_BOOL;
    }
  }
  return ERR_OK;
}

/* =========================================================================
 * 6. Function Call Argument Parsing & Checking
 * ========================================================================= */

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
        // Only () Unit literal is allowed as argument in base IFJ26
        ts_adv();
        if (ts_cur()->type != TOKEN_RPAREN) {
          free(arg_types);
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
            return rc;
          }
          sym_data_t *sym = symtable_search(sem_get_symtable(), var_name);
          if (sym == NULL) {
            free(arg_types);
            return ERR_SEM_UNDEF;
          }
          arg_t = sym->data_type;
          if (mode == MODE_CODEGEN) {
            char *cg_name = NULL;
            rc = get_cg_var_alloc(var_name, &cg_name);
            if (rc != ERR_OK) {
              free(arg_types);
              return rc;
            }
            gen_pushs_var("LF", cg_name);
            free(cg_name);
          }
        }
      } else {
        free(arg_types);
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
          // Trailing comma valid ONLY across line break
          if (comma_line >= ts_cur()->line) {
            free(arg_types);
            return ERR_SYNTAX;
          }
          break;
        }
      } else if (ts_cur()->type == TOKEN_RPAREN) {
        break;
      } else {
        free(arg_types);
        return ERR_SYNTAX;
      }
    }
  }

  // Consume ')'
  ts_adv();

  if (mode == MODE_SYNTAX) {
    free(arg_types);
    *out_ret = TYPE_UNIT;
    return ERR_OK;
  }

  int rc = sem_check_call_args(func_name, arg_types, arg_cnt);
  free(arg_types);
  if (rc != ERR_OK) {
    return rc;
  }

  if (mode == MODE_INFER && !sem_func_is_builtin(func_name)) {
    InferState st = sem_get_func_infer_state(func_name);
    if (st == INF_VISITING) {
      return ERR_SEM_TYPE; // Recursion without explicit return type
    }
    if (st == INF_UNVISITED) {
      FuncDecl *target = find_func_decl(func_name);
      if (target == NULL) {
        return ERR_INTERNAL;
      }
      rc = infer_function(target);
      if (rc != ERR_OK) {
        return rc;
      }
    }
  }

  *out_ret = sem_get_func_ret_type(func_name);

  if (mode == MODE_CODEGEN) {
    codegen_call(func_name, arg_cnt, sem_func_is_builtin(func_name));
  }

  return ERR_OK;
}

/* =========================================================================
 * 7. Statements & Blocks (Unified Syntax, Infer & Codegen)
 * ========================================================================= */

static int parse_rhs(PassMode mode, sym_data_type_t *out_type) {
  if (ts_cur()->type == TOKEN_IDENTIFIER && ts_peek(1)->type == TOKEN_LPAREN) {
    const char *fname = ts_cur()->value.str_val;
    ts_adv();
    return parse_and_check_call(mode, fname, out_type);
  }
  ExprInfo info;
  int rc = parse_expr_eq(mode, &info);
  if (rc != ERR_OK) {
    return rc;
  }
  *out_type = info.type;
  return ERR_OK;
}

static int parse_stmt(PassMode mode, FuncDecl *cur_fn, bool keep_value,
                      bool *out_returned, sym_data_type_t *out_val_type) {
  *out_returned = false;
  *out_val_type = TYPE_UNIT;
  const Token *tok = ts_cur();

  if (tok->type == TOKEN_KW_VAL || tok->type == TOKEN_KW_VAR) {
    bool is_val = (tok->type == TOKEN_KW_VAL);
    ts_adv();

    if (ts_cur()->type != TOKEN_IDENTIFIER) {
      return ERR_SYNTAX;
    }
    const char *var_name = ts_cur()->value.str_val;
    ts_adv();

    bool has_type = false;
    TokenType var_tok_type = TOKEN_NONE;
    if (ts_cur()->type == TOKEN_COLON) {
      ts_adv();
      if (!is_type_tok(ts_cur()->type)) {
        return ERR_SYNTAX;
      }
      has_type = true;
      var_tok_type = ts_cur()->type;
      ts_adv();
    }

    if (ts_cur()->type != TOKEN_ASSIGN) {
      return ERR_SYNTAX;
    }
    ts_adv();

    sym_data_type_t rhs_type = TYPE_UNIT;
    int rc = parse_rhs(mode, &rhs_type);
    if (rc != ERR_OK) {
      return rc;
    }

    if (mode != MODE_SYNTAX) {
      if (rhs_type == TYPE_BOOL) {
        return ERR_SEM_TYPE;
      }

      sym_data_type_t final_type = rhs_type;
      if (has_type) {
        sym_data_type_t explicit_t = sem_token_to_sym_type(var_tok_type);
        rc = sem_check_type_compatibility(explicit_t, rhs_type);
        if (rc != ERR_OK) {
          return rc;
        }
        if (mode == MODE_CODEGEN && explicit_t == TYPE_DOUBLE && rhs_type == TYPE_INT) {
          gen_int2floats();
        }
        final_type = explicit_t;
      }

      rc = sem_define_var(var_name, is_val, final_type);
      if (rc != ERR_OK) {
        return rc;
      }

      if (mode == MODE_CODEGEN) {
        char *cg_name = NULL;
        rc = get_cg_var_alloc(var_name, &cg_name);
        if (rc != ERR_OK) {
          return rc;
        }
        codegen_var_define(cg_name);
        free(cg_name);
      }
    }
    return ERR_OK;
  }

  if (tok->type == TOKEN_KW_RETURN) {
    ts_adv();
    bool has_expr = !is_stmt_end(ts_cur()->type);
    sym_data_type_t rhs_type = TYPE_UNIT;

    if (has_expr) {
      int rc = parse_rhs(mode, &rhs_type);
      if (rc != ERR_OK) {
        return rc;
      }
    }

    if (mode != MODE_SYNTAX) {
      if (!cur_fn->has_explicit_ret) {
        return ERR_SEM_TYPE; // return not allowed without explicit return type
      }
      sym_data_type_t expected_ret = sem_token_to_sym_type(cur_fn->ret_tok);

      if (!has_expr) {
        if (expected_ret != TYPE_UNIT) {
          return ERR_SEM_OTHER; // Bare return only valid in : Unit functions
        }
        if (mode == MODE_CODEGEN) {
          codegen_return_unit();
        }
      } else {
        if (rhs_type == TYPE_BOOL) {
          return ERR_SEM_TYPE;
        }
        if (expected_ret == TYPE_UNIT) {
          // Evaluate expression for side effects, discard, and return Unit
          if (mode == MODE_CODEGEN) {
            codegen_discard();
            codegen_return_unit();
          }
        } else {
          int rc = sem_check_type_compatibility(expected_ret, rhs_type);
          if (rc != ERR_OK) {
            return rc;
          }
          if (mode == MODE_CODEGEN) {
            if (expected_ret == TYPE_DOUBLE && rhs_type == TYPE_INT) {
              gen_int2floats();
            }
            codegen_return_value();
          }
        }
      }
    }

    *out_returned = true;
    return ERR_OK;
  }

  if (tok->type == TOKEN_KW_IF) {
    ts_adv();
    ExprInfo cond;
    int rc = parse_expr_eq(mode, &cond);
    if (rc != ERR_OK) {
      return rc;
    }

    if (mode != MODE_SYNTAX && cond.type != TYPE_BOOL) {
      return ERR_SEM_TYPE;
    }

    if (ts_cur()->type != TOKEN_KW_THEN) {
      return ERR_SYNTAX;
    }
    ts_adv();

    // Must have newline + INDENT after 'then'
    if (ts_cur()->type != TOKEN_NEWLINE) {
      return ERR_SYNTAX;
    }
    while (ts_cur()->type == TOKEN_NEWLINE) {
      ts_adv();
    }
    if (ts_cur()->type != TOKEN_INDENT) {
      return ERR_SYNTAX;
    }

    int label_id = 0;
    if (mode == MODE_CODEGEN) {
      label_id = codegen_next_label_id();
      codegen_if_start(label_id);
    }

    BlockInfo then_info;
    rc = parse_block(mode, cur_fn, false, &then_info);
    if (rc != ERR_OK) {
      return rc;
    }

    while (ts_cur()->type == TOKEN_NEWLINE) {
      ts_adv();
    }
    if (ts_cur()->type != TOKEN_KW_ELSE) {
      return ERR_SYNTAX;
    }
    ts_adv();

    if (ts_cur()->type != TOKEN_NEWLINE) {
      return ERR_SYNTAX;
    }
    while (ts_cur()->type == TOKEN_NEWLINE) {
      ts_adv();
    }
    if (ts_cur()->type != TOKEN_INDENT) {
      return ERR_SYNTAX;
    }

    if (mode == MODE_CODEGEN) {
      codegen_if_else(label_id);
    }

    BlockInfo else_info;
    rc = parse_block(mode, cur_fn, false, &else_info);
    if (rc != ERR_OK) {
      return rc;
    }

    if (mode == MODE_CODEGEN) {
      codegen_if_end(label_id);
    }

    *out_returned = then_info.definitely_returns && else_info.definitely_returns;
    *out_val_type = TYPE_UNIT;
    return ERR_OK;
  }

  if (tok->type == TOKEN_KW_WHILE) {
    ts_adv();

    int label_id = 0;
    if (mode == MODE_CODEGEN) {
      label_id = codegen_next_label_id();
      codegen_while_start(label_id);
    }

    ExprInfo cond;
    int rc = parse_expr_eq(mode, &cond);
    if (rc != ERR_OK) {
      return rc;
    }

    if (mode != MODE_SYNTAX && cond.type != TYPE_BOOL) {
      return ERR_SEM_TYPE;
    }

    if (ts_cur()->type != TOKEN_KW_DO) {
      return ERR_SYNTAX;
    }
    ts_adv();

    if (ts_cur()->type != TOKEN_NEWLINE) {
      return ERR_SYNTAX;
    }
    while (ts_cur()->type == TOKEN_NEWLINE) {
      ts_adv();
    }
    if (ts_cur()->type != TOKEN_INDENT) {
      return ERR_SYNTAX;
    }

    if (mode == MODE_CODEGEN) {
      codegen_while_cond(label_id);
    }

    BlockInfo body_info;
    rc = parse_block(mode, cur_fn, false, &body_info);
    if (rc != ERR_OK) {
      return rc;
    }

    if (mode == MODE_CODEGEN) {
      codegen_while_end(label_id);
    }

    *out_returned = false;
    *out_val_type = TYPE_UNIT;
    return ERR_OK;
  }

  if (tok->type == TOKEN_IDENTIFIER) {
    if (ts_peek(1)->type == TOKEN_ASSIGN) {
      const char *var_name = tok->value.str_val;
      ts_adv(); // id
      ts_adv(); // '='

      sym_data_type_t rhs_type = TYPE_UNIT;
      int rc = parse_rhs(mode, &rhs_type);
      if (rc != ERR_OK) {
        return rc;
      }

      if (mode != MODE_SYNTAX) {
        rc = sem_check_assignment(var_name);
        if (rc != ERR_OK) {
          return rc;
        }
        if (rhs_type == TYPE_BOOL) {
          return ERR_SEM_TYPE;
        }

        sym_data_t *sym = symtable_search(sem_get_symtable(), var_name);
        if (sym == NULL) {
          return ERR_SEM_UNDEF;
        }

        rc = sem_check_type_compatibility(sym->data_type, rhs_type);
        if (rc != ERR_OK) {
          return rc;
        }

        if (mode == MODE_CODEGEN) {
          if (sym->data_type == TYPE_DOUBLE && rhs_type == TYPE_INT) {
            gen_int2floats();
          }
          char *cg_name = NULL;
          rc = get_cg_var_alloc(var_name, &cg_name);
          if (rc != ERR_OK) {
            return rc;
          }
          gen_pops("LF", cg_name);
          free(cg_name);
        }
      }
      return ERR_OK;
    }

    if (ts_peek(1)->type == TOKEN_LPAREN) {
      const char *fname = tok->value.str_val;
      ts_adv();
      sym_data_type_t ret_t = TYPE_UNIT;
      int rc = parse_and_check_call(mode, fname, &ret_t);
      if (rc != ERR_OK) {
        return rc;
      }
      if (mode == MODE_CODEGEN && !keep_value) {
        codegen_discard();
      }
      *out_val_type = ret_t;
      return ERR_OK;
    }

    // Expression starting with identifier
    ExprInfo info;
    int rc = parse_expr_eq(mode, &info);
    if (rc != ERR_OK) {
      return rc;
    }
    if (mode != MODE_SYNTAX && info.type == TYPE_BOOL) {
      return ERR_SEM_TYPE;
    }
    if (mode == MODE_CODEGEN && !keep_value) {
      codegen_discard();
    }
    *out_val_type = info.type;
    return ERR_OK;
  }

  if (tok->type == TOKEN_LIT_INT || tok->type == TOKEN_LIT_DOUBLE ||
      tok->type == TOKEN_LIT_STRING || tok->type == TOKEN_LPAREN) {
    ExprInfo info;
    int rc = parse_expr_eq(mode, &info);
    if (rc != ERR_OK) {
      return rc;
    }
    if (mode != MODE_SYNTAX && info.type == TYPE_BOOL) {
      return ERR_SEM_TYPE;
    }
    if (mode == MODE_CODEGEN && !keep_value) {
      codegen_discard();
    }
    *out_val_type = info.type;
    return ERR_OK;
  }

  return ERR_SYNTAX;
}

static bool line_has_more_stmts_in_block(void) {
  // Look ahead across semicolons to check if another statement follows in this block
  if (ts_cur()->type != TOKEN_SEMICOLON) {
    return false;
  }
  size_t off = 1;
  while (ts_peek(off)->type == TOKEN_SEMICOLON) {
    off++;
  }
  TokenType after = ts_peek(off)->type;
  return after != TOKEN_NEWLINE && after != TOKEN_DEDENT && after != TOKEN_EOF;
}

static int parse_block(PassMode mode, FuncDecl *cur_fn, bool is_func_body, BlockInfo *out) {
  out->definitely_returns = false;
  out->implicit_type = TYPE_UNIT;

  if (ts_cur()->type != TOKEN_INDENT) {
    return ERR_SYNTAX;
  }
  ts_adv();

  while (ts_cur()->type == TOKEN_NEWLINE) {
    ts_adv();
  }

  // Empty block is illegal
  if (ts_cur()->type == TOKEN_DEDENT || ts_cur()->type == TOKEN_EOF) {
    return ERR_SYNTAX;
  }

  if (mode != MODE_SYNTAX && !is_func_body) {
    if (sem_enter_scope() != ERR_OK) {
      return ERR_INTERNAL;
    }
  }

  bool func_keeps_tail = false;
  if (is_func_body && mode == MODE_CODEGEN) {
    func_keeps_tail = (!cur_fn->is_main && sem_get_func_ret_type(cur_fn->name) != TYPE_UNIT);
  }

  while (ts_cur()->type != TOKEN_DEDENT && ts_cur()->type != TOKEN_EOF) {
    if (ts_cur()->type == TOKEN_SEMICOLON) {
      if (mode != MODE_SYNTAX && !is_func_body) {
        sem_exit_scope();
      }
      return ERR_SYNTAX; // Leading ';'
    }

    // Parse logical line: stmt (';' stmt)* [';'] (NEWLINE | DEDENT | EOF)
    for (;;) {
      bool is_block_stmt = (ts_cur()->type == TOKEN_KW_IF || ts_cur()->type == TOKEN_KW_WHILE);

      // Determine whether this statement is the absolute last statement in the block
      // Lookahead check for simple tail detection in MODE_CODEGEN
      bool is_last_in_line = !line_has_more_stmts_in_block();
      bool is_last_in_block = false;
      if (is_last_in_line) {
        // Note: exact last-in-block detection requires checking if only NEWLINEs precede DEDENT
        // For expressions/calls at the end of a function body, we inspect after parsing statement or pre-check.
      }
      (void)is_last_in_block;

      bool stmt_ret = false;
      sym_data_type_t stmt_val = TYPE_UNIT;

      // In MODE_CODEGEN for a function body, keep value on stack ONLY if it's the final stmt and function keeps tail
      // Wait: if we don't know if more lines follow before parsing, how do we know whether to emit codegen_discard()?
      // We CAN know cleanly: check if this statement is NOT if/while/val/var/assign/return, and check after parsing!
      bool might_keep = func_keeps_tail && !out->definitely_returns &&
                        (ts_cur()->type == TOKEN_IDENTIFIER && ts_peek(1)->type != TOKEN_ASSIGN);
      bool might_keep_lit = func_keeps_tail && !out->definitely_returns &&
                            (ts_cur()->type == TOKEN_LIT_INT || ts_cur()->type == TOKEN_LIT_DOUBLE ||
                             ts_cur()->type == TOKEN_LIT_STRING || ts_cur()->type == TOKEN_LPAREN);

      int rc = parse_stmt(mode, cur_fn, (might_keep || might_keep_lit), &stmt_ret, &stmt_val);
      if (rc != ERR_OK) {
        if (mode != MODE_SYNTAX && !is_func_body) {
          sem_exit_scope();
        }
        return rc;
      }

      if (!out->definitely_returns) {
        if (stmt_ret) {
          out->definitely_returns = true;
          out->implicit_type = TYPE_UNIT;
        } else {
          out->implicit_type = stmt_val;
        }
      }

      // Check if more statements follow in this block
      bool more_in_line = false;
      if (!is_block_stmt && ts_cur()->type == TOKEN_SEMICOLON) {
        ts_adv();
        if (ts_cur()->type == TOKEN_SEMICOLON) {
          if (mode != MODE_SYNTAX && !is_func_body) {
            sem_exit_scope();
          }
          return ERR_SYNTAX; // Consecutive ';;'
        }
        if (ts_cur()->type != TOKEN_NEWLINE && ts_cur()->type != TOKEN_DEDENT && ts_cur()->type != TOKEN_EOF) {
          more_in_line = true;
        }
      }

      bool more_in_block = more_in_line;
      if (!more_in_line) {
        if (!is_block_stmt && !is_stmt_end(ts_cur()->type)) {
          if (mode != MODE_SYNTAX && !is_func_body) {
            sem_exit_scope();
          }
          return ERR_SYNTAX;
        }
        while (ts_cur()->type == TOKEN_NEWLINE) {
          ts_adv();
        }
        if (ts_cur()->type != TOKEN_DEDENT && ts_cur()->type != TOKEN_EOF) {
          more_in_block = true;
        }
      }

      // If we kept a value on the stack, but it turned out NOT to be the last statement of the block, discard it now!
      if (mode == MODE_CODEGEN && (might_keep || might_keep_lit) && !stmt_ret) {
        if (more_in_block || out->definitely_returns) {
          codegen_discard();
        }
      }

      if (!more_in_line) {
        break;
      }
    }
  }

  if (ts_cur()->type != TOKEN_DEDENT) {
    if (mode != MODE_SYNTAX && !is_func_body) {
      sem_exit_scope();
    }
    return ERR_SYNTAX;
  }
  ts_adv(); // Consume DEDENT

  if (mode != MODE_SYNTAX && !is_func_body) {
    sem_exit_scope();
  }
  return ERR_OK;
}

static int parse_single_line_body(PassMode mode, FuncDecl *cur_fn, BlockInfo *out) {
  out->definitely_returns = false;
  out->implicit_type = TYPE_UNIT;

  const Token *tok = ts_cur();
  // Single-line function body CANNOT contain val, var, return, if, while, or assignment
  if (tok->type == TOKEN_KW_VAL || tok->type == TOKEN_KW_VAR ||
      tok->type == TOKEN_KW_RETURN || tok->type == TOKEN_KW_IF ||
      tok->type == TOKEN_KW_WHILE ||
      (tok->type == TOKEN_IDENTIFIER && ts_peek(1)->type == TOKEN_ASSIGN)) {
    return ERR_SYNTAX;
  }

  sym_data_type_t rhs_type = TYPE_UNIT;
  int rc = parse_rhs(mode, &rhs_type);
  if (rc != ERR_OK) {
    return rc;
  }

  if (ts_cur()->type != TOKEN_NEWLINE && ts_cur()->type != TOKEN_EOF) {
    return ERR_SYNTAX;
  }

  if (mode != MODE_SYNTAX && rhs_type == TYPE_BOOL) {
    return ERR_SEM_TYPE;
  }

  if (mode == MODE_CODEGEN) {
    bool is_unit_fn = cur_fn->is_main ||
                      (cur_fn->has_explicit_ret && sem_token_to_sym_type(cur_fn->ret_tok) == TYPE_UNIT) ||
                      (!cur_fn->has_explicit_ret && sem_get_func_ret_type(cur_fn->name) == TYPE_UNIT);
    if (is_unit_fn) {
      codegen_discard();
    }
  }

  out->implicit_type = rhs_type;
  return ERR_OK;
}

/* =========================================================================
 * 8. Pass 1: Prolog & Function Header + Syntax Scan
 * ========================================================================= */

static int parse_prolog_p1(void) {
  while (ts_cur()->type == TOKEN_NEWLINE) {
    ts_adv();
  }

  if (ts_cur()->type != TOKEN_KW_IMPORT) return ERR_SYNTAX;
  ts_adv();

  if (ts_cur()->type != TOKEN_IDENTIFIER || strcmp(ts_cur()->value.str_val, "ifj26") != 0) {
    return ERR_SYNTAX;
  }
  ts_adv();

  if (ts_cur()->type != TOKEN_DOT) return ERR_SYNTAX;
  ts_adv();

  if (ts_cur()->type != TOKEN_MUL) return ERR_SYNTAX;
  ts_adv();

  if (ts_cur()->type != TOKEN_NEWLINE && ts_cur()->type != TOKEN_EOF) {
    return ERR_SYNTAX; // Reject ';' or trailing tokens after prolog
  }

  return ERR_OK;
}

static int parse_func_p1(bool is_main) {
  FuncDecl decl;
  memset(&decl, 0, sizeof(decl));
  decl.is_main = is_main;

  if (ts_cur()->type != TOKEN_IDENTIFIER) {
    return ERR_SYNTAX;
  }
  decl.name = strdup(ts_cur()->value.str_val);
  if (decl.name == NULL) {
    return ERR_INTERNAL;
  }
  ts_adv();

  if (ts_cur()->type != TOKEN_LPAREN) {
    free_func_decl_temp(&decl);
    return ERR_SYNTAX;
  }
  ts_adv();

  // Parameters
  if (ts_cur()->type != TOKEN_RPAREN) {
    for (;;) {
      if (ts_cur()->type != TOKEN_IDENTIFIER) {
        free_func_decl_temp(&decl);
        return ERR_SYNTAX;
      }
      const char *pname = ts_cur()->value.str_val;
      ts_adv();

      if (ts_cur()->type != TOKEN_COLON) {
        free_func_decl_temp(&decl);
        return ERR_SYNTAX;
      }
      ts_adv();

      if (!is_type_tok(ts_cur()->type)) {
        free_func_decl_temp(&decl);
        return ERR_SYNTAX;
      }
      TokenType ptype = ts_cur()->type;
      ts_adv();

      if (func_add_param(&decl, pname, ptype) != ERR_OK) {
        free_func_decl_temp(&decl);
        return ERR_INTERNAL;
      }

      if (ts_cur()->type == TOKEN_COMMA) {
        int comma_line = ts_cur()->line;
        ts_adv();
        if (ts_cur()->type == TOKEN_RPAREN) {
          if (comma_line >= ts_cur()->line) {
            free_func_decl_temp(&decl);
            return ERR_SYNTAX;
          }
          break;
        }
      } else if (ts_cur()->type == TOKEN_RPAREN) {
        break;
      } else {
        free_func_decl_temp(&decl);
        return ERR_SYNTAX;
      }
    }
  }
  ts_adv(); // Consume ')'

  // Optional ': Type'
  if (ts_cur()->type == TOKEN_COLON) {
    ts_adv();
    if (!is_type_tok(ts_cur()->type)) {
      free_func_decl_temp(&decl);
      return ERR_SYNTAX;
    }
    decl.has_explicit_ret = true;
    decl.ret_tok = ts_cur()->type;
    ts_adv();
  }

  if (ts_cur()->type != TOKEN_ASSIGN) {
    free_func_decl_temp(&decl);
    return ERR_SYNTAX;
  }
  ts_adv();

  if (ts_cur()->type == TOKEN_NEWLINE) {
    while (ts_cur()->type == TOKEN_NEWLINE) {
      ts_adv();
    }
    if (ts_cur()->type != TOKEN_INDENT) {
      free_func_decl_temp(&decl);
      return ERR_SYNTAX; // Must indent after newline
    }
    decl.is_single_line = false;
    decl.body_start = ts.pos;

    BlockInfo dummy;
    int rc = parse_block(MODE_SYNTAX, &decl, true, &dummy);
    if (rc != ERR_OK) {
      free_func_decl_temp(&decl);
      return rc;
    }
    decl.body_end = ts.pos;
  } else {
    decl.is_single_line = true;
    decl.body_start = ts.pos;

    BlockInfo dummy;
    int rc = parse_single_line_body(MODE_SYNTAX, &decl, &dummy);
    if (rc != ERR_OK) {
      free_func_decl_temp(&decl);
      return rc;
    }
    decl.body_end = ts.pos;
  }

  if (add_func_decl(&decl) != ERR_OK) {
    free_func_decl_temp(&decl);
    return ERR_INTERNAL;
  }
  return ERR_OK;
}

static int run_pass1_syntax(void) {
  int rc = parse_prolog_p1();
  if (rc != ERR_OK) {
    return rc;
  }

  while (ts_cur()->type != TOKEN_EOF) {
    if (ts_cur()->type == TOKEN_NEWLINE) {
      ts_adv();
      continue;
    }

    if (ts_cur()->type == TOKEN_MAIN_ANNOTATION) {
      ts_adv();
      while (ts_cur()->type == TOKEN_NEWLINE) {
        ts_adv();
      }
      if (ts_cur()->type != TOKEN_KW_DEF) {
        return ERR_SYNTAX;
      }
      ts_adv();
      rc = parse_func_p1(true);
      if (rc != ERR_OK) {
        return rc;
      }
    } else if (ts_cur()->type == TOKEN_KW_DEF) {
      ts_adv();
      rc = parse_func_p1(false);
      if (rc != ERR_OK) {
        return rc;
      }
    } else {
      return ERR_SYNTAX;
    }
  }

  return ERR_OK;
}

/* =========================================================================
 * 9. Pass 2 (Registration & Inference) and Pass 3 (Codegen)
 * ========================================================================= */

static int register_all_headers(void) {
  int main_count = 0;

  for (int i = 0; i < funcs.count; i++) {
    FuncDecl *f = &funcs.items[i];

    if (f->is_main) {
      if (main_count > 0) {
        return ERR_SEM_REDEF; // Duplicate @main
      }
      main_count++;
      int rc = sem_check_main(f->param_cnt, f->has_explicit_ret ? f->ret_tok : TOKEN_NONE);
      if (rc != ERR_OK) {
        return rc;
      }
    }

    sem_clear_params();
    for (int p = 0; p < f->param_cnt; p++) {
      int rc = sem_add_param(f->params[p].name, f->params[p].type);
      if (rc != ERR_OK) {
        return rc;
      }
    }

    int rc = sem_define_func_full(f->name, f->is_main, f->has_explicit_ret,
                                  f->has_explicit_ret ? f->ret_tok : TOKEN_NONE);
    sem_clear_params();
    if (rc != ERR_OK) {
      return rc;
    }
  }

  if (main_count == 0) {
    return ERR_SEM_UNDEF; // Missing @main
  }

  return ERR_OK;
}

static int prepare_func_scope(FuncDecl *f) {
  if (sem_enter_scope() != ERR_OK) {
    return ERR_INTERNAL;
  }
  sem_clear_params();
  for (int p = 0; p < f->param_cnt; p++) {
    int rc = sem_add_param(f->params[p].name, f->params[p].type);
    if (rc != ERR_OK) {
      sem_clear_params();
      return rc;
    }
  }
  int rc = sem_push_params_to_scope();
  if (rc != ERR_OK) {
    sem_exit_scope();
    return rc;
  }
  return ERR_OK;
}

static int infer_function(FuncDecl *f) {
  size_t saved_pos = ts.pos;
  sem_set_func_infer_state(f->name, INF_VISITING, TYPE_UNIT);

  int rc = prepare_func_scope(f);
  if (rc != ERR_OK) {
    ts.pos = saved_pos;
    return rc;
  }

  ts.pos = f->body_start;
  BlockInfo info;
  if (f->is_single_line) {
    rc = parse_single_line_body(MODE_INFER, f, &info);
  } else {
    rc = parse_block(MODE_INFER, f, true, &info);
  }

  sem_exit_scope();
  ts.pos = saved_pos;

  if (rc != ERR_OK) {
    return rc;
  }

  if (f->is_main && info.implicit_type != TYPE_UNIT) {
    return ERR_SEM_TYPE;
  }

  sem_set_func_infer_state(f->name, INF_RESOLVED, info.implicit_type);
  return ERR_OK;
}

static int run_pass2_inference(void) {
  for (int i = 0; i < funcs.count; i++) {
    FuncDecl *f = &funcs.items[i];
    if (!f->has_explicit_ret && sem_get_func_infer_state(f->name) == INF_UNVISITED) {
      int rc = infer_function(f);
      if (rc != ERR_OK) {
        return rc;
      }
    }
  }
  return ERR_OK;
}

static int run_pass3_codegen(void) {
  codegen_program_start();
  codegen_builtins();

  for (int i = 0; i < funcs.count; i++) {
    FuncDecl *f = &funcs.items[i];

    codegen_func_start(f->name, f->is_main);

    int rc = prepare_func_scope(f);
    if (rc != ERR_OK) {
      return rc;
    }

    // Emit parameter moves from LF@%arg<i> to LF@<mangled_param_name>
    for (int p = 0; p < f->param_cnt; p++) {
      char *cg_name = NULL;
      rc = get_cg_var_alloc(f->params[p].name, &cg_name);
      if (rc != ERR_OK) {
        sem_exit_scope();
        return rc;
      }
      codegen_func_param(cg_name, p);
      free(cg_name);
    }

    ts.pos = f->body_start;
    BlockInfo info;
    if (f->is_single_line) {
      rc = parse_single_line_body(MODE_CODEGEN, f, &info);
    } else {
      rc = parse_block(MODE_CODEGEN, f, true, &info);
    }

    sem_exit_scope();
    if (rc != ERR_OK) {
      return rc;
    }

    if (!f->is_main) {
      if (f->has_explicit_ret) {
        sym_data_type_t expected_ret = sem_token_to_sym_type(f->ret_tok);
        if (expected_ret != TYPE_UNIT && !info.definitely_returns) {
          rc = sem_check_type_compatibility(expected_ret, info.implicit_type);
          if (rc != ERR_OK) {
            return rc;
          }
          if (expected_ret == TYPE_DOUBLE && info.implicit_type == TYPE_INT) {
            gen_int2floats();
          }
          codegen_return_value();
        }
      } else {
        sym_data_type_t inferred_ret = sem_get_func_ret_type(f->name);
        if (inferred_ret != TYPE_UNIT) {
          codegen_return_value();
        }
      }
    }

    codegen_func_end(f->is_main);
  }

  codegen_program_finish();
  return ERR_OK;
}

/* =========================================================================
 * 10. Compiler Entry Point
 * ========================================================================= */

int parse(void) {
  int rc = ts_tokenize_all();
  if (rc != ERR_OK) {
    ts_free();
    return rc;
  }

  rc = run_pass1_syntax();
  if (rc != ERR_OK) {
    funcs_free();
    ts_free();
    return rc;
  }

  if (sem_init() != ERR_OK) {
    funcs_free();
    ts_free();
    return ERR_INTERNAL;
  }

  rc = register_all_headers();
  if (rc != ERR_OK) {
    sem_cleanup();
    funcs_free();
    ts_free();
    return rc;
  }

  rc = run_pass2_inference();
  if (rc != ERR_OK) {
    sem_cleanup();
    funcs_free();
    ts_free();
    return rc;
  }

  rc = run_pass3_codegen();
  if (rc != ERR_OK) {
    codegen_abort();
    sem_cleanup();
    funcs_free();
    ts_free();
    return rc;
  }

  sem_cleanup();
  funcs_free();
  ts_free();
  return ERR_OK;
}