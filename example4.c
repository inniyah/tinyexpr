#include "tinyexpr.h"
#include <stdio.h>
#include <complex.h>

int main(int argc, char *argv[])
{
    /* Interpret a complex expression directly. */
    const char *c = "sqrt(-4) + (1+2i)*(3-i)";
    te_complex r = te_interp_complex(c, 0);
    printf("The expression:\n\t%s\nevaluates to:\n\t%f%+fi\n", c, creal(r), cimag(r));

    /* Bind a complex variable and evaluate a polynomial in it. */
    te_complex z;
    te_variable vars[] = {{"z", &z}};

    int err;
    te_expr *n = te_compile_complex("z^2 + 1", vars, 1, &err);

    if (n) {
        z = I;
        r = te_eval_complex(n);
        printf("z^2 + 1 at z = i:\n\t%f%+fi\n", creal(r), cimag(r));

        z = 2 + I;
        r = te_eval_complex(n);
        printf("z^2 + 1 at z = 2+i:\n\t%f%+fi\n", creal(r), cimag(r));

        te_free(n);
    } else {
        printf("Parse error at %d\n", err);
    }

    return 0;
}
