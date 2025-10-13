/**************************************************************************/
/*                                                                        */
/*                                 OCaml                                  */
/*                                                                        */
/*           Custom continuation tracking for effect handlers             */
/*                                                                        */
/**************************************************************************/

#ifndef CAML_CONTINUATION_SLL_H
#define CAML_CONTINUATION_SLL_H

#ifdef CAML_INTERNALS

#include "misc.h"
#include "mlvalues.h"

/* Node structure for singly linked list - 3 fields only */
struct cont_sll_node {
  value cont_value;              /* The OCaml continuation object */
  uintnat count;                 /* Counter/metadata field */
  struct cont_sll_node* next;    /* Pointer to next node in list */
};

/* Insert continuation object into todo list - called from assembly */
CAMLexport void caml_insert_continuation_todo(value cont_obj);

#endif /* CAML_INTERNALS */

#endif /* CAML_CONTINUATION_SLL_H */
