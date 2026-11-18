/* Project IFJ26, Author: Matúš Heldi (xheldim00) */

#include <stdio.h>
#include <string.h>
#include "parser.h"

// TODO: Replace with scanner.h
typedef  enum {
  TOKEN_KW_IMPORT,
  TOKEN_KW_DEF,
  TOKEN_KW_VAL,
  TOKEN_KW_VAR,
  TOKEN_KW_RETURN,
  TOKEN_KW_WHILE,
  TOKEN_KW_DO,
  TOKEN_KW_IF,
  TOKEN_KW_THEN,
  TOKEN_KW_ELSE,
  TOKEN_AT,
  TOKEN_ID,
  TOKEN_INT_LIT,
  TOKEN_DOUBLE_LIT,
  TOKEN_STRING_LIT,
  TOKEN_UNIT_LIT,
  TOKEN_LPAREN,
  TOKEN_RPAREN,
  TOKEN_COMMA,
  TOKEN_COLON,
  TOKEN_ASSIGN,
  TOKEN_PLUS,
  TOKEN_MINUS,
  TOKEN_SLASH,
  TOKEN_LT,
  TOKEN_LE,
  TOKEN_GT,
  TOKEN_GE,
  TOKEN_EQ,
  TOKEN_NEQ,
  TOKEN_KW_INT,
  TOKEN_KW_DOUBLE,
  TOKEN_KW_STRING,
  TOKEN_KW_UNIT,
  TOKEN_DOT,
  TOKEN_STAR,
  TOKEN_EOL,
  TOKEN_EOF
} TokenType;

typedef struct {
  TokenType type;
  char *text;
} Token;

//Global variable storing the currently processed token
static Token current_token;

//Forward declaration of the scanner function
int get_next_token(Token *token);

static int parse_statement(void);
static int parse_arguments(void);

/*
 *Checks if the given token represents a valid IFJ26 data type
 */
static int is_type(TokenType type) {
  return (type == TOKEN_KW_INT || type == TOKEN_KW_DOUBLE || type == TOKEN_KW_STRING || type == TOKEN_KW_UNIT);
}

/*
 *Checks if the given token represents a literal value
 */
static int is_literal(TokenType type) {
  return (type == TOKEN_INT_LIT || type == TOKEN_DOUBLE_LIT || type == TOKEN_STRING_LIT || type == TOKEN_UNIT_LIT);
}

/*
 *Checks if the given token represents a relational operator
 */
static int is_relop(TokenType type) {
  return (type == TOKEN_LT || type == TOKEN_LE || type == TOKEN_GT || type == TOKEN_GE || type == TOKEN_EQ || type == TOKEN_NEQ);
}

/*
 *Checks if the given token can start a statement
 */
static int is_statement_start(TokenType type) {
  return (type == TOKEN_KW_VAL || type == TOKEN_KW_VAR || type == TOKEN_KW_RETURN || type == TOKEN_ID || type == TOKEN_KW_WHILE || type == TOKEN_KW_IF || is_literal(type) || type == TOKEN_LPAREN);
}

/*
 *Checks if the given token represents an arithmetic operator
 */
static int is_arithmetic(TokenType type) {
  return (type == TOKEN_PLUS || type == TOKEN_MINUS || type == TOKEN_STAR || type == TOKEN_SLASH);
}

/*
 *Fetches the next token and verifies its type
 *Returns 0 (success), 1 (lexical error), 2 (syntax error)
 */
