// SPDX-License-Identifier: Zlib
/*
 * TINYEXPR - Tiny recursive descent parser and evaluation engine in C
 *
 * Copyright (c) 2015-2026 Lewis Van Winkle
 *
 * http://CodePlea.com
 *
 * A complex-number port of TinyExpr, by SifeYassine: adds te_*_complex.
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

/* COMPILE TIME OPTIONS */

/* Exponentiation associativity:
For a^b^c = (a^b)^c and -a^b = (-a)^b do nothing.
For a^b^c = a^(b^c) and -a^b = -(a^b) uncomment the next line.*/
/* #define TE_POW_FROM_RIGHT */

/* Logarithms
For log = base 10 log do nothing
For log = natural log uncomment the next line. */
/* #define TE_NAT_LOG */

/* Physical units
For te_*_units, with units in brackets (90[km/h]), uncomment the next line. */
/* #define TE_UNITS */

#include "tinyexpr.h"
#include <stdlib.h>
#include <math.h>
#include <complex.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>

#ifndef NAN
#define NAN (0.0/0.0)
#endif

#ifndef INFINITY
#define INFINITY (1.0/0.0)
#endif


enum {
    TOK_NULL = TE_CLOSURE7+1, TOK_ERROR, TOK_END, TOK_SEP,
    TOK_OPEN, TOK_CLOSE, TOK_NUMBER, TOK_VARIABLE, TOK_INFIX, TOK_UNIT
};

/* Binary operator precedence, lowest first. PREC_NONE marks tokens that
   are never a binary operator (e.g. unary "!"). */
enum {
    PREC_NONE, PREC_LIST, PREC_OR, PREC_AND, PREC_EQ,
    PREC_REL, PREC_SUM, PREC_TERM, PREC_POW
};


enum {TE_CONSTANT = 1};

/* Set on the root of an expression from te_compile_complex. */
enum {TE_FLAG_COMPLEX = 64};


#ifdef TE_UNITS
/* Exponents of the SI base quantities m, kg, s, A, K, mol and cd, in
   twelfths, so that square and cube roots of units stay exact. */
#define TE_DIM_DEN 12
typedef struct te_dim {int e[7];} te_dim;
#endif

typedef struct state {
    const char *next;
    int type;
    int prec;
    union {double value; te_complex cvalue; const double *bound; const void *function;};
    void *context;

    const te_variable *lookup;
    int lookup_len;
    int applied_unary;
    int depth;
    int is_complex;
#ifdef TE_UNITS
    int units;                      /* Brackets are accepted. */
    te_dim dim;                     /* Dimension of the last parsed node. */
    double ufactor; te_dim udim;    /* Value of a TOK_UNIT. */
    const char *unit;               /* Unit of a TOK_VARIABLE. */
    const te_variable *var;         /* Entry of a function token... */
    int builtin;                    /* ...and whether it is a builtin. */
#endif
} state;


#define TYPE_MASK(TYPE) ((TYPE)&0x0000001F)

#define IS_PURE(TYPE) (((TYPE) & TE_FLAG_PURE) != 0)
#define IS_FUNCTION(TYPE) (((TYPE) & TE_FUNCTION0) != 0)
#define IS_CLOSURE(TYPE) (((TYPE) & TE_CLOSURE0) != 0)
#define ARITY(TYPE) ( ((TYPE) & (TE_FUNCTION0 | TE_CLOSURE0)) ? ((TYPE) & 0x00000007) : 0 )
#define NEW_EXPR(type, ...) new_expr((type), (const te_expr*[]){__VA_ARGS__})
#define CHECK_NULL(ptr, ...) if ((ptr) == NULL) { __VA_ARGS__; return NULL; }

#ifndef TE_MAX_DEPTH
#define TE_MAX_DEPTH 512
#endif

/* Character classes, in ASCII whatever the locale: isalpha() accepts
   accented letters in single-byte locales such as ISO-8859-1. */
