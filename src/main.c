#include <stdio.h>
#include "codegen.h"

int main(void) {
    gen_header();
    gen_createframe();
    gen_defvar("TF", "counter");
    gen_move_int("TF", "counter", 10);
    gen_write_var("TF", "counter");
    return 0;
}