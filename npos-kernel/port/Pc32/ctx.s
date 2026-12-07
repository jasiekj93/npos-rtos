# x86-32 (System V cdecl): argumenty są na stosie, a rejestry, które funkcja musi zachować,
# to ebp, ebx, esi, edi. Dlatego tylko je odkładamy.
#
# Stos w chwili wejścia:  [esp] = adres powrotu, [esp+4] = saveSp, [esp+8] = loadSp

    .text
    .global NPOS_ctxSwitch
    .type NPOS_ctxSwitch, @function
NPOS_ctxSwitch:
    movl 4(%esp), %eax      # eax = saveSp
    movl 8(%esp), %edx      # edx = loadSp
    pushl %ebp              # 1. odłóż rejestry bieżącego kontekstu
    pushl %ebx
    pushl %esi
    pushl %edi
    movl %esp, (%eax)       # 2. *saveSp = esp   (zakładka w książce)
    movl %edx, %esp         # 3. przełącz stos na ten drugiego kontekstu
    popl %edi               # 4. zdejmij jego rejestry
    popl %esi
    popl %ebx
    popl %ebp
    ret                     # 5. skocz pod adres zapisany na JEGO stosie
    .size NPOS_ctxSwitch, .-NPOS_ctxSwitch

    .section .note.GNU-stack,"",@progbits
