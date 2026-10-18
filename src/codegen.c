//
// Created by slpet on 10/18/2026.
//

#include "codegen.h"
#include <string.h>
#include <stdio.h>

void gen_header(void)
{
  printf(".IFJcode26\n");
}

// pomocna funkcia-prevedie medzery a specialne znaky na \xyz format
void print_escaped_string(const char *str)
{
  if (str == NULL) return;

  for (int i = 0; str[i] != '\0'; i++)
    {
      unsigned char c = str[i];

      if (c <= 32 || c == 35 || c == 92)
        {
          printf("\\%03d", c);
        }
      else
        {
          printf("%c", c);
        }
    }
}

// PRACA S RAMCAMI
void gen_createframe(void)
{
  printf("CREATEFRAME\n");
}

void gen_pushframe(void)
{
  printf("PUSHFRAME\n");
}

void gen_popframe(void)
{
  printf("POPFRAME\n");
}

void gen_defvar(const char *frame, const char *name)
{
  printf("DEFVAR %s@%s\n", frame, name);
}

void gen_call(const char *label_name)
{
  printf("CALL %s\n", label_name);
}

void gen_return(void)
{
  printf("RETURN\n");
}


// INSTRUKCIE MOVE
void gen_move_var(const char *dest_frame, const char *dest_name, const char *src_frame, const char *src_name)
{
  printf("MOVE %s@%s %s@%s\n", dest_frame, dest_name, src_frame, src_name);
}

void gen_move_int(const char *dest_frame, const char *dest_name, int value)
{
  printf("MOVE %s@%s int@%d\n", dest_frame, dest_name, value);
}

void gen_move_float(const char *dest_frame, const char *dest_name, double value)
{
  //float sa tu vypisuje hexadecimalne pomocou %a
  printf("MOVE %s@%s float@%a\n", dest_frame, dest_name, value);
}

void gen_move_string(const char *dest_frame, const char *dest_name, const char *value)
{
  printf("MOVE %s@%s string@\n", dest_frame, dest_name);
  print_escaped_string(value);
  printf("\n");
}

void gen_move_bool(const char *dest_frame, const char *dest_name, bool value)
{
  printf("MOVE %s@%s bool@%s\n", dest_frame, dest_name, value ? "true" : "false");
}

void gen_move_nil(const char *dest_frame, const char *dest_name)
{
  printf("MOVE %s@%s nil@nil\n", dest_frame, dest_name);
}
