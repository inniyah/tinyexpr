#include <stddef.h>
#include <stdio.h>

#define TE_CUSTOM_ALLOC
#include "tinyexpr.h"

_Alignas(max_align_t) unsigned char mem[1024 * 5];
unsigned long head = 0;

void *te_mem_alloc(size_t n) {
  if (n > sizeof mem - head)
    return NULL;

  void *result = mem + head;
  head += n;
  return result;
}

void te_mem_free(void *p) { (void)p; }
void te_mem_reset(void) { head = 0; }

int main(int argc, char *argv[]) {
  int error;

  double a = te_interp("(5+5)", 0);      /* Returns 10. */
  double b = te_interp("(5+5)", &error); /* Returns 10, error is set to 0. */
  double c = te_interp("(5+5", &error);  /* Returns NaN, error is set to 4. */

  te_mem_reset();

  printf("%f %f %f \t %d\n", a, b, c, error);

  return 0;
}
