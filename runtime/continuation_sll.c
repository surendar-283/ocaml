/**************************************************************************/
/*                                                                        */
/*                                 OCaml                                  */
/*                                                                        */
/*           Custom continuation tracking for effect handlers             */
/*                                                                        */
/**************************************************************************/

#define CAML_INTERNALS

#include <stdlib.h>
#include <stdio.h>
#include "caml/continuation_sll.h"
#include "caml/mlvalues.h"
#include "caml/domain_state.h"

/* Insert continuation object into todo list - called from assembly code */
CAMLexport void caml_insert_continuation_todo(value cont_obj)
{
  struct cont_sll_node* node = (struct cont_sll_node*)malloc(sizeof(struct cont_sll_node));
  
  node->cont_value = cont_obj;
  node->count = 0;
  node->next = Caml_state->cont_todo_list;
  
  Caml_state->cont_todo_list = node;
  
  /* Count nodes for debug print */
  uintnat total = 0;
  struct cont_sll_node* temp = Caml_state->cont_todo_list;
  while (temp != NULL) {
    total++;
    temp = temp->next;
  }
  
  printf("[CONT_TRACK] Added continuation %p to todo list (total: %lu)\n", 
         (void*)cont_obj, total);
  fflush(stdout);
}
