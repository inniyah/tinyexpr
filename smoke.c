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

#include "tinyexpr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>
#include <limits.h>
#include <locale.h>
#include "minctest.h"


typedef struct {
    const char *expr;
    double answer;
} test_case;

typedef struct {
    const char *expr1;
    const char *expr2;
} test_equ;



void test_results() {
    test_case cases[] = {
        {"1", 1},
        {"1 ", 1},
        {"(1)", 1},

        {"pi", 3.14159},
        {"atan(1)*4 - pi", 0},
        {"e", 2.71828},

        {"2+1", 2+1},
        {"(((2+(1))))", 2+1},
        {"3+2", 3+2},

        {"3+2+4", 3+2+4},
        {"(3+2)+4", 3+2+4},
        {"3+(2+4)", 3+2+4},
        {"(3+2+4)", 3+2+4},

        {"3*2*4", 3*2*4},
        {"(3*2)*4", 3*2*4},
        {"3*(2*4)", 3*2*4},
        {"(3*2*4)", 3*2*4},

        {"3-2-4", 3-2-4},
        {"(3-2)-4", (3-2)-4},
        {"3-(2-4)", 3-(2-4)},
        {"(3-2-4)", 3-2-4},

        {"3/2/4", 3.0/2.0/4.0},
        {"(3/2)/4", (3.0/2.0)/4.0},
        {"3/(2/4)", 3.0/(2.0/4.0)},
        {"(3/2/4)", 3.0/2.0/4.0},

        {"(3*2/4)", 3.0*2.0/4.0},
        {"(3/2*4)", 3.0/2.0*4.0},
        {"3*(2/4)", 3.0*(2.0/4.0)},

        {"asin sin .5", 0.5},
        {"sin asin .5", 0.5},
        {"ln exp .5", 0.5},
        {"exp ln .5", 0.5},

        {"asin sin-.5", -0.5},
        {"asin sin-0.5", -0.5},
        {"asin sin -0.5", -0.5},
        {"asin (sin -0.5)", -0.5},
        {"asin (sin (-0.5))", -0.5},
        {"asin sin (-0.5)", -0.5},
        {"(asin sin (-0.5))", -0.5},

        {"log10 1000", 3},
        {"log10 1e3", 3},
        {"log10 1000", 3},
        {"log10 1e3", 3},
        {"log10(1000)", 3},
        {"log10(1e3)", 3},
        {"log10 1.0e3", 3},
        {"10^5*5e-5", 5},

#ifdef TE_NAT_LOG
        {"log 1000", 6.9078},
        {"log e", 1},
        {"log (e^10)", 10},
#else
        {"log 1000", 3},
#endif

        {"ln (e^10)", 10},
        {"100^.5+1", 11},
        {"100 ^.5+1", 11},
        {"100^+.5+1", 11},
        {"100^--.5+1", 11},
        {"100^---+-++---++-+-+-.5+1", 11},

        {"100^-.5+1", 1.1},
        {"100^---.5+1", 1.1},
        {"100^+---.5+1", 1.1},
        {"1e2^+---.5e0+1e0", 1.1},
        {"--(1e2^(+(-(-(-.5e0))))+1e0)", 1.1},

        {"sqrt 100 + 7", 17},
        {"sqrt 100 * 7", 70},
        {"sqrt (100 * 100)", 100},

        {"1,2", 2},
        {"1,2+1", 3},
        {"1+1,2+2,2+1", 3},
        {"1,2,3", 3},
        {"(1,2),3", 3},
        {"1,(2,3)", 3},
        {"-(1,(2,3))", -3},

        {"2^2", 4},
        {"pow(2,2)", 4},

        {"atan2(1,1)", 0.7854},
        {"atan2(1,2)", 0.4636},
        {"atan2(2,1)", 1.1071},
        {"atan2(3,4)", 0.6435},
        {"atan2(3+3,4*2)", 0.6435},
        {"atan2(3+3,(4*2))", 0.6435},
        {"atan2((3+3),4*2)", 0.6435},
        {"atan2((3+3),(4*2))", 0.6435},

    };


    int i;
    for (i = 0; i < sizeof(cases) / sizeof(test_case); ++i) {
        const char *expr = cases[i].expr;
        const double answer = cases[i].answer;

        int err;
        const double ev = te_interp(expr, &err);
        lok(!err);
        lfequal(ev, answer);

        if (err) {
            printf("FAILED: %s (%d)\n", expr, err);
        }
    }
}


void test_syntax() {
    test_case errors[] = {
        {"", 1},
        {"1+", 2},
        {"1)", 2},
        {"(1", 2},
        {"1**1", 3},
        {"1*2(+4", 4},
        {"1*2(1+4", 4},
        {"a+5", 1},
        {"_a+5", 1},
        {"#a+5", 1},
        {"1^^5", 3},
        {"1**5", 3},
        {"sin(cos5", 8},
    };


    int i;
    for (i = 0; i < sizeof(errors) / sizeof(test_case); ++i) {
        const char *expr = errors[i].expr;
        const int e = errors[i].answer;

        int err;
        const double r = te_interp(expr, &err);
        lequal(err, e);
        lok(r != r);

        te_expr *n = te_compile(expr, 0, 0, &err);
        lequal(err, e);
        lok(!n);

        if (err != e) {
            printf("FAILED: %s\n", expr);
        }

        const double k = te_interp(expr, 0);
        lok(k != k);
    }
}


void test_nans() {

    const char *nans[] = {
        "0/0",
        "1%0",
        "1%(1%0)",
        "(1%0)%1",
        "fac(-1)",
        "ncr(2, 4)",
        "ncr(-2, 4)",
        "ncr(2, -4)",
        "npr(2, 4)",
        "npr(-2, 4)",
        "npr(2, -4)",
    };

    int i;
    for (i = 0; i < sizeof(nans) / sizeof(const char *); ++i) {
        const char *expr = nans[i];

        int err;
        const double r = te_interp(expr, &err);
        lequal(err, 0);
        lok(r != r);

        te_expr *n = te_compile(expr, 0, 0, &err);
        lok(n);
        lequal(err, 0);
        const double c = te_eval(n);
        lok(c != c);
        te_free(n);
    }
}


void test_infs() {

    const char *infs[] = {
            "1/0",
            "log(0)",
            "pow(2,10000000)",
            "fac(300)",
            "ncr(300,100)",
            "ncr(300000,100)",
            "ncr(300000,100)*8",
            "npr(3,2)*ncr(300000,100)",
            "npr(100,90)",
            "npr(30,25)",
            "ncr(68,34)",
    };

    int i;
    for (i = 0; i < sizeof(infs) / sizeof(const char *); ++i) {
        const char *expr = infs[i];

        int err;
        const double r = te_interp(expr, &err);
        lequal(err, 0);
        lok(r == r + 1);

        te_expr *n = te_compile(expr, 0, 0, &err);
        lok(n);
        lequal(err, 0);
        const double c = te_eval(n);
        lok(c == c + 1);
        te_free(n);
    }
}


