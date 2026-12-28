/* Union del codigo del traductor directo con la capa del motor (Cortex-A9, Thumb-2). Registros: ver emit.c.
   CPU (xlrt_mac.h): r[8] en 0 (eax ecx edx ebx esp ebp esi edi), x[8] en 32, st[8] en 160 (24 octetos: d, i, isint, used), top en 352. */
        .syntax unified
        .thumb
        .text
        .arch armv7-a
        .fpu neon
#define TOP 352
#define ST0 160
.macro sym r, s
        movw \r, #:lower16:\s
        movt \r, #:upper16:\s
.endm
.macro fun n
        .p2align 3
        .global \n
        .type \n, %function
        .thumb_func
\n:
.endm

/* desde C: r0 = CPU*, ip = cuerpo de la funcion */
fun h_entry
        push {r4-r11, lr}
        sub sp, #4
        vpush {d8-d15}
        mov r10, r0
        sym r11, gmem
        ldr r11, [r11]
        ldmia r10, {r0, r2, r3, r4}
        mov r1, r3
        ldr r7, [r10, #16]
        ldr r8, [r10, #20]
        ldr r5, [r10, #24]
        ldr r6, [r10, #28]
        add r7, r7, r11
        adds r7, #4                     /* el cuerpo vuelve a bajar el hueco de la vuelta */
        add r8, r8, r11
        orr ip, ip, #1
        blx ip
        sub r7, r7, r11
        sub r8, r8, r11
        mov r3, r1
        stmia r10, {r0, r2, r3, r4}
        str r7, [r10, #16]
        str r8, [r10, #20]
        str r5, [r10, #24]
        str r6, [r10, #28]
        vpop {d8-d15}
        add sp, #4
        pop {r4-r11, pc}

/* a una funcion de la capa (ip): IMP_x(CPU*). Devuelve en eax y puede quitar argumentos de la pila */
fun h_nat
        push {r3, lr}
        sub r3, r7, r11
        subs r3, #4
        sub r9, r8, r11
        str r0, [r10]
        str r2, [r10, #4]
        str r1, [r10, #8]
        str r3, [r10, #16]
        str r9, [r10, #20]
        mov r0, r10
        blx ip
        ldr r7, [r10, #16]
        ldr r0, [r10]
        ldr r2, [r10, #4]
        ldr r1, [r10, #8]
        add r7, r7, r11
        pop {r3, pc}

/* atajos (versiones propias de una funcion, opcionales). ip = int NAT_x(CPU*), con la pila como al entrar en x86: si da 1, la funcion ya esta hecha */
.macro guarda
        sub r9, r7, r11
        str r0, [r10]
        str r2, [r10, #4]
        str r1, [r10, #8]
        str r4, [r10, #12]
        str r9, [r10, #16]
        sub r9, r8, r11
        str r9, [r10, #20]
        str r5, [r10, #24]
        str r6, [r10, #28]
        mov r0, r10
        blx ip
.endm
fun h_atajo
        push {r3, lr}
        guarda
        cbz r0, 1f
        ldr r7, [r10, #16]
        add r7, r7, r11
        add sp, sp, #8
1:      mov r3, r0
        ldr r0, [r10]
        ldr r2, [r10, #4]
        ldr r1, [r10, #8]
        pop {r3, pc}
/* void NATL_x(CPU*): a mitad de funcion; no cambia registros */
fun h_atajol
        push {r3, lr}
        guarda
        ldr r0, [r10]
        ldr r2, [r10, #4]
        ldr r1, [r10, #8]
        pop {r3, pc}

/* llamada indirecta: r3 = direccion x86 */
fun h_icall
        push {r3, lr}
        sub r9, r7, r11
        sub r9, r9, #4
        str r0, [r10]
        str r2, [r10, #4]
        str r1, [r10, #8]
        str r4, [r10, #12]
        str r9, [r10, #16]
        sub r9, r8, r11
        str r9, [r10, #20]
        str r5, [r10, #24]
        str r6, [r10, #28]
        mov r0, r10
        mov r1, r3
        bl CALLI
        ldr r7, [r10, #16]
        ldr r0, [r10]
        ldr r2, [r10, #4]
        ldr r1, [r10, #8]
        add r7, r7, r11
        pop {r3, pc}

/* direccion de invitado -> puntero de verdad, en r3 o en r12. Solo cambia ese registro y los indicadores */
.macro vr n, s, esc
fun \n
        cmp \s, #0
        blt 1f
        add \s, \s, r11
        bx lr
1:      push {r0-r2, lr}
        sym r1, vinst
        ubfx r0, \s, #16, #15
        add r0, r0, r0, lsl #1
        add r1, r1, r0, lsl #2
        ldmia r1, {r0, r1, r2}          /* datos, casilla -> celda, celdas */
        ubfx lr, \s, #4, #12
        ldrh lr, [r1, lr, lsl #1]
        cmp lr, r2
        bhs 2f
.if \esc
        cmp lr, #0
        beq 2f
.endif
        and \s, \s, #15
        add r0, r0, lr, lsl #4
        add \s, \s, r0
        pop {r0-r2, pc}
2:      push {r3, r9, r12, lr}          /* raro: celda sin crear. En C */
        vpush {d0-d7}
        mov r0, \s
.if \esc
        bl vwr
.else
        bl vrd
.endif
        vpop {d0-d7}
.ifc \s, r3
        str r0, [sp]
.else
        str r0, [sp, #8]
.endif
        pop {r3, r9, r12, lr}
        pop {r0-r2, pc}
.endm
        vr h_vrd3, r3, 0
        vr h_vrd12, r12, 0
        vr h_vwr3, r3, 1
        vr h_vwr12, r12, 1

/* instruccion rara: r3 = direccion de invitado; detras del bl, 4 octetos con el codigo. Conserva registros, xmm e indicadores */
fun h_slow
        mrs ip, apsr
        sub sp, sp, #216
        stmia sp, {r0-r7}
        sub r9, r7, r11
        str r9, [sp, #28]
        sub r9, r8, r11
        str r9, [sp, #32]
        str ip, [sp, #64]
        str lr, [sp, #208]
        str r10, [sp, #72]
        add r9, sp, #80
        vstmia r9, {d0-d15}
        bic r9, lr, #1
        ldr r1, [r9]
        mov r2, r3
        mov r0, sp
        bl dslow
        cbz r0, 1f
        ldr r0, [sp, #208]
        bl h_slow_mal
1:      add r9, sp, #80
        vldmia r9, {d0-d15}
        ldr ip, [sp, #64]
        ldr lr, [sp, #208]
        ldmia sp, {r0-r7}
        add r7, r7, r11
        add sp, sp, #216
        add lr, lr, #4
        msr APSR_nzcvq, ip
        bx lr

/* r3 = (int)d16 como cvttsd2si. Quien llama guarda los indicadores en r9 si hacen falta: aqui NO se puede tocar r9 */
fun h_cvtt
        vcvt.s32.f64 s16, d16           /* d8-d15 no los usa el codigo traducido */
        vmov r3, s16
        vcmp.f64 d16, d16
        vmrs APSR_nzcv, fpscr
        it vs
        movvs r3, #0x80000000
        mvn ip, #0x80000000
        cmp r3, ip
        it ne
        bxne lr
        vldr d17, 3f
        vcmp.f64 d16, d17
        vmrs APSR_nzcv, fpscr
        it ge
        movge r3, #0x80000000
        bx lr
        .p2align 3
3:      .double 2147483648.0

fun h_trap
        mov r0, r3
        bl h_trampa
        b .

/* x87: r3 = puntero de verdad. No tocan los indicadores */
.macro empuja                           /* r9 = hueco nuevo en la cima */
        ldr ip, [r10, #TOP]
        sub ip, ip, #1
        and ip, ip, #7
        str ip, [r10, #TOP]
        add ip, ip, ip, lsl #1
        add r9, r10, ip, lsl #3
        mov ip, #0x100                  /* isint = 0, used = 1 */
        strh ip, [r9, #ST0+16]
.endm
.macro saca                             /* r9 = la cima que se va; d16 = su valor */
        ldr ip, [r10, #TOP]
        add r9, ip, #1
        and r9, r9, #7
        str r9, [r10, #TOP]
        add ip, ip, ip, lsl #1
        add r9, r10, ip, lsl #3
        ldrb ip, [r9, #ST0+16]
        push {r0, r1}
        mov r0, ip
        movw ip, #0
        strb ip, [r9, #ST0+17]
        cbnz r0, 8f
        vldr d16, [r9, #ST0]
9:      pop {r0, r1}
.endm
.macro entero                           /* la cima era un entero de 64 bits */
8:      mrs ip, apsr
        push {r2, r3, ip, lr}
        vpush {d0-d7}
        ldr r0, [r9, #ST0+8]
        ldr r1, [r9, #ST0+12]
        bl __aeabi_l2d
        vmov d16, r0, r1
        vpop {d0-d7}
        pop {r2, r3, ip, lr}
        msr APSR_nzcvq, ip
        b 9b
.endm
fun h_fld64
        empuja
        ldr ip, [r3]
        str ip, [r9, #ST0]
        ldr ip, [r3, #4]
        str ip, [r9, #ST0+4]
        bx lr
fun h_fld32
        empuja
        push {r0}
        ldr ip, [r3]
        vmov r0, s0
        vmov s0, ip
        vcvt.f64.f32 d16, s0
        vmov s0, r0
        vstr d16, [r9, #ST0]
        pop {r0}
        bx lr
fun h_fstp64
        saca
        vmov ip, r9, d16
        str ip, [r3]
        str r9, [r3, #4]
        bx lr
        entero
fun h_fstp32
        saca
        vmov ip, s0
        vcvt.f32.f64 s0, d16
        vmov r9, s0
        vmov s0, ip
        str r9, [r3]
        bx lr
        entero
