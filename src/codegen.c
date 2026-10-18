//
// Created by slpet on 10/18/2026.
//

#include "codegen.h"


void gen_header(void)
{
  printf(".IFJcode26\n");
}

void gen_var_def(const char *var_name)
{
  printf("DEFVAR GF@%s\n", var_name);
}

void gen_write_var(const char *var_name) {
  printf("WRITE GF@%s\n", var_name);
}