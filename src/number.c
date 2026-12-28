#include <inttypes.h>
#include <stdio.h>
#include "number.h"

/* --- 128-bit unsigned magnitudes -------------------------------------
 * One small set of operations, implemented twice. Every operand is at
 * most 2^127 - 1, which keeps the portable long division within 128
 * bits. Algorithms above this section use only these operations, so the
 * two implementations cannot differ in anything but speed. */

#if defined(__SIZEOF_INT128__) && !defined(MOOP_PORTABLE_WIDE)

__extension__ typedef unsigned __int128 Wide;
#define WIDE_IMPL "native"

static Wide w_make(uint64_t hi, uint64_t lo) { return (Wide)hi << 64 | lo; }
static Wide w_add(Wide a, Wide b) { return a + b; }
static Wide w_sub(Wide a, Wide b) { return a - b; }  /* a >= b */
static Wide w_mul(uint64_t a, uint64_t b) { return (Wide)a * b; }
static Wide w_shl1(Wide a) { return a << 1; }
static int w_cmp(Wide a, Wide b) { return a < b ? -1 : a > b; }
static bool w_zero(Wide a) { return a == 0; }
static uint64_t w_lo(Wide a) { return (uint64_t)a; }

static void w_divmod(Wide a, Wide b, Wide *quo, Wide *rem)
{
    *quo = a / b;
    *rem = a % b;
}

#else

typedef struct {
    uint64_t hi, lo;
} Wide;
#define WIDE_IMPL "portable"

static Wide w_make(uint64_t hi, uint64_t lo) { return (Wide){ hi, lo }; }
static uint64_t w_lo(Wide a) { return a.lo; }
static bool w_zero(Wide a) { return a.hi == 0 && a.lo == 0; }

static Wide w_add(Wide a, Wide b)
{
    Wide r = { a.hi + b.hi, a.lo + b.lo };
    if (r.lo < a.lo)
        r.hi++;
    return r;
}

static Wide w_sub(Wide a, Wide b)
{
    Wide r = { a.hi - b.hi, a.lo - b.lo };
    if (a.lo < b.lo)
        r.hi--;
    return r;
}

/* 64 by 64 bits, from the four products of 32-bit halves */
static Wide w_mul(uint64_t a, uint64_t b)
{
    uint64_t al = a & UINT32_MAX, ah = a >> 32;
    uint64_t bl = b & UINT32_MAX, bh = b >> 32;
    uint64_t low = al * bl;
    uint64_t mid = ah * bl + (low >> 32);  /* cannot overflow */
    uint64_t mid2 = al * bh + (mid & UINT32_MAX);
    return (Wide){ ah * bh + (mid >> 32) + (mid2 >> 32),
                   mid2 << 32 | (low & UINT32_MAX) };
}

static Wide w_shl1(Wide a)
{
    return (Wide){ a.hi << 1 | a.lo >> 63, a.lo << 1 };
}

static int w_cmp(Wide a, Wide b)
{
    if (a.hi != b.hi)
        return a.hi < b.hi ? -1 : 1;
    if (a.lo != b.lo)
        return a.lo < b.lo ? -1 : 1;
    return 0;
}

/* Binary long division, one bit at a time from the top. With both
 * operands at most 2^127 - 1 the remainder never needs a 129th bit. */
static void w_divmod(Wide a, Wide b, Wide *quo, Wide *rem)
{
    Wide q = { 0, 0 }, r = { 0, 0 };
    for (int i = 127; i >= 0; i--) {
        r = w_shl1(r);
        r.lo |= i >= 64 ? a.hi >> (i - 64) & 1 : a.lo >> i & 1;
        q = w_shl1(q);
        if (w_cmp(r, b) >= 0) {
            r = w_sub(r, b);
            q.lo |= 1;
        }
    }
    *quo = q;
    *rem = r;
}

#endif

const char *moop_number_wide(void)
{
    return WIDE_IMPL;
}

/* 2^127 - 1: the largest written part of a literal (U1) */
static Wide part_limit(void)
{
    return w_make(INT64_MAX, UINT64_MAX);
}

static Wide w_from(uint64_t v)
{
    return w_make(0, v);
}

static Wide w_gcd(Wide a, Wide b)
{
    while (!w_zero(b)) {
        Wide q, r;
        w_divmod(a, b, &q, &r);
        a = b;
        b = r;
    }
    return a;
}

/* --- numbers ----------------------------------------------------------- */

/* The one way a number is made from wide parts (F5): reduce, then check
 * the bounds. False exactly when the reduced value does not fit. `den`
 * must not be 0. */
static bool settle(bool neg, Wide num, Wide den, MoopNumber *out)
{
    if (w_zero(num)) {
        *out = (MoopNumber){ 0, 1 };  /* no negative zero */
        return true;
    }
    Wide g = w_gcd(num, den), rem;
    w_divmod(num, g, &num, &rem);
    w_divmod(den, g, &den, &rem);
    Wide bound = w_from(MOOP_NUMBER_BOUND);
    if (w_cmp(num, bound) > 0 || w_cmp(den, bound) > 0)
        return false;
    int64_t p = (int64_t)w_lo(num);
    *out = (MoopNumber){ neg ? -p : p, (int64_t)w_lo(den) };
    return true;
}

/* A literal in a message, shortened if long, so that no message is cut
 * short by its buffer. */
static int shown(size_t len)
{
    return len > 40 ? 40 : (int)len;
}

static const char *ellipsis(size_t len)
{
    return len > 40 ? "..." : "";
}

