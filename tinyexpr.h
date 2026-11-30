// SPDX-License-Identifier: Zlib
/*
 * TINYEXPR - Tiny recursive descent parser and evaluation engine in C
 *
 * Copyright (c) 2015-2026 Lewis Van Winkle
 *
 * http://CodePlea.com
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 * claim that you wrote the original software. If you use this software
 * in a product, an acknowledgement in the product documentation would be
 * appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 * misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 */

#ifndef TINYEXPR_H
#define TINYEXPR_H

#ifdef TE_CUSTOM_ALLOC
void *te_mem_alloc(unsigned long n);
void te_mem_free(void *p);
#else
#include <stdlib.h>
static inline void *te_mem_alloc(unsigned long n) { return malloc(n); }
static inline void te_mem_free(void *p) { free(p); }
#endif

#ifdef __cplusplus
extern "C" {
#endif


#ifdef __CC_ARM
#pragma anon_unions
#endif


/* A complex number, as C99 'double complex'. */
typedef double _Complex te_complex;


typedef struct te_expr {
    int type;
    union {
        double value; const double *bound;
        te_complex cvalue; const te_complex *cbound;
        const void *function;
    };
    void *parameters[];
} te_expr;

enum {
    TE_VARIABLE = 0,

    TE_FUNCTION0 = 8, TE_FUNCTION1, TE_FUNCTION2, TE_FUNCTION3,
    TE_FUNCTION4, TE_FUNCTION5, TE_FUNCTION6, TE_FUNCTION7,

    TE_CLOSURE0 = 16, TE_CLOSURE1, TE_CLOSURE2, TE_CLOSURE3,
    TE_CLOSURE4, TE_CLOSURE5, TE_CLOSURE6, TE_CLOSURE7,

    TE_FLAG_PURE = 32
};

typedef struct te_variable {
    const char *name;
    const void *address;
    int type;
    void *context;
    const char *unit; /* Only used by the _units functions, e.g. "km/h". */
} te_variable;



/* Parses the input expression, evaluates it, and frees it. */
/* Returns NaN on error. */
double te_interp(const char *expression, int *error);

/* Parses the input expression and binds variables. */
/* Returns NULL on error. */
te_expr *te_compile(const char *expression, const te_variable *variables, int var_count, int *error);

/* Evaluates the expression. */
/* On an expression from te_compile_complex, returns the real part if the
   result is real, NaN otherwise. */
double te_eval(const te_expr *n);

/* Prints debugging information on the syntax tree. */
void te_print(const te_expr *n);

/* Frees the expression. */
/* This is safe to call on NULL pointers. */
void te_free(te_expr *n);


/* Complex versions of te_interp, te_compile and te_eval. Values are
   te_complex, bound variables point to te_complex, custom functions take
   and return te_complex, and numbers take an 'i' suffix (3+2i). The
   comparison, logical and % operators and the integer functions are not
   available. te_free and te_print work on either kind of expression. */

/* Returns NaN on error. */
te_complex te_interp_complex(const char *expression, int *error);

/* Returns NULL on error. */
te_expr *te_compile_complex(const char *expression, const te_variable *variables, int var_count, int *error);

/* Evaluates an expression from either compile function. */
te_complex te_eval_complex(const te_expr *n);


/* Versions with physical units, available when tinyexpr.c is compiled with
   TE_UNITS. A unit in brackets follows a number (90[km/h]) or stands alone
   ([m]); bound variables take their unit from te_variable.unit. Dimensions
   are checked at compile time. The result is expressed in result_unit, or
   in SI base units if result_unit is NULL. On error, *error is the position
   of the error as usual, -2 if the result's dimension does not match
   result_unit, or -3 if result_unit is not a valid unit. */

/* Returns NaN on error. */
double te_interp_units(const char *expression, const char *result_unit, int *error);

/* Return NULL on error. Evaluate with te_eval or te_eval_complex. */
te_expr *te_compile_units(const char *expression, const te_variable *variables, int var_count, const char *result_unit, int *error);
te_expr *te_compile_units_complex(const char *expression, const te_variable *variables, int var_count, const char *result_unit, int *error);


#ifdef __cplusplus
}
#endif

#endif /*TINYEXPR_H*/
