/* Project IFJ26, Author: Matúš Heldi (xheldim00) */

#include <stdio.h>
#include <string.h>
#include "parser.h"

// TODO: Replace with scanner.h
typedef  enum {
  TOKEN_KW_IMPORT,
  TOKEN_ID,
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

int parse(void) {
  int result;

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
      }

    //TODO: Parse functions and statements

    else {
        return 2;
    }
  }

  return 0;
}