bool moop_number_read(const char *s, size_t len, MoopNumber *out,
                      char *err, size_t errlen)
{
    Wide limit = part_limit(), lim10, last;
    w_divmod(limit, w_from(10), &lim10, &last);

    bool neg = len > 0 && s[0] == '-';
    Wide part[2] = { w_from(0), w_from(0) };
    size_t digits[2] = { 0, 0 };
    int k = 0;
    for (size_t i = neg ? 1 : 0; i < len; i++) {
        if (s[i] == '/' && k == 0) {
            k = 1;
            continue;
        }
        if (s[i] < '0' || s[i] > '9')
            goto malformed;
        uint64_t d = (uint64_t)(s[i] - '0');
        int c = w_cmp(part[k], lim10);
        if (c > 0 || (c == 0 && d > w_lo(last))) {
            snprintf(err, errlen,
                     "%.*s%s has a part too large to read: each part of a "
                     "literal is at most 170141183460469231731687303715884105727",
                     shown(len), s, ellipsis(len));
            return false;
        }
        /* part * 10 + d, exact: part is at most (2^127 - 1) / 10 here */
        Wide twice = w_shl1(part[k]);
        part[k] = w_add(w_add(twice, w_shl1(w_shl1(twice))), w_from(d));
        digits[k]++;
    }
    if (digits[0] == 0 || (k == 1 && digits[1] == 0))
        goto malformed;

    Wide num = part[0], den = k == 1 ? part[1] : w_from(1);
    if (w_zero(den)) {
        snprintf(err, errlen, "%.*s%s has a denominator of 0",
                 shown(len), s, ellipsis(len));
        return false;
    }
    if (!settle(neg, num, den, out)) {
        snprintf(err, errlen,
                 "%.*s%s cannot be represented: reduced, its numerator and "
                 "denominator must be at most 9223372036854775807",
                 shown(len), s, ellipsis(len));
        return false;
    }
    return true;

malformed:
    snprintf(err, errlen, "%.*s%s is not a number", shown(len), s,
             ellipsis(len));
    return false;
}

MoopNumber moop_number_whole(int64_t n)
{
    return (MoopNumber){ n, 1 };
}

bool moop_number_is_whole(MoopNumber n)
{
    return n.q == 1;
}

bool moop_number_equal(MoopNumber a, MoopNumber b)
{
    return a.p == b.p && a.q == b.q;
}

/* --- arithmetic (F5, F10) ----------------------------------------------
 * Each operation computes its exact result on 128-bit magnitudes: with
 * M = 2^63 - 1, products are at most M^2 and sums at most 2M^2, below
 * 2^127. Negating a part is always safe, since the bounds are symmetric. */

static uint64_t magnitude(int64_t v)
{
    return (uint64_t)(v < 0 ? -v : v);
}

static bool too_large(MoopNumber a, const char *word, MoopNumber b,
                      char *err, size_t errlen)
{
    char ta[MOOP_NUMBER_TEXT_MAX], tb[MOOP_NUMBER_TEXT_MAX];
    moop_number_text(a, ta, sizeof ta);
    moop_number_text(b, tb, sizeof tb);
    snprintf(err, errlen,
             "%s %s %s cannot be represented: reduced, its numerator and "
             "denominator must be at most 9223372036854775807", ta, word, tb);
    return false;
}

static bool sum(MoopNumber a, MoopNumber b, MoopNumber *out)
{
    Wide x = w_mul(magnitude(a.p), (uint64_t)b.q);
    Wide y = w_mul(magnitude(b.p), (uint64_t)a.q);
    Wide den = w_mul((uint64_t)a.q, (uint64_t)b.q);
    bool nx = a.p < 0, ny = b.p < 0;
    if (nx == ny)
        return settle(nx, w_add(x, y), den, out);
    return w_cmp(x, y) >= 0 ? settle(nx, w_sub(x, y), den, out)
                            : settle(ny, w_sub(y, x), den, out);
}

static bool product(MoopNumber a, MoopNumber b, MoopNumber *out)
{
    return settle((a.p < 0) != (b.p < 0),
                  w_mul(magnitude(a.p), magnitude(b.p)),
                  w_mul((uint64_t)a.q, (uint64_t)b.q), out);
}

bool moop_number_plus(MoopNumber a, MoopNumber b, MoopNumber *out,
                      char *err, size_t errlen)
{
    return sum(a, b, out) || too_large(a, "plus", b, err, errlen);
}

bool moop_number_minus(MoopNumber a, MoopNumber b, MoopNumber *out,
                       char *err, size_t errlen)
{
    return sum(a, (MoopNumber){ -b.p, b.q }, out) ||
           too_large(a, "minus", b, err, errlen);
}

bool moop_number_times(MoopNumber a, MoopNumber b, MoopNumber *out,
                       char *err, size_t errlen)
{
    return product(a, b, out) || too_large(a, "times", b, err, errlen);
}

bool moop_number_over(MoopNumber a, MoopNumber b, MoopNumber *out,
                      char *err, size_t errlen)
{
    if (b.p == 0) {
        char ta[MOOP_NUMBER_TEXT_MAX];
        moop_number_text(a, ta, sizeof ta);
        snprintf(err, errlen, "%s over 0 divides by 0", ta);
        return false;
    }
    MoopNumber inverse = { b.p < 0 ? -b.q : b.q, b.p < 0 ? -b.p : b.p };
    return product(a, inverse, out) || too_large(a, "over", b, err, errlen);
}

size_t moop_number_text(MoopNumber n, char *buf, size_t cap)
{
    int w = n.q == 1 ? snprintf(buf, cap, "%" PRId64, n.p)
                     : snprintf(buf, cap, "%" PRId64 "/%" PRId64, n.p, n.q);
    return w < 0 ? 0 : (size_t)w;
}