int check_next_token(TokenType expected_type) {
  if (get_next_token(&current_token) != 0) {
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

  result = check_next_token(TOKEN_ID);
  if (result != 0)
    return result;

  if (strcmp(current_token.text, "ifj26") != 0)
      return 2;

  result = check_next_token(TOKEN_DOT);
  if (result != 0)
    return result;

  result = check_next_token(TOKEN_STAR);
  if (result != 0)
    return result;

  result = check_next_token(TOKEN_EOL);
  if (result != 0)
    return result;

  //Fetch the next token to prepare for further parsing stages
  if (get_next_token(&current_token) != 0)
    return 1;

  return 0;
}

/*
 *Parses formal parameters: ( [id : Type (, id : Type)* [,] ] )
 */
static int parse_params(void) {
  int result;

  //Empty parameter list: ()
  if (current_token.type == TOKEN_RPAREN) {
    return 0;
  }

  while (1) {
    //Check parameter identifier
    if (current_token.type != TOKEN_ID)
      return 2;

    //Check ";"
    result = check_next_token(TOKEN_COLON);
    if (result != 0)
      return result;

    //Check parameter type
    if (get_next_token(&current_token) != 0)
      return 1;

    if (!is_type(current_token.type))
      return 2;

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
  if (!is_literal(current_token.type) && current_token.type != TOKEN_ID)
    return 2;

  //Relational operator
  if (get_next_token(&current_token) != 0)
    return 1;

  if (!is_relop(current_token.type))
    return 2;

  //Right operand
  if (get_next_token(&current_token) != 0)
    return 1;

  if (!is_literal(current_token.type) && current_token.type != TOKEN_ID)
    return 2;

  //Fetch token after condition ("do" or "then")
  if (get_next_token(&current_token) != 0)
    return 1;

  return 0;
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

  //Must end with EOL
  result = check_next_token(TOKEN_EOL);
  if (result != 0)
    return result;

  //Fetch first token of while body
  if (get_next_token(&current_token) != 0)
    return 1;

  while (current_token.type == TOKEN_EOL) {
    if (get_next_token(&current_token) != 0)
      return 1;
  }

  //Parse statements in while body
  while (is_statement_start (current_token.type)) {
    result = parse_statement();
    if (result != 0)
      return result;

    while (current_token.type == TOKEN_EOL) {
        if (get_next_token(&current_token) != 0)
          return 1;
    }
  }

  return 0;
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

  //Must end with EOL
  result = check_next_token(TOKEN_EOL);
  if (result != 0)
    return result;

  //Fetch first token of "then" body
  if (get_next_token(&current_token) != 0)
    return 1;

  while (current_token.type == TOKEN_EOL) {
    if (get_next_token(&current_token) != 0)
      return 1;
  }

  //Parse statements in "then" body
  while (is_statement_start(current_token.type)) {
    result = parse_statement();
    if (result != 0)
      return result;

    while (current_token.type == TOKEN_EOL) {
      if (get_next_token(&current_token) != 0)
        return 1;
    }
  }

  //Check mandatory "else" keyword
  if (current_token.type != TOKEN_KW_ELSE)
    return 2;

  //Must end with EOL
  result = check_next_token(TOKEN_EOL);
  if (result != 0)
    return result;

  //Fetch first token of "else" body
  if (get_next_token(&current_token) != 0)
    return 1;

  while (current_token.type == TOKEN_EOL) {
    if (get_next_token(&current_token) != 0)
      return 1;
  }

  //Parse statements in "else" body
  while (is_statement_start (current_token.type)) {
    result = parse_statement();
    if (result != 0)
      return result;

    while (current_token.type == TOKEN_EOL) {
      if (get_next_token(&current_token) != 0)
        return 1;
    }
  }

  return 0;
}

/*
 *Parses expression: term (arith_op term)*
 */
static int parse_expression(void) {
  int result;

  //Literal, variable or function call
  if (is_literal (current_token.type)) {
      if (get_next_token(&current_token) != 0)
        return 1;
    } else if (current_token.type == TOKEN_ID) {
      if (get_next_token(&current_token) != 0)
        return 1;

      //Check if it is a function call: id(args)
      if (current_token.type == TOKEN_LPAREN) {
        if (get_next_token(&current_token) != 0)
          return 1;

        result = parse_arguments();
        if (result != 0)
          return result;

        if (get_next_token(&current_token) != 0)
          return 1;
      }
    } else {
      return 2;
    }

  //Chained arithmetic operators (+, -, *, /) term
  while (is_arithmetic(current_token.type)) {
    if (get_next_token(&current_token) != 0)
      return 1;

    if (is_literal(current_token.type)) {
      if(get_next_token(&current_token) != 0)
        return 1;
    } else if (current_token.type == TOKEN_ID) {
      if (get_next_token(&current_token) != 0)
        return 1;

      if (current_token.type == TOKEN_LPAREN) {
        if (get_next_token(&current_token) != 0)
          return 1;

        result = parse_arguments();
        if (result != 0)
          return result;

        if (get_next_token(&current_token) != 0)
          return 1;
      }
    } else {
      return 2;
    }
  }

  return 0;
}

/*
 *Parses variable definition_ (val | var) id [: Type] = (literal | id)
 */
static int parse_var_def(void) {
  int result;

  //Check variable identifier
  result = check_next_token(TOKEN_ID);
  if (result != 0)
    return result;

  //Fetch next token to check for optional type or "="
  if (get_next_token(&current_token) != 0)
    return 1;

  //Optional type [: Type]
  if (current_token.type == TOKEN_COLON) {
      if (get_next_token(&current_token) != 0)
        return 1;

      if (!is_type(current_token.type))
        return 2;

    if (get_next_token(&current_token) != 0)
      return 1;
  }

  //Mandatory "="
  if (current_token.type != TOKEN_ASSIGN)
    return 2;

  //Fetch first token of expression
  if (get_next_token(&current_token) != 0)
    return 1;

  result = parse_expression();
  if (result != 0)
    return result;

  if (current_token.type != TOKEN_EOL)
    return 2;

  //Fetch next token for subsequent statements
  if (get_next_token(&current_token) != 0)
    return 1;

  return 0;
}

/*
 *Parses return statement: return [literal | id]
 */
static int parse_return(void) {
  int result;

  //Fetch token after "return"
  if (get_next_token(&current_token) != 0)
    return 1;

  //If there is an expression/value
  if (current_token.type != TOKEN_EOL) {
    result = parse_expression();
    if (result != 0)
      return result;

    if (current_token.type != TOKEN_EOL)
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
static int parse_arguments(void) {
  //Empty arguments list: ()
  if (current_token.type == TOKEN_RPAREN) {
    return 0;
  }

  while (1) {
    //Arguments must be literal or v variable identifier
    if (!is_literal (current_token.type) && current_token.type != TOKEN_ID)
      return 2;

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

  //Fetch token after identifier can be "=", "(", EOL (standalone expression)
  if (get_next_token(&current_token) != 0)
    return 1;

  if (current_token.type == TOKEN_ASSIGN) {
    //Assigment: id = expression (x = 42, x = i + 1, x = readInt())
    if (get_next_token(&current_token) != 0)
      return 1;

    result = parse_expression();
    if (result != 0)
      return result;

    //Statement must end with EOL
    if (current_token.type != TOKEN_EOL)
      return 2;

    if (get_next_token(&current_token) != 0)
      return 1;

    return 0;
  } else if (current_token.type == TOKEN_LPAREN) {
    //Standalone function call: id(args) print(result)
    if (get_next_token(&current_token) != 0)
      return 1;

    result = parse_arguments();
    if (result != 0)
      return result;

    //Statement must end with EOL
    result = check_next_token(TOKEN_EOL);
    if (result != 0)
      return result;

    if (get_next_token(&current_token) != 0)
      return 1;

    return 0;
  } else if (current_token.type == TOKEN_EOL) {
    //Standalone identifier expression (implicit return: result\n)
    if (get_next_token(&current_token) != 0)
      return 1;

    return 0;
  } else if (is_arithmetic(current_token.type)) {
    while (is_arithmetic(current_token.type)) {
      if (get_next_token(&current_token) != 0)
        return 1;

      if (is_literal(current_token.type)) {
        if (get_next_token(&current_token) != 0)
          return 1;
        } else if (current_token.type == TOKEN_ID) {
          if (get_next_token(&current_token) != 0)
            return 1;

          if (current_token.type == TOKEN_LPAREN) {
            if (get_next_token(&current_token) != 0)
              return 1;

            result = parse_arguments();
            if (result != 0)
              return result;

            if (get_next_token(&current_token) != 0)
              return 1;
          }
        } else {
          return 2;
        }
      }

    if (current_token.type != TOKEN_EOL)
      return 2;

    if (get_next_token(&current_token) != 0)
      return 1;

    return 0;
  }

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
  } else if (current_token.type == TOKEN_ID) {
    return parse_id_statement();
  } else if (current_token.type == TOKEN_KW_WHILE) {
    return parse_while();
  } else if (current_token.type == TOKEN_KW_IF) {
    return parse_if();
  } else if (is_literal(current_token.type)) {
      //Standalone literal expression (42 or ())
    int result = check_next_token(TOKEN_EOL);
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

      result = check_next_token(TOKEN_EOL);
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
int parse_function(void) {
  int result;

  //Check function identifier
  result = check_next_token(TOKEN_ID);
  if (result != 0)
    return result;

  //Check "("
  result = check_next_token(TOKEN_LPAREN);
  if (result != 0)
    return result;

  //Fetch first token inside parentheses
  if (get_next_token(&current_token) != 0)
    return 1;

  //Parse parameters
  result = parse_params();
  if (result != 0)
    return result;

  //Fetch next token to check for optional return type or "="
  if (get_next_token(&current_token) != 0)
    return 1;

  //Optional return type [: Type]
  if (current_token.type == TOKEN_COLON) {
      if (get_next_token(&current_token) != 0)
        return 1;

      if (!is_type(current_token.type))
        return 2;

      if (get_next_token(&current_token) != 0)
        return 1;
  }
  //Mandatory "="
  if (current_token.type != TOKEN_ASSIGN)
    return 2;

  //Fetch first token of function body
  if (get_next_token(&current_token) != 0)
    return 1;

  //Skip newlines before body statements
  while (current_token.type == TOKEN_EOL) {
      if (get_next_token(&current_token) != 0)
        return 1;
    }

  //Parse statements in function body
  while (is_statement_start(current_token.type)) {
    result = parse_statement();
    if (result != 0)
      return result;

    while (current_token.type == TOKEN_EOL) {
      if (get_next_token(&current_token) != 0)
        return 1;
    }
  }

  return 0;
}

int parse(void) {
  int result;
  int main_count = 0;

  if (get_next_token(&current_token) != 0) {
      return 1;
    }

  result = parse_prolog();
  if (result != 0) {
      return result;
    }

  //Main parser loop
  while (current_token.type != TOKEN_EOF) {
      if (current_token.type == TOKEN_EOL) {
          //skip empty lines
          if (get_next_token(&current_token) != 0) {
            return 1;
          }
      } else if (current_token.type == TOKEN_AT) {
          //Semantic error 4: multiple @main definitions
        if (main_count > 0)
            return 4;
        main_count++;

        //Must be followed by "main"
        result = check_next_token(TOKEN_ID);
        if (result != 0)
          return result;

        if (strcmp(current_token.text, "main") != 0)
          return 2;

        //Fetch next token (can be "def" directly or on the next line)
        if (get_next_token(&current_token) != 0)
          return 1;

        while (current_token.type == TOKEN_EOL) {
            if (get_next_token(&current_token) != 0)
              return 1;
          }

        if (current_token.type != TOKEN_KW_DEF)
          return 2;

        result = parse_function();
        if (result != 0)
          return result;
      } else if (current_token.type == TOKEN_KW_DEF) {
          result = parse_function();
        if (result != 0) {
            return result;
        }
      } else {
        return 2;
      }
  }

  //Semantic error 3: missing mandatory @main function
  if (main_count == 0)
    return 3;

  return 0;
}
