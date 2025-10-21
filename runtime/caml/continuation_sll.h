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

/* Process todo list after mark phase - called from major GC */
CAMLexport void caml_process_continuation_todo_after_mark(void);

/* Print both continuation lists for debugging */
CAMLexport void caml_print_continuation_lists(void);

/* Cleanup leaked continuations - called from pending actions */
CAMLexport void caml_cleanup_leaked_continuations(void);

#endif /* CAML_INTERNALS */

#endif /* CAML_CONTINUATION_SLL_H */
