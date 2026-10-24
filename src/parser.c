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

int parse_prolog(void) {
  if (current_token.type != TOKEN_KW_IMPORT) {
      return 2;
    }
  if (get_next_token(&current_token) != 0) {
      return 1;
    }
  if (current_token.type != TOKEN_ID) {
      return 2;
    }
  if (strcmp(current_token.text, "ifj26") != 0) {
      return 2;
    }
  if (get_next_token(&current_token) != 0) {
      return 1;
    }
  if (current_token.type != TOKEN_DOT) {
      return 2;
    }
  if (get_next_token(&current_token) != 0) {
      return 1;
    }
  if (current_token.type != TOKEN_STAR) {
      return 2;
    }
  if (get_next_token(&current_token) != 0) {
      return 1;
    }
  if (current_token.type != TOKEN_EOL) {
      return 2;
    }
  if (get_next_token(&current_token) != 0) {
      return 1;
    }
  return 0;
}