#ifndef TPREAL_H
#define TPREAL_H
#include <stdint.h>
typedef struct { uint16_t ax, bx, dx; } tpreal;
tpreal tp_real_mul(tpreal a, tpreal b);
tpreal tp_real_div(tpreal a, tpreal b);
tpreal tp_real_from_long(int32_t v);
int32_t tp_real_to_long(tpreal r, int round, int *err);
tpreal tp_real_const(uint16_t cx, uint16_t si, uint16_t di);
#endif
