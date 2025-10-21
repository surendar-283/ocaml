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
  uintnat moved_to_cleanup = 0;
  uintnat deleted_used = 0;
  uintnat kept_marked = 0;
  
  printf("\n[CONT_GC] Processing todo list after mark phase...\n");
  fflush(stdout);
  
  while (curr != Val_long(0)) {
    value next = Field(curr, 2);
    header_t hd = Hd_val(curr);
    
    /* Check if continuation has been used (continued/discontinued) */
    if (is_continuation_used(curr)) {
      /* Case 3: Continuation is used - remove from todo list */
      printf("[CONT_GC] Continuation %p is used - removing from todo\n", (void*)curr);
      fflush(stdout);
      
      if (prev == Val_long(0)) {
        Caml_state->cont_todo_list = next;
      } else {
        Field(prev, 2) = next;
      }
      deleted_used++;
      curr = next;
      continue;
    }
    
    /* Check if marked */
    if (Has_status_hd(hd, caml_global_heap_state.MARKED)) {
      /* Case 1: Marked - skip it (will be unmarked in next cycle) */
      printf("[CONT_GC] Continuation %p is MARKED - keeping in todo\n", (void*)curr);
      fflush(stdout);
      kept_marked++;
      prev = curr;
      curr = next;
      continue;
    }
    
    /* Case 2: Unmarked - darken it and move to cleanup list */
    printf("[CONT_GC] Continuation %p is UNMARKED - darkening and moving to cleanup\n", (void*)curr);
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
    moved_to_cleanup++;
    
    curr = next;
  }
  
  printf("[CONT_GC] Processing complete: %lu kept (marked), %lu moved to cleanup, %lu deleted (used)\n",
         kept_marked, moved_to_cleanup, deleted_used);
  fflush(stdout);
  
  /* Print both lists for debugging */
  caml_print_continuation_lists();
}

/* Print both continuation lists for debugging */
CAMLexport void caml_print_continuation_lists(void)
{
  uintnat todo_count = 0;
  uintnat cleanup_count = 0;
  value temp;
  
  printf("\n[CONT_LIST] === TODO LIST ===\n");
  temp = Caml_state->cont_todo_list;
  while (temp != Val_long(0)) {
    printf("[CONT_LIST] Todo[%lu]: continuation = %p, next = %p\n",
           todo_count, (void*)temp, (void*)Field(temp, 2));
    todo_count++;
    temp = Field(temp, 2);
  }
  printf("[CONT_LIST] Total in todo list: %lu\n", todo_count);
  
  printf("\n[CONT_LIST] === CLEANUP LIST ===\n");
  temp = Caml_state->cont_cleanup_list;
  while (temp != Val_long(0)) {
    printf("[CONT_LIST] Cleanup[%lu]: continuation = %p, next = %p\n",
           cleanup_count, (void*)temp, (void*)Field(temp, 2));
    cleanup_count++;
    temp = Field(temp, 2);
  }
  printf("[CONT_LIST] Total in cleanup list: %lu\n\n", cleanup_count);
  fflush(stdout);
}

/* Discontinue all continuations in cleanup list and clear the list
   Called from caml_process_pending_actions to cleanup leaked continuations */
CAMLexport void caml_cleanup_leaked_continuations(void)
{
  value curr = Caml_state->cont_cleanup_list;
  uintnat count = 0;
  
  if (curr == Val_long(0)) {
    /* No continuations to cleanup */
    return;
  }
  
  printf("\n[CONT_CLEANUP] Starting cleanup of leaked continuations...\n");
  fflush(stdout);
  
  /* First pass: discontinue all continuations in the cleanup list */
  while (curr != Val_long(0)) {
    printf("[CONT_CLEANUP] Discontinuing continuation %p\n", (void*)curr);
    fflush(stdout);
    
    /* Call caml_continuation_use_noexc to discontinue the continuation
       This will close file descriptors and cleanup resources */
    value result = caml_continuation_use_noexc(curr);
    
    if (Ptr_val(result) != NULL) {
      /* Continuation was successfully discontinued */
      printf("[CONT_CLEANUP] Successfully discontinued continuation %p\n", (void*)curr);
    } else {
      /* Continuation was already used (shouldn't happen, but handle it) */
      printf("[CONT_CLEANUP] Continuation %p was already used\n", (void*)curr);
    }
    fflush(stdout);
    
    count++;
    curr = Field(curr, 2);
  }
  
  printf("[CONT_CLEANUP] Discontinued %lu continuations, clearing cleanup list\n", count);
  fflush(stdout);
  
  /* Second pass: clear the cleanup list */
  Caml_state->cont_cleanup_list = Val_long(0);
  
  printf("[CONT_CLEANUP] Cleanup complete!\n\n");
  fflush(stdout);
}
