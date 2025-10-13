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

/* Continuation object layout (3 words):
   Field 0: stack pointer (used by runtime)
   Field 1: metadata (used by runtime)
   Field 2: next pointer (for linked list tracking) */

/* Insert continuation object into todo list - called from assembly */
CAMLexport void caml_insert_continuation_todo(value cont_obj);

#endif /* CAML_INTERNALS */

#endif /* CAML_CONTINUATION_SLL_H */
