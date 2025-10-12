#ifndef CAML_CONT_DLL_H
#define CAML_CONT_DLL_H

#include "mlvalues.h"

CAMLextern void caml_cont_dll_init(void);
CAMLextern void caml_cont_dll_insert_todo(value cont);
CAMLextern void caml_cont_dll_insert_live(value cont);
CAMLextern void caml_cont_dll_delete(value cont);
CAMLextern void caml_cont_dll_move_marked_to_live(void);
CAMLextern void caml_cont_dll_print_lists(void);

#endif