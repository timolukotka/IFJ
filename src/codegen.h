//
// Created by slpet on 10/18/2026.
//

#ifndef IFJ_CODEGEN_H
#define IFJ_CODEGEN_H

#include <stdio.h>

// vytlaci povinnu hlavicku .IFJcode26 na stdout
void gen_header(void);

// vygeneruje definiciu premennej v globalnom ramci
void gen_var_def(const char *var_name);

// vygeneruje vypis premennej na obrazovku
void gen_write_var(const char *var_name);

#endif // IFJ_CODEGEN_H
