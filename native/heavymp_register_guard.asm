; ETS2 is built with whole-program optimisation: callers of some small UI getters
; keep values in volatile registers across the call, because the stock function
; never touches them. A C++ replacement does, so it is entered through this guard.
.data
PUBLIC heavyMpVisibilityTarget
PUBLIC heavyMpEnabledTarget
heavyMpVisibilityTarget dq 0
heavyMpEnabledTarget dq 0

.code

GUARD MACRO name, target
name PROC FRAME
    sub rsp, 0B8h
    .allocstack 0B8h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    mov [rsp+40h], r10
    mov [rsp+48h], r11
    movdqa [rsp+50h], xmm0
    movdqa [rsp+60h], xmm1
    movdqa [rsp+70h], xmm2
    movdqa [rsp+80h], xmm3
    movdqa [rsp+90h], xmm4
    movdqa [rsp+0A0h], xmm5
    call qword ptr [target]
    movdqa xmm0, [rsp+50h]
    movdqa xmm1, [rsp+60h]
    movdqa xmm2, [rsp+70h]
    movdqa xmm3, [rsp+80h]
    movdqa xmm4, [rsp+90h]
    movdqa xmm5, [rsp+0A0h]
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    mov r10, [rsp+40h]
    mov r11, [rsp+48h]
    add rsp, 0B8h
    ret
name ENDP
ENDM

GUARD heavyMpVisibilityGuard, heavyMpVisibilityTarget
GUARD heavyMpEnabledGuard, heavyMpEnabledTarget

; Test helper: calls guard(control) with sentinels in r8-r11 and returns 1 when
; they all survive.
heavyMpProbeRegisters PROC FRAME
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    mov rax, rcx
    mov rcx, rdx
    mov r8, 1111h
    mov r9, 2222h
    mov r10, 3333h
    mov r11, 4444h
    call rax
    xor eax, eax
    cmp r8, 1111h
    jne done
    cmp r9, 2222h
    jne done
    cmp r10, 3333h
    jne done
    cmp r11, 4444h
    jne done
    mov eax, 1
done:
    add rsp, 28h
    ret
heavyMpProbeRegisters ENDP
END
