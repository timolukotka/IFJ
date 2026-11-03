//
// Created by slpet on 10/18/2026.
//

#ifndef IFJ_CODEGEN_H
#define IFJ_CODEGEN_H

#include <stdio.h>
#include <stdbool.h>

// vytlaci povinnu hlavicku .IFJcode26 na stdout
void gen_header(void);

// pomocna funkcia na escapovanie
void print_escaped_string(const char *str);

// PRACA S RAMCAMI
void gen_createframe(void);
void gen_pushframe(void);
void gen_popframe(void);
void gen_defvar(const char *frame, const char *name);
void gen_call(const char *label_name);
void gen_return(void);

//instrukcie MOVE pre vsetky datove typy
void gen_move_var(const char *dest_frame, const char *dest_name, const char *src_frame, const char *src_name);
void gen_move_int(const char *dest_frame, const char *dest_name, int value);
void gen_move_float(const char *dest_frame, const char *dest_name, double value);
void gen_move_string(const char *dest_frame, const char *dest_name, const char *value);
void gen_move_bool(const char *dest_frame, const char *dest_name, bool value);
void gen_move_nil(const char *dest_frame, const char *dest_name);


#endif // IFJ_CODEGEN_H
