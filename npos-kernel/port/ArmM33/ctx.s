@ Cortex-M33, hard-float (AAPCS). Rejestry, które funkcja musi zachować: r4-r11, s16-s31 (i lr jako adres powrotu).
@ Argumenty: r0 = saveSp, r1 = loadSp.
@
@ UWAGA: ten kod tylko się kompiluje w tym repo, nie był uruchamiany na sprzęcie.

    .syntax unified
    .thumb
    .text
    .global NPOS_ctxSwitch
    .type NPOS_ctxSwitch, %function
    .thumb_func
NPOS_ctxSwitch:
    push    {r4-r11, lr}    @ 1. odłóż rejestry bieżącego kontekstu (9 słów)
    vpush   {s16-s31}       @    (16 słów)
    str     sp, [r0]        @ 2. *saveSp = sp
    mov     sp, r1          @ 3. przełącz stos
    vpop    {s16-s31}       @ 4. zdejmij rejestry drugiego kontekstu
    pop     {r4-r11, pc}    @ 5. pc = adres zapisany na jego stosie
    .size NPOS_ctxSwitch, .-NPOS_ctxSwitch
