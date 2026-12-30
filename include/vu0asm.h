// vu0asm.h -- VU0 registers loaded from C
//
// Assembly in the original too: no C construct gives `lqc2`. This is the closed list of these helpers that
// the project's owner approved. VU0_LOAD_... load registers that the microcode of the caller reads.
// VU0_PART_..., only for the two particle functions at 0x1ce8b0 and 0x1cec48, hold their VU0 arithmetic.
// VU0_LIGHT_..., only for the two functions of the lights at 0x1c5078 and 0x1c57f8. Names are invented.

#ifndef VU0ASM_H
#define VU0ASM_H

// A sMat44 into vf27 to vf30
#define VU0_LOAD_MATRIX(mat) \
    __asm__ __volatile__( \
        "lqc2 vf27,0(%0)\n" \
        "lqc2 vf28,16(%0)\n" \
        "lqc2 vf29,32(%0)\n" \
        "lqc2 vf30,48(%0)" : : "r" (mat))

// The same into vf25 to vf28
#define VU0_LOAD_TEXGEN_MATRIX(mat) \
    __asm__ __volatile__( \
        "lqc2 vf25,0(%0)\n" \
        "lqc2 vf26,16(%0)\n" \
        "lqc2 vf27,32(%0)\n" \
        "lqc2 vf28,48(%0)" : : "r" (mat))

// A sVec4 into vf31
#define VU0_LOAD_VECTOR(vec) \
    __asm__ __volatile__("lqc2 vf31,0(%0)" : : "r" (vec))

// A sVec4 into vf31, and two sMat44, one after the other, into vf17 to vf24. The address of the matrices is a
// constant, which the assembly itself puts in $9.
#define VU0_LOAD_VECTOR_AND_PAIR(vec, mats) \
    __asm__( \
        "li $9,%1\n" \
        "lqc2 vf31,0(%0)\n" \
        "lqc2 vf17,0($9)\n" \
        "lqc2 vf18,16($9)\n" \
        "lqc2 vf19,32($9)\n" \
        "lqc2 vf20,48($9)\n" \
        "lqc2 vf21,64($9)\n" \
        "lqc2 vf22,80($9)\n" \
        "lqc2 vf23,96($9)\n" \
        "lqc2 vf24,112($9)" : : "r" (vec), "i" (mats) : "$9")

// For the particles of vbpart.c, which VU0_PART_... use: vf20 gravity, vf21 wind, vf22 the step squared, vf23
// and vf24 how much of the previous and of the current position is used, vf25 what a normal has when there is
// none, vf26 one half
#define VU0_LOAD_PART_CONSTANTS(gravity, wind, stepSquared, previousPart, currentPart, fallback, half) \
    __asm__ __volatile__( \
        "lqc2 vf20,0(%0)\n" \
        "lqc2 vf21,0(%1)\n" \
        "lqc2 vf22,0(%2)\n" \
        "lqc2 vf23,0(%3)\n" \
        "lqc2 vf24,0(%4)\n" \
        "lqc2 vf25,0(%5)\n" \
        "lqc2 vf26,0(%6)" : : "r" (gravity), "r" (wind), "r" (stepSquared), "r" (previousPart), \
                              "r" (currentPart), "r" (fallback), "r" (half))

// The particles of vbpart.c, for two functions only: 0x1ce8b0 and 0x1cec48. Each says what it reads and
// writes; vf20 to vf26 stay loaded for both functions.

// Into vf2 and vf3
#define VU0_PART_LOAD_POSITIONS(previous, current) \
    __asm__ __volatile__( \
        "lqc2 vf2,0(%0)\n" \
        "lqc2 vf3,0(%1)" : : "r" (previous), "r" (current))

// Into vf4
#define VU0_PART_LOAD_NORMAL(normal) \
    __asm__ __volatile__("lqc2 vf4,0(%0)" : : "r" (normal))

// vf2 = a * vf22 + vf3 * vf24 + vf2 * vf23, the next position, and from there to memory. The acceleration `a`
// is vf20
#define VU0_PART_MOVE(position) \
    __asm__ __volatile__( \
        "vmula.xyz ACC,vf20,vf22\n" \
        "vmadda.xyz ACC,vf3,vf24\n" \
        "vmadd.xyz vf2,vf2,vf23\n" \
        "sqc2 vf2,0(%0)" : : "r" (position))

// The same with the part of the wind that goes along the normal: `a` is vf11 = (vf4 . vf21) * vf4 + vf20
#define VU0_PART_MOVE_IN_WIND(position) \
    __asm__ __volatile__( \
        "vmul.xyz vf11,vf4,vf21\n" \
        "vaddy.x vf11,vf11,vf11y\n" \
        "vaddz.x vf11,vf11,vf11z\n" \
        "vmul.xyz vf11,vf11,vf4\n" \
        "vadd.xyz vf11,vf11,vf20\n" \
        "vmula.xyz ACC,vf11,vf22\n" \
        "vmadda.xyz ACC,vf3,vf24\n" \
        "vmadd.xyz vf2,vf2,vf23\n" \
        "sqc2 vf2,0(%0)" : : "r" (position))

// Into vf3 and vf4
#define VU0_PART_LOAD_EDGES(edge1, edge2) \
    __asm__ __volatile__( \
        "lqc2 vf3,0(%0)\n" \
        "lqc2 vf4,0(%1)" : : "r" (edge1), "r" (edge2))