static int te_isdigit(int c) {return c >= '0' && c <= '9';}
static int te_isxdigit(int c) {return te_isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');}
static int te_isalpha(int c) {return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');}
static int te_isalnum(int c) {return te_isalpha(c) || te_isdigit(c);}


static int greek_letter(int cp) {
    /* The Greek letters allowed in names: those that look like no Latin
       letter, without accents. Returns the letter for code point cp, with
       look-alikes typed by some keyboards (Mac Option+J gives ∆, not Δ) or
       by LaTeX (ϕ for φ) mapped to it, or 0. */
    switch (cp) {
        case 0x2206: return 0x394;  /* ∆ INCREMENT -> Δ */
        case 0x00B5: return 0x3BC;  /* µ MICRO SIGN -> μ */
        case 0x2126: return 0x3A9;  /* Ω OHM SIGN -> Ω */
        case 0x03D5: return 0x3C6;  /* ϕ -> φ */
        case 0x03F5: return 0x3B5;  /* ϵ -> ε */
        case 0x03D1: return 0x3B8;  /* ϑ -> θ */
        /* Γ Δ Θ Λ Ξ Π Σ Φ Ψ Ω */
        case 0x393: case 0x394: case 0x398: case 0x39B: case 0x39E:
        case 0x3A0: case 0x3A3: case 0x3A6: case 0x3A8: case 0x3A9:
            return cp;
    }
    /* α to ω, but not ν, ο (like v and o) or the final ς. */
    if (cp >= 0x3B1 && cp <= 0x3C9 && cp != 0x3BD && cp != 0x3BF && cp != 0x3C2) return cp;
    return 0;
}

static int name_char(const char *p, int *c) {
    /* Length in bytes of the name character at p (an ASCII letter, digit
       or underscore, or an allowed Greek letter in UTF-8), setting *c to
       the character, or 0. */
    const unsigned char *u = (const unsigned char *)p;
    int cp;
    if (te_isalnum(u[0]) || u[0] == '_') {*c = u[0]; return 1;}
    if ((u[0] & 0xE0) == 0xC0 && (u[1] & 0xC0) == 0x80) {
        cp = (u[0] & 0x1F) << 6 | (u[1] & 0x3F);
        return (*c = greek_letter(cp)) ? 2 : 0;
    }
    if ((u[0] & 0xF0) == 0xE0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80) {
        cp = (u[0] & 0x0F) << 12 | (u[1] & 0x3F) << 6 | (u[2] & 0x3F);
        return (*c = greek_letter(cp)) ? 3 : 0;
    }
    return 0;
}

static int name_start(const char *p) {
    /* A name starts with a letter. */
    int c;
    return name_char(p, &c) && !te_isdigit(c) && c != '_';
}

static te_expr *new_expr(const int type, const te_expr *parameters[]) {
    const int arity = ARITY(type);
    const int psize = sizeof(void*) * arity;
    const int size = sizeof(te_expr) + psize + (IS_CLOSURE(type) ? sizeof(void*) : 0);
    te_expr *ret = te_mem_alloc(size);
    CHECK_NULL(ret);

    memset(ret, 0, size);
    if (arity && parameters) {
        memcpy(ret->parameters, parameters, psize);
    }
    ret->type = type;
    return ret;
}


static te_expr *new_fun(int type, const void *function, te_expr *a, te_expr *b) {
    /* Builds a function node over a (and b, for arity 2), taking
       ownership of both: on any failure they are freed and NULL returned. */
    te_expr *ret = !a || (ARITY(type) == 2 && !b) ? NULL : NEW_EXPR(type, a, b);
    if (!ret) {
        te_free(a);
        te_free(b);
        return NULL;
    }
    ret->function = function;
    return ret;
}


static void te_free_parameters(te_expr *n) {
    int i;
    if (!n) return;
    for (i = 0; i < ARITY(n->type); ++i) te_free(n->parameters[i]);
}


void te_free(te_expr *n) {
    te_free_parameters(n);
    te_mem_free(n);
}


static double pi(void) {return 3.14159265358979323846;}
static double e(void) {return 2.71828182845904523536;}
static double phi(void) {return 1.61803398874989484820;} /* Golden ratio. */
static double fac(double a) {
    if (!(a >= 0.0))
        return NAN;
    if (a > UINT_MAX)
        return INFINITY;
    unsigned int ua = (unsigned int)(a);
    unsigned long long int result = 1, i;
    for (i = 1; i <= ua; i++) {
        if (i > ULLONG_MAX / result)
            return INFINITY;
        result *= i;
    }
    return (double)result;
}
static unsigned long long int gcd(unsigned long long int a, unsigned long long int b) {
    while (b) {
        unsigned long long int t = a % b;
        a = b;
        b = t;
    }
    return a;
}
static double ncr(double n, double r) {
    if (!(n >= 0.0) || !(r >= 0.0) || n < r) return NAN;
    if (n > UINT_MAX || r > UINT_MAX) return INFINITY;
    unsigned long long int un = (unsigned int)(n), ur = (unsigned int)(r), i;
    unsigned long long int result = 1;
    if (ur > un / 2) ur = un - ur;
    for (i = 1; i <= ur; i++) {
        /* result * m / i is an exact integer, so reduce by gcd(result, i)
         * first and the remaining divisor of i must divide m. */
        unsigned long long int m = un - ur + i;
        unsigned long long int g = gcd(result, i);
        result /= g;
        m /= i / g;
        if (result > ULLONG_MAX / m)
            return INFINITY;
        result *= m;
    }
    return result;
}
static double npr(double n, double r) {return ncr(n, r) * fac(r);}

#ifdef _MSC_VER
#pragma function (ceil)
#pragma function (floor)
#endif

static const te_variable functions[] = {
    /* must be in alphabetical order */
    {"abs", fabs,     TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"acos", acos,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"acosh", acosh,  TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"asin", asin,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"asinh", asinh,  TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"atan", atan,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"atan2", atan2,  TE_FUNCTION2 | TE_FLAG_PURE, 0},
    {"atanh", atanh,  TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"ceil", ceil,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"cos", cos,      TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"cosh", cosh,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"e", e,          TE_FUNCTION0 | TE_FLAG_PURE, 0},
    {"exp", exp,      TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"fac", fac,      TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"floor", floor,  TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"ln", log,       TE_FUNCTION1 | TE_FLAG_PURE, 0},
#ifdef TE_NAT_LOG
    {"log", log,      TE_FUNCTION1 | TE_FLAG_PURE, 0},
#else
    {"log", log10,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
#endif
    {"log10", log10,  TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"ncr", ncr,      TE_FUNCTION2 | TE_FLAG_PURE, 0},
    {"npr", npr,      TE_FUNCTION2 | TE_FLAG_PURE, 0},
    {"phi", phi,      TE_FUNCTION0 | TE_FLAG_PURE, 0},
    {"pi", pi,        TE_FUNCTION0 | TE_FLAG_PURE, 0},
    {"pow", pow,      TE_FUNCTION2 | TE_FLAG_PURE, 0},
    {"sin", sin,      TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"sinh", sinh,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"sqrt", sqrt,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"tan", tan,      TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"tanh", tanh,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"\xCF\x80", pi,  TE_FUNCTION0 | TE_FLAG_PURE, 0}, /* π, sorts after ASCII */
    {"\xCF\x86", phi, TE_FUNCTION0 | TE_FLAG_PURE, 0}, /* φ */
    {"\xCF\x95", phi, TE_FUNCTION0 | TE_FLAG_PURE, 0}, /* ϕ */
    {0, 0, 0, 0}
};


static te_complex make_complex(double re, double im) {
    /* Sets the parts directly: re + im * I would turn an infinite im into
       a NaN real part. */
    union {te_complex z; double d[2];} u;
    u.d[0] = re;
    u.d[1] = im;
    return u.z;
}

static te_complex c_pi(void) {return 3.14159265358979323846;}
static te_complex c_e(void) {return 2.71828182845904523536;}
static te_complex c_phi(void) {return 1.61803398874989484820;}
static te_complex c_i(void) {return make_complex(0.0, 1.0);}
static te_complex c_abs(te_complex a) {return cabs(a);}
static te_complex c_arg(te_complex a) {return carg(a);}
static te_complex c_re(te_complex a) {return creal(a);}
static te_complex c_im(te_complex a) {return cimag(a);}
static te_complex c_log10(te_complex a) {return clog(a) / log(10.0);}

static const te_variable complex_functions[] = {
    /* must be in alphabetical order */
    {"abs", c_abs,      TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"acos", cacos,     TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"acosh", cacosh,   TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"arg", c_arg,      TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"asin", casin,     TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"asinh", casinh,   TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"atan", catan,     TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"atanh", catanh,   TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"conj", conj,      TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"cos", ccos,       TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"cosh", ccosh,     TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"e", c_e,          TE_FUNCTION0 | TE_FLAG_PURE, 0},
    {"exp", cexp,       TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"i", c_i,          TE_FUNCTION0 | TE_FLAG_PURE, 0},
    {"im", c_im,        TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"ln", clog,        TE_FUNCTION1 | TE_FLAG_PURE, 0},
#ifdef TE_NAT_LOG
    {"log", clog,       TE_FUNCTION1 | TE_FLAG_PURE, 0},
#else
    {"log", c_log10,    TE_FUNCTION1 | TE_FLAG_PURE, 0},
#endif
    {"log10", c_log10,  TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"phi", c_phi,      TE_FUNCTION0 | TE_FLAG_PURE, 0},
    {"pi", c_pi,        TE_FUNCTION0 | TE_FLAG_PURE, 0},
    {"pow", cpow,       TE_FUNCTION2 | TE_FLAG_PURE, 0},
    {"re", c_re,        TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"sin", csin,       TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"sinh", csinh,     TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"sqrt", csqrt,     TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"tan", ctan,       TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"tanh", ctanh,     TE_FUNCTION1 | TE_FLAG_PURE, 0},
    {"\xCF\x80", c_pi,  TE_FUNCTION0 | TE_FLAG_PURE, 0}, /* π, sorts after ASCII */
    {"\xCF\x86", c_phi, TE_FUNCTION0 | TE_FLAG_PURE, 0}, /* φ */
    {"\xCF\x95", c_phi, TE_FUNCTION0 | TE_FLAG_PURE, 0}, /* ϕ */
    {0, 0, 0, 0}
};

static const te_variable *find_builtin(const state *s, const char *name, int len) {
    const te_variable *table = s->is_complex ? complex_functions : functions;
    int imin = 0, imax = (s->is_complex ? sizeof(complex_functions) : sizeof(functions)) / sizeof(te_variable) - 2;

    while (imax >= imin) {
        const int i = imin + (imax - imin) / 2;
        int c = strncmp(name, table[i].name, len);
        if (!c) c = '\0' - table[i].name[len];
        if (c == 0) return table + i;
        if (c > 0) imin = i + 1; else imax = i - 1;
    }
    return 0;
}

static const te_variable *find_lookup(const state *s, const char *name, int len) {
    int i;
    for (i = 0; s->lookup && i < s->lookup_len; ++i) {
        const te_variable *var = s->lookup + i;
        /* Compares by character, so that ∆x finds Δx. */
        const char *a = name, *b = var->name;
        int ca, cb, la, lb;
        while (a < name + len && (la = name_char(a, &ca)) && (lb = name_char(b, &cb)) && ca == cb) {
            a += la;
            b += lb;
        }
        if (a == name + len && *b == '\0') return var;
    }
    return 0;
}


static double add(double a, double b) {return a + b;}
static double sub(double a, double b) {return a - b;}
static double mul(double a, double b) {return a * b;}
static double divide(double a, double b) {return a / b;}
static double negate(double a) {return -a;}
static double comma(double a, double b) {(void)a; return b;}

static double greater(double a, double b) {return a > b;}
static double greater_eq(double a, double b) {return a >= b;}
static double lower(double a, double b) {return a < b;}
static double lower_eq(double a, double b) {return a <= b;}
static double equal(double a, double b) {return a == b;}
static double not_equal(double a, double b) {return a != b;}
static double logical_and(double a, double b) {return a != 0.0 && b != 0.0;}
static double logical_or(double a, double b) {return a != 0.0 || b != 0.0;}
static double logical_not(double a) {return a == 0.0;}
static double logical_notnot(double a) {return a != 0.0;}
static double negate_logical_not(double a) {return -(a == 0.0);}
static double negate_logical_notnot(double a) {return -(a != 0.0);}

static te_complex c_add(te_complex a, te_complex b) {return a + b;}
static te_complex c_sub(te_complex a, te_complex b) {return a - b;}
static te_complex c_mul(te_complex a, te_complex b) {return a * b;}
static te_complex c_divide(te_complex a, te_complex b) {return a / b;}
/* Part by part rather than -a, so a zero part stays +0: -1 is -1+0i, just
   above the branch cut, and sqrt(-1) is i rather than -i. */
static te_complex c_negate(te_complex a) {return make_complex(0.0 - creal(a), 0.0 - cimag(a));}
static te_complex c_comma(te_complex a, te_complex b) {(void)a; return b;}


#ifdef TE_UNITS

static double eval(const te_expr *n);
static te_complex eval_complex(const te_expr *n);
static void to_complex(te_expr *n);

typedef struct te_unit {
    const char *name;
    double factor;          /* Value in SI base units. */
    signed char d[7];       /* Dimension: m, kg, s, A, K, mol, cd. */
    char prefixable;        /* Accepts SI prefixes (km, mA...). */
} te_unit;

static const te_unit unit_table[] = {
    {"m",   1,      {1,0,0,0,0,0,0}, 1},
    {"g",   1e-3,   {0,1,0,0,0,0,0}, 1},
    {"s",   1,      {0,0,1,0,0,0,0}, 1},
    {"A",   1,      {0,0,0,1,0,0,0}, 1},
    {"K",   1,      {0,0,0,0,1,0,0}, 1},
    {"mol", 1,      {0,0,0,0,0,1,0}, 1},
    {"cd",  1,      {0,0,0,0,0,0,1}, 1},
    {"rad", 1,      {0,0,0,0,0,0,0}, 1},
    {"sr",  1,      {0,0,0,0,0,0,0}, 0},
    {"deg", 3.14159265358979323846 / 180, {0,0,0,0,0,0,0}, 0},
    {"\xC2\xB0", 3.14159265358979323846 / 180, {0,0,0,0,0,0,0}, 0}, /* ° */
    {"Hz",  1,      {0,0,-1,0,0,0,0}, 1},
    {"N",   1,      {1,1,-2,0,0,0,0}, 1},
    {"Pa",  1,      {-1,1,-2,0,0,0,0}, 1},
    {"J",   1,      {2,1,-2,0,0,0,0}, 1},
    {"W",   1,      {2,1,-3,0,0,0,0}, 1},
    {"C",   1,      {0,0,1,1,0,0,0}, 1},
    {"V",   1,      {2,1,-3,-1,0,0,0}, 1},
    {"F",   1,      {-2,-1,4,2,0,0,0}, 1},
    {"ohm", 1,      {2,1,-3,-2,0,0,0}, 1},
    {"\xCE\xA9", 1, {2,1,-3,-2,0,0,0}, 1}, /* Ω, U+03A9 GREEK CAPITAL LETTER OMEGA */
    {"\xE2\x84\xA6", 1, {2,1,-3,-2,0,0,0}, 1}, /* Ω, U+2126 OHM SIGN */
    {"S",   1,      {-2,-1,3,2,0,0,0}, 1},
    {"Wb",  1,      {2,1,-2,-1,0,0,0}, 1},
    {"T",   1,      {0,1,-2,-1,0,0,0}, 1},
    {"H",   1,      {2,1,-2,-2,0,0,0}, 1},
    {"L",   1e-3,   {3,0,0,0,0,0,0}, 1},
    {"l",   1e-3,   {3,0,0,0,0,0,0}, 1},
    {"t",   1e3,    {0,1,0,0,0,0,0}, 1},
    {"eV",  1.602176634e-19, {2,1,-2,0,0,0,0}, 1},
    {"Wh",  3600,   {2,1,-2,0,0,0,0}, 1},
    {"cal", 4.184,  {2,1,-2,0,0,0,0}, 1},
    {"bar", 1e5,    {-1,1,-2,0,0,0,0}, 1},
    {"min", 60,     {0,0,1,0,0,0,0}, 0},
    {"h",   3600,   {0,0,1,0,0,0,0}, 0},
    {"d",   86400,  {0,0,1,0,0,0,0}, 0},
    {"in",  0.0254, {1,0,0,0,0,0,0}, 0},
    {"ft",  0.3048, {1,0,0,0,0,0,0}, 0},
    {"yd",  0.9144, {1,0,0,0,0,0,0}, 0},
    {"mi",  1609.344, {1,0,0,0,0,0,0}, 0},
    {"nmi", 1852,   {1,0,0,0,0,0,0}, 0},
    {"angstrom", 1e-10, {1,0,0,0,0,0,0}, 0},
    {"\xC3\x85", 1e-10, {1,0,0,0,0,0,0}, 0},     /* Å, U+00C5 LATIN CAPITAL LETTER A WITH RING ABOVE */
    {"\xE2\x84\xAB", 1e-10, {1,0,0,0,0,0,0}, 0}, /* Å, U+212B ANGSTROM SIGN */
    {"kn",  1852.0 / 3600, {1,0,-1,0,0,0,0}, 0},
    {"lb",  0.45359237, {0,1,0,0,0,0,0}, 0},
    {"oz",  0.028349523125, {0,1,0,0,0,0,0}, 0},
    {"atm", 101325, {-1,1,-2,0,0,0,0}, 0},
    {"psi", 6894.757293168361, {-1,1,-2,0,0,0,0}, 0},
};

static const struct {const char *name; double scale; int divide;} prefixes[] = {
    /* "da" before "d", so that "dam" is a decametre. */
    {"Y", 1e24, 0}, {"Z", 1e21, 0}, {"E", 1e18, 0}, {"P", 1e15, 0},
    {"T", 1e12, 0}, {"G", 1e9, 0}, {"M", 1e6, 0}, {"k", 1e3, 0},
    {"h", 1e2, 0}, {"da", 1e1, 0}, {"d", 1e1, 1}, {"c", 1e2, 1},
    {"m", 1e3, 1}, {"u", 1e6, 1},
    {"\xC2\xB5", 1e6, 1}, /* µ, U+00B5 MICRO SIGN */
    {"\xCE\xBC", 1e6, 1}, /* μ, U+03BC GREEK SMALL LETTER MU */
    {"n", 1e9, 1}, {"p", 1e12, 1}, {"f", 1e15, 1}, {"a", 1e18, 1},
    {"z", 1e21, 1}, {"y", 1e24, 1}
};

static const te_unit *find_unit(const char *name, int len) {
    int i;
    for (i = 0; i < (int)(sizeof(unit_table) / sizeof(*unit_table)); ++i) {
        if (strncmp(name, unit_table[i].name, len) == 0 && unit_table[i].name[len] == '\0') return unit_table + i;
    }
    return 0;
}

static int lookup_unit(const char *name, int len, double *f, te_dim *d) {
    /* A whole name wins over prefix + unit, so "min" is a minute and "Pa"
       a pascal, not a milli-inch or a peta-year. */
    const te_unit *u = find_unit(name, len);
    double factor = u ? u->factor : 0.0;
    int i;
    for (i = 0; !u && i < (int)(sizeof(prefixes) / sizeof(*prefixes)); ++i) {
        const int plen = strlen(prefixes[i].name);
        if (plen >= len || strncmp(name, prefixes[i].name, plen) != 0) continue;
        u = find_unit(name + plen, len - plen);
        if (u && !u->prefixable) u = 0;
        if (u) factor = prefixes[i].divide ? u->factor / prefixes[i].scale : u->factor * prefixes[i].scale;
    }
    if (!u) return 0;
    *f = factor;
    for (i = 0; i < 7; ++i) d->e[i] = u->d[i] * TE_DIM_DEN;
    return 1;
}


static int dim_zero(const te_dim *a) {
    int i;
    for (i = 0; i < 7; ++i) if (a->e[i]) return 0;
    return 1;
}

static int dim_eq(const te_dim *a, const te_dim *b) {
    return memcmp(a, b, sizeof(te_dim)) == 0;
}

static void dim_combine(te_dim *r, const te_dim *a, const te_dim *b, int sign) {
    int i;
    for (i = 0; i < 7; ++i) r->e[i] = a->e[i] + sign * b->e[i];
}

static int dim_scale(te_dim *r, const te_dim *a, double p) {
    /* Raises a dimension to the power p; fails unless every exponent stays
       a whole number of twelfths. */
    te_dim t;
    int i;
    if (!isfinite(p)) return 0;
    for (i = 0; i < 7; ++i) {
        const double v = a->e[i] * p, rv = floor(v + 0.5);
        if (fabs(v - rv) > 1e-9 * (fabs(v) > 1.0 ? fabs(v) : 1.0) || fabs(rv) > 1000 * TE_DIM_DEN) return 0;
        t.e[i] = (int)rv;
    }
    *r = t;
    return 1;
}


/* Unit expressions, as in [kg*m^2/s^2], [J/(kg*K)] or [kg·m²/s²]:
       <uexpr>  =  <uterm> {("*" | "·" | "⋅" | "/") <uterm>}
       <uterm>  =  <uatom> ["^" ["-" | "−" | "+"] <digits>
                            | ["⁻" | "⁺"] <superscript digits>]
       <uatom>  =  <name> | "1" | "(" <uexpr> ")"
   On failure, *pp is left at the offending character. */

static int utf8_match(const char *p, const char *seq) {
    /* Length of seq if p starts with it, else 0. */
    const int n = strlen(seq);
    return strncmp(p, seq, n) == 0 ? n : 0;
}

static int unit_times(const char *p) {
    /* "*", or U+00B7 MIDDLE DOT or U+22C5 DOT OPERATOR. */
    return *p == '*' ? 1 : utf8_match(p, "\xC2\xB7") + utf8_match(p, "\xE2\x8B\x85");
}

static int superscript(const char *p, int *digit) {
    /* Length of a superscript digit (¹ ² ³ in Latin-1, the rest at
       U+2070), setting *digit, else 0. A superscript sign sets -1 or -2. */
    const unsigned char *u = (const unsigned char *)p;
    if (u[0] == 0xC2 && (u[1] == 0xB2 || u[1] == 0xB3)) {*digit = u[1] - 0xB0; return 2;}
    if (u[0] == 0xC2 && u[1] == 0xB9) {*digit = 1; return 2;}
    if (u[0] == 0xE2 && u[1] == 0x81) {
        if (u[2] == 0xB0 || (u[2] >= 0xB4 && u[2] <= 0xB9)) {*digit = u[2] - 0xB0; return 3;}
        if (u[2] == 0xBB) {*digit = -1; return 3;} /* ⁻ */
        if (u[2] == 0xBA) {*digit = -2; return 3;} /* ⁺ */
    }
    return 0;
}

static const char *skip_space(const char *p) {
    while (*p == ' ' || *p == '\t') p++;
    return p;
}

static int unit_expr(const char **pp, double *f, te_dim *d, int depth);

static int unit_atom(const char **pp, double *f, te_dim *d, int depth) {
    const char *p = skip_space(*pp), *start = p;
    *pp = p;
    if (*p == '(') {
        if (depth >= 16) return 0;
        *pp = p + 1;
        if (!unit_expr(pp, f, d, depth + 1)) return 0;
        *pp = skip_space(*pp);
        if (**pp != ')') return 0;
        (*pp)++;
        return 1;
    }
    if (*p == '1' && !te_isdigit((unsigned char)p[1]) && p[1] != '.') {
        *f = 1.0;
        memset(d, 0, sizeof(*d));
        *pp = p + 1;
        return 1;
    }
    for (;;) {
        int digit;
        if (te_isalpha((unsigned char)*p)) {
            p++;
        } else if ((unsigned char)*p >= 0x80 && !superscript(p, &digit) && !unit_times(p)) {
            /* A whole UTF-8 sequence, such as µ or Ω. */
            p++;
            while (((unsigned char)*p & 0xC0) == 0x80) p++;
        } else {
            break;
        }
    }
    if (p == start || !lookup_unit(start, p - start, f, d)) return 0;
    *pp = p;
    return 1;
}

static int unit_term(const char **pp, double *f, te_dim *d, int depth) {
    const char *p;
    int n = 0, sign = 1, i, len, digit;
    if (!unit_atom(pp, f, d, depth)) return 0;
    p = skip_space(*pp);
    if (*p == '^') {
        /* m^2, s^-1 */
        p = skip_space(p + 1);
        if (*p == '-' || *p == '+') sign = *p++ == '-' ? -1 : 1;
        else if ((len = utf8_match(p, "\xE2\x88\x92"))) {sign = -1; p += len;}
        *pp = p;
        if (!te_isdigit((unsigned char)*p)) return 0;
        while (te_isdigit((unsigned char)*p)) {
            n = n * 10 + (*p - '0');
            if (n > 64) {*pp = p; return 0;}
            p++;
        }
    } else if ((len = superscript(p, &digit))) {
        /* m², s⁻¹ */
        if (digit < 0) {
            sign = digit == -1 ? -1 : 1;
            p += len;
            *pp = p;
            if (!(len = superscript(p, &digit)) || digit < 0) return 0;
        }
        while ((len = superscript(p, &digit)) && digit >= 0) {
            n = n * 10 + digit;
            if (n > 64) {*pp = p; return 0;}
            p += len;
        }
    } else {
        return 1;
    }
    n *= sign;
    *f = pow(*f, n);
    for (i = 0; i < 7; ++i) d->e[i] *= n;
    *pp = p;
    return 1;
}

static int unit_expr(const char **pp, double *f, te_dim *d, int depth) {
    if (!unit_term(pp, f, d, depth)) return 0;
    for (;;) {
        const char *p = skip_space(*pp);
        const int times = unit_times(p);
        double f2;
        te_dim d2;
        if (!times && *p != '/') return 1;
        *pp = p + (times ? times : 1);
        if (!unit_term(pp, &f2, &d2, depth)) return 0;
        if (times) *f *= f2; else *f /= f2;
        dim_combine(d, d, &d2, times ? 1 : -1);
    }
}

static int parse_unit(const char *str, char end, double *f, te_dim *d, const char **stop) {
    /* Parses a whole unit expression up to the character end. */
    const char *p = str;
    const int ok = unit_expr(&p, f, d, 0) && *(p = skip_space(p)) == end;
    if (stop) *stop = p;
    return ok;
}


static void unit_token(state *s) {
    /* Called after a "[". */
    const char *stop;
    if (s->units && parse_unit(s->next, ']', &s->ufactor, &s->udim, &stop)) {
        s->type = TOK_UNIT;
        s->next = stop + 1;
    } else {
        s->type = TOK_ERROR;
        if (s->units) s->next = *stop ? stop + 1 : stop;
    }
}


static te_expr *new_constant(const state *s, double value) {
    te_expr *ret = new_expr(TE_CONSTANT, 0);
    CHECK_NULL(ret);
    if (s->is_complex) ret->cvalue = value; else ret->value = value;
    return ret;
}


static int is_constant_tree(const te_expr *n) {
    int i;
    if (n->type == TE_CONSTANT) return 1;
    if (!IS_FUNCTION(n->type) || IS_CLOSURE(n->type) || !IS_PURE(n->type)) return 0;
    for (i = 0; i < ARITY(n->type); ++i) {
        if (!is_constant_tree(n->parameters[i])) return 0;
    }
    return 1;
}

static int pow_dim(const state *s, const te_dim *a, te_expr *exponent, te_dim *out) {
    /* Dimension of a^exponent, for a dimensionless exponent. A dimensioned
       base needs an exponent known at compile time: m^2, not m^x. */
    double p;
    if (dim_zero(a)) {
        memset(out, 0, sizeof(*out));
        return 1;
    }
    if (!is_constant_tree(exponent)) return 0;
    if (s->is_complex) {
        to_complex(exponent);
        const te_complex z = eval_complex(exponent);
        if (cimag(z) != 0.0) return 0;
        p = creal(z);
    } else {
        p = eval(exponent);
    }
    return dim_scale(out, a, p);
}

static int op_dim(const state *s, const void *function, const te_dim *a, const te_dim *b, te_expr *rhs, te_dim *out) {
    /* Dimension of a binary operator applied to dimensions a and b. */
    te_dim r;
    memset(&r, 0, sizeof(r));
    if (function == add || function == sub || function == fmod) {
        if (!dim_eq(a, b)) return 0;
        r = *a;
    } else if (function == mul || function == divide) {
        dim_combine(&r, a, b, function == mul ? 1 : -1);
    } else if (function == pow) {
        if (!dim_zero(b) || !pow_dim(s, a, rhs, &r)) return 0;
    } else if (function == comma) {
        r = *b;
    } else if (function == logical_and || function == logical_or) {
        if (!dim_zero(a) || !dim_zero(b)) return 0;
    } else {
        /* Comparisons. */
        if (!dim_eq(a, b)) return 0;
    }
    *out = r;
    return 1;
}

static int func_dim(const state *s, const char *name, const te_dim *args, te_expr *n, te_dim *out) {
    /* Dimension of a function call. name is NULL for user functions, which
       take and return dimensionless values. */
    static const char *const keep[] = {"abs", "ceil", "conj", "floor", "im", "re"};
    int i;
    memset(out, 0, sizeof(*out));
    if (name) {
        for (i = 0; i < (int)(sizeof(keep) / sizeof(*keep)); ++i) {
            if (strcmp(name, keep[i]) == 0) {*out = args[0]; return 1;}
        }
        if (strcmp(name, "sqrt") == 0) return dim_scale(out, &args[0], 0.5);
        if (strcmp(name, "pow") == 0) return op_dim(s, pow, &args[0], &args[1], n->parameters[1], out);
        if (strcmp(name, "atan2") == 0) return dim_eq(&args[0], &args[1]);
        if (strcmp(name, "arg") == 0) return 1;
    }
    for (i = 0; i < ARITY(n->type); ++i) {
        if (!dim_zero(&args[i])) return 0;
    }
    return 1;
}

#endif /* TE_UNITS */


/* Powers of ten up to 1e22 are exact doubles, so dividing by one gives a
   correctly rounded literal where multiplying by pow(10, -n) was an ulp off. */
static const double exact_pow10[] = {
    1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
    1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
};

static double parse_number(state *s) {
    /* Parses a decimal or hex constant manually, so that the result does
       not depend on LC_NUMERIC. Sets s->type. */
    const char *p = s->next;
    double value = 0.0;

    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X') &&
        te_isxdigit((unsigned char)p[2])) {
        p += 2;
        while (te_isxdigit((unsigned char)p[0])) {
            const char c = p[0];
            const int d = te_isdigit((unsigned char)c) ? c - '0' :
                          (c >= 'a' ? c - 'a' + 10 : c - 'A' + 10);
            value = value * 16.0 + d;
            p++;
        }
    } else {
        int exponent = 0, digits = 0;

        while (te_isdigit((unsigned char)p[0])) {
            value = value * 10.0 + (p[0] - '0');
            p++; digits++;
        }

        if (p[0] == '.') {
            p++;
            while (te_isdigit((unsigned char)p[0])) {
                value = value * 10.0 + (p[0] - '0');
                p++; digits++; exponent--;
            }
        }

        if (digits == 0) {
            /* A lone '.' is not a number. */
            s->type = TOK_ERROR;
            return 0.0;
        }

        if (p[0] == 'e' || p[0] == 'E') {
            /* Only consume the exponent if digits follow it, so that
               "1e" still parses as the number 1 then the variable e. */
            const char *ep = p + 1;
            int esign = 1, e = 0;

            if (ep[0] == '+') {
                ep++;
            } else if (ep[0] == '-') {
                esign = -1;
                ep++;
            }

            if (te_isdigit((unsigned char)ep[0])) {
                while (te_isdigit((unsigned char)ep[0])) {
                    if (e < 100000000) e = e * 10 + (ep[0] - '0');
                    ep++;
                }
                exponent += esign * e;
                p = ep;
            }
        }

        /* The zero check keeps a huge exponent from producing 0 * inf. */
        if (exponent && value != 0.0) {
            if (exponent < 0 && exponent >= -22) {
                value /= exact_pow10[-exponent];
            } else {
                value *= pow(10.0, exponent);
            }
        }
    }

    s->type = TOK_NUMBER;
    s->next = p;
    return value;
}


static void infix(state *s, const void *function, int prec) {
    s->type = TOK_INFIX;
    s->function = function;
    s->prec = prec;
}

static int match(state *s, char c) {
    if (s->next[0] != c) return 0;
    s->next++;
    return 1;
}

static void next_token(state *s) {
    s->type = TOK_NULL;
    s->prec = PREC_NONE;

    do {
        if (!*s->next) {
            s->type = TOK_END;
            return;
        }

        if (te_isdigit((unsigned char)s->next[0]) || s->next[0] == '.') {
            const double value = parse_number(s);
            if (!s->is_complex) {
                s->value = value;
            } else if (s->next[0] == 'i' && !name_char(s->next + 1, &(int){0})) {
                /* Imaginary literal, e.g. 2i, unless the i starts a name. */
                s->next++;
                s->cvalue = make_complex(0.0, value);
            } else {
                s->cvalue = value;
            }
        } else if (name_start(s->next)) {
            const char *start = s->next;
            int c, len;
            while ((len = name_char(s->next, &c))) s->next += len;

            const te_variable *var = find_lookup(s, start, s->next - start);
#ifdef TE_UNITS
            s->builtin = !var;
#endif
            if (!var) var = find_builtin(s, start, s->next - start);
#ifdef TE_UNITS
            s->var = var;
            if (var) s->unit = var->unit;
#endif

            if (!var) {
                s->type = TOK_ERROR;
            } else if (TYPE_MASK(var->type) == TE_VARIABLE) {
                s->type = TOK_VARIABLE;
                s->bound = var->address;
            } else if (IS_FUNCTION(var->type) != IS_CLOSURE(var->type)) {
                if (IS_CLOSURE(var->type)) s->context = var->context;
                s->type = var->type;
                s->function = var->address;
            } else {
                /* Not a type the header defines. */
                s->type = TOK_ERROR;
            }
        } else if (strncmp(s->next, "\xE2\x88\x92", 3) == 0) {
            /* U+2212 MINUS SIGN, as pasted from typeset text. */
            s->next += 3;
            infix(s, sub, PREC_SUM);
        } else if (s->is_complex && strchr("%!=<>&|", s->next[0])) {
            /* Comparisons, logic and modulo have no complex meaning. */
            s->next++;
            s->type = TOK_ERROR;
        } else {
            switch (s->next++[0]) {
                case '+': infix(s, add, PREC_SUM); break;
                case '-': infix(s, sub, PREC_SUM); break;
                case '*': infix(s, mul, PREC_TERM); break;
                case '/': infix(s, divide, PREC_TERM); break;
                case '^': infix(s, pow, PREC_POW); break;
                case '%': infix(s, fmod, PREC_TERM); break;
                case '!': if (match(s, '=')) infix(s, not_equal, PREC_EQ); else infix(s, logical_not, PREC_NONE); break;
                case '=': if (match(s, '=')) infix(s, equal, PREC_EQ); else s->type = TOK_ERROR; break;
                case '<': if (match(s, '=')) infix(s, lower_eq, PREC_REL); else infix(s, lower, PREC_REL); break;
                case '>': if (match(s, '=')) infix(s, greater_eq, PREC_REL); else infix(s, greater, PREC_REL); break;
                case '&': if (match(s, '&')) infix(s, logical_and, PREC_AND); else s->type = TOK_ERROR; break;
                case '|': if (match(s, '|')) infix(s, logical_or, PREC_OR); else s->type = TOK_ERROR; break;
                case '(': s->type = TOK_OPEN; break;
                case ')': s->type = TOK_CLOSE; break;
                case ',': s->type = TOK_SEP; s->function = comma; s->prec = PREC_LIST; break;
                case ' ': case '\t': case '\n': case '\r': break;
#ifdef TE_UNITS
                case '[': unit_token(s); break;
#endif
                default: s->type = TOK_ERROR; break;
            }
        }
    } while (s->type == TOK_NULL);
}


static te_expr *binary(state *s, int prec);
static te_expr *power(state *s);

static te_expr *base(state *s) {
    /* <base>      =    <constant> | <variable> | <function-0> {"(" ")"} | <function-1> <power> | <function-X> "(" <expr> {"," <expr>} ")" | "(" <list> ")" */
    te_expr *ret;
    int arity;
#ifdef TE_UNITS
    /* Dimension of this node, and of the arguments of a function. */
    te_dim d, args[7];
    memset(&d, 0, sizeof(d));
    memset(args, 0, sizeof(args));
    const char *fname = NULL;
#endif

    switch (TYPE_MASK(s->type)) {
        case TOK_NUMBER:
            ret = new_expr(TE_CONSTANT, 0);
            CHECK_NULL(ret);

            if (s->is_complex) ret->cvalue = s->cvalue; else ret->value = s->value;
            next_token(s);
#ifdef TE_UNITS
            /* A number with a unit, as in 90[km/h]. */
            if (s->type == TOK_UNIT) {
                if (s->is_complex) ret->cvalue *= s->ufactor; else ret->value *= s->ufactor;
                d = s->udim;
                next_token(s);
            }
#endif
            break;

#ifdef TE_UNITS
        case TYPE_MASK(TOK_UNIT):
            /* A unit on its own, as in x*[m]. (TOK_UNIT is above 0x1F.) */
            ret = new_constant(s, s->ufactor);
            CHECK_NULL(ret);

            d = s->udim;
            next_token(s);
            break;
#endif

        case TOK_VARIABLE:
            ret = new_expr(TE_VARIABLE, 0);
            CHECK_NULL(ret);

            ret->bound = s->bound;
#ifdef TE_UNITS
            if (s->units && s->unit && *s->unit) {
                /* Converts the variable to SI as it is read. */
                double f;
                if (!parse_unit(s->unit, '\0', &f, &d, NULL)) {
                    s->type = TOK_ERROR;
                    break;
                }
                if (f != 1.0) {
                    ret = new_fun(TE_FUNCTION2 | TE_FLAG_PURE, mul, ret, new_constant(s, f));
                    CHECK_NULL(ret);
                }
            }
#endif
            next_token(s);
            break;

        case TE_FUNCTION0: case TE_FUNCTION1: case TE_FUNCTION2: case TE_FUNCTION3:
        case TE_FUNCTION4: case TE_FUNCTION5: case TE_FUNCTION6: case TE_FUNCTION7:
        case TE_CLOSURE0: case TE_CLOSURE1: case TE_CLOSURE2: case TE_CLOSURE3:
        case TE_CLOSURE4: case TE_CLOSURE5: case TE_CLOSURE6: case TE_CLOSURE7:
            arity = ARITY(s->type);
#ifdef TE_UNITS
            if (s->builtin) fname = s->var->name;
#endif

            ret = new_expr(s->type, 0);
            CHECK_NULL(ret);

            ret->function = s->function;
            if (IS_CLOSURE(s->type)) ret->parameters[arity] = s->context;
            next_token(s);

            if (arity == 1) {
                ret->parameters[0] = power(s);
                CHECK_NULL(ret->parameters[0], te_free(ret));
#ifdef TE_UNITS
                args[0] = s->dim;
#endif
            } else if (s->type == TOK_OPEN) {
                int i = 0;
                next_token(s);
                while (i < arity) {
                    ret->parameters[i] = binary(s, PREC_OR);
                    CHECK_NULL(ret->parameters[i], te_free(ret));
#ifdef TE_UNITS
                    args[i] = s->dim;
#endif
                    i++;
                    if (i < arity) {
                        if (s->type != TOK_SEP) break;
                        next_token(s);
                    }
                }
                if (i != arity || s->type != TOK_CLOSE) {
                    s->type = TOK_ERROR;
                } else {
                    next_token(s);
                }
            } else if (arity != 0) {
                /* Parentheses are optional only on a 0-arity function. */
                s->type = TOK_ERROR;
            }
#ifdef TE_UNITS
            if (s->units && s->type != TOK_ERROR && !func_dim(s, fname, args, ret, &d)) s->type = TOK_ERROR;
#endif
            break;

        case TOK_OPEN:
            next_token(s);
            ret = binary(s, PREC_LIST);
            CHECK_NULL(ret);
#ifdef TE_UNITS
            d = s->dim;
#endif

            if (s->type != TOK_CLOSE) {
                s->type = TOK_ERROR;
            } else {
                next_token(s);
            }
            break;

        default:
            ret = new_expr(0, 0);
            CHECK_NULL(ret);

            s->type = TOK_ERROR;
            ret->value = NAN;
            break;
    }

#ifdef TE_UNITS
    s->dim = d;
#endif
    return ret;
}


static te_expr *power(state *s) {
    /* <power>     =    {("-" | "+" | "!")} <base> */
    static double (*const unary[2][3])(double) = {
        {NULL, logical_not, logical_notnot},
        {negate, negate_logical_not, negate_logical_notnot}
    };
    int sign = 1, logical = 0;

    /* A sign after a "!" is dropped, since !(-x) == !x. */
    while (s->type == TOK_INFIX && (s->function == add || s->function == sub || s->function == logical_not)) {
        if (s->function == logical_not) logical = logical == 1 ? 2 : 1;
        else if (!logical && s->function == sub) sign = -sign;
        next_token(s);
    }

    double (*const f)(double) = unary[sign != 1][logical];

    if (s->depth >= TE_MAX_DEPTH) {
        s->type = TOK_ERROR;
        return NULL;
    }
    s->depth++;
    te_expr *ret = base(s);
    s->depth--;

    if (f) ret = new_fun(TE_FUNCTION1 | TE_FLAG_PURE, f, ret, NULL);

#ifdef TE_UNITS
    /* "-" keeps the dimension; "!" needs and gives a dimensionless value. */
    if (logical) {
        if (s->units && s->type != TOK_ERROR && !dim_zero(&s->dim)) s->type = TOK_ERROR;
        memset(&s->dim, 0, sizeof(s->dim));
    }
#endif

    /* Distinguishes "-1" from "(-1)" for factor(), which must only hoist
       unary operators actually written to the left of a "^". Set last so
       nested parsing inside base() can't clobber it. */
    s->applied_unary = f != NULL;

    return ret;
}


#ifdef TE_POW_FROM_RIGHT
static te_expr *factor(state *s) {
    /* <factor>    =    <power> {"^" <power>} */
    te_expr *ret = power(s);
    CHECK_NULL(ret);

#ifdef TE_UNITS
    te_dim d = s->dim;
    int exponents_ok = 1;
#endif

    const void *left_function = NULL;

    if (s->applied_unary && ret->type == (TE_FUNCTION1 | TE_FLAG_PURE)) {
        left_function = ret->function;
        te_expr *se = ret->parameters[0];
        te_mem_free(ret);
        ret = se;
    }

    /* Slot where the next exponent inserts, to make "^" go right-to-left.
       A unary operator on an exponent applies to the whole chain after it,
       so the slot moves inside the unary node. */
    void **slot = NULL;

    while (s->type == TOK_INFIX && s->function == pow) {
        next_token(s);

        te_expr *p = power(s);
        CHECK_NULL(p, te_free(ret));
        const int p_unary = s->applied_unary;
#ifdef TE_UNITS
        if (!dim_zero(&s->dim)) exponents_ok = 0;
#endif

        if (slot) {
            te_expr *insert = NEW_EXPR(TE_FUNCTION2 | TE_FLAG_PURE, *slot, p);
            CHECK_NULL(insert, te_free(p), te_free(ret));

            insert->function = pow;
            *slot = insert;
            slot = p_unary ? &p->parameters[0] : &insert->parameters[1];
        } else {
            ret = new_fun(TE_FUNCTION2 | TE_FLAG_PURE, pow, ret, p);
            CHECK_NULL(ret);
            slot = p_unary ? &p->parameters[0] : &ret->parameters[1];
        }
    }

#ifdef TE_UNITS
    /* ret is now the top "^", and its exponent is the whole chain. */
    if (slot && s->units && s->type != TOK_ERROR) {
        if (!exponents_ok || !pow_dim(s, &d, ret->parameters[1], &d)) s->type = TOK_ERROR;
    }
#endif

    if (left_function) {
        ret = new_fun(TE_FUNCTION1 | TE_FLAG_PURE, left_function, ret, NULL);
        CHECK_NULL(ret);
    }

#ifdef TE_UNITS
    s->dim = d;
#endif
    return ret;
}
#else
static te_expr *factor(state *s) {
    return binary(s, PREC_POW);
}
#endif


static te_expr *operand(state *s, int prec) {
    return prec == PREC_POW ? power(s) :
           prec == PREC_TERM ? factor(s) : binary(s, prec + 1);
}

static te_expr *binary(state *s, int prec) {
    /* Parses one precedence level of left-associative binary operators:
       <list>      =    <or>     {"," <or>}
       <or>        =    <and>    {"||" <and>}
       <and>       =    <eq>     {"&&" <eq>}
       <eq>        =    <rel>    {("==" | "!=") <rel>}
       <rel>       =    <sum>    {("<" | "<=" | ">" | ">=") <sum>}
       <sum>       =    <term>   {("+" | "-") <term>}
       <term>      =    <factor> {("*" | "/" | "%") <factor>}
       <pow>       =    <power>  {"^" <power>}   (only without TE_POW_FROM_RIGHT) */
    te_expr *ret = operand(s, prec);
    CHECK_NULL(ret);
#ifdef TE_UNITS
    te_dim d = s->dim;
#endif

    while ((s->type == TOK_INFIX || s->type == TOK_SEP) && s->prec == prec) {
        const void *function = s->function;
        next_token(s);
        ret = new_fun(TE_FUNCTION2 | TE_FLAG_PURE, function, ret, operand(s, prec));
        CHECK_NULL(ret);
#ifdef TE_UNITS
        if (s->units && s->type != TOK_ERROR && !op_dim(s, function, &d, &s->dim, ret->parameters[1], &d)) s->type = TOK_ERROR;
#endif
    }

#ifdef TE_UNITS
    s->dim = d;
#endif
    return ret;
}


static void to_complex(te_expr *n) {
    /* The parser builds operators from the real functions in both modes.
       Swap in the complex ones; builtins and user functions were already
       looked up as complex. */
    static const void *const ops[][2] = {
        {add, c_add}, {sub, c_sub}, {mul, c_mul}, {divide, c_divide},
        {pow, cpow}, {negate, c_negate}, {comma, c_comma}
    };
    int i;
    for (i = 0; i < ARITY(n->type); ++i) to_complex(n->parameters[i]);
    if (!IS_FUNCTION(n->type)) return;
    for (i = 0; i < (int)(sizeof(ops) / sizeof(*ops)); ++i) {
        if (n->function == ops[i][0]) {
            n->function = ops[i][1];
            return;
        }
    }
}


#define TE_FUN(...) ((double(*)(__VA_ARGS__))n->function)
#define M(e) eval(n->parameters[e])


static double eval(const te_expr *n) {
    if (!n) return NAN;

    switch(TYPE_MASK(n->type)) {
        case TE_CONSTANT: return n->value;
        case TE_VARIABLE: return *n->bound;

        case TE_FUNCTION0: case TE_FUNCTION1: case TE_FUNCTION2: case TE_FUNCTION3:
        case TE_FUNCTION4: case TE_FUNCTION5: case TE_FUNCTION6: case TE_FUNCTION7:
            switch(ARITY(n->type)) {
                case 0: return TE_FUN(void)();
                case 1: return TE_FUN(double)(M(0));
                case 2: return TE_FUN(double, double)(M(0), M(1));
                case 3: return TE_FUN(double, double, double)(M(0), M(1), M(2));
                case 4: return TE_FUN(double, double, double, double)(M(0), M(1), M(2), M(3));
                case 5: return TE_FUN(double, double, double, double, double)(M(0), M(1), M(2), M(3), M(4));
                case 6: return TE_FUN(double, double, double, double, double, double)(M(0), M(1), M(2), M(3), M(4), M(5));
                case 7: return TE_FUN(double, double, double, double, double, double, double)(M(0), M(1), M(2), M(3), M(4), M(5), M(6));
                default: return NAN;
            }

        case TE_CLOSURE0: case TE_CLOSURE1: case TE_CLOSURE2: case TE_CLOSURE3:
        case TE_CLOSURE4: case TE_CLOSURE5: case TE_CLOSURE6: case TE_CLOSURE7:
            switch(ARITY(n->type)) {
                case 0: return TE_FUN(void*)(n->parameters[0]);
                case 1: return TE_FUN(void*, double)(n->parameters[1], M(0));
                case 2: return TE_FUN(void*, double, double)(n->parameters[2], M(0), M(1));
                case 3: return TE_FUN(void*, double, double, double)(n->parameters[3], M(0), M(1), M(2));
                case 4: return TE_FUN(void*, double, double, double, double)(n->parameters[4], M(0), M(1), M(2), M(3));
                case 5: return TE_FUN(void*, double, double, double, double, double)(n->parameters[5], M(0), M(1), M(2), M(3), M(4));
                case 6: return TE_FUN(void*, double, double, double, double, double, double)(n->parameters[6], M(0), M(1), M(2), M(3), M(4), M(5));
                case 7: return TE_FUN(void*, double, double, double, double, double, double, double)(n->parameters[7], M(0), M(1), M(2), M(3), M(4), M(5), M(6));
                default: return NAN;
            }

        default: return NAN;
    }

}

#undef TE_FUN
#undef M


#define TE_FUN(...) ((te_complex(*)(__VA_ARGS__))n->function)
#define M(e) eval_complex(n->parameters[e])
#define C te_complex


static te_complex eval_complex(const te_expr *n) {
    if (!n) return NAN;

    switch(TYPE_MASK(n->type)) {
        case TE_CONSTANT: return n->cvalue;
        case TE_VARIABLE: return *n->cbound;

        case TE_FUNCTION0: case TE_FUNCTION1: case TE_FUNCTION2: case TE_FUNCTION3:
        case TE_FUNCTION4: case TE_FUNCTION5: case TE_FUNCTION6: case TE_FUNCTION7:
            switch(ARITY(n->type)) {
                case 0: return TE_FUN(void)();
                case 1: return TE_FUN(C)(M(0));
                case 2: return TE_FUN(C, C)(M(0), M(1));
                case 3: return TE_FUN(C, C, C)(M(0), M(1), M(2));
                case 4: return TE_FUN(C, C, C, C)(M(0), M(1), M(2), M(3));
                case 5: return TE_FUN(C, C, C, C, C)(M(0), M(1), M(2), M(3), M(4));
                case 6: return TE_FUN(C, C, C, C, C, C)(M(0), M(1), M(2), M(3), M(4), M(5));
                case 7: return TE_FUN(C, C, C, C, C, C, C)(M(0), M(1), M(2), M(3), M(4), M(5), M(6));
                default: return NAN;
            }

        case TE_CLOSURE0: case TE_CLOSURE1: case TE_CLOSURE2: case TE_CLOSURE3:
        case TE_CLOSURE4: case TE_CLOSURE5: case TE_CLOSURE6: case TE_CLOSURE7:
            switch(ARITY(n->type)) {
                case 0: return TE_FUN(void*)(n->parameters[0]);
                case 1: return TE_FUN(void*, C)(n->parameters[1], M(0));
                case 2: return TE_FUN(void*, C, C)(n->parameters[2], M(0), M(1));
                case 3: return TE_FUN(void*, C, C, C)(n->parameters[3], M(0), M(1), M(2));
                case 4: return TE_FUN(void*, C, C, C, C)(n->parameters[4], M(0), M(1), M(2), M(3));
                case 5: return TE_FUN(void*, C, C, C, C, C)(n->parameters[5], M(0), M(1), M(2), M(3), M(4));
                case 6: return TE_FUN(void*, C, C, C, C, C, C)(n->parameters[6], M(0), M(1), M(2), M(3), M(4), M(5));
                case 7: return TE_FUN(void*, C, C, C, C, C, C, C)(n->parameters[7], M(0), M(1), M(2), M(3), M(4), M(5), M(6));
                default: return NAN;
            }

        default: return NAN;
    }
}

#undef TE_FUN
#undef M
#undef C


double te_eval(const te_expr *n) {
    if (n && (n->type & TE_FLAG_COMPLEX)) {
        const te_complex z = eval_complex(n);
        return cimag(z) == 0.0 ? creal(z) : NAN;
    }
    return eval(n);
}


te_complex te_eval_complex(const te_expr *n) {
    if (n && (n->type & TE_FLAG_COMPLEX)) return eval_complex(n);
    return eval(n);
}


static void optimize(te_expr *n, int is_complex) {
    /* Only functions flagged as pure can be folded. Constants and variables
       never carry the flag. */
    if (!IS_PURE(n->type)) return;

    const int arity = ARITY(n->type);
    int known = 1, i;
    for (i = 0; i < arity; ++i) {
        optimize(n->parameters[i], is_complex);
        if (((te_expr*)(n->parameters[i]))->type != TE_CONSTANT) known = 0;
    }
    if (known) {
        if (is_complex) {
            const te_complex value = eval_complex(n);
            te_free_parameters(n);
            n->cvalue = value;
        } else {
            const double value = eval(n);
            te_free_parameters(n);
            n->value = value;
        }
        n->type = TE_CONSTANT;
    }
}


static te_expr *compile(const char *expression, const te_variable *variables, int var_count, int *error, int is_complex, int units, const char *result_unit) {
    state s;
#ifdef TE_UNITS
    memset(&s, 0, sizeof(s));
    s.units = units;
#else
    (void)units; (void)result_unit;
#endif
    s.next = expression;
    s.lookup = variables;
    s.lookup_len = var_count;
    s.depth = 0;
    s.is_complex = is_complex;

    next_token(&s);
    te_expr *root = binary(&s, PREC_LIST);
    if (root == NULL) {
        if (error) *error = -1;
        return NULL;
    }

    if (s.type != TOK_END) {
        te_free(root);
        if (error) {
            *error = s.next - expression;
            if (*error == 0) *error = 1;
        }
        return NULL;
    }

#ifdef TE_UNITS
    if (units) {
        /* Converts the SI result to result_unit. */
        double f = 1.0;
        te_dim d;
        memset(&d, 0, sizeof(d));
        if (result_unit && !parse_unit(result_unit, '\0', &f, &d, NULL)) {
            te_free(root);
            if (error) *error = -3;
            return NULL;
        }
        if (result_unit && !dim_eq(&d, &s.dim)) {
            te_free(root);
            if (error) *error = -2;
            return NULL;
        }
        if (f != 1.0) {
            root = new_fun(TE_FUNCTION2 | TE_FLAG_PURE, divide, root, new_constant(&s, f));
            if (!root) {
                if (error) *error = -1;
                return NULL;
            }
        }
    }
#endif

    if (is_complex) to_complex(root);
    optimize(root, is_complex);

    /* Marks the root, so te_eval and te_eval_complex know how to read it. */
    if (is_complex) root->type |= TE_FLAG_COMPLEX; else root->type &= ~TE_FLAG_COMPLEX;

    if (error) *error = 0;
    return root;
}


te_expr *te_compile(const char *expression, const te_variable *variables, int var_count, int *error) {
    return compile(expression, variables, var_count, error, 0, 0, NULL);
}


te_expr *te_compile_complex(const char *expression, const te_variable *variables, int var_count, int *error) {
    return compile(expression, variables, var_count, error, 1, 0, NULL);
}


double te_interp(const char *expression, int *error) {
    te_expr *n = te_compile(expression, 0, 0, error);
    const double ret = n ? te_eval(n) : NAN;
    te_free(n);
    return ret;
}


te_complex te_interp_complex(const char *expression, int *error) {
    te_expr *n = te_compile_complex(expression, 0, 0, error);
    const te_complex ret = n ? eval_complex(n) : NAN;
    te_free(n);
    return ret;
}

#ifdef TE_UNITS
te_expr *te_compile_units(const char *expression, const te_variable *variables, int var_count, const char *result_unit, int *error) {
    return compile(expression, variables, var_count, error, 0, 1, result_unit);
}


te_expr *te_compile_units_complex(const char *expression, const te_variable *variables, int var_count, const char *result_unit, int *error) {
    return compile(expression, variables, var_count, error, 1, 1, result_unit);
}


double te_interp_units(const char *expression, const char *result_unit, int *error) {
    te_expr *n = te_compile_units(expression, 0, 0, result_unit, error);
    const double ret = n ? te_eval(n) : NAN;
    te_free(n);
    return ret;
}
#endif


static void pn (const te_expr *n, int depth, int is_complex) {
    int i, arity;
    printf("%*s", depth, "");

    switch(TYPE_MASK(n->type)) {
    case TE_CONSTANT:
        if (is_complex) printf("%f%+fi\n", creal(n->cvalue), cimag(n->cvalue));
        else printf("%f\n", n->value);
        break;
    case TE_VARIABLE: printf("bound %p\n", n->bound); break;

    default:
         arity = ARITY(n->type);
         printf("f%d", arity);
         for(i = 0; i < arity; i++) {
             printf(" %p", n->parameters[i]);
         }
         printf("\n");
         for(i = 0; i < arity; i++) {
             pn(n->parameters[i], depth + 1, is_complex);
         }
         break;
    }
}


void te_print(const te_expr *n) {
    pn(n, 0, (n->type & TE_FLAG_COMPLEX) != 0);
}
