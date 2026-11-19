/* Project IFJ26, Author: Matus Heldi (xheldim00) */

#include <stdio.h>
#include  <stdlib.h>
#include <string.h>
#include "parser.h"
#include "scanner.h"
#include "semantics.h"
#include "express.h"
#include "codegen.h"

//Global variable storing the currently processed token
static Token current_token;

/*
 *Fetches the next token from scanner while freeing the previous one
 */
static int next_token(void) {
  token_free (&current_token);
  return get_next_token(&current_token);
}

static int parse_statement(void);
static int parse_arguments(int *arg_count);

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
 *Checks if the given token represents a relational operator
 */
static int is_relop(TokenType type) {
  return (type == TOKEN_LT || type == TOKEN_LTE || type == TOKEN_GT || type == TOKEN_GTE || type == TOKEN_EQ || type == TOKEN_NEQ);
}

/*
 *Checks if the given token can start a statement
 */
static int is_statement_start(TokenType type) {
  return (type == TOKEN_KW_VAL || type == TOKEN_KW_VAR || type == TOKEN_KW_RETURN || type == TOKEN_IDENTIFIER || type == TOKEN_KW_WHILE || type == TOKEN_KW_IF || is_literal(type) || type == TOKEN_LPAREN);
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
 *Parses formal parameters: ( [id : Type (, id : Type)* [,] ] )
 */
static int parse_params(int *param_count) {
  int result;
  *param_count = 0;
  sem_clear_params();

  //Empty parameter list: ()
  if (current_token.type == TOKEN_RPAREN) {
    return 0;
  }

  while (1) {
    //Check parameter identifier
    if (current_token.type != TOKEN_IDENTIFIER)
      return 2;

    char param_name[128];
    strncpy(param_name, current_token.value.str_val, sizeof(param_name) - 1);
    param_name[sizeof(param_name) - 1] = '\0';

    //Check ";"
    result = check_next_token(TOKEN_COLON);
    if (result != 0)
      return result;

    //Check parameter type
    if (get_next_token(&current_token) != 0)
      return 1;

    if (!is_type(current_token.type))
      return 2;

    TokenType param_type = current_token.type;
    result = sem_add_param(param_name, param_type);
    if (result != 0)
      return result;

    (*param_count)++;

    //Fetch next token after type
    if (get_next_token(&current_token) != 0)
      return 1;

    if (current_token.type == TOKEN_COMMA) {
      if (get_next_token(&current_token) != 0)
        return 1;

      //Allow optional trailing comma before ")"
      if (current_token.type == TOKEN_RPAREN) {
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
 *Parses realtional condition: (literal | id) RELOP (literal | id)
 */
static int parse_condition(void) {
  //Left operand
  if (current_token.type == TOKEN_IDENTIFIER) {
    int res = sem_check_var_use(current_token.value.str_val);
    if (res != 0)
      return res;
  } else if (!is_literal(current_token.type)) {
    return 2;
  }

  //Relational operator
  if (get_next_token(&current_token) != 0)
    return 1;

  if (!is_relop(current_token.type))
    return 2;

  //Right operand
  if (get_next_token(&current_token) != 0)
    return 1;

  if (current_token.type == TOKEN_IDENTIFIER) {
    int res = sem_check_var_use(current_token.value.str_val);
    if (res != 0)
      return res;
  } else if (!is_literal(current_token.type)) {
    return 2;
  }

  //Fetch token after condition ("do" or "then")
  if (get_next_token(&current_token) != 0)
    return 1;

  return 0;
}

/*
 *Parses a block of statements delimited by INDENT and DEDENT or a single-line statement
 */
static int parse_block(void) {
  int result;

  if (current_token.type == TOKEN_INDENT) {
      //Indented multi_line block
      if (sem_enter_scope() != 0)
        return ERR_INTERNAL;

    if (sem_push_params_to_scope() != 0)
      return ERR_INTERNAL;

      if (next_token () != 0)
        return 1;

      //Skip empty lines at the start of the block
      while (current_token.type == TOKEN_NEWLINE) {
        if (next_token () != 0)
          return 1;
      }

      //Parse statements until DEDENT or EOF
      while (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF) {
          result = parse_statement();
          if (result != 0)
            return result;

          //Skip empty lines between statements
          while (current_token.type == TOKEN_NEWLINE) {
            if (next_token () != 0)
              return 1;
          }
      }

        //Must close with DEDENT
        if (current_token.type != TOKEN_DEDENT)
          return 2;

        //Consume DEDENT and fetch next token
        if (next_token () != 0)
          return 1;

        sem_exit_scope();
        return 0;
      } else if (is_statement_start(current_token.type)) {
        //Single-line statement (def halfLength(...) = length / 2.0)
        if (sem_enter_scope() != 0)
          return ERR_INTERNAL;
        if (sem_push_params_to_scope() != 0)
          return ERR_INTERNAL;

        return parse_statement();

        sem_exit_scope();
        return result;
      }

  return 2;
}

/*
 *Parses while loop: while condition do \n body
 */
static int parse_while(void) {
  int result;

  //Fetch first token of condition
  if (get_next_token(&current_token) != 0)
    return 1;

  result = parse_condition();
  if (result != 0)
    return result;

  //Check "do" keyword
  if (current_token.type != TOKEN_KW_DO)
    return 2;

  if (next_token () != 0)
    return 1;

  while (current_token.type == TOKEN_NEWLINE) {
    if (next_token () != 0)
      return 1;
  }

  return parse_block();
}

/*
 *Parses if-then-else statement: if condition then \n body1 else \n body2
 */
static int parse_if(void)
{
  int result;

  //Fetch first token of condition
  if (get_next_token(&current_token) != 0)
    return 1;

  result = parse_condition();
  if (result != 0)
    return result;

  //Check "then" keyword
  if (current_token.type != TOKEN_KW_THEN)
    return 2;

  if (next_token () != 0)
    return 1;

  while (current_token.type == TOKEN_NEWLINE) {
    if (next_token () != 0)
      return 1;
  }

  result = parse_block();
  if (result != 0)
    return result;

  //Check mandatory "else" keyword
  if (current_token.type != TOKEN_KW_ELSE)
    return 2;

  if (next_token () != 0)
    return 1;

  while (current_token.type == TOKEN_NEWLINE) {
    if (next_token () != 0)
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
  if (get_next_token(&current_token) != 0) {
    free(var_name);
    return 1;
  }
  //Optional type [: Type]
  if (current_token.type == TOKEN_COLON) {
    if (get_next_token(&current_token) != 0) {
      free(var_name);
      return 1;
    }
    if (!is_type(current_token.type)) {
      free(var_name);
      return 2;
    }
    var_type = current_token.type;
    if (get_next_token(&current_token) != 0) {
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
  if (get_next_token(&current_token) != 0) {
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
    if (get_next_token(&current_token) != 0) {
      free(var_name);
      free(func_name);
      return 1;
    }
    if (current_token.type != TOKEN_LPAREN) {
      free(var_name);
      free(func_name);
      return 2;
    }
    if (get_next_token(&current_token) != 0) {
      free(var_name);
      free(func_name);
      return 1;
    }
    int arg_count = 0;
    result = parse_arguments(&arg_count);
    if (result != 0) {
      free(var_name);
      free(func_name);
      return result;
    }
    result = sem_check_func_call(func_name, arg_count);
    free(func_name);
    if (result != 0) {
      free(var_name);
      return result;
    }
    expr_type = func_sym->data_type;
    if (get_next_token(&current_token) != 0) {
      free(var_name);
      return 1;
    }
  } else {
    //Right-hand side is an arithmetic/relational expression
    ExprResult expr_res;
    result = parse_expression(&current_token, sem_get_symtable(), &expr_res);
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
  if (get_next_token(&current_token) != 0)
    return 1;
  return 0;
}

/*
 *Parses return statement: return [expression | function_call]
 */
static int parse_return(void) {
  int result;
  //Fetch token after "return"
  if (get_next_token(&current_token) != 0)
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
      if (get_next_token(&current_token) != 0) {
        free(func_name);
        return 1;
      }
      if (current_token.type != TOKEN_LPAREN) {
        free(func_name);
        return 2;
      }
      if (get_next_token(&current_token) != 0) {
        free(func_name);
        return 1;
      }
      int arg_count = 0;
      result = parse_arguments(&arg_count);
      if (result != 0) {
        free(func_name);
        return result;
      }
      result = sem_check_func_call(func_name, arg_count);
      free(func_name);
      if (result != 0)
        return result;
      if (get_next_token(&current_token) != 0)
        return 1;
    } else {
      ExprResult expr_res;
      result = parse_expression(&current_token, sem_get_symtable(), &expr_res);
      if (result != 0)
        return result;
    }
    if (current_token.type != TOKEN_NEWLINE && current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF)
      return 2;
  }
  //Fetch next token for following statements
  if (get_next_token(&current_token) != 0)
    return 1;
  return 0;
}

/*
 *Parses argument list for function call: ( [ (literal | id) (, (literal | id))* [,] ] )
 */
static int parse_arguments(int *arg_count) {
  //Empty arguments list: ()
  if (current_token.type == TOKEN_RPAREN) {
    return 0;
  }

  while (1)
    {
      //Arguments must be literal or v variable identifier
      if (is_literal (current_token.type)) {
        (*arg_count)++;
      } else if (current_token.type == TOKEN_IDENTIFIER) {
        //Semantic check: variable used as argument must exist (Error 3)
        int res = sem_check_var_use(current_token.value.str_val);
        if (res != 0)
          return res;
        (*arg_count)++;
      } else {
        return 2;
      }

    //Fetch next token after argument
    if (get_next_token(&current_token) != 0)
      return 1;

    if (current_token.type == TOKEN_COMMA) {
      if (get_next_token(&current_token) != 0)
        return 1;

      //Allow optional trailing comma before ")"
      if (current_token.type == TOKEN_RPAREN) {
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
 *Parses statement starting with identifier: assignment or function call or standalone identifier
 */
static int parse_id_statement(void) {
  int result;
  char *id_name = strdup(current_token.value.str_val);
  if (id_name == NULL)
    return ERR_INTERNAL;

  //Fetch token after identifier can be "=", "(", EOL (standalone expression)
  if (get_next_token(&current_token) != 0) {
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
    if (get_next_token(&current_token) != 0)
      return 1;

    ExprResult expr_res;
    result = parse_expression(&current_token, sem_get_symtable(), &expr_res);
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
      if (get_next_token(&current_token) != 0)
        return 1;
    }

    return 0;
  } else if (current_token.type == TOKEN_LPAREN) {
    //Standalone function call: id(args) print(result)
    if (get_next_token(&current_token) != 0) {
      free(id_name);
      return 1;
    }

    int arg_count = 0;
    result = parse_arguments(&arg_count);
    if (result != 0) {
      free(id_name);
      return result;
    }

    result = sem_check_func_call(id_name, arg_count);
    free(id_name);
    if (result != 0)
      return result;

    //Statement can end with EOL, DEDENT or EOF
    if (get_next_token(&current_token) != 0)
      return 1;

    if (current_token.type == TOKEN_NEWLINE) {
      if (get_next_token(&current_token) != 0)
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
    if (get_next_token(&current_token) != 0)
      return 1;

    return 0;
  } else if (is_arithmetic(current_token.type)) {
    //Check that variable in expression is defined (Error 3)
    result = sem_check_var_use(id_name);
    free(id_name);
    if (result != 0)
      return result;

    while (is_arithmetic(current_token.type)) {
      if (get_next_token(&current_token) != 0)
        return 1;

      if (is_literal(current_token.type)) {
        if (get_next_token(&current_token) != 0)
          return 1;
      } else if (current_token.type == TOKEN_IDENTIFIER) {
        if (get_next_token(&current_token) != 0)
          return 1;

        if (current_token.type == TOKEN_LPAREN) {
          if (get_next_token(&current_token) != 0)
            return 1;

          int arg_count = 0;
          result = parse_arguments(&arg_count);
          if (result != 0)
            return result;

          if (get_next_token(&current_token) != 0)
            return 1;
        }
      } else {
        return 2;
      }
    }

    if (current_token.type != TOKEN_NEWLINE && current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF)
      return 2;

    if (current_token.type == TOKEN_NEWLINE) {
      if (get_next_token(&current_token) != 0)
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

    if (get_next_token(&current_token) != 0)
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

      if (get_next_token(&current_token) != 0)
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
  if (get_next_token(&current_token) != 0) {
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
  if (get_next_token(&current_token) != 0) {
    free(func_name);
    return 1;
  }

  //Optional return type [: Type]
  if (current_token.type == TOKEN_COLON) {
      if (get_next_token(&current_token) != 0) {
        free(func_name);
        return 1;
      }

      if (!is_type(current_token.type)) {
        free(func_name);
        return 2;
      }

      return_type = current_token.type;

      if (get_next_token(&current_token) != 0) {
        free(func_name);
        return 1;
      }
  }

  //Semantic validation for @main function
  if (is_main) {
    result = sem_check_main(param_count, return_type);
    if (result != 0) {
      free(func_name);
      return result;
    }
  }

  //Register function in global scope (unless it is @main, which was already counted)
  if (!is_main) {
    result = sem_define_func(func_name, param_count, return_type);
    free(func_name);
    if (result != 0)
      return result;
  } else {
    free(func_name);
  }

  //Mandatory "="
  if (current_token.type != TOKEN_ASSIGN)
    return 2;

  //Fetch first token of function body
  if (get_next_token(&current_token) != 0)
    return 1;

  //Skip newlines before body statements
  while (current_token.type == TOKEN_NEWLINE) {
      if (get_next_token(&current_token) != 0)
        return 1;
    }

  return parse_block();
}

int parse(void) {
  int result;
  int main_count = 0;

  scanner_init();
  if (sem_init() != 0) {
    codegen_abort();
    return ERR_INTERNAL;
  }

  //Initialize IFJcode26 generation and built-in functions
  codegen_program_start();
  codegen_builtins();

  if (get_next_token(&current_token) != 0) {
    codegen_abort();
    sem_cleanup();
    return 1;
  }

  result = parse_prolog();
  if (result != 0) {
    codegen_abort();
    sem_cleanup();
    token_free(&current_token);
    return result;
  }

  //Main parser loop
  while (current_token.type != TOKEN_EOF) {
    if (current_token.type == TOKEN_NEWLINE) {
      //skip empty lines
      if (get_next_token(&current_token) != 0) {
        codegen_abort();
        sem_cleanup();
        return 1;
      }
    } else if (current_token.type == TOKEN_MAIN_ANNOTATION) {
      //Semantic error 4: multiple @main definitions
      if (main_count > 0) {
        codegen_abort();
        sem_cleanup();
        token_free(&current_token);
        return 4;
      }
      main_count++;

      //Fetch next token (can be "def" directly or on the next line)
      if (get_next_token(&current_token) != 0) {
        codegen_abort();
        sem_cleanup();
        return 1;
      }

      while (current_token.type == TOKEN_NEWLINE) {
        if (get_next_token(&current_token) != 0) {
          codegen_abort();
          sem_cleanup();
          return 1;
        }
      }

      if (current_token.type != TOKEN_KW_DEF) {
        codegen_abort();
        sem_cleanup();
        token_free(&current_token);
        return 2;
      }

      result = parse_function(true);
      if (result != 0) {
        codegen_abort();
        sem_cleanup();
        token_free(&current_token);
        return result;
      }
    } else if (current_token.type == TOKEN_KW_DEF) {
      result = parse_function(false);
      if (result != 0) {
        codegen_abort();
        sem_cleanup();
        token_free(&current_token);
        return result;
      }
    } else {
      codegen_abort();
      sem_cleanup();
      token_free(&current_token);
      return 2;
    }
  }

  //Semantic error 3: missing mandatory @main function
  if (main_count == 0) {
    codegen_abort();
    sem_cleanup();
    token_free(&current_token);
    return 3;
  }

  //Validate that all called functions exist (Error 3) and have matching param count (Error 5)
  result = sem_validate_pending_calls();
  if (result != 0) {
    codegen_abort();
    sem_cleanup();
    token_free(&current_token);
    return result;
  }

  //Clean up semantic analyzer and print the complete generated program to stdout
  sem_cleanup();
  token_free(&current_token);
  codegen_program_finish();
  return 0;
}
