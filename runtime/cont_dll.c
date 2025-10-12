#define CAML_INTERNALS

#include "caml/config.h"
#include "caml/mlvalues.h"
#include "caml/memory.h"
#include "caml/misc.h"
#include "caml/gc.h"
#include "caml/major_gc.h"
#include "caml/gc_ctrl.h"
#include "caml/cont_dll.h"
#include <stdio.h>

// OCaml heap roots
static value todo_head = Val_long(0);
static value live_head = Val_long(0);

// Registers todo_head and live_head as global GC roots (OCaml GC will always keep these values alive)
CAMLexport void caml_cont_dll_init(void)
{
  caml_register_global_root(&todo_head);
  caml_register_global_root(&live_head);
}

static inline value cont_prev(value cont) { 
  return Is_block(cont) ? Field(cont, 2) : Val_long(0); 
}

static inline value cont_next(value cont) { 
  return Is_block(cont) ? Field(cont, 3) : Val_long(0); 
}

static void unlink_from_any_list(value cont)
{
  if (!Is_block(cont)) return;

  value prev = cont_prev(cont);
  value next = cont_next(cont);

  if (Is_block(prev)) {
    Field(prev, 3) = next;
  } else {
    if (todo_head == cont) todo_head = next;
    if (live_head == cont) live_head = next;
  }

  if (Is_block(next)) {
    Field(next, 2) = prev;
  }

  Field(cont, 2) = Val_long(0);
  Field(cont, 3) = Val_long(0);
}

CAMLexport void caml_cont_dll_insert_todo(value cont)
{
  if (!Is_block(cont)) return;
  
  unlink_from_any_list(cont);

  value head = todo_head;
  Field(cont, 2) = Val_long(0);
  Field(cont, 3) = head;
  if (Is_block(head)) Field(head, 2) = cont;
  todo_head = cont;
}

CAMLexport void caml_cont_dll_insert_live(value cont)
{
  if (!Is_block(cont)) return;
  
  unlink_from_any_list(cont);

  value head = live_head;
  Field(cont, 2) = Val_long(0);
  Field(cont, 3) = head;
  if (Is_block(head)) Field(head, 2) = cont;
  live_head = cont;
}

CAMLexport void caml_cont_dll_delete(value cont)
{
  unlink_from_any_list(cont);
}

CAMLexport void caml_cont_dll_move_marked_to_live(void)
{
  printf("[DEBUG] caml_cont_dll_move_marked_to_live called\n");
  
  value cur = todo_head;
  int moved = 0;
  
  /* Move ALL continuations from TODO to LIVE 
     (they survived GC, so they're marked/reachable) */
  while (Is_block(cur)) {
    value next = cont_next(cur);
    
    printf("[DEBUG] Moving continuation at %p from TODO to LIVE\n", (void*)cur);
    
    /* Remove from TODO list */
    todo_head = next;
    if (Is_block(next)) {
      Field(next, 2) = Val_long(0);
    }
    
    /* Insert into LIVE list */
    Field(cur, 2) = Val_long(0);
    Field(cur, 3) = live_head;
    if (Is_block(live_head)) Field(live_head, 2) = cur;
    live_head = cur;
    
    moved++;
    cur = next;
  }
  
  printf("[DEBUG] Moved %d continuations from TODO to LIVE\n", moved);
}

CAMLexport void caml_cont_dll_print_lists(void)
{
  int todo_count = 0;
  int live_count = 0;
  
  printf("\n=== Continuation Lists Status ===\n");
  
  printf("TODO List: ");
  value cur = todo_head;
  if (!Is_block(cur)) {
    printf("(empty)\n");
  } else {
    printf("\n");
    while (Is_block(cur)) {
      printf("  Cont %d at %p\n", todo_count++, (void*)cur);
      cur = cont_next(cur);
    }
  }
  
  printf("LIVE List: ");
  cur = live_head;
  if (!Is_block(cur)) {
    printf("(empty)\n");
  } else {
    printf("\n");
    while (Is_block(cur)) {
      printf("  Cont %d at %p\n", live_count++, (void*)cur);
      cur = cont_next(cur);
    }
  }
  
  printf("Total: %d in TODO, %d in LIVE\n", todo_count, live_count);
  printf("================================\n\n");
}