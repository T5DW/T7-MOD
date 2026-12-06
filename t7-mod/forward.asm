option casemap:none
EXTERN resolve_export:PROC
.code
proxy_0 PROC
 mov r10d, 0
 jmp forward_common
proxy_0 ENDP
proxy_1 PROC
 mov r10d, 1
 jmp forward_common
proxy_1 ENDP
proxy_2 PROC
 mov r10d, 2
 jmp forward_common
proxy_2 ENDP
proxy_3 PROC
 mov r10d, 3
 jmp forward_common
proxy_3 ENDP
proxy_4 PROC
 mov r10d, 4
 jmp forward_common
proxy_4 ENDP
proxy_5 PROC
 mov r10d, 5
 jmp forward_common
proxy_5 ENDP
proxy_6 PROC
 mov r10d, 6
 jmp forward_common
proxy_6 ENDP
proxy_7 PROC
 mov r10d, 7
 jmp forward_common
proxy_7 ENDP
proxy_8 PROC
 mov r10d, 8
 jmp forward_common
proxy_8 ENDP
proxy_9 PROC
 mov r10d, 9
 jmp forward_common
proxy_9 ENDP
proxy_10 PROC
 mov r10d, 10
 jmp forward_common
proxy_10 ENDP
proxy_11 PROC
 mov r10d, 11
 jmp forward_common
proxy_11 ENDP
proxy_12 PROC
 mov r10d, 12
 jmp forward_common
proxy_12 ENDP
proxy_13 PROC
 mov r10d, 13
 jmp forward_common
proxy_13 ENDP
proxy_14 PROC
 mov r10d, 14
 jmp forward_common
proxy_14 ENDP
proxy_15 PROC
 mov r10d, 15
 jmp forward_common
proxy_15 ENDP
proxy_16 PROC
 mov r10d, 16
 jmp forward_common
proxy_16 ENDP
proxy_17 PROC
 mov r10d, 17
 jmp forward_common
proxy_17 ENDP
proxy_18 PROC
 mov r10d, 18
 jmp forward_common
proxy_18 ENDP
proxy_19 PROC
 mov r10d, 19
 jmp forward_common
proxy_19 ENDP
proxy_20 PROC
 mov r10d, 20
 jmp forward_common
proxy_20 ENDP
proxy_21 PROC
 mov r10d, 21
 jmp forward_common
proxy_21 ENDP
proxy_22 PROC
 mov r10d, 22
 jmp forward_common
proxy_22 ENDP
proxy_23 PROC
 mov r10d, 23
 jmp forward_common
proxy_23 ENDP
proxy_24 PROC
 mov r10d, 24
 jmp forward_common
proxy_24 ENDP
proxy_25 PROC
 mov r10d, 25
 jmp forward_common
proxy_25 ENDP
proxy_26 PROC
 mov r10d, 26
 jmp forward_common
proxy_26 ENDP
proxy_27 PROC
 mov r10d, 27
 jmp forward_common
proxy_27 ENDP
proxy_28 PROC
 mov r10d, 28
 jmp forward_common
proxy_28 ENDP
proxy_29 PROC
 mov r10d, 29
 jmp forward_common
proxy_29 ENDP
proxy_30 PROC
 mov r10d, 30
 jmp forward_common
proxy_30 ENDP
proxy_31 PROC
 mov r10d, 31
 jmp forward_common
proxy_31 ENDP
proxy_32 PROC
 mov r10d, 32
 jmp forward_common
proxy_32 ENDP
proxy_33 PROC
 mov r10d, 33
 jmp forward_common
proxy_33 ENDP
proxy_34 PROC
 mov r10d, 34
 jmp forward_common
proxy_34 ENDP
proxy_35 PROC
 mov r10d, 35
 jmp forward_common
proxy_35 ENDP
proxy_36 PROC
 mov r10d, 36
 jmp forward_common
proxy_36 ENDP
proxy_37 PROC
 mov r10d, 37
 jmp forward_common
proxy_37 ENDP
proxy_38 PROC
 mov r10d, 38
 jmp forward_common
proxy_38 ENDP
proxy_39 PROC
 mov r10d, 39
 jmp forward_common
proxy_39 ENDP
proxy_40 PROC
 mov r10d, 40
 jmp forward_common
proxy_40 ENDP
proxy_41 PROC
 mov r10d, 41
 jmp forward_common
proxy_41 ENDP
proxy_42 PROC
 mov r10d, 42
 jmp forward_common
proxy_42 ENDP
proxy_43 PROC
 mov r10d, 43
 jmp forward_common
proxy_43 ENDP
proxy_44 PROC
 mov r10d, 44
 jmp forward_common
proxy_44 ENDP
proxy_45 PROC
 mov r10d, 45
 jmp forward_common
proxy_45 ENDP
proxy_46 PROC
 mov r10d, 46
 jmp forward_common
proxy_46 ENDP
proxy_47 PROC
 mov r10d, 47
 jmp forward_common
proxy_47 ENDP
proxy_48 PROC
 mov r10d, 48
 jmp forward_common
proxy_48 ENDP
proxy_49 PROC
 mov r10d, 49
 jmp forward_common
proxy_49 ENDP
proxy_50 PROC
 mov r10d, 50
 jmp forward_common
proxy_50 ENDP
forward_common PROC
 sub rsp, 0A8h
 mov [rsp+20h], rcx
 mov [rsp+28h], rdx
 mov [rsp+30h], r8
 mov [rsp+38h], r9
 movdqu [rsp+40h], xmm0
 movdqu [rsp+50h], xmm1
 movdqu [rsp+60h], xmm2
 movdqu [rsp+70h], xmm3
 mov ecx, r10d
 call resolve_export
 mov r11, rax
 mov rcx, [rsp+20h]
 mov rdx, [rsp+28h]
 mov r8, [rsp+30h]
 mov r9, [rsp+38h]
 movdqu xmm0, [rsp+40h]
 movdqu xmm1, [rsp+50h]
 movdqu xmm2, [rsp+60h]
 movdqu xmm3, [rsp+70h]
 add rsp, 0A8h
 jmp r11
forward_common ENDP
END