void test_variables() {

    double x, y, test;
    te_variable lookup[] = {{"x", &x}, {"y", &y}, {"te_st", &test}};

    int err;

    te_expr *expr1 = te_compile("cos x + sin y", lookup, 2, &err);
    lok(expr1);
    lok(!err);

    te_expr *expr2 = te_compile("x+x+x-y", lookup, 2, &err);
    lok(expr2);
    lok(!err);

    te_expr *expr3 = te_compile("x*y^3", lookup, 2, &err);
    lok(expr3);
    lok(!err);

    te_expr *expr4 = te_compile("te_st+5", lookup, 3, &err);
    lok(expr4);
    lok(!err);

    for (y = 2; y < 3; ++y) {
        for (x = 0; x < 5; ++x) {
            double ev;

            ev = te_eval(expr1);
            lfequal(ev, cos(x) + sin(y));

            ev = te_eval(expr2);
            lfequal(ev, x+x+x-y);

            ev = te_eval(expr3);
            lfequal(ev, x*y*y*y);

            test = x;
            ev = te_eval(expr4);
            lfequal(ev, x+5);
        }
    }

    te_free(expr1);
    te_free(expr2);
    te_free(expr3);
    te_free(expr4);



    te_expr *expr5 = te_compile("xx*y^3", lookup, 2, &err);
    lok(!expr5);
    lok(err);

    te_expr *expr6 = te_compile("tes", lookup, 3, &err);
    lok(!expr6);
    lok(err);

    te_expr *expr7 = te_compile("sinn x", lookup, 2, &err);
    lok(!expr7);
    lok(err);

    te_expr *expr8 = te_compile("si x", lookup, 2, &err);
    lok(!expr8);
    lok(err);

    /* A lookup entry whose type is not a variable, function or closure
       must be a compile error, not silently skipped. */
    double z = 1;
    te_variable bogus[] = {{"z", &z, 7}, {"w", &z, TE_FUNCTION0 | TE_CLOSURE0}};
    te_expr *expr9 = te_compile("z+1", bogus, 2, &err);
    lok(!expr9);
    lok(err);
    te_expr *expr10 = te_compile("w+1", bogus, 2, &err);
    lok(!expr10);
    lok(err);
}



#define cross_check(a, b) do {\
    if ((b)!=(b)) break;\
    expr = te_compile((a), lookup, 2, &err);\
    lfequal(te_eval(expr), (b));\
    lok(!err);\
    te_free(expr);\
}while(0)

void test_functions() {

    double x, y;
    te_variable lookup[] = {{"x", &x}, {"y", &y}};

    int err;
    te_expr *expr;

    for (x = -5; x < 5; x += .2) {
        cross_check("abs x", fabs(x));
        cross_check("acos x", acos(x));
        cross_check("asin x", asin(x));
        cross_check("atan x", atan(x));
        cross_check("ceil x", ceil(x));
        cross_check("cos x", cos(x));
        cross_check("cosh x", cosh(x));
        cross_check("exp x", exp(x));
        cross_check("floor x", floor(x));
        cross_check("ln x", log(x));
        cross_check("log10 x", log10(x));
        cross_check("sin x", sin(x));
        cross_check("sinh x", sinh(x));
        cross_check("sqrt x", sqrt(x));
        cross_check("tan x", tan(x));
        cross_check("tanh x", tanh(x));

        for (y = -2; y < 2; y += .2) {
            if (fabs(x) < 0.01) break;
            cross_check("atan2(x,y)", atan2(x, y));
            cross_check("pow(x,y)", pow(x, y));
        }
    }
}


double sum0() {
    return 6;
}
double sum1(double a) {
    return a * 2;
}
double sum2(double a, double b) {
    return a + b;
}
double sum3(double a, double b, double c) {
    return a + b + c;
}
double sum4(double a, double b, double c, double d) {
    return a + b + c + d;
}
double sum5(double a, double b, double c, double d, double e) {
    return a + b + c + d + e;
}
double sum6(double a, double b, double c, double d, double e, double f) {
    return a + b + c + d + e + f;
}
double sum7(double a, double b, double c, double d, double e, double f, double g) {
    return a + b + c + d + e + f + g;
}


void test_dynamic() {

    double x, f;
    te_variable lookup[] = {
        {"x", &x},
        {"f", &f},
        {"sum0", sum0, TE_FUNCTION0},
        {"sum1", sum1, TE_FUNCTION1},
        {"sum2", sum2, TE_FUNCTION2},
        {"sum3", sum3, TE_FUNCTION3},
        {"sum4", sum4, TE_FUNCTION4},
        {"sum5", sum5, TE_FUNCTION5},
        {"sum6", sum6, TE_FUNCTION6},
        {"sum7", sum7, TE_FUNCTION7},
    };

    test_case cases[] = {
        {"x", 2},
        {"f+x", 7},
        {"x+x", 4},
        {"x+f", 7},
        {"f+f", 10},
        {"f+sum0", 11},
        {"sum0+sum0", 12},
        {"sum0()+sum0", 12},
        {"sum0+sum0()", 12},
        {"sum0()+(0)+sum0()", 12},
        {"sum1 sum0", 12},
        {"sum1(sum0)", 12},
        {"sum1 f", 10},
        {"sum1 x", 4},
        {"sum2 (sum0, x)", 8},
        {"sum3 (sum0, x, 2)", 10},
        {"sum2(2,3)", 5},
        {"sum3(2,3,4)", 9},
        {"sum4(2,3,4,5)", 14},
        {"sum5(2,3,4,5,6)", 20},
        {"sum6(2,3,4,5,6,7)", 27},
        {"sum7(2,3,4,5,6,7,8)", 35},
    };

    x = 2;
    f = 5;

    int i;
    for (i = 0; i < sizeof(cases) / sizeof(test_case); ++i) {
        const char *expr = cases[i].expr;
        const double answer = cases[i].answer;

        int err;
        te_expr *ex = te_compile(expr, lookup, sizeof(lookup)/sizeof(te_variable), &err);
        lok(ex);
        lfequal(te_eval(ex), answer);
        te_free(ex);
    }
}


double clo0(void *context) {
    if (context) return *((double*)context) + 6;
    return 6;
}
double clo1(void *context, double a) {
    if (context) return *((double*)context) + a * 2;
    return a * 2;
}
double clo2(void *context, double a, double b) {
    if (context) return *((double*)context) + a + b;
    return a + b;
}

double cell(void *context, double a) {
    double *c = context;
    return c[(int)a];
}

