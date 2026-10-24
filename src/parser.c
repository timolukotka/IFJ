/* Project IFJ26, Author: Matúš Heldi (xheldim00) */

#include <stdio.h>
#include <string.h>
#include "parser.h"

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

static Token current_token;

int get_next_token(Token *token);

int check_next_token(Token expected_type) {
  if (get_next_token(&current_token) != 0) {
      return 1;
    }

  if (current_token.type != expected_type) {
      return 2;
    }
  return 0;
}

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

  if (get_next_token(&current_token) != 0)
    return 1;

  return 0;
}