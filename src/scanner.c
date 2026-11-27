/**
 * @file scanner.c
 * @brief Lexical analyzer implementation for IFJ26 compiler
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#include "scanner.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dynamic_string.h"

#define MAX_INDENT_STACK 256

#define SCANNER_SUCCESS 0
#define LEXICAL_ERROR 1
#define SYNTAX_ERROR 2
#define INTERNAL_ERROR 99

/**
 * @brief Internal scanner state tracking line, column, parentheses depth, and
 * indentation
 */
static struct
{
  int indent_stack[MAX_INDENT_STACK];
  int indent_top;
  int dedents_pending;
  int paren_depth;
  int logical_line_indent;
  int line;
  int column;
  int prev_line_end_col;
  int saved_char;
  int unget_depth;
  bool at_line_start;
} scanner_state;

/**
 * @brief Reads one character from stdin (or 2nd-level lookahead slot) and
 * updates line/column.
 */
static int
next_char (void)
{
  int c;
  if (scanner_state.unget_depth == 2)
    {
      c = scanner_state.saved_char;
      scanner_state.unget_depth = 1;
    }
  else
    {
      c = getchar ();
      if (scanner_state.unget_depth == 1)
        {
          scanner_state.unget_depth = 0;
        }
    }

  if (c == '\n')
    {
      scanner_state.prev_line_end_col = scanner_state.column;
      scanner_state.line++;
      scanner_state.column = 1;
    }
  else if (c != EOF)
    {
      scanner_state.column++;
    }
  return c;
}

/**
 * @brief Pushes one character back onto stdin (with a fallback slot for 2-char
 * lookahead) and restores line and column counters.
 */
static void
unget_char (int c)
{
  if (c == EOF)
    {
      return;
    }

  if (scanner_state.unget_depth == 0)
    {
      ungetc (c, stdin);
      scanner_state.unget_depth = 1;
    }
  else
    {
      scanner_state.saved_char = c;
      scanner_state.unget_depth = 2;
    }

  if (c == '\n')
    {
      scanner_state.line--;
      scanner_state.column = scanner_state.prev_line_end_col;
    }
  else
    {
      scanner_state.column--;
    }
}

/**
 * @brief Initializes a valueless token (operators, keywords, punctuation) and
 * zeroes its payload.
 */

static void
init_token (Token *token, TokenType type, int line, int column)
{
  token->type = type;
  token->value.int_val = 0;
  token->line = line;
  token->column = column;
}

/**
 * @brief Skips a single-line comment ('//' already read) until newline or EOF.
 */
static void
skip_line_comment (void)
{
  int c;
  while ((c = next_char ()) != EOF && c != '\n')
    {
      // Ignore characters inside line comment
    }
  if (c == '\n')
    {
      unget_char (c);
    }
}

/**
 * @brief Skips a nested block comment, opening slash-star already read.
 * Sets @p had_newline to true if the comment contained at least one '\n'.
 *
 * @return 0 on success, or 1 (LEXICAL_ERROR) if EOF is reached before closing.
 */
static int
skip_block_comment (bool *had_newline)
{
  if (had_newline != NULL)
    {
      *had_newline = false;
    }

  int depth = 1;
  while (depth > 0)
    {
      int c = next_char ();
      if (c == EOF)
        {
          return LEXICAL_ERROR;
        }
      if (c == '\n' && had_newline != NULL)
        {
          *had_newline = true;
        }
      if (c == '/')
        {
          int next = next_char ();
          if (next == '*')
            {
              depth++;
            }
          else
            {
              unget_char (next);
            }
        }
      else if (c == '*')
        {
          int next = next_char ();
          if (next == '/')
            {
              depth--;
            }
          else
            {
              unget_char (next);
            }
        }
    }
  return SCANNER_SUCCESS;
}

/**
 * @brief Checks that only horizontal whitespace and further comments precede
 * '\n' or EOF after a multiline block comment. Leaves '\n' or EOF in the
 * stream.
 */
/* AI-assisted. Prompt: "after a multiline block comment make sure only spaces
 * or more comments come before newline or EOF, otherwise return lexical error
 * 1" */