void test_closure() {

    double extra;
    double c[] = {5,6,7,8,9};

    te_variable lookup[] = {
        {"c0", clo0, TE_CLOSURE0, &extra},
        {"c1", clo1, TE_CLOSURE1, &extra},
        {"c2", clo2, TE_CLOSURE2, &extra},
        {"cell", cell, TE_CLOSURE1, c},
    };

    test_case cases[] = {
        {"c0", 6},
        {"c1 4", 8},
        {"c2 (10, 20)", 30},
    };

    int i;
    for (i = 0; i < sizeof(cases) / sizeof(test_case); ++i) {
        const char *expr = cases[i].expr;
        const double answer = cases[i].answer;

        int err;
        te_expr *ex = te_compile(expr, lookup, sizeof(lookup)/sizeof(te_variable), &err);
        lok(ex);

        extra = 0;
        lfequal(te_eval(ex), answer + extra);

        extra = 10;
        lfequal(te_eval(ex), answer + extra);

        te_free(ex);
    }


    test_case cases2[] = {
        {"cell 0", 5},
        {"cell 1", 6},
        {"cell 0 + cell 1", 11},
        {"cell 1 * cell 3 + cell 4", 57},
    };

    for (i = 0; i < sizeof(cases2) / sizeof(test_case); ++i) {
        const char *expr = cases2[i].expr;
        const double answer = cases2[i].answer;

        int err;
        te_expr *ex = te_compile(expr, lookup, sizeof(lookup)/sizeof(te_variable), &err);
        lok(ex);
        lfequal(te_eval(ex), answer);
        te_free(ex);
    }
}

void test_optimize() {

    test_case cases[] = {
        {"5+5", 10},
        {"pow(2,2)", 4},
        {"sqrt 100", 10},
        {"pi * 2", 6.2832},
    };

    int i;
    for (i = 0; i < sizeof(cases) / sizeof(test_case); ++i) {
        const char *expr = cases[i].expr;
        const double answer = cases[i].answer;

        int err;
        te_expr *ex = te_compile(expr, 0, 0, &err);
        lok(ex);
        if (!ex) continue;

        /* The answer should be know without
         * even running eval. */
        lfequal(ex->value, answer);
        lfequal(te_eval(ex), answer);

        te_free(ex);
    }
}

void test_pow() {
#ifdef TE_POW_FROM_RIGHT
    test_equ cases[] = {
        {"2^3^4", "2^(3^4)"},
        {"-2^2", "-(2^2)"},
        {"--2^2", "(2^2)"},
        {"---2^2", "-(2^2)"},
        {"-(2*1)^2", "-(2^2)"},
        {"-2^2", "-4"},
        {"2^1.1^1.2^1.3", "2^(1.1^(1.2^1.3))"},
        {"-a^b", "-(a^b)"},
        {"-a^-b", "-(a^-b)"},
        {"1^0", "1"},
        {"(1)^0", "1"},
        {"-(2)^2", "-(2^2)"},
        {"(-2)^2", "4"},
        {"(-1)^0", "1"},
        {"(-5)^0", "1"},
        {"(!0)^0", "1"},
        {"(!!5)^0", "1"},
        {"2^-3^4", "2^(-(3^4))"},
        {"-2^-3^-4", "-(2^(-(3^-4)))"}
    };
#else
    test_equ cases[] = {
        {"2^3^4", "(2^3)^4"},
        {"-2^2", "(-2)^2"},
        {"(-2)^2", "4"},
        {"--2^2", "2^2"},
        {"---2^2", "(-2)^2"},
        {"-2^2", "4"},
        {"2^1.1^1.2^1.3", "((2^1.1)^1.2)^1.3"},
        {"-a^b", "(-a)^b"},
        {"-a^-b", "(-a)^(-b)"},
        {"1^0", "1"},
        {"(1)^0", "1"},
        {"(-1)^0", "1"},
        {"(-5)^0", "1"},
        {"(!0)^0", "1"},
        {"(!!5)^0", "1"},
        {"2^-3^4", "(2^(-3))^4"},
        {"-2^-3^-4", "((-2)^(-3))^(-4)"}
    };
#endif

    double a = 2, b = 3;

    te_variable lookup[] = {
        {"a", &a},
        {"b", &b}
    };

    int i;
    for (i = 0; i < sizeof(cases) / sizeof(test_equ); ++i) {
        const char *expr1 = cases[i].expr1;
        const char *expr2 = cases[i].expr2;

        te_expr *ex1 = te_compile(expr1, lookup, sizeof(lookup)/sizeof(te_variable), 0);
        te_expr *ex2 = te_compile(expr2, lookup, sizeof(lookup)/sizeof(te_variable), 0);

        lok(ex1);
        lok(ex2);

        double r1 = te_eval(ex1);
        double r2 = te_eval(ex2);

        fflush(stdout);
        const int olfail = lfails;
        lfequal(r1, r2);
        if (olfail != lfails) {
            printf("Failed expression: %s <> %s\n", expr1, expr2);
        }

        te_free(ex1);
        te_free(ex2);
    }

}

void test_combinatorics() {
    test_case cases[] = {
            {"fac(0)", 1},
            {"fac(0.2)", 1},
            {"fac(1)", 1},
            {"fac(2)", 2},
            {"fac(3)", 6},
            {"fac(4.8)", 24},
            {"fac(10)", 3628800},

            {"ncr(0,0)", 1},
            {"ncr(10,1)", 10},
            {"ncr(10,0)", 1},
            {"ncr(10,10)", 1},
            {"ncr(16,7)", 11440},
            {"ncr(16,9)", 11440},
            {"ncr(100,95)", 75287520},
            {"ncr(63,29)", 759510004936100355},
            {"ncr(63,30)", 860778005594247069},
            {"ncr(64,32)", 1832624140942590534},
            {"ncr(66,33)", 7219428434016265740},

            {"npr(0,0)", 1},
            {"npr(10,1)", 10},
            {"npr(10,0)", 1},
            {"npr(10,10)", 3628800},
            {"npr(20,5)", 1860480},
            {"npr(100,4)", 94109400},
            {"npr(63,3)", 238266},
            {"npr(66,2)", 4290},
    };


    int i;
    for (i = 0; i < sizeof(cases) / sizeof(test_case); ++i) {
        const char *expr = cases[i].expr;
        const double answer = cases[i].answer;

        int err;
        const double ev = te_interp(expr, &err);
        lok(!err);
        lfequal(ev, answer);

        if (err) {
            printf("FAILED: %s (%d)\n", expr, err);
        }
    }
}


