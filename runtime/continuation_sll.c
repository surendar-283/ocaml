#define CAML_INTERNALS

#include <stdio.h>
#include "caml/continuation_sll.h"
#include "caml/mlvalues.h"
#include "caml/domain_state.h"
#include "caml/memory.h"
#include "caml/major_gc.h"
#include "caml/fiber.h"
#include "caml/shared_heap.h"
#include "caml/addrmap.h"
#include "caml/callback.h"
#include "caml/alloc.h"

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
}

/* Check if a continuation has been used (continued or discontinued)
   Returns 1 if used, 0 otherwise */
static int is_continuation_used(value cont)
{
  value stk = Field(cont, 0);
  return (Ptr_val(stk) == NULL);
}

/* Process todo list after mark phase of major GC
   Called after marking is complete, before sweep phase */
CAMLexport void caml_process_continuation_todo_after_mark(void)
{
  value prev = Val_long(0);
  value curr = Caml_state->cont_todo_list;
  
  while (curr != Val_long(0)) {
    value next = Field(curr, 2);
    header_t hd = Hd_val(curr);
    
    /* Check if continuation has been used (continued/discontinued) */
    if (is_continuation_used(curr)) {
      /* Case 3: Continuation is used - remove from todo list */
      printf("[CONT] Deleted from todo (already used): %p\n", (void*)curr);
      fflush(stdout);
      
      if (prev == Val_long(0)) {
        Caml_state->cont_todo_list = next;
      } else {
        Field(prev, 2) = next;
      }
      curr = next;
      continue;
    }
    
    /* Check if marked */
    if (Has_status_hd(hd, caml_global_heap_state.MARKED)) {
      /* Case 1: Marked - skip it (will be unmarked in next cycle) */
      prev = curr;
      curr = next;
      continue;
    }
    
    /* Case 2: Unmarked - darken it and move to cleanup list */
    printf("[CONT] Shifted from todo to cleanup: %p\n", (void*)curr);
    fflush(stdout);
    
    /* Call caml_darken_cont to mark the continuation and all reachable objects from it */
    caml_darken_cont(curr);
    
    /* Remove from todo list */
    if (prev == Val_long(0)) {
      Caml_state->cont_todo_list = next;
    } else {
      Field(prev, 2) = next;
    }
    
    /* Add to cleanup list */
    Field(curr, 2) = Caml_state->cont_cleanup_list;
    Caml_state->cont_cleanup_list = curr;
    
    curr = next;
  }
  
  /* Print both lists at end of cycle */
  caml_print_continuation_lists();
}

/* Print both continuation lists for debugging */
CAMLexport void caml_print_continuation_lists(void)
{
  uintnat todo_count = 0;
  uintnat cleanup_count = 0;
  value temp;
  
  printf("\n[CONT] === End of GC Cycle ===\n");
  
  temp = Caml_state->cont_todo_list;
  printf("[CONT] Todo list: ");
  if (temp == Val_long(0)) {
    printf("empty\n");
  } else {
    while (temp != Val_long(0)) {
      printf("%p ", (void*)temp);
      todo_count++;
      temp = Field(temp, 2);
    }
    printf("(total: %lu)\n", todo_count);
  }
  
  temp = Caml_state->cont_cleanup_list;
  printf("[CONT] Cleanup list: ");
  if (temp == Val_long(0)) {
    printf("empty\n");
  } else {
    while (temp != Val_long(0)) {
      printf("%p ", (void*)temp);
      cleanup_count++;
      temp = Field(temp, 2);
    }
    printf("(total: %lu)\n", cleanup_count);
  }
  printf("\n");
  fflush(stdout);
}

/* Discontinue all continuations in cleanup list and clear the list
   Called from caml_process_pending_actions to cleanup leaked continuations */
CAMLexport void caml_cleanup_leaked_continuations(void)
{
  CAMLparam0();
  CAMLlocal3(curr, discontinue_closure, exn);
  
  printf("[CONT] caml_cleanup_leaked_continuations() called\n");
  fflush(stdout);
  
  if (Caml_state->cont_cleanup_list == Val_long(0)) {
    /* No continuations to cleanup */
    printf("[CONT] Cleanup list is empty, returning\n");
    fflush(stdout);
    CAMLreturn0;
  }
  
  /* Get the discontinue function from Effect module */
  const value *discontinue_fn = caml_named_value("Effect.Deep.discontinue");
  if (discontinue_fn == NULL) {
    printf("[CONT] ERROR: Effect.Deep.discontinue not registered!\n");
    fflush(stdout);
    CAMLreturn0;
  }
  
  /* Count continuations in cleanup list */
  uintnat count = 0;
  value temp = Caml_state->cont_cleanup_list;
  while (temp != Val_long(0)) {
    count++;
    temp = Field(temp, 2);
  }
  
  printf("[CONT] Found discontinue function, processing %lu continuations\n", 
         (unsigned long)count);
  fflush(stdout);
  
  discontinue_closure = *discontinue_fn;
  
  /* Create an exception for leaked continuations.
     Use the registered Continuation_already_resumed exception. */
  const value *exn_name = caml_named_value("Effect.Continuation_already_resumed");
  if (exn_name != NULL) {
    exn = *exn_name;
  } else {
    /* Fallback: construct a Failure exception */
    exn = caml_alloc_small(2, 0);
    Field(exn, 0) = *caml_named_value("Failure");
    Field(exn, 1) = caml_copy_string("Leaked continuation discontinued by GC");
  }
  
  /* Process one continuation at a time from the cleanup list */
  while (Caml_state->cont_cleanup_list != Val_long(0)) {
    curr = Caml_state->cont_cleanup_list;
    
    /* Remove from cleanup list before calling discontinue */
    Caml_state->cont_cleanup_list = Field(curr, 2);
    Field(curr, 2) = Val_long(0);
    
    printf("[CONT] Calling discontinue on: %p\n", (void*)curr);
    fflush(stdout);
    
    /* Call Effect.Deep.discontinue(cont, exn) */
    value result = caml_callback2_exn(discontinue_closure, curr, exn);
    
    if (Is_exception_result(result)) {
      /* Continue processing other continuations even if one fails */
    }
  }
  
  CAMLreturn0;
}