static int
expect_eol_after_multiline_comment (void)
{
  for (;;)
    {
      int c = next_char ();
      if (c == ' ' || c == '\t' || c == '\r')
        {
          continue;
        }
      if (c == '\n' || c == EOF)
        {
          unget_char (c);
          return SCANNER_SUCCESS;
        }
      if (c == '/')
        {
          int next = next_char ();
          if (next == '/')
            {
              skip_line_comment ();
              continue;
            }
          if (next == '*')
            {
              int err = skip_block_comment (NULL);
              if (err != SCANNER_SUCCESS)
                {
                  return err;
                }
              continue;
            }
          unget_char (next);
          unget_char (c);
          return LEXICAL_ERROR;
        }
      unget_char (c);
      return LEXICAL_ERROR;
    }
}

/**
 * @brief Checks indentation on continuation lines inside parentheses.
 * Continuation lines must be indented strictly more than the start of the
 * logical line (a standalone closing ')' aligned with the logical line start
 * is allowed).
 */
/* AI-assisted. Prompt: "check indentation on wrapped lines inside parentheses
 * leading tab should return error 1 and not enough spaces should return syntax
 * error 2 unless it's just the closing paren" */
static int
check_paren_continuation_indent (void)
{
  int indent_cols = 0;
  bool has_leading_tab = false;
  bool seen_block_comment = false;

  for (;;)
    {
      int c = next_char ();

      if (c == ' ')
        {
          if (!seen_block_comment)
            {
              indent_cols++;
            }
        }
      else if (c == '\t')
        {
          if (!seen_block_comment)
            {
              has_leading_tab = true;
              indent_cols++;
            }
        }
      else if (c == '\r')
        {
          continue;
        }
      else if (c == '\n')
        {
          indent_cols = 0;
          has_leading_tab = false;
          seen_block_comment = false;
        }
      else if (c == '/')
        {
          int next = next_char ();
          if (next == '/')
            {
              skip_line_comment ();
            }
          else if (next == '*')
            {
              bool had_nl = false;
              int err = skip_block_comment (&had_nl);
              if (err != SCANNER_SUCCESS)
                {
                  return err;
                }
              if (had_nl)
                {
                  err = expect_eol_after_multiline_comment ();
                  if (err != SCANNER_SUCCESS)
                    {
                      return err;
                    }
                }
              seen_block_comment = true;
            }
          else
            {
              unget_char (next);
              unget_char (c);
              break;
            }
        }
      else if (c == EOF)
        {
          unget_char (c);
          return SCANNER_SUCCESS;
        }
      else
        {
          unget_char (c);
          if (has_leading_tab)
            {
              return LEXICAL_ERROR;
            }
          if (c == ')')
            {
              if (indent_cols < scanner_state.logical_line_indent)
                {
                  return SYNTAX_ERROR;
                }
            }
          else if (indent_cols <= scanner_state.logical_line_indent)
            {
              return SYNTAX_ERROR;
            }
          return SCANNER_SUCCESS;
        }
    }

  if (has_leading_tab)
    {
      return LEXICAL_ERROR;
    }
  if (indent_cols <= scanner_state.logical_line_indent)
    {
      return SYNTAX_ERROR;
    }
  return SCANNER_SUCCESS;
}

/**
 * @brief Checks leading spaces at the start of a line and emits INDENT or
 * DEDENT tokens. Blank lines and comment-only lines are ignored without
 * changing indentation.
 */