void test_logic() {
    test_case cases[] = {
            {"1 && 1", 1},
            {"1 && 0", 0},
            {"0 && 1", 0},
            {"0 && 0", 0},
            {"1 || 1", 1},
            {"1 || 0", 1},
            {"0 || 1", 1},
            {"0 || 0", 0},
            {"!0", 1},
            {"!1", 0},
            {"!2", 0},

            {"!-2", 0},
            {"-!2", 0},
            {"!!0", 0},
            {"!!1", 1},
            {"!!2", 1},
            {"!!-2", 1},
            {"!-!2", 1},
            {"-!!2", -1},
            {"--!!2", 1},

            {"1 < 2", 1},
            {"2 < 2", 0},
            {"2 <= 2", 1},
            {"2 > 1", 1},
            {"2 > 2", 0},
            {"2 >= 2", 1},
            {"2 > -2", 1},
            {"-2 < 2", 1},

            {"0 == 0", 1},
            {"0 != 0", 0},
            {"2 == 2", 1},
            {"2 != 2", 0},
            {"2 == 3", 0},
            {"2 != 3", 1},
            {"2 == 2.0001", 0},
            {"2 != 2.0001", 1},

            {"1 < 2 && 2 < 3", 1},
            {"1 < 2 && 3 < 2", 0},
            {"2 < 1 && 2 < 3", 0},
            {"2 < 1 && 3 < 2", 0},
            {"1 < 2 || 2 < 3", 1},
            {"1 < 2 || 3 < 2", 1},
            {"2 < 1 || 2 < 3", 1},
            {"2 < 1 || 3 < 2", 0},

            {"0 == 1 < 2", 0},
            {"1 == 1 < 2", 1},
            {"1 != 2 > 3", 1},
            {"1 || 0 && 0", 1},
            {"1 || 1 && 0", 1},
            {"0 && 0 || 1", 1},
            {"!1 == 0", 1},

            {"1 < 1+1", 1},
            {"1 < 1*2", 1},
            {"1 < 2/2", 0},
            {"1 < 2^2", 1},

            {"5+5 < 4+10", 1},
            {"5+(5 < 4)+10", 15},
            {"5+(5 < 4+10)", 6},
            {"(5+5 < 4)+10", 10},
            {"5+!(5 < 4)+10", 16},
            {"5+!(5 < 4+10)", 5},
            {"!(5+5 < 4)+10", 11},

#ifdef TE_POW_FROM_RIGHT
            {"!0^2", 1},
            {"!0^-1", 0},
            {"-!0^2", -1},
#else
            {"!0^2", 1},
            {"!0^-1", 1},
            {"-!0^2", 1},
#endif

    };


    int i;
    for (i = 0; i < sizeof(cases) / sizeof(test_case); ++i) {
        const char *expr = cases[i].expr;
        const double answer = cases[i].answer;

        int err;
        const double ev = te_interp(expr, &err);
        lok(!err);
        lfequal(ev, answer);

        if (err) {
            printf("FAILED: %s (%d)\n", expr, err);
        }
    }
}


void test_depth() {
    /* Expressions nested deeper than TE_MAX_DEPTH must fail cleanly
     * instead of overflowing the stack. */
    int depths[] = {100, 400, 1000, 5000};
    int i;
    for (i = 0; i < (int)(sizeof(depths) / sizeof(int)); ++i) {
        const int depth = depths[i];
        const int ok = depth < 500;
        int j, err;

        /* ((((...1...)))) */
        char *expr = malloc(depth * 2 + 2);
        if (!expr) { lok(0); continue; }
        memset(expr, '(', depth);
        expr[depth] = '1';
        memset(expr + depth + 1, ')', depth);
        expr[depth * 2 + 1] = '\0';

        double r = te_interp(expr, &err);
        lok(ok ? (err == 0 && r == 1.0) : (err != 0 && r != r));
        free(expr);

        /* sin sin sin ... 1 */
        expr = malloc(depth * 4 + 2);
        if (!expr) { lok(0); continue; }
        for (j = 0; j < depth; ++j) memcpy(expr + j * 4, "sin ", 4);
        expr[depth * 4] = '1';
        expr[depth * 4 + 1] = '\0';

        r = te_interp(expr, &err);
        lok(ok ? (err == 0) : (err != 0 && r != r));
        free(expr);
    }
}


static unsigned long long number_rand_state = 1;

static unsigned long number_rand(unsigned long modulus) {
    number_rand_state = number_rand_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (unsigned long)((number_rand_state >> 33) % modulus);
}


void test_number() {
    /* Number parsing no longer uses strtod, so fuzz it against strtod.
     * Must run in the C locale, where strtod is a trusted reference. */
    int i;
    for (i = 0; i < 5000; ++i) {
        char expr[64];
        char *p = expr;
        int j;

        if (number_rand(8) == 0) {
            /* Hex constant. */
            const int digits = 1 + number_rand(8);
            p += sprintf(p, "0x");
            for (j = 0; j < digits; ++j)
                p += sprintf(p, "%c", "0123456789abcdefABCDEF"[number_rand(22)]);
        } else {
            const int int_digits = number_rand(11);
            const int frac_digits = int_digits ? number_rand(11) : 1 + number_rand(10);

            for (j = 0; j < int_digits; ++j)
                p += sprintf(p, "%c", "0123456789"[number_rand(10)]);
            if (frac_digits || number_rand(2)) {
                p += sprintf(p, ".");
                for (j = 0; j < frac_digits; ++j)
                    p += sprintf(p, "%c", "0123456789"[number_rand(10)]);
            }
            if (number_rand(2)) {
                p += sprintf(p, "%c", "eE"[number_rand(2)]);
                if (number_rand(2)) p += sprintf(p, "%c", "+-"[number_rand(2)]);
                p += sprintf(p, "%lu", number_rand(320));
            }
        }

        {
            const double expected = strtod(expr, 0);
            int err;
            const double got = te_interp(expr, &err);
            /* The small absolute slack covers subnormals, where scaling by
             * pow() legitimately differs from strtod by more than a ulp. */
            const int ok = err == 0 && (got == expected ||
                fabs(got - expected) <= 1e-14 * fabs(expected) + 1e-304);
            lok(ok);
            if (!ok) printf("FAILED: %s => %.17g, expected %.17g (err=%d)\n",
                expr, got, expected, err);
        }
    }

    /* Forms that stop being a number partway through must still parse the
     * same way: "1e" is the number 1 times nothing (syntax error at "e"),
     * "0x" is the number 0 then the unknown variable x. */
    {
        const char *partial[] = {"1e", "1e+", "0x", "."};
        int j;
        for (j = 0; j < (int)(sizeof(partial) / sizeof(*partial)); ++j) {
            int err;
            const double r = te_interp(partial[j], &err);
            lok(r != r);
            lok(err != 0);
        }
    }

    /* Short decimal literals (up to 15 significant digits) must match strtod
     * exactly, not just within the fuzz slack above. Scaling by an inexact
     * pow(10, -n) made these one ulp off, so 0.1+0.2==0.3 was true. */
    {
        const char *exact[] = {
            "0.3", "0.7", "867.4", "26.06", "522.526", "1.1", "2.675",
            "0.0001", "123456.789", "9.87654321e-5", "4.35e-10", "1.5e-22",
            "0.1", "0.2", "3.14159265358979"
        };
        int j;
        for (j = 0; j < (int)(sizeof(exact) / sizeof(*exact)); ++j) {
            int err;
            const double expected = strtod(exact[j], 0);
            const double got = te_interp(exact[j], &err);
            lok(err == 0 && got == expected);
            if (err != 0 || got != expected)
                printf("FAILED: %s => %.17g, expected %.17g (err=%d)\n",
                    exact[j], got, expected, err);
        }
        lok(te_interp("0.1+0.2==0.3", 0) == 0.0);
        lok(te_interp("0.1+0.2", 0) == 0.1 + 0.2);
    }
}


