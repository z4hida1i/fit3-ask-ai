/* Division that cannot stop the band. SPDX-License-Identifier: Apache-2.0
 * The firmware turns on the trap for a division by zero (CCR.DIV_0_TRP), and clang, which does not know, moves divisions out of loops and in front of the test that guards them: 1.3 restarted the
 * band like that, dividing by the number of suggestions while there were none. So the app is built without the division instruction (-mhwdiv=none): the compiler calls these, and a call stays
 * where it was written. x / 0 is 0. tools/build_band.py checks that no other division is left. */
#ifdef __arm__
#define DIV_FN __attribute__((naked, used, noinline)) void
/* 0xfb90f0f1: sdiv r0, r0, r1; 0xfbb0f0f1: udiv r0, r0, r1; the remainder goes to r1 */
DIV_FN __aeabi_idiv(void)     { __asm__("cbz r1, 1f\n .inst.w 0xfb90f0f1\n bx lr\n 1: movs r0, #0\n bx lr"); }
DIV_FN __aeabi_uidiv(void)    { __asm__("cbz r1, 1f\n .inst.w 0xfbb0f0f1\n bx lr\n 1: movs r0, #0\n bx lr"); }
DIV_FN __aeabi_idivmod(void)  { __asm__("cbz r1, 1f\n mov r2, r0\n .inst.w 0xfb90f0f1\n mls r1, r0, r1, r2\n bx lr\n 1: movs r0, #0\n bx lr"); }
DIV_FN __aeabi_uidivmod(void) { __asm__("cbz r1, 1f\n mov r2, r0\n .inst.w 0xfbb0f0f1\n mls r1, r0, r1, r2\n bx lr\n 1: movs r0, #0\n bx lr"); }
#endif
