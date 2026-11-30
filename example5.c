#include "tinyexpr.h"
#include <stdio.h>

/* Compile with -DTE_UNITS, for both this file and tinyexpr.c. */
int main(int argc, char *argv[])
{
    /* Interpret an expression with units directly, giving the result in km. */
    const char *c = "90[km/h] * 2[h] + 500[m]";
    int err;
    double r = te_interp_units(c, "km", &err);
    printf("The expression:\n\t%s\nevaluates to:\n\t%f km\n", c, r);

    /* Dimension errors are found when compiling. */
    const char *bad = "1[m] + 1[s]";
    te_interp_units(bad, NULL, &err);
    printf("\n\t%s\n\t%*s^\nDimension error near here\n\n", bad, err-1, "");

    /* Bind variables with units. */
    double v, t;
    te_variable vars[] = {
        {"v", &v, TE_VARIABLE, 0, "km/h"},
        {"t", &t, TE_VARIABLE, 0, "min"}
    };

    te_expr *n = te_compile_units("v*t", vars, 2, "mi", &err);

    if (n) {
        v = 100; t = 45;
        printf("100 km/h for 45 min:\n\t%f mi\n", te_eval(n));
        te_free(n);
    } else {
        printf("Error %d\n", err);
    }

    return 0;
}