void test_locale() {
    /* Number parsing must not depend on LC_NUMERIC. */
    const char *locales[] = {"de_DE.UTF-8", "de_DE.utf8", "fr_FR.UTF-8",
        "fr_FR.utf8", "es_ES.UTF-8", "es_ES.utf8", "German_Germany.1252"};
    const char *found = 0;
    int i;

    for (i = 0; i < (int)(sizeof(locales) / sizeof(*locales)); ++i) {
        if (setlocale(LC_ALL, locales[i]) &&
            localeconv()->decimal_point[0] == ',') {
            found = locales[i];
            break;
        }
    }

    if (!found) {
        setlocale(LC_ALL, "C");
        printf("no comma-decimal locale installed, skipping\n");
        return;
    }

    lfequal(te_interp("1.5", 0), 1.5);
    lfequal(te_interp(".5", 0), 0.5);
    lfequal(te_interp("2.25+3.5", 0), 5.75);
    lfequal(te_interp("1e3", 0), 1000);
    lfequal(te_interp("1.5e-1", 0), 0.15);
    lfequal(te_interp("0x1F", 0), 31);
    lfequal(te_interp("1,5", 0), 5); /* Comma is the list operator. */

    setlocale(LC_ALL, "C");
}


static te_complex make_test_complex(double re, double im) {
    union {te_complex z; double d[2];} u;
    u.d[0] = re; u.d[1] = im;
    return u.z;
}


typedef struct {
    const char *expr;
    double re, im;
} test_complex_case;


static te_complex cfun2(te_complex a, te_complex b) {return a * b + 1;}
static te_complex cclo1(void *context, te_complex a) {return *(te_complex*)context * a;}


void test_complex() {
    test_complex_case cases[] = {
        {"3+2i", 3, 2},
        {"2i", 0, 2},
        {"-2i", 0, -2},
        {".5i", 0, 0.5},
        {"1.5e2i", 0, 150},
        {"0x10i", 0, 16},
        {"i", 0, 1},
        {"i^2", -1, 0},
        {"(1+2i)*(1-3i)", 7, -1},
        {"1/(1+i)", 0.5, -0.5},
        {"e^(i*pi)+1", 0, 0},
        {"exp(i*pi/2)", 0, 1},
        {"sqrt(-1)", 0, 1},
        {"sqrt(-4)", 0, 2},
        {"ln(-1)", 0, 3.14159265358979323846},
        {"(-8)^(1/3)", 1, 1.73205080756887729},
        {"pow(i, 2)", -1, 0},
        {"abs(3+4i)", 5, 0},
        {"arg(i)", 1.57079632679489662, 0},
        {"re(3+4i)", 3, 0},
        {"im(3+4i)", 4, 0},
        {"conj(3+4i)", 3, -4},
        {"log10(100)", 2, 0},
        {"asinh(1)", 0.881373587019543025, 0},
        {"acosh(0)", 0, 1.57079632679489662},
        {"atanh(2)", 0.549306144334054846, 1.57079632679489662},
        {"sinh(asinh(1+2i))", 1, 2},
        {"cos(i)", 1.54308063481524378, 0},
        {"1, 2i", 0, 2},
        {"(1+i) - (1+i)", 0, 0},
#ifdef TE_NAT_LOG
        {"log(e)", 1, 0},
#else
        {"log(100)", 2, 0},
#endif
    };

    int i;
    for (i = 0; i < (int)(sizeof(cases) / sizeof(*cases)); ++i) {
        int err;
        const te_complex z = te_interp_complex(cases[i].expr, &err);
        lequal(err, 0);
        lfequal(creal(z), cases[i].re);
        lfequal(cimag(z), cases[i].im);
        if (err || fabs(creal(z) - cases[i].re) > 0.001 || fabs(cimag(z) - cases[i].im) > 0.001) {
            printf("FAILED: %s => %f%+fi\n", cases[i].expr, creal(z), cimag(z));
        }
    }

    /* Operator precedence and TE_POW_FROM_RIGHT match real mode. */
    const char *same[] = {"-2^2", "2^3^2", "--2^2", "2^-3^2", "1+2*3^2/4-5"};
    for (i = 0; i < (int)(sizeof(same) / sizeof(*same)); ++i) {
        const te_complex z = te_interp_complex(same[i], 0);
        lfequal(creal(z), te_interp(same[i], 0));
        lfequal(cimag(z), 0);
    }

    /* Infinite imaginary literal: no NaN real part. */
    {
        const te_complex z = te_interp_complex("1e400i", 0);
        lok(creal(z) == 0);
        lok(isinf(cimag(z)));
    }

    /* Real-only syntax, and names that only look like literals. */
    const char *errors[] = {
        "2im", "2i_", "2ii", "2 i", "1<2", "1==1", "1%2", "!1", "1&&1",
        "1||0", "fac(3)", "floor(1)", "ceil(1)", "ncr(3,2)", "atan2(1,1)", ""
    };
    for (i = 0; i < (int)(sizeof(errors) / sizeof(*errors)); ++i) {
        int err;
        const te_complex z = te_interp_complex(errors[i], &err);
        lok(err != 0);
        lok(isnan(creal(z)));
        te_expr *n = te_compile_complex(errors[i], 0, 0, &err);
        lok(!n);
        lok(err != 0);
    }

    /* Real mode has no imaginary unit. */
    {
        int err;
        te_interp("2i", &err); lok(err != 0);
        te_interp("i", &err); lok(err != 0);
        lok(isnan(te_interp("sqrt(-1)", 0)));
    }

    /* Bound variables, functions and closures. */
    {
        te_complex x = 7, z = make_test_complex(1, 2), k = make_test_complex(0, 1);
        te_variable lookup[] = {
            {"x", &x}, {"z", &z},
            {"f", cfun2, TE_FUNCTION2 | TE_FLAG_PURE, 0},
            {"rot", cclo1, TE_CLOSURE1, &k},
        };
        int err;
        te_expr *n = te_compile_complex("x*2i + z", lookup, 4, &err);
        lok(n); lequal(err, 0);
        te_complex r = te_eval_complex(n);
        lfequal(creal(r), 1); lfequal(cimag(r), 16);
        x = make_test_complex(0, 1);
        r = te_eval_complex(n);
        lfequal(creal(r), -1); lfequal(cimag(r), 2);
        te_free(n);

        n = te_compile_complex("f(z, i) + rot(z)", lookup, 4, &err);
        lok(n); lequal(err, 0);
        r = te_eval_complex(n); /* (1+2i)i + 1 + i(1+2i) = -3 + 2i */
        lfequal(creal(r), -3); lfequal(cimag(r), 2);
        k = 2;
        r = te_eval_complex(n); /* (1+2i)i + 1 + 2(1+2i) = 1 + 5i */
        lfequal(creal(r), 1); lfequal(cimag(r), 5);
        te_free(n);
    }

    /* Mixing the two evaluators. */
    {
        te_expr *n = te_compile_complex("(1+i)*(1-i)", 0, 0, 0);
        lfequal(te_eval(n), 2);
        te_free(n);

        n = te_compile_complex("1+i", 0, 0, 0);
        lok(isnan(te_eval(n)));
        te_free(n);

        n = te_compile("2^10", 0, 0, 0);
        const te_complex r = te_eval_complex(n);
        lfequal(creal(r), 1024); lfequal(cimag(r), 0);
        te_free(n);
    }

    /* Constant folding. */
    {
        te_expr *n = te_compile_complex("(1+2i)*3 + sqrt(-9)", 0, 0, 0);
        lok(n);
        lok(n->type == (1 | 64)); /* TE_CONSTANT, TE_FLAG_COMPLEX */
        lfequal(creal(n->cvalue), 3); lfequal(cimag(n->cvalue), 9);
        te_free(n);
    }

    /* Deep nesting errors out instead of overflowing the stack. */
    {
        char deep[4002];
        int err;
        memset(deep, '(', 2000); deep[2000] = '1'; memset(deep + 2001, ')', 2000); deep[4001] = 0;
        lok(!te_compile_complex(deep, 0, 0, &err));
        lok(err != 0);
    }

    /* New real builtins. */
    lfequal(te_interp("asinh(1)", 0), asinh(1.0));
    lfequal(te_interp("acosh(2)", 0), acosh(2.0));
    lfequal(te_interp("atanh(0.5)", 0), atanh(0.5));
}