// vf11 = vf3 x vf4 + vf25
#define VU0_PART_CROSS() \
    __asm__ __volatile__( \
        "vopmula.xyz ACC,vf3,vf4\n" \
        "vopmsub.xyz vf11,vf4,vf3\n" \
        "vadd.xyz vf11,vf11,vf25")

// vf12.x = the length of vf11
#define VU0_PART_LENGTH() \
    __asm__ __volatile__( \
        "vmul.xyz vf12,vf11,vf11\n" \
        "vaddy.x vf12,vf12,vf12y\n" \
        "vaddz.x vf12,vf12,vf12z\n" \
        "vsqrt Q,vf12x\n" \
        "vwaitq\n" \
        "vaddq.x vf12,vf0,Q\n" \
        "vnop\n" \
        "vnop")

// vf13 = vf11 / vf12.x, and from there to memory
#define VU0_PART_STORE_NORMALIZED(normal) \
    __asm__ __volatile__( \
        "vdiv Q,vf0w,vf12x\n" \
        "vsub.xyzw vf13,vf0,vf0\n" \
        "vwaitq\n" \
        "vmulq.xyz vf13,vf11,Q\n" \
        "sqc2 vf13,0(%0)" : : "r" (normal))

// The whole of a spring. vf1 and vf2 are its ends, and free1 and free2 are negative for an end that is fixed.
// vf10 = vf2 - vf1, which also goes to `way`, then what the spring is too long, along it; vf11 is half of
// that. Each end takes half of it, or the free one takes all of it. The branches are in here because they are
// in the block of the original: the bytes have `bltz` and two `nop`, the one that was written and the one
// that the assembler adds. Approved by the project's owner, as one macro.
#define VU0_PART_PULL_SPRING(end1, end2, way, length, free1, free2) \
    __asm__ __volatile__( \
        "lqc2 vf1,0(%0)\n" \
        "lqc2 vf2,0(%1)\n" \
        "vsub.xyz vf10,vf2,vf1\n" \
        "vmul.xyz vf11,vf10,vf10\n" \
        "vaddy.x vf11,vf11,vf11y\n" \
        "vaddz.x vf11,vf11,vf11z\n" \
        "vsqrt Q,vf11x\n" \
        "mfc1 $8,%3\n" \
        "qmtc2 $8,vf3\n" \
        "vwaitq\n" \
        "vaddq.x vf11,vf0,Q\n" \
        "vsub.xyz vf12,vf11,vf3\n" \
        "vdiv Q,vf12x,vf11x\n" \
        "sqc2 vf10,0(%2)\n" \
        "vwaitq\n" \
        "vmulq.xyz vf10,vf10,Q\n" \
        "vmul.xyz vf11,vf10,vf26\n" \
        "bltz %4,1f\n" \
        "nop\n" \
        "bltz %5,2f\n" \
        "nop\n" \
        "vsub.xyz vf2,vf2,vf11\n" \
        "vadd.xyz vf1,vf1,vf11\n" \
        "b 3f\n" \
        "nop\n" \
        "1:\n" \
        "vsub.xyz vf2,vf2,vf10\n" \
        "b 3f\n" \
        "nop\n" \
        "2:\n" \
        "vadd.xyz vf1,vf1,vf10\n" \
        "3:\n" \
        "sqc2 vf1,0(%0)\n" \
        "sqc2 vf2,0(%1)" : : "r" (end1), "r" (end2), "r" (way), "f" (length), "r" (free1), "r" (free2) : "$8")

// The lights, for two functions of light.c only: 0x1c5078 and 0x1c57f8, also approved by the project's owner.
// They start the first microprogram, which prepares VU0 while the matrices go in, and tell the next ones by
// vi15 (`pass`) whether the normals have a highlight. `colors` is a sVec3Quad of each light.

// The directions into vf1 to vf3, and the colors into vf5 to vf8
#define VU0_LIGHT_BEGIN(matrix, colors, pass) \
    __asm__ __volatile__( \
        "vcallms 0x0\n" \
        "lqc2 vf1,0(%0)\n" \
        "lqc2 vf2,16(%0)\n" \
        "lqc2 vf3,32(%0)\n" \
        "lqc2 vf5,0(%1)\n" \
        "lqc2 vf6,16(%1)\n" \
        "lqc2 vf7,32(%1)\n" \
        "lqc2 vf8,48(%1)\n" \
        "ctc2 %2,vi15" : : "r" (matrix), "r" (colors), "r" (pass))

// Another color for the highlight
#define VU0_LIGHT_SET_HIGHLIGHT(color, pass) \
    __asm__ __volatile__( \
        "lqc2 vf7,0(%0)\n" \
        "ctc2 %1,vi15" : : "r" (color), "r" (pass))

// The same for a model with bones: the colors into vf7 to vf10. Its directions are in the memory of VU0, and
// nothing here loads `matrix`, but it is an operand, as in the block above: in the bytes its register is
// still taken ($16 is not used again for `colors`), and no form without it gives that.
#define VU0_LIGHT_BEGIN_BONES(matrix, colors, pass) \
    __asm__ __volatile__( \
        "vcallms 0x0\n" \
        "lqc2 vf7,0(%1)\n" \
        "lqc2 vf8,16(%1)\n" \
        "lqc2 vf9,32(%1)\n" \
        "lqc2 vf10,48(%1)\n" \
        "ctc2 %2,vi15" : : "r" (matrix), "r" (colors), "r" (pass))

#define VU0_LIGHT_SET_HIGHLIGHT_BONES(color, pass) \
    __asm__ __volatile__( \
        "lqc2 vf9,0(%0)\n" \
        "ctc2 %1,vi15" : : "r" (color), "r" (pass))

#endif
