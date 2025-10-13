/**************************************************************************/
/*                                                                        */
/*                                 OCaml                                  */
/*                                                                        */
/*           Custom continuation tracking for effect handlers             */
/*                                                                        */
/**************************************************************************/

#define CAML_INTERNALS

#include <stdio.h>
#include "caml/continuation_sll.h"
#include "caml/mlvalues.h"
#include "caml/domain_state.h"

/* Insert continuation object into todo list - called from assembly code
   The continuation object itself is 3 words:
   Field(cont, 0) = stack pointer
   Field(cont, 1) = metadata
   Field(cont, 2) = next pointer (for linked list)
*/
CAMLexport void caml_insert_continuation_todo(value cont_obj)
{
  /* Link this continuation at the head of the todo list */
  Field(cont_obj, 2) = Caml_state->cont_todo_list;
  Caml_state->cont_todo_list = cont_obj;
  
  /* Count nodes for debug print */
  uintnat total = 0;
  value temp = Caml_state->cont_todo_list;
  while (temp != Val_long(0)) {
    total++;
    temp = Field(temp, 2);
  }
  
  printf("[CONT_TRACK] Added continuation %p to todo list (total: %lu)\n", 
         (void*)cont_obj, total);
  fflush(stdout);
}