void test_unicode() {
    /* U+2212 MINUS SIGN works like "-". */
    int err;
    lfequal(te_interp("3 \xE2\x88\x92 1", &err), 2);
    lequal(err, 0);
    lfequal(te_interp("\xE2\x88\x92" "2", 0), -2);
    lfequal(te_interp("2\xE2\x88\x92\xE2\x88\x92" "1", 0), 3);
    lfequal(te_interp("2^\xE2\x88\x92" "1", 0), 0.5);
    lfequal(creal(te_interp_complex("1 \xE2\x88\x92 2i", 0)), 1);
    lfequal(cimag(te_interp_complex("1 \xE2\x88\x92 2i", 0)), -2);

    /* Other non-ASCII characters are errors, as is a partial minus sign. */
    te_interp("1 \xE2\x88", &err);
    lequal(err, 3);
    te_interp("2\xC2\xB7" "3", &err);
    lequal(err, 2);

    /* Names are ASCII whatever the locale: in ISO-8859-1, isalpha()
       accepts 0xE1 (á), which would make "\xE1rea" a valid name. */
    {
        const char *latin1[] = {"es_ES.ISO-8859-1", "es_ES.iso88591", "de_DE.ISO-8859-1",
            "de_DE.iso88591", "fr_FR.ISO-8859-1", "fr_FR.iso88591", "Spanish_Spain.1252"};
        double x = 2;
        te_variable vars[] = {{"\xE1rea", &x}, {"a1_b", &x}};
        int i, found = 0;
        for (i = 0; i < (int)(sizeof(latin1) / sizeof(*latin1)) && !found; ++i) {
            found = setlocale(LC_ALL, latin1[i]) != 0;
        }
        te_expr *n = te_compile("\xE1rea*2", vars, 2, &err);
        lok(!n);
        lequal(err, 1);
        n = te_compile("a1_b*2", vars, 2, &err);
        lok(n);
        lfequal(te_eval(n), 4);
        te_free(n);
        setlocale(LC_ALL, "C");
        if (!found) printf("(no ISO-8859-1 locale) ");
    }

    /* Greek letters that look like no Latin letter. */
    {
        double theta = 0.5, dx = 3, omega = 2, mu = 4, phi = 5, eps = 6, a1 = 7;
        te_variable vars[] = {
            {"\xCE\xB8", &theta},                 /* θ */
            {"\xCE\x94x", &dx},                   /* Δx */
            {"\xCF\x89", &omega},                 /* ω */
            {"\xC2\xB5", &mu},                    /* µ (micro sign), found as μ */
            {"\xCF\x86", &phi},                   /* φ */
            {"\xCF\xB5", &eps},                   /* ϵ, found as ε */
            {"x_\xCE\xB1" "1", &a1},              /* x_α1 */
            {"\xC3\xA1rea", &theta},              /* área: never matches */
        };
        const int nv = sizeof(vars) / sizeof(*vars);
        struct {const char *expr; double answer;} ok[] = {
            {"\xCE\xB8*2", 1},                     /* θ*2 */
            {"\xCE\x94x + \xCF\x89", 5},         /* Δx + ω */
            {"\xE2\x88\x86x", 3},                 /* ∆x (Mac Option+J) */
            {"\xCE\xBC", 4},                       /* μ (Greek mu) */
            {"\xC2\xB5", 4},                       /* µ (micro sign) */
            {"\xCF\x95", 5},                       /* ϕ, LaTeX \\phi */
            {"\xCE\xB5", 6},                       /* ε */
            {"x_\xCE\xB1" "1", 7},
            {"sin(\xCE\xB8)\xE2\x88\x92\xCE\xB8", sin(0.5) - 0.5}, /* sin(θ)−θ */
            {"2*\xCF\x80", 6.28319},               /* 2*π */
        };
        int i;
        for (i = 0; i < (int)(sizeof(ok) / sizeof(*ok)); ++i) {
            te_expr *n = te_compile(ok[i].expr, vars, nv, &err);
            lok(n);
            lequal(err, 0);
            lfequal(te_eval(n), ok[i].answer);
            if (!n) printf("FAILED: %s (err %d)\n", ok[i].expr, err);
            te_free(n);
        }
        /* Golden ratio: phi^2 == phi + 1. */
        lfequal(te_interp("phi", 0), 1.618034);
        lfequal(te_interp("phi*phi - phi - 1", 0), 0);
        lfequal(te_interp("\xCF\x86 - phi", 0), 0);           /* φ */
        lfequal(te_interp("\xCF\x95 - phi", 0), 0);           /* ϕ */
        lfequal(creal(te_interp_complex("phi + 0i", 0)), 1.618034);
        lfequal(creal(te_interp_complex("\xCF\x86", 0)), 1.618034);
        {
            /* A variable of the same name wins, as for pi and e. */
            te_expr *n = te_compile("\xCF\x95 + phi", vars, nv, &err);
            lfequal(te_eval(n), 5 + 1.618034);
            te_free(n);
        }
        lfequal(creal(te_interp_complex("\xCF\x80*i", 0)), 0);
        lfequal(cimag(te_interp_complex("\xCF\x80*i", 0)), 3.14159);

        struct {const char *expr; int err;} bad[] = {
            {"area", 4},                             /* área is declared, not area */
            {"\xC3\xA1rea", 1},                    /* área */
            {"\xCE\xBF", 1},                       /* ο, omicron */
            {"\xCE\xBD", 1},                       /* ν, nu */
            {"\xCE\x91", 1},                       /* Α, capital alpha */
            {"\xCE\xAC", 1},                       /* ά, accented alpha */
            {"\xCF\x82", 1},                       /* ς, final sigma */
            {"\xE2\x88\x91x", 1},                 /* ∑x */
            {"\xCE\xB8\xCE", 3},                  /* θ and a truncated sequence */
        };
        for (i = 0; i < (int)(sizeof(bad) / sizeof(*bad)); ++i) {
            te_expr *n = te_compile(bad[i].expr, vars, nv, &err);
            lok(!n);
            lequal(err, bad[i].err);
            te_free(n);
        }
    }
}