static int
handle_line_indentation (Token *token, bool *emitted)
{
  *emitted = false;
  int indent_cols = 0;
  bool has_leading_tab = false;
  bool seen_block_comment = false;
  int line_start = scanner_state.line;

  for (;;)
    {
      int c = next_char ();

      if (c == ' ')
        {
          if (!seen_block_comment)
            {
              indent_cols++;
            }
        }
      else if (c == '\t')
        {
          if (!seen_block_comment)
            {
              has_leading_tab = true;
              indent_cols++;
            }
        }
      else if (c == '\r')
        {
          continue;
        }
      else if (c == '\n')
        {
          // Blank or comment-only line: reset count and move to the next line
          indent_cols = 0;
          has_leading_tab = false;
          seen_block_comment = false;
          line_start = scanner_state.line;
        }
      else if (c == '/')
        {
          int next = next_char ();
          if (next == '/')
            {
              skip_line_comment ();
            }
          else if (next == '*')
            {
              bool had_nl = false;
              int err = skip_block_comment (&had_nl);
              if (err != SCANNER_SUCCESS)
                {
                  return err;
                }
              if (had_nl)
                {
                  err = expect_eol_after_multiline_comment ();
                  if (err != SCANNER_SUCCESS)
                    {
                      return err;
                    }
                }
              seen_block_comment = true;
            }
          else
            {
              unget_char (next);
              unget_char (c);
              break;
            }
        }
      else if (c == EOF)
        {
          scanner_state.at_line_start = false;
          unget_char (c);
          return SCANNER_SUCCESS;
        }
      else
        {
          unget_char (c);
          break;
        }
    }

  scanner_state.at_line_start = false;

  if (has_leading_tab)
    {
      return LEXICAL_ERROR;
    }

  scanner_state.logical_line_indent = indent_cols;

  int current_indent = scanner_state.indent_stack[scanner_state.indent_top];

  if (indent_cols > current_indent)
    {
      if (scanner_state.indent_top + 1 >= MAX_INDENT_STACK)
        {
          return INTERNAL_ERROR;
        }
      scanner_state.indent_stack[++scanner_state.indent_top] = indent_cols;
      init_token (token, TOKEN_INDENT, line_start, 1);
      *emitted = true;
      return SCANNER_SUCCESS;
    }

  if (indent_cols < current_indent)
    {
      while (scanner_state.indent_top > 0
             && scanner_state.indent_stack[scanner_state.indent_top]
                    > indent_cols)
        {
          scanner_state.indent_top--;
          scanner_state.dedents_pending++;
        }

      if (scanner_state.indent_stack[scanner_state.indent_top] != indent_cols)
        {
          return LEXICAL_ERROR;
        }

      scanner_state.dedents_pending--;
      init_token (token, TOKEN_DEDENT, line_start, 1);
      *emitted = true;
      return SCANNER_SUCCESS;
    }

  return SCANNER_SUCCESS;
}

/**
 * @brief Keyword and built-in type lookup table.
 */
static const struct
{
  const char *word;
  TokenType type;
} keywords[] = {
  { "def", TOKEN_KW_DEF },         { "if", TOKEN_KW_IF },
  { "then", TOKEN_KW_THEN },       { "else", TOKEN_KW_ELSE },
  { "while", TOKEN_KW_WHILE },     { "do", TOKEN_KW_DO },
  { "val", TOKEN_KW_VAL },         { "var", TOKEN_KW_VAR },
  { "return", TOKEN_KW_RETURN },   { "import", TOKEN_KW_IMPORT },
  { "Int", TOKEN_TYPE_INT },       { "Double", TOKEN_TYPE_DOUBLE },
  { "String", TOKEN_TYPE_STRING }, { "Unit", TOKEN_TYPE_UNIT },
};

/**
 * @brief True for ASCII letters and underscore (valid first char of an
 * identifier).
 */
