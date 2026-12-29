#ifndef GTE_MATRIX_H
#define GTE_MATRIX_H

#include <psxgte.h>

/* gte_SetRotMatrix/gte_SetTransMatrix in one, SAYING WHAT THEY REALLY OVERWRITE:
   the SDK's leave $t0 and $t1 out of their clobber lists, so a value the
   compiler kept in either comes back wrong. */
static inline void gte_load_matrix(const MATRIX *m) {
    __asm__ volatile (
        "lw $8, 0(%0);  lw $9, 4(%0);  ctc2 $8, $0; ctc2 $9, $1;"
        "lw $8, 8(%0);  lw $9, 12(%0); lhu $10, 16(%0); nop;"
        "ctc2 $8, $2; ctc2 $9, $3; ctc2 $10, $4;"
        "lw $8, 20(%0); lw $9, 24(%0); lw $10, 28(%0); nop;"
        "ctc2 $8, $5; ctc2 $9, $6; ctc2 $10, $7; nop;"
        : : "r"(m) : "$8", "$9", "$10", "memory");
}

#endif