#ifdef TE_UNITS
static double ufun2(double a, double b) {return a + b;}

void test_units() {
    test_case cases[] = {
        /* Conversions. */
        {"2[km] + 300[m]", 2300},
        {"1[mi]", 1609.344},
        {"3[ft] + 1[in]", 0.9398},
        {"1[h] + 30[min]", 5400},
        {"1[kWh]", 3.6e6},
        {"1[atm]", 101325},
        {"1[dam]", 10},
        {"1[mg]", 1e-6},
        {"1[kg]", 1},
        {"5[kg] * 9.81[m/s^2]", 49.05},
        {"90[km/h] * 2[h]", 180000},
        {"20[mA] * 5[kohm]", 100},
        {"20[mA] * 5[k\xCE\xA9]", 100},
        {"1[J/(kg*K)] * 2[kg] * 3[K]", 6},
        {"1[1/s] * 2[s]", 2},
        {"[m]", 1},
        {"3 * [km]", 3000},
        {"-2[m]", -2},
        {"2.5e3[m]", 2500},
        {"0x10[m]", 16},
        {".5 [ m / s ]", 0.5},
        /* Functions and operators. */
        {"sin(90[deg])", 1},
        {"cos(180[\xC2\xB0])", -1},
        {"sqrt(16[m^2])", 4},
        {"(27[m^3])^(1/3)", 3},
        {"pow(4[m^2], 0.5)", 2},
        {"abs(-3[m])", 3},
        {"atan2(1[m], 1[m])", 0.785398},
        {"1[km] > 999[m]", 1},
        {"1[km] == 1000[m]", 1},
        {"5[m] % 2[m]", 1},
        {"(1[m], 2[s])", 2},
        {"2^3 * [m]", 8},
        {"!0 + 1", 2},
    };

    int i;
    for (i = 0; i < (int)(sizeof(cases) / sizeof(test_case)); ++i) {
        int err = -99;
        const double ev = te_interp_units(cases[i].expr, NULL, &err);
        lok(!err);
        lfequal(ev / cases[i].answer, 1.0);
        if (err || fabs(ev / cases[i].answer - 1.0) > 0.001) printf("FAILED: %s (%f, err %d)\n", cases[i].expr, ev, err);
    }

    /* Results in a requested unit. */
    struct {const char *expr, *unit; double answer;} conv[] = {
        {"90[km/h] * 2[h]", "km", 180},
        {"100[km] / 2[h]", "m/s", 13.8889},
        {"1[mi]", "km", 1.609344},
        {"1[atm]", "kPa", 101.325},
        {"1[\xC2\xB5m]", "nm", 1000},
        {"1[nm]", "pm", 1000},
        {"1[J/(kg*K)]", "J/(g*K)", 0.001},
        {"60[mi/h]", "kn", 52.1386},
        {"2[m] * 3[m]", "m^2", 6},
        {"1[s^-1]", "Hz", 1},
        {"2", "1", 2},
        /* Unicode spellings. */
        {"1[\xCE\xBCm]", "nm", 1000},                  /* μ, Greek mu */
        {"1[k\xE2\x84\xA6]", "ohm", 1000},            /* Ω, ohm sign */
        {"1[m\xC2\xB2]", "m^2", 1},                    /* m² */
        {"1[m\xC2\xB3]", "L", 1000},                   /* m³ */
        {"1[kg\xC2\xB7m\xC2\xB2/s\xC2\xB2]", "J", 1}, /* kg·m²/s² */
        {"1[N\xE2\x8B\x85m]", "J", 1},                /* N⋅m */
        {"1[s\xE2\x81\xBB\xC2\xB9]", "Hz", 1},      /* s⁻¹ */
        {"1[m\xE2\x81\xBA\xC2\xB2]", "m^2", 1},     /* m⁺² */
        {"1[m\xC2\xB9\xE2\x81\xB0]", "m^10", 1},    /* m¹⁰ */
        {"1[s^\xE2\x88\x92" "1]", "Hz", 1},           /* s^−1 */
        {"2[m] \xE2\x88\x92 50[cm]", "m", 1.5},       /* − */
        {"1[m]", "\xCE\xBCm", 1e6},
        {"1[\xC3\x85]", "pm", 100},                    /* Å, A with ring */
        {"1[\xE2\x84\xAB]", "pm", 100},               /* Å, angstrom sign */
        {"1[angstrom]", "pm", 100},
        {"1[nm]", "\xC3\x85", 10},
        {"1[\xC3\x85\xC2\xB3]", "pm^3", 1e6},        /* Å³ */
    };
    for (i = 0; i < (int)(sizeof(conv) / sizeof(*conv)); ++i) {
        int err = -99;
        const double ev = te_interp_units(conv[i].expr, conv[i].unit, &err);
        lok(!err);
        lfequal(ev / conv[i].answer, 1.0);
        if (err || fabs(ev / conv[i].answer - 1.0) > 0.001) printf("FAILED: %s in %s (%f, err %d)\n", conv[i].expr, conv[i].unit, ev, err);
    }

    /* Errors, at the position where they are found. */
    struct {const char *expr, *unit; int err;} errors[] = {
        {"1[m] + 1[s]", NULL, 11},
        {"sin(1[m])", NULL, 9},
        {"exp(2[s])", NULL, 9},
        {"1[furlong]", NULL, 3},
        {"1[km", NULL, 4},
        {"1[]", NULL, 3},
        {"1[m^]", NULL, 5},
        {"1[m*]", NULL, 5},
        {"1[(m]", NULL, 5},
        {"1[m] 2", NULL, 6},
        {"(1)[m]", NULL, 6},
        {"!1[m]", NULL, 5},
        {"1[m] && 1", NULL, 9},
        {"1[m] < 1[s]", NULL, 11},
        {"1[m] % 1[s]", NULL, 11},
        {"2^1[m]", NULL, 6},
        {"(1[m])^0.2", NULL, 10},
        {"sqrt(1[m])^3 + 1[m]", NULL, 19},
        {"atan2(1[m], 1[s])", NULL, 17},
        {"[m]^(1i)", NULL, 7},
        {"1[m]", "s", -2},
        {"1[m]", NULL, 0},
        {"1", "m", -2},
        {"1[m]", "parsec", -3},
        {"1[m]", "", -3},
        {"1[m\xE2\x81\xBB]", NULL, 7},                /* m⁻ */
        {"1[m^\xC2\xB2]", NULL, 5},                    /* m^² */
        {"1[\xC2\xB7m]", NULL, 3},                     /* ·m */
        {"1[m\xC2\xB2\xC2\xB2\xC2\xB2]", NULL, 8},  /* m²²² */
        {"1[\xC3\xA9]", NULL, 3},                      /* é */
        {"1[k\xC3\x85]", NULL, 3},                     /* kÅ: no prefixes */
    };
    for (i = 0; i < (int)(sizeof(errors) / sizeof(*errors)); ++i) {
        int err = -99;
        const double ev = te_interp_units(errors[i].expr, errors[i].unit, &err);
        lequal(err, errors[i].err);
        if (err) lok(ev != ev);
        if (err != errors[i].err) printf("FAILED: %s (err %d)\n", errors[i].expr, err);
    }

    /* Brackets need the _units functions. */
    {
        int err;
        lok(te_interp("1[m]", &err) != te_interp("1[m]", &err));
        lequal(err, 2);
    }

    /* Bound variables with units. */
    {
        double v = 72, t = 30, x = 2;
        te_variable vars[] = {
            {"v", &v, TE_VARIABLE, 0, "km/h"},
            {"t", &t, TE_VARIABLE, 0, "min"},
            {"x", &x},
            {"bad", &x, TE_VARIABLE, 0, "furlong"},
            {"f", ufun2, TE_FUNCTION2},
        };
        int err;
        te_expr *n = te_compile_units("v*t", vars, 5, "km", &err);
        lok(n);
        lequal(err, 0);
        lfequal(te_eval(n), 36);
        v = 36;
        lfequal(te_eval(n), 18);
        te_free(n);

        n = te_compile_units("x^2 * [m] + v*t", vars, 5, "m", &err);
        lok(n);
        v = 72;
        lfequal(te_eval(n), 36004);
        te_free(n);

        n = te_compile_units("f(1, x)", vars, 5, NULL, &err);
        lok(n);
        lfequal(te_eval(n), 3);
        te_free(n);

        lok(!te_compile_units("v*t", vars, 5, "s", &err));
        lequal(err, -2);
        lok(!te_compile_units("x^t", vars, 5, NULL, &err));
        lok(err > 0);
        lok(!te_compile_units("[m]^x", vars, 5, NULL, &err));
        lequal(err, 5);
        lok(!te_compile_units("bad + 1", vars, 5, NULL, &err));
        lequal(err, 3);
        lok(!te_compile_units("f(1[m], 2)", vars, 5, NULL, &err));
        lok(err > 0);

        /* te_compile ignores the units. */
        n = te_compile("v*t", vars, 2, &err);
        lfequal(te_eval(n), 72 * 30);
        te_free(n);
    }

    /* Exponentiation associativity. */
    {
        int err;
#ifdef TE_POW_FROM_RIGHT
        lfequal(te_interp_units("(2[m])^2^3", "m^8", &err), 256);
        lfequal(te_interp_units("-2[m]^2", "m^2", &err), -4);
#else
        lfequal(te_interp_units("(2[m])^2^3", "m^6", &err), 64);
        lfequal(te_interp_units("-2[m]^2", "m^2", &err), 4);
#endif
        lequal(err, 0);
        lok(te_interp_units("[m]^2^[m]", NULL, &err) != te_interp_units("[m]^2^[m]", NULL, &err));
        lok(err > 0);
    }

    /* Complex. */
    {
        int err;
        te_expr *n = te_compile_units_complex("(3[V] + 4i[V]) / 2[ohm]", 0, 0, "mA", &err);
        lok(n);
        te_complex r = te_eval_complex(n);
        lfequal(creal(r), 1500);
        lfequal(cimag(r), 2000);
        te_free(n);

        n = te_compile_units_complex("sqrt(-4[m^2])", 0, 0, "cm", &err);
        r = te_eval_complex(n);
        lfequal(creal(r), 0);
        lfequal(cimag(r), 200);
        te_free(n);

        n = te_compile_units_complex("abs(3[m] + 4i[m]) + re(1[m]+1i[m])", 0, 0, "m", &err);
        lok(n);
        lfequal(creal(te_eval_complex(n)), 6);
        te_free(n);

        te_complex z = 2;
        te_variable vars[] = {{"z", &z, TE_VARIABLE, 0, "km"}};
        n = te_compile_units_complex("(z^2)^(1/2) + 1i[m]", vars, 1, "m", &err);
        lok(n);
        r = te_eval_complex(n);
        lfequal(creal(r), 2000);
        lfequal(cimag(r), 1);
        te_free(n);

        lok(!te_compile_units_complex("[m]^(1+i)", 0, 0, NULL, &err));
        lok(err > 0);
        lok(!te_compile_units_complex("1[m] + 1[s]", 0, 0, NULL, &err));
        lok(err > 0);
    }
}
#endif



int main(int argc, char *argv[])
{
    lrun("Results", test_results);
    lrun("Syntax", test_syntax);
    lrun("NaNs", test_nans);
    lrun("INFs", test_infs);
    lrun("Variables", test_variables);
    lrun("Functions", test_functions);
    lrun("Dynamic", test_dynamic);
    lrun("Closure", test_closure);
    lrun("Optimize", test_optimize);
    lrun("Pow", test_pow);
    lrun("Combinatorics", test_combinatorics);
    lrun("Logic", test_logic);
    lrun("Depth", test_depth);
    lrun("Number", test_number);
    lrun("Locale", test_locale);
    lrun("Complex", test_complex);
    lrun("Unicode", test_unicode);
#ifdef TE_UNITS
    lrun("Units", test_units);
#endif
    lresults();

    return lfails != 0;
}