static bool
is_ident_start (int c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

/**
 * @brief True for ASCII letters, digits, and underscore (valid inner
 * identifier char).
 */
static bool
is_ident_char (int c)
{
  return is_ident_start (c) || (c >= '0' && c <= '9');
}

/**
 * @brief Reads identifier characters into @p ds, starting with @p first.
 * Stops at the first non-identifier character and pushes it back.
 *
 * @return 0 on success, 99 on allocation failure.
 */
static int
read_ident_chars (DynamicString *ds, int first)
{
  if (ds_append_char (ds, (char)first) != DS_SUCCESS)
    {
      return INTERNAL_ERROR;
    }

  int c;
  while (is_ident_char (c = next_char ()))
    {
      if (ds_append_char (ds, (char)c) != DS_SUCCESS)
        {
          return INTERNAL_ERROR;
        }
    }
  unget_char (c);
  return SCANNER_SUCCESS;
}

/**
 * @brief Scans an identifier or keyword whose first character is @p first.
 *
 * @return 0 on success, 1 for a standalone '_', 99 on allocation failure.
 */
static int
scan_identifier (Token *token, int first, int line, int column)
{
  DynamicString ds;
  if (ds_init (&ds) != DS_SUCCESS)
    {
      return INTERNAL_ERROR;
    }

  int err = read_ident_chars (&ds, first);
  if (err != SCANNER_SUCCESS)
    {
      ds_free (&ds);
      return err;
    }

  // A lone '_' is not a valid identifier
  if (strcmp (ds.data, "_") == 0)
    {
      ds_free (&ds);
      return LEXICAL_ERROR;
    }

  size_t kw_count = sizeof (keywords) / sizeof (keywords[0]);
  for (size_t i = 0; i < kw_count; i++)
    {
      if (strcmp (ds.data, keywords[i].word) == 0)
        {
          ds_free (&ds);
          init_token (token, keywords[i].type, line, column);
          return SCANNER_SUCCESS;
        }
    }

  init_token (token, TOKEN_IDENTIFIER, line, column);
  token->value.str_val = ds_take (&ds);
  return SCANNER_SUCCESS;
}

/**
 * @brief Scans an annotation ('@' already read). Only '@main' is valid.
 *
 * @return 0 on success, 1 for any other annotation, 99 on allocation failure.
 */
static int
scan_annotation (Token *token, int line, int column)
{
  int c = next_char ();
  if (!is_ident_start (c))
    {
      unget_char (c);
      return LEXICAL_ERROR;
    }

  DynamicString ds;
  if (ds_init (&ds) != DS_SUCCESS)
    {
      return INTERNAL_ERROR;
    }

  int err = read_ident_chars (&ds, c);
  if (err != SCANNER_SUCCESS)
    {
      ds_free (&ds);
      return err;
    }

  bool is_main = strcmp (ds.data, "main") == 0;
  ds_free (&ds);

  if (!is_main)
    {
      return LEXICAL_ERROR;
    }

  init_token (token, TOKEN_MAIN_ANNOTATION, line, column);
  return SCANNER_SUCCESS;
}

/**
 * @brief True for ASCII decimal digits.
 */
static bool
is_digit (int c)
{
  return c >= '0' && c <= '9';
}

/**
 * @brief Reads a run of digits into @p ds. Underscores are allowed only
 * strictly between two digits and are not copied into @p ds.
 *
 * @return 0 on success, 1 if the run is empty or an underscore is misplaced,
 *         99 on allocation failure.
 */
/* AI-assisted. Prompt: "read digits into DynamicString and allow underscores
 * only between two digits, skip saving the underscores into the buffer" */
static int
read_digit_run (DynamicString *ds)
{
  int c = next_char ();
  if (!is_digit (c))
    {
      unget_char (c);
      return LEXICAL_ERROR;
    }

  for (;;)
    {
      if (ds_append_char (ds, (char)c) != DS_SUCCESS)
        {
          return INTERNAL_ERROR;
        }

      c = next_char ();
      if (c == '_')
        {
          // One or more '_' characters must be followed by a digit
          while (c == '_')
            {
              c = next_char ();
            }
          if (!is_digit (c))
            {
              unget_char (c);
              return LEXICAL_ERROR;
            }
        }
      else if (!is_digit (c))
        {
          unget_char (c);
          return SCANNER_SUCCESS;
        }
    }
}

/**
 * @brief Scans an Int or Double literal whose first character is @p first (a
 * digit or '.').
 *
 * A number is made of up to 4 parts:
 *   1. Integer part  (optional if '.' + digits follow)  e.g. 42, 1_000
 *   2. Fraction      (optional; required if part 1 omitted)  '.' + digits,
 * e.g. .5
 *   3. Exponent      (optional)  'e'/'E', optional '+'/'-', digits, e.g. e-3
 *   4. Suffix        (optional)  'd' or 'D'
 *
 * Only part 1         -> Int     (42, 1_000)
 * Any of parts 2-4    -> Double  (3.14, .5, 1e3, 1.5e-3, 2d)
 *
 * @return 0 on success, 1 on malformed number, 99 on allocation failure.
 */
static int
scan_number (Token *token, int first, int line, int column)
{
  DynamicString ds;
  if (ds_init (&ds) != DS_SUCCESS)
    {
      return INTERNAL_ERROR;
    }

  bool is_double = false;
  int c;
  int err;

  if (first == '.')
    {
      // Leading-dot Double literal (e.g. .5, .25e-2, .5d)
      is_double = true;
      if (ds_append_char (&ds, '0') != DS_SUCCESS
          || ds_append_char (&ds, '.') != DS_SUCCESS)
        {
          ds_free (&ds);
          return INTERNAL_ERROR;
        }
      err = read_digit_run (&ds);
      if (err != SCANNER_SUCCESS)
        {
          ds_free (&ds);
          return err;
        }
      c = next_char ();
    }
  else
    {
      // Integer part (re-read the first digit so read_digit_run sees it)
      unget_char (first);
      err = read_digit_run (&ds);
      if (err != SCANNER_SUCCESS)
        {
          ds_free (&ds);
          return err;
        }

      // Leading zeros are not allowed (e.g. "05", "0_0")
      if (ds.data[0] == '0' && ds.length > 1)
        {
          ds_free (&ds);
          return LEXICAL_ERROR;
        }

      c = next_char ();

      // Fractional part: '.' must be followed by a digit
      if (c == '.')
        {
          is_double = true;
          if (ds_append_char (&ds, '.') != DS_SUCCESS)
            {
              ds_free (&ds);
              return INTERNAL_ERROR;
            }
          err = read_digit_run (&ds);
          if (err != SCANNER_SUCCESS)
            {
              ds_free (&ds);
              return err;
            }
          c = next_char ();
        }
    }

  // Exponent: 'e' or 'E', optional sign, then at least one digit
  if (c == 'e' || c == 'E')
    {
      is_double = true;
      if (ds_append_char (&ds, 'e') != DS_SUCCESS)
        {
          ds_free (&ds);
          return INTERNAL_ERROR;
        }
      c = next_char ();
      if (c == '+' || c == '-')
        {
          if (ds_append_char (&ds, (char)c) != DS_SUCCESS)
            {
              ds_free (&ds);
              return INTERNAL_ERROR;
            }
        }
      else
        {
          unget_char (c);
        }
      err = read_digit_run (&ds);
      if (err != SCANNER_SUCCESS)
        {
          ds_free (&ds);
          return err;
        }
      c = next_char ();
    }

  // Optional Double suffix
  if (c == 'd' || c == 'D')
    {
      is_double = true;
      c = next_char ();
    }

  // A number must not run directly into an identifier or another dot (e.g.
  // "12abc", "1.2.3", "2e0.01")
  if (is_ident_char (c) || c == '.')
    {
      ds_free (&ds);
      return LEXICAL_ERROR;
    }
  unget_char (c);

  errno = 0;
  if (is_double)
    {
      double value = strtod (ds.data, NULL);
      if (errno == ERANGE)
        {
          ds_free (&ds);
          return LEXICAL_ERROR;
        }
      init_token (token, TOKEN_LIT_DOUBLE, line, column);
      token->value.double_val = value;
    }
  else
    {
      long long value = strtoll (ds.data, NULL, 10);
      if (errno == ERANGE)
        {
          ds_free (&ds);
          return LEXICAL_ERROR;
        }
      init_token (token, TOKEN_LIT_INT, line, column);
      token->value.int_val = (int64_t)value;
    }

  ds_free (&ds);
  return SCANNER_SUCCESS;
}

/**
 * @brief Reads one escape sequence (the backslash is already read) and
 * appends the resulting character to @p ds.
 *
 * Supported: \"  \\  \n  \r  \t
 *
 * @return 0 on success, 1 on unknown/invalid escape, 99 on allocation failure.
 */
static int
read_escape (DynamicString *ds)
{
  int c = next_char ();
  char result;

  switch (c)
    {
    case '"':
      result = '"';
      break;
    case '\\':
      result = '\\';
      break;
    case 'n':
      result = '\n';
      break;
    case 'r':
      result = '\r';
      break;
    case 't':
      result = '\t';
      break;
    default:
      return LEXICAL_ERROR;
    }

  if (ds_append_char (ds, result) != DS_SUCCESS)
    {
      return INTERNAL_ERROR;
    }
  return SCANNER_SUCCESS;
}

/**
 * @brief Reads the body of a single-line string "..." (opening quote already
 * read). Escape sequences are processed. A raw newline or EOF before the
 * closing quote is an error.
 *
 * @return 0 on success, 1 on lexical error, 99 on allocation failure.
 */
static int
read_single_line_string (DynamicString *ds)
{
  for (;;)
    {
      int c = next_char ();

      if (c == EOF || c == '\n')
        {
          return LEXICAL_ERROR;
        }
      if (c == '"')
        {
          return SCANNER_SUCCESS;
        }
      if (c == '\\')
        {
          int err = read_escape (ds);
          if (err != SCANNER_SUCCESS)
            {
              return err;
            }
          continue;
        }
      if (ds_append_char (ds, (char)c) != DS_SUCCESS)
        {
          return INTERNAL_ERROR;
        }
    }
}

/**
 * @brief Reads the body of a multiline string """...""" (opening quotes
 * already read). Content is raw: newlines are kept and escape sequences are
 * NOT processed.
 *
 * The string ends at the LAST three quotes of a run of 3 or more quotes,
 * so """a""""" gives the value: a""
 *
 * @return 0 on success, 1 if EOF is reached before closing, 99 on allocation
 * failure.
 */
/* AI-assisted. Prompt: "handle raw multiline strings with triple quotes where
 * 4+ quotes in a row keep the extra quotes inside the string and close on the
 * last 3" */
static int
read_multiline_string (DynamicString *ds)
{
  int c = next_char ();

  for (;;)
    {
      if (c == EOF)
        {
          return LEXICAL_ERROR;
        }

      if (c == '"')
        {
          // Count how many quotes are in a row
          int quotes = 0;
          while (c == '"')
            {
              quotes++;
              c = next_char ();
            }

          // Fewer than 3 quotes are part of the content;
          // with 3 or more, the last 3 close the string
          int content_quotes = (quotes >= 3) ? quotes - 3 : quotes;
          for (int i = 0; i < content_quotes; i++)
            {
              if (ds_append_char (ds, '"') != DS_SUCCESS)
                {
                  return INTERNAL_ERROR;
                }
            }

          if (quotes >= 3)
            {
              unget_char (c);
              return SCANNER_SUCCESS;
            }
          continue; // c already holds the next character to process
        }

      if (ds_append_char (ds, (char)c) != DS_SUCCESS)
        {
          return INTERNAL_ERROR;
        }
      c = next_char ();
    }
}

/**
 * @brief Scans a string literal (first '"' already read).
 *
 * Decides between three cases by looking at the next characters:
 *   ""      -> empty string
 *   """...  -> multiline raw string
 *   "...    -> single-line string with escape sequences
 *
 * @return 0 on success, 1 on lexical error, 99 on allocation failure.
 */
static int
scan_string (Token *token, int line, int column)
{
  DynamicString ds;
  if (ds_init (&ds) != DS_SUCCESS)
    {
      return INTERNAL_ERROR;
    }

  int err;
  int second = next_char ();

  if (second != '"')
    {
      // "...  -> single-line string
      unget_char (second);
      err = read_single_line_string (&ds);
    }
  else
    {
      int third = next_char ();
      if (third == '"')
        {
          // """...  -> multiline string
          err = read_multiline_string (&ds);
        }
      else
        {
          // ""  -> empty string
          unget_char (third);
          err = SCANNER_SUCCESS;
        }
    }

  if (err != SCANNER_SUCCESS)
    {
      ds_free (&ds);
      return err;
    }

  init_token (token, TOKEN_LIT_STRING, line, column);
  token->value.str_val = ds_take (&ds);
  return SCANNER_SUCCESS;
}

void
scanner_init (void)
{
  scanner_state.indent_stack[0] = 0;
  scanner_state.indent_top = 0;
  scanner_state.dedents_pending = 0;
  scanner_state.paren_depth = 0;
  scanner_state.logical_line_indent = 0;
  scanner_state.line = 1;
  scanner_state.column = 1;
  scanner_state.prev_line_end_col = 1;
  scanner_state.saved_char = EOF;
  scanner_state.unget_depth = 0;
  scanner_state.at_line_start = true;
}

int
get_next_token (Token *token)
{
  if (token == NULL)
    {
      return INTERNAL_ERROR;
    }

  if (scanner_state.dedents_pending > 0)
    {
      scanner_state.dedents_pending--;
      init_token (token, TOKEN_DEDENT, scanner_state.line, 1);
      return SCANNER_SUCCESS;
    }

  for (;;)
    {
      if (scanner_state.at_line_start && scanner_state.paren_depth == 0)
        {
          bool emitted = false;
          int err = handle_line_indentation (token, &emitted);
          if (err != SCANNER_SUCCESS)
            {
              return err;
            }
          if (emitted)
            {
              return SCANNER_SUCCESS;
            }
        }

      int tok_line = scanner_state.line;
      int tok_col = scanner_state.column;
      int c = next_char ();

      if (c == ' ' || c == '\t' || c == '\r')
        {
          continue;
        }

      if (c == '\n')
        {
          if (scanner_state.paren_depth > 0)
            {
              int err = check_paren_continuation_indent ();
              if (err != SCANNER_SUCCESS)
                {
                  return err;
                }
              continue;
            }
          scanner_state.at_line_start = true;
          init_token (token, TOKEN_NEWLINE, tok_line, tok_col);
          return SCANNER_SUCCESS;
        }

      if (c == EOF)
        {
          if (scanner_state.indent_top > 0)
            {
              while (scanner_state.indent_top > 0)
                {
                  scanner_state.indent_top--;
                  scanner_state.dedents_pending++;
                }
              scanner_state.dedents_pending--;
              init_token (token, TOKEN_DEDENT, tok_line, tok_col);
              return SCANNER_SUCCESS;
            }
          init_token (token, TOKEN_EOF, tok_line, tok_col);
          return SCANNER_SUCCESS;
        }

      if (is_ident_start (c))
        {
          return scan_identifier (token, c, tok_line, tok_col);
        }

      if (c == '@')
        {
          return scan_annotation (token, tok_line, tok_col);
        }

      if (is_digit (c))
        {
          return scan_number (token, c, tok_line, tok_col);
        }

      if (c == '"')
        {
          return scan_string (token, tok_line, tok_col);
        }

      switch (c)
        {
        case '+':
          init_token (token, TOKEN_PLUS, tok_line, tok_col);
          return SCANNER_SUCCESS;
        case '-':
          init_token (token, TOKEN_MINUS, tok_line, tok_col);
          return SCANNER_SUCCESS;
        case '*':
          init_token (token, TOKEN_MUL, tok_line, tok_col);
          return SCANNER_SUCCESS;
        case '/':
          {
            int next = next_char ();
            if (next == '/')
              {
                skip_line_comment ();
                continue;
              }
            if (next == '*')
              {
                bool had_nl = false;
                int err = skip_block_comment (&had_nl);
                if (err != SCANNER_SUCCESS)
                  {
                    return err;
                  }
                if (had_nl)
                  {
                    err = expect_eol_after_multiline_comment ();
                    if (err != SCANNER_SUCCESS)
                      {
                        return err;
                      }
                  }
                continue;
              }
            unget_char (next);
            init_token (token, TOKEN_DIV, tok_line, tok_col);
            return SCANNER_SUCCESS;
          }
        case '(':
          scanner_state.paren_depth++;
          init_token (token, TOKEN_LPAREN, tok_line, tok_col);
          return SCANNER_SUCCESS;
        case ')':
          if (scanner_state.paren_depth > 0)
            {
              scanner_state.paren_depth--;
            }
          init_token (token, TOKEN_RPAREN, tok_line, tok_col);
          return SCANNER_SUCCESS;
        case ':':
          init_token (token, TOKEN_COLON, tok_line, tok_col);
          return SCANNER_SUCCESS;
        case ',':
          init_token (token, TOKEN_COMMA, tok_line, tok_col);
          return SCANNER_SUCCESS;
        case '.':
          {
            int next = next_char ();
            unget_char (next);
            if (is_digit (next))
              {
                return scan_number (token, '.', tok_line, tok_col);
              }
            init_token (token, TOKEN_DOT, tok_line, tok_col);
            return SCANNER_SUCCESS;
          }
        case ';':
          init_token (token, TOKEN_SEMICOLON, tok_line, tok_col);
          return SCANNER_SUCCESS;
        case '=':
          {
            int next = next_char ();
            if (next == '=')
              {
                init_token (token, TOKEN_EQ, tok_line, tok_col);
              }
            else
              {
                unget_char (next);
                init_token (token, TOKEN_ASSIGN, tok_line, tok_col);
              }
            return SCANNER_SUCCESS;
          }
        case '!':
          {
            int next = next_char ();
            if (next == '=')
              {
                init_token (token, TOKEN_NEQ, tok_line, tok_col);
                return SCANNER_SUCCESS;
              }
            unget_char (next);
            return LEXICAL_ERROR;
          }
        case '<':
          {
            int next = next_char ();
            if (next == '=')
              {
                init_token (token, TOKEN_LTE, tok_line, tok_col);
              }
            else
              {
                unget_char (next);
                init_token (token, TOKEN_LT, tok_line, tok_col);
              }
            return SCANNER_SUCCESS;
          }
        case '>':
          {
            int next = next_char ();
            if (next == '=')
              {
                init_token (token, TOKEN_GTE, tok_line, tok_col);
              }
            else
              {
                unget_char (next);
                init_token (token, TOKEN_GT, tok_line, tok_col);
              }
            return SCANNER_SUCCESS;
          }
        default:
          return LEXICAL_ERROR;
        }
    }
}

void
token_free (Token *token)
{
  if (token == NULL)
    {
      return;
    }

  if (token->type == TOKEN_IDENTIFIER || token->type == TOKEN_LIT_STRING)
    {
      free (token->value.str_val);
      token->value.str_val = NULL;
    }

  token->type = TOKEN_NONE;
  token->value.int_val = 0;
  token->line = 0;
  token->column = 0;
}

/* AI-assisted. Prompt: "write a switch in token_type_to_string that returns
 * the string name for every TokenType enum value" */
const char *
token_type_to_string (TokenType type)
{
  switch (type)
    {
    case TOKEN_NONE:
      return "TOKEN_NONE";
    case TOKEN_EOF:
      return "TOKEN_EOF";
    case TOKEN_NEWLINE:
      return "TOKEN_NEWLINE";
    case TOKEN_INDENT:
      return "TOKEN_INDENT";
    case TOKEN_DEDENT:
      return "TOKEN_DEDENT";
    case TOKEN_MAIN_ANNOTATION:
      return "TOKEN_MAIN_ANNOTATION";

    case TOKEN_KW_DEF:
      return "TOKEN_KW_DEF";
    case TOKEN_KW_IF:
      return "TOKEN_KW_IF";
    case TOKEN_KW_THEN:
      return "TOKEN_KW_THEN";
    case TOKEN_KW_ELSE:
      return "TOKEN_KW_ELSE";
    case TOKEN_KW_WHILE:
      return "TOKEN_KW_WHILE";
    case TOKEN_KW_DO:
      return "TOKEN_KW_DO";
    case TOKEN_KW_VAL:
      return "TOKEN_KW_VAL";
    case TOKEN_KW_VAR:
      return "TOKEN_KW_VAR";
    case TOKEN_KW_RETURN:
      return "TOKEN_KW_RETURN";
    case TOKEN_KW_IMPORT:
      return "TOKEN_KW_IMPORT";

    case TOKEN_TYPE_INT:
      return "TOKEN_TYPE_INT";
    case TOKEN_TYPE_DOUBLE:
      return "TOKEN_TYPE_DOUBLE";
    case TOKEN_TYPE_STRING:
      return "TOKEN_TYPE_STRING";
    case TOKEN_TYPE_UNIT:
      return "TOKEN_TYPE_UNIT";

    case TOKEN_IDENTIFIER:
      return "TOKEN_IDENTIFIER";
    case TOKEN_LIT_INT:
      return "TOKEN_LIT_INT";
    case TOKEN_LIT_DOUBLE:
      return "TOKEN_LIT_DOUBLE";
    case TOKEN_LIT_STRING:
      return "TOKEN_LIT_STRING";

    case TOKEN_ASSIGN:
      return "TOKEN_ASSIGN";
    case TOKEN_PLUS:
      return "TOKEN_PLUS";
    case TOKEN_MINUS:
      return "TOKEN_MINUS";
    case TOKEN_MUL:
      return "TOKEN_MUL";
    case TOKEN_DIV:
      return "TOKEN_DIV";

    case TOKEN_EQ:
      return "TOKEN_EQ";
    case TOKEN_NEQ:
      return "TOKEN_NEQ";
    case TOKEN_LT:
      return "TOKEN_LT";
    case TOKEN_LTE:
      return "TOKEN_LTE";
    case TOKEN_GT:
      return "TOKEN_GT";
    case TOKEN_GTE:
      return "TOKEN_GTE";

    case TOKEN_LPAREN:
      return "TOKEN_LPAREN";
    case TOKEN_RPAREN:
      return "TOKEN_RPAREN";
    case TOKEN_COLON:
      return "TOKEN_COLON";
    case TOKEN_COMMA:
      return "TOKEN_COMMA";
    case TOKEN_DOT:
      return "TOKEN_DOT";
    case TOKEN_SEMICOLON:
      return "TOKEN_SEMICOLON";

    default:
      return "TOKEN_UNKNOWN";
    }
}
