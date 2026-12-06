; Auto-generated x64 forwarding stubs for System32\powrprof.dll
EXTERN g_powrprofProcs:QWORD
EXTERN EqolResolvePowrprofProc:PROC
.CODE

eqol_lazy_dispatch PROC
    sub rsp, 098h
    mov [rsp+020h], rcx
    mov [rsp+028h], rdx
    mov [rsp+030h], r8
    mov [rsp+038h], r9
    mov [rsp+040h], r10
    mov [rsp+048h], r11
    movdqa [rsp+050h], xmm0
    movdqa [rsp+060h], xmm1
    movdqa [rsp+070h], xmm2
    movdqa [rsp+080h], xmm3
    mov ecx, eax
    call EqolResolvePowrprofProc
    movdqa xmm3, [rsp+080h]
    movdqa xmm2, [rsp+070h]
    movdqa xmm1, [rsp+060h]
    movdqa xmm0, [rsp+050h]
    mov r11, [rsp+048h]
    mov r10, [rsp+040h]
    mov r9,  [rsp+038h]
    mov r8,  [rsp+030h]
    mov rdx, [rsp+028h]
    mov rcx, [rsp+020h]
    add rsp, 098h
    jmp rax
eqol_lazy_dispatch ENDP

PUBLIC eqol_fwd_0
eqol_fwd_0 PROC
    mov rax, qword ptr [g_powrprofProcs + 0]
    test rax, rax
    jz eqol_lazy_0
    jmp rax
eqol_lazy_0:
    mov eax, 0
    jmp eqol_lazy_dispatch
eqol_fwd_0 ENDP
PUBLIC eqol_fwd_1
eqol_fwd_1 PROC
    mov rax, qword ptr [g_powrprofProcs + 8]
    test rax, rax
    jz eqol_lazy_1
    jmp rax
eqol_lazy_1:
    mov eax, 1
    jmp eqol_lazy_dispatch
eqol_fwd_1 ENDP
PUBLIC eqol_fwd_2
eqol_fwd_2 PROC
    mov rax, qword ptr [g_powrprofProcs + 16]
    test rax, rax
    jz eqol_lazy_2
    jmp rax
eqol_lazy_2:
    mov eax, 2
    jmp eqol_lazy_dispatch
eqol_fwd_2 ENDP
PUBLIC eqol_fwd_3
eqol_fwd_3 PROC
    mov rax, qword ptr [g_powrprofProcs + 24]
    test rax, rax
    jz eqol_lazy_3
    jmp rax
eqol_lazy_3:
    mov eax, 3
    jmp eqol_lazy_dispatch
eqol_fwd_3 ENDP
PUBLIC eqol_fwd_4
eqol_fwd_4 PROC
    mov rax, qword ptr [g_powrprofProcs + 32]
    test rax, rax
    jz eqol_lazy_4
    jmp rax
eqol_lazy_4:
    mov eax, 4
    jmp eqol_lazy_dispatch
eqol_fwd_4 ENDP
PUBLIC eqol_fwd_5
eqol_fwd_5 PROC
    mov rax, qword ptr [g_powrprofProcs + 40]
    test rax, rax
    jz eqol_lazy_5
    jmp rax
eqol_lazy_5:
    mov eax, 5
    jmp eqol_lazy_dispatch
eqol_fwd_5 ENDP
PUBLIC eqol_fwd_6
eqol_fwd_6 PROC
    mov rax, qword ptr [g_powrprofProcs + 48]
    test rax, rax
    jz eqol_lazy_6
    jmp rax
eqol_lazy_6:
    mov eax, 6
    jmp eqol_lazy_dispatch
eqol_fwd_6 ENDP
PUBLIC eqol_fwd_7
eqol_fwd_7 PROC
    mov rax, qword ptr [g_powrprofProcs + 56]
    test rax, rax
    jz eqol_lazy_7
    jmp rax
eqol_lazy_7:
    mov eax, 7
    jmp eqol_lazy_dispatch
eqol_fwd_7 ENDP
PUBLIC eqol_fwd_8
eqol_fwd_8 PROC
    mov rax, qword ptr [g_powrprofProcs + 64]
    test rax, rax
    jz eqol_lazy_8
    jmp rax
eqol_lazy_8:
    mov eax, 8
    jmp eqol_lazy_dispatch
eqol_fwd_8 ENDP
PUBLIC eqol_fwd_9
eqol_fwd_9 PROC
    mov rax, qword ptr [g_powrprofProcs + 72]
    test rax, rax
    jz eqol_lazy_9
    jmp rax
eqol_lazy_9:
    mov eax, 9
    jmp eqol_lazy_dispatch
eqol_fwd_9 ENDP
PUBLIC eqol_fwd_10
eqol_fwd_10 PROC
    mov rax, qword ptr [g_powrprofProcs + 80]
    test rax, rax
    jz eqol_lazy_10
    jmp rax
eqol_lazy_10:
    mov eax, 10
    jmp eqol_lazy_dispatch
eqol_fwd_10 ENDP
PUBLIC eqol_fwd_11
eqol_fwd_11 PROC
    mov rax, qword ptr [g_powrprofProcs + 88]
    test rax, rax
    jz eqol_lazy_11
    jmp rax
eqol_lazy_11:
    mov eax, 11
    jmp eqol_lazy_dispatch
eqol_fwd_11 ENDP
PUBLIC eqol_fwd_12
eqol_fwd_12 PROC
    mov rax, qword ptr [g_powrprofProcs + 96]
    test rax, rax
    jz eqol_lazy_12
    jmp rax
eqol_lazy_12:
    mov eax, 12
    jmp eqol_lazy_dispatch
eqol_fwd_12 ENDP
PUBLIC eqol_fwd_13
eqol_fwd_13 PROC
    mov rax, qword ptr [g_powrprofProcs + 104]
    test rax, rax
    jz eqol_lazy_13
    jmp rax
eqol_lazy_13:
    mov eax, 13
    jmp eqol_lazy_dispatch
eqol_fwd_13 ENDP
PUBLIC eqol_fwd_14
eqol_fwd_14 PROC
    mov rax, qword ptr [g_powrprofProcs + 112]
    test rax, rax
    jz eqol_lazy_14
    jmp rax
eqol_lazy_14:
    mov eax, 14
    jmp eqol_lazy_dispatch
eqol_fwd_14 ENDP
PUBLIC eqol_fwd_15
eqol_fwd_15 PROC
    mov rax, qword ptr [g_powrprofProcs + 120]
    test rax, rax
    jz eqol_lazy_15
    jmp rax
eqol_lazy_15:
    mov eax, 15
    jmp eqol_lazy_dispatch
eqol_fwd_15 ENDP
PUBLIC eqol_fwd_16
eqol_fwd_16 PROC
    mov rax, qword ptr [g_powrprofProcs + 128]
    test rax, rax
    jz eqol_lazy_16
    jmp rax
eqol_lazy_16:
    mov eax, 16
    jmp eqol_lazy_dispatch
eqol_fwd_16 ENDP
PUBLIC eqol_fwd_17
eqol_fwd_17 PROC
    mov rax, qword ptr [g_powrprofProcs + 136]
    test rax, rax
    jz eqol_lazy_17
    jmp rax
eqol_lazy_17:
    mov eax, 17
    jmp eqol_lazy_dispatch
eqol_fwd_17 ENDP
PUBLIC eqol_fwd_18
eqol_fwd_18 PROC
    mov rax, qword ptr [g_powrprofProcs + 144]
    test rax, rax
    jz eqol_lazy_18
    jmp rax
eqol_lazy_18:
    mov eax, 18
    jmp eqol_lazy_dispatch
eqol_fwd_18 ENDP
PUBLIC eqol_fwd_19
eqol_fwd_19 PROC
    mov rax, qword ptr [g_powrprofProcs + 152]
    test rax, rax
    jz eqol_lazy_19
    jmp rax
eqol_lazy_19:
    mov eax, 19
    jmp eqol_lazy_dispatch
eqol_fwd_19 ENDP
PUBLIC eqol_fwd_20
eqol_fwd_20 PROC
    mov rax, qword ptr [g_powrprofProcs + 160]
    test rax, rax
    jz eqol_lazy_20
    jmp rax
eqol_lazy_20:
    mov eax, 20
    jmp eqol_lazy_dispatch
eqol_fwd_20 ENDP
PUBLIC eqol_fwd_21
eqol_fwd_21 PROC
    mov rax, qword ptr [g_powrprofProcs + 168]
    test rax, rax
    jz eqol_lazy_21
    jmp rax
eqol_lazy_21:
    mov eax, 21
    jmp eqol_lazy_dispatch
eqol_fwd_21 ENDP
PUBLIC eqol_fwd_22
eqol_fwd_22 PROC
    mov rax, qword ptr [g_powrprofProcs + 176]
    test rax, rax
    jz eqol_lazy_22
    jmp rax
eqol_lazy_22:
    mov eax, 22
    jmp eqol_lazy_dispatch
eqol_fwd_22 ENDP
PUBLIC eqol_fwd_23
eqol_fwd_23 PROC
    mov rax, qword ptr [g_powrprofProcs + 184]
    test rax, rax
    jz eqol_lazy_23
    jmp rax
eqol_lazy_23:
    mov eax, 23
    jmp eqol_lazy_dispatch
eqol_fwd_23 ENDP
PUBLIC eqol_fwd_24
eqol_fwd_24 PROC
    mov rax, qword ptr [g_powrprofProcs + 192]
    test rax, rax
    jz eqol_lazy_24
    jmp rax
eqol_lazy_24:
    mov eax, 24
    jmp eqol_lazy_dispatch
eqol_fwd_24 ENDP
PUBLIC eqol_fwd_25
eqol_fwd_25 PROC
    mov rax, qword ptr [g_powrprofProcs + 200]
    test rax, rax
    jz eqol_lazy_25
    jmp rax
eqol_lazy_25:
    mov eax, 25
    jmp eqol_lazy_dispatch
eqol_fwd_25 ENDP
PUBLIC eqol_fwd_26
eqol_fwd_26 PROC
    mov rax, qword ptr [g_powrprofProcs + 208]
    test rax, rax
    jz eqol_lazy_26
    jmp rax
eqol_lazy_26:
    mov eax, 26
    jmp eqol_lazy_dispatch
eqol_fwd_26 ENDP
PUBLIC eqol_fwd_27
eqol_fwd_27 PROC
    mov rax, qword ptr [g_powrprofProcs + 216]
    test rax, rax
    jz eqol_lazy_27
    jmp rax
eqol_lazy_27:
    mov eax, 27
    jmp eqol_lazy_dispatch
eqol_fwd_27 ENDP
PUBLIC eqol_fwd_28
eqol_fwd_28 PROC
    mov rax, qword ptr [g_powrprofProcs + 224]
    test rax, rax
    jz eqol_lazy_28
    jmp rax
eqol_lazy_28:
    mov eax, 28
    jmp eqol_lazy_dispatch
eqol_fwd_28 ENDP
PUBLIC eqol_fwd_29
eqol_fwd_29 PROC
    mov rax, qword ptr [g_powrprofProcs + 232]
    test rax, rax
    jz eqol_lazy_29
    jmp rax
eqol_lazy_29:
    mov eax, 29
    jmp eqol_lazy_dispatch
eqol_fwd_29 ENDP
PUBLIC eqol_fwd_30
eqol_fwd_30 PROC
    mov rax, qword ptr [g_powrprofProcs + 240]
    test rax, rax
    jz eqol_lazy_30
    jmp rax
eqol_lazy_30:
    mov eax, 30
    jmp eqol_lazy_dispatch
eqol_fwd_30 ENDP
PUBLIC eqol_fwd_31
eqol_fwd_31 PROC
    mov rax, qword ptr [g_powrprofProcs + 248]
    test rax, rax
    jz eqol_lazy_31
    jmp rax
eqol_lazy_31:
    mov eax, 31
    jmp eqol_lazy_dispatch
eqol_fwd_31 ENDP
PUBLIC eqol_fwd_32
eqol_fwd_32 PROC
    mov rax, qword ptr [g_powrprofProcs + 256]
    test rax, rax
    jz eqol_lazy_32
    jmp rax
eqol_lazy_32:
    mov eax, 32
    jmp eqol_lazy_dispatch
eqol_fwd_32 ENDP
PUBLIC eqol_fwd_33
eqol_fwd_33 PROC
    mov rax, qword ptr [g_powrprofProcs + 264]
    test rax, rax
    jz eqol_lazy_33
    jmp rax
eqol_lazy_33:
    mov eax, 33
    jmp eqol_lazy_dispatch
eqol_fwd_33 ENDP
PUBLIC eqol_fwd_34
eqol_fwd_34 PROC
    mov rax, qword ptr [g_powrprofProcs + 272]
    test rax, rax
    jz eqol_lazy_34
    jmp rax
eqol_lazy_34:
    mov eax, 34
    jmp eqol_lazy_dispatch
eqol_fwd_34 ENDP
PUBLIC eqol_fwd_35
eqol_fwd_35 PROC
    mov rax, qword ptr [g_powrprofProcs + 280]
    test rax, rax
    jz eqol_lazy_35
    jmp rax
eqol_lazy_35:
    mov eax, 35
    jmp eqol_lazy_dispatch
eqol_fwd_35 ENDP
PUBLIC eqol_fwd_36
eqol_fwd_36 PROC
    mov rax, qword ptr [g_powrprofProcs + 288]
    test rax, rax
    jz eqol_lazy_36
    jmp rax
eqol_lazy_36:
    mov eax, 36
    jmp eqol_lazy_dispatch
eqol_fwd_36 ENDP
PUBLIC eqol_fwd_37
eqol_fwd_37 PROC
    mov rax, qword ptr [g_powrprofProcs + 296]
    test rax, rax
    jz eqol_lazy_37
    jmp rax
eqol_lazy_37:
    mov eax, 37
    jmp eqol_lazy_dispatch
eqol_fwd_37 ENDP
PUBLIC eqol_fwd_38
eqol_fwd_38 PROC
    mov rax, qword ptr [g_powrprofProcs + 304]
    test rax, rax
    jz eqol_lazy_38
    jmp rax
eqol_lazy_38:
    mov eax, 38
    jmp eqol_lazy_dispatch
eqol_fwd_38 ENDP
PUBLIC eqol_fwd_39
eqol_fwd_39 PROC
    mov rax, qword ptr [g_powrprofProcs + 312]
    test rax, rax
    jz eqol_lazy_39
    jmp rax
eqol_lazy_39:
    mov eax, 39
    jmp eqol_lazy_dispatch
eqol_fwd_39 ENDP
PUBLIC eqol_fwd_40
eqol_fwd_40 PROC
    mov rax, qword ptr [g_powrprofProcs + 320]
    test rax, rax
    jz eqol_lazy_40
    jmp rax
eqol_lazy_40:
    mov eax, 40
    jmp eqol_lazy_dispatch
eqol_fwd_40 ENDP
PUBLIC eqol_fwd_41
eqol_fwd_41 PROC
    mov rax, qword ptr [g_powrprofProcs + 328]
    test rax, rax
    jz eqol_lazy_41
    jmp rax
eqol_lazy_41:
    mov eax, 41
    jmp eqol_lazy_dispatch
eqol_fwd_41 ENDP
PUBLIC eqol_fwd_42
eqol_fwd_42 PROC
    mov rax, qword ptr [g_powrprofProcs + 336]
    test rax, rax
    jz eqol_lazy_42
    jmp rax
eqol_lazy_42:
    mov eax, 42
    jmp eqol_lazy_dispatch
eqol_fwd_42 ENDP
PUBLIC eqol_fwd_43
eqol_fwd_43 PROC
    mov rax, qword ptr [g_powrprofProcs + 344]
    test rax, rax
    jz eqol_lazy_43
    jmp rax
eqol_lazy_43:
    mov eax, 43
    jmp eqol_lazy_dispatch
eqol_fwd_43 ENDP
PUBLIC eqol_fwd_44
eqol_fwd_44 PROC
    mov rax, qword ptr [g_powrprofProcs + 352]
    test rax, rax
    jz eqol_lazy_44
    jmp rax
eqol_lazy_44:
    mov eax, 44
    jmp eqol_lazy_dispatch
eqol_fwd_44 ENDP
PUBLIC eqol_fwd_45
eqol_fwd_45 PROC
    mov rax, qword ptr [g_powrprofProcs + 360]
    test rax, rax
    jz eqol_lazy_45
    jmp rax
eqol_lazy_45:
    mov eax, 45
    jmp eqol_lazy_dispatch
eqol_fwd_45 ENDP
PUBLIC eqol_fwd_46
eqol_fwd_46 PROC
    mov rax, qword ptr [g_powrprofProcs + 368]
    test rax, rax
    jz eqol_lazy_46
    jmp rax
eqol_lazy_46:
    mov eax, 46
    jmp eqol_lazy_dispatch
eqol_fwd_46 ENDP
PUBLIC eqol_fwd_47
eqol_fwd_47 PROC
    mov rax, qword ptr [g_powrprofProcs + 376]
    test rax, rax
    jz eqol_lazy_47
    jmp rax
eqol_lazy_47:
    mov eax, 47
    jmp eqol_lazy_dispatch
eqol_fwd_47 ENDP
PUBLIC eqol_fwd_48
eqol_fwd_48 PROC
    mov rax, qword ptr [g_powrprofProcs + 384]
    test rax, rax
    jz eqol_lazy_48
    jmp rax
eqol_lazy_48:
    mov eax, 48
    jmp eqol_lazy_dispatch
eqol_fwd_48 ENDP
PUBLIC eqol_fwd_49
eqol_fwd_49 PROC
    mov rax, qword ptr [g_powrprofProcs + 392]
    test rax, rax
    jz eqol_lazy_49
    jmp rax
eqol_lazy_49:
    mov eax, 49
    jmp eqol_lazy_dispatch
eqol_fwd_49 ENDP
PUBLIC eqol_fwd_50
eqol_fwd_50 PROC
    mov rax, qword ptr [g_powrprofProcs + 400]
    test rax, rax
    jz eqol_lazy_50
    jmp rax
eqol_lazy_50:
    mov eax, 50
    jmp eqol_lazy_dispatch
eqol_fwd_50 ENDP
PUBLIC eqol_fwd_51
eqol_fwd_51 PROC
    mov rax, qword ptr [g_powrprofProcs + 408]
    test rax, rax
    jz eqol_lazy_51
    jmp rax
eqol_lazy_51:
    mov eax, 51
    jmp eqol_lazy_dispatch
eqol_fwd_51 ENDP
PUBLIC eqol_fwd_52
eqol_fwd_52 PROC
    mov rax, qword ptr [g_powrprofProcs + 416]
    test rax, rax
    jz eqol_lazy_52
    jmp rax
eqol_lazy_52:
    mov eax, 52
    jmp eqol_lazy_dispatch
eqol_fwd_52 ENDP
PUBLIC eqol_fwd_53
eqol_fwd_53 PROC
    mov rax, qword ptr [g_powrprofProcs + 424]
    test rax, rax
    jz eqol_lazy_53
    jmp rax
eqol_lazy_53:
    mov eax, 53
    jmp eqol_lazy_dispatch
eqol_fwd_53 ENDP
PUBLIC eqol_fwd_54
eqol_fwd_54 PROC
    mov rax, qword ptr [g_powrprofProcs + 432]
    test rax, rax
    jz eqol_lazy_54
    jmp rax
eqol_lazy_54:
    mov eax, 54
    jmp eqol_lazy_dispatch
eqol_fwd_54 ENDP
PUBLIC eqol_fwd_55
eqol_fwd_55 PROC
    mov rax, qword ptr [g_powrprofProcs + 440]
    test rax, rax
    jz eqol_lazy_55
    jmp rax
eqol_lazy_55:
    mov eax, 55
    jmp eqol_lazy_dispatch
eqol_fwd_55 ENDP
PUBLIC eqol_fwd_56
eqol_fwd_56 PROC
    mov rax, qword ptr [g_powrprofProcs + 448]
    test rax, rax
    jz eqol_lazy_56
    jmp rax
eqol_lazy_56:
    mov eax, 56
    jmp eqol_lazy_dispatch
eqol_fwd_56 ENDP
PUBLIC eqol_fwd_57
eqol_fwd_57 PROC
    mov rax, qword ptr [g_powrprofProcs + 456]
    test rax, rax
    jz eqol_lazy_57
    jmp rax
eqol_lazy_57:
    mov eax, 57
    jmp eqol_lazy_dispatch
eqol_fwd_57 ENDP
PUBLIC eqol_fwd_58
eqol_fwd_58 PROC
    mov rax, qword ptr [g_powrprofProcs + 464]
    test rax, rax
    jz eqol_lazy_58
    jmp rax
eqol_lazy_58:
    mov eax, 58
    jmp eqol_lazy_dispatch
eqol_fwd_58 ENDP
PUBLIC eqol_fwd_59
eqol_fwd_59 PROC
    mov rax, qword ptr [g_powrprofProcs + 472]
    test rax, rax
    jz eqol_lazy_59
    jmp rax
eqol_lazy_59:
    mov eax, 59
    jmp eqol_lazy_dispatch
eqol_fwd_59 ENDP
PUBLIC eqol_fwd_60
eqol_fwd_60 PROC
    mov rax, qword ptr [g_powrprofProcs + 480]
    test rax, rax
    jz eqol_lazy_60
    jmp rax
eqol_lazy_60:
    mov eax, 60
    jmp eqol_lazy_dispatch
eqol_fwd_60 ENDP
PUBLIC eqol_fwd_61
eqol_fwd_61 PROC
    mov rax, qword ptr [g_powrprofProcs + 488]
    test rax, rax
    jz eqol_lazy_61
    jmp rax
eqol_lazy_61:
    mov eax, 61
    jmp eqol_lazy_dispatch
eqol_fwd_61 ENDP
PUBLIC eqol_fwd_62
eqol_fwd_62 PROC
    mov rax, qword ptr [g_powrprofProcs + 496]
    test rax, rax
    jz eqol_lazy_62
    jmp rax
eqol_lazy_62:
    mov eax, 62
    jmp eqol_lazy_dispatch
eqol_fwd_62 ENDP
PUBLIC eqol_fwd_63
eqol_fwd_63 PROC
    mov rax, qword ptr [g_powrprofProcs + 504]
    test rax, rax
    jz eqol_lazy_63
    jmp rax
eqol_lazy_63:
    mov eax, 63
    jmp eqol_lazy_dispatch
eqol_fwd_63 ENDP
PUBLIC eqol_fwd_64
eqol_fwd_64 PROC
    mov rax, qword ptr [g_powrprofProcs + 512]
    test rax, rax
    jz eqol_lazy_64
    jmp rax
eqol_lazy_64:
    mov eax, 64
    jmp eqol_lazy_dispatch
eqol_fwd_64 ENDP
PUBLIC eqol_fwd_65
eqol_fwd_65 PROC
    mov rax, qword ptr [g_powrprofProcs + 520]
    test rax, rax
    jz eqol_lazy_65
    jmp rax
eqol_lazy_65:
    mov eax, 65
    jmp eqol_lazy_dispatch
eqol_fwd_65 ENDP
PUBLIC eqol_fwd_66
eqol_fwd_66 PROC
    mov rax, qword ptr [g_powrprofProcs + 528]
    test rax, rax
    jz eqol_lazy_66
    jmp rax
eqol_lazy_66:
    mov eax, 66
    jmp eqol_lazy_dispatch
eqol_fwd_66 ENDP
PUBLIC eqol_fwd_67
eqol_fwd_67 PROC
    mov rax, qword ptr [g_powrprofProcs + 536]
    test rax, rax
    jz eqol_lazy_67
    jmp rax
eqol_lazy_67:
    mov eax, 67
    jmp eqol_lazy_dispatch
eqol_fwd_67 ENDP
PUBLIC eqol_fwd_68
eqol_fwd_68 PROC
    mov rax, qword ptr [g_powrprofProcs + 544]
    test rax, rax
    jz eqol_lazy_68
    jmp rax
eqol_lazy_68:
    mov eax, 68
    jmp eqol_lazy_dispatch
eqol_fwd_68 ENDP
PUBLIC eqol_fwd_69
eqol_fwd_69 PROC
    mov rax, qword ptr [g_powrprofProcs + 552]
    test rax, rax
    jz eqol_lazy_69
    jmp rax
eqol_lazy_69:
    mov eax, 69
    jmp eqol_lazy_dispatch
eqol_fwd_69 ENDP
PUBLIC eqol_fwd_70
eqol_fwd_70 PROC
    mov rax, qword ptr [g_powrprofProcs + 560]
    test rax, rax
    jz eqol_lazy_70
    jmp rax
eqol_lazy_70:
    mov eax, 70
    jmp eqol_lazy_dispatch
eqol_fwd_70 ENDP
PUBLIC eqol_fwd_71
eqol_fwd_71 PROC
    mov rax, qword ptr [g_powrprofProcs + 568]
    test rax, rax
    jz eqol_lazy_71
    jmp rax
eqol_lazy_71:
    mov eax, 71
    jmp eqol_lazy_dispatch
eqol_fwd_71 ENDP
PUBLIC eqol_fwd_72
eqol_fwd_72 PROC
    mov rax, qword ptr [g_powrprofProcs + 576]
    test rax, rax
    jz eqol_lazy_72
    jmp rax
eqol_lazy_72:
    mov eax, 72
    jmp eqol_lazy_dispatch
eqol_fwd_72 ENDP
PUBLIC eqol_fwd_73
eqol_fwd_73 PROC
    mov rax, qword ptr [g_powrprofProcs + 584]
    test rax, rax
    jz eqol_lazy_73
    jmp rax
eqol_lazy_73:
    mov eax, 73
    jmp eqol_lazy_dispatch
eqol_fwd_73 ENDP
PUBLIC eqol_fwd_74
eqol_fwd_74 PROC
    mov rax, qword ptr [g_powrprofProcs + 592]
    test rax, rax
    jz eqol_lazy_74
    jmp rax
eqol_lazy_74:
    mov eax, 74
    jmp eqol_lazy_dispatch
eqol_fwd_74 ENDP
PUBLIC eqol_fwd_75
eqol_fwd_75 PROC
    mov rax, qword ptr [g_powrprofProcs + 600]
    test rax, rax
    jz eqol_lazy_75
    jmp rax
eqol_lazy_75:
    mov eax, 75
    jmp eqol_lazy_dispatch
eqol_fwd_75 ENDP
PUBLIC eqol_fwd_76
eqol_fwd_76 PROC
    mov rax, qword ptr [g_powrprofProcs + 608]
    test rax, rax
    jz eqol_lazy_76
    jmp rax
eqol_lazy_76:
    mov eax, 76
    jmp eqol_lazy_dispatch
eqol_fwd_76 ENDP
PUBLIC eqol_fwd_77
eqol_fwd_77 PROC
    mov rax, qword ptr [g_powrprofProcs + 616]
    test rax, rax
    jz eqol_lazy_77
    jmp rax
eqol_lazy_77:
    mov eax, 77
    jmp eqol_lazy_dispatch
eqol_fwd_77 ENDP
PUBLIC eqol_fwd_78
eqol_fwd_78 PROC
    mov rax, qword ptr [g_powrprofProcs + 624]
    test rax, rax
    jz eqol_lazy_78
    jmp rax
eqol_lazy_78:
    mov eax, 78
    jmp eqol_lazy_dispatch
eqol_fwd_78 ENDP
PUBLIC eqol_fwd_79
eqol_fwd_79 PROC
    mov rax, qword ptr [g_powrprofProcs + 632]
    test rax, rax
    jz eqol_lazy_79
    jmp rax
eqol_lazy_79:
    mov eax, 79
    jmp eqol_lazy_dispatch
eqol_fwd_79 ENDP
PUBLIC eqol_fwd_80
eqol_fwd_80 PROC
    mov rax, qword ptr [g_powrprofProcs + 640]
    test rax, rax
    jz eqol_lazy_80
    jmp rax
eqol_lazy_80:
    mov eax, 80
    jmp eqol_lazy_dispatch
eqol_fwd_80 ENDP
PUBLIC eqol_fwd_81
eqol_fwd_81 PROC
    mov rax, qword ptr [g_powrprofProcs + 648]
    test rax, rax
    jz eqol_lazy_81
    jmp rax
eqol_lazy_81:
    mov eax, 81
    jmp eqol_lazy_dispatch
eqol_fwd_81 ENDP
PUBLIC eqol_fwd_82
eqol_fwd_82 PROC
    mov rax, qword ptr [g_powrprofProcs + 656]
    test rax, rax
    jz eqol_lazy_82
    jmp rax
eqol_lazy_82:
    mov eax, 82
    jmp eqol_lazy_dispatch
eqol_fwd_82 ENDP
PUBLIC eqol_fwd_83
eqol_fwd_83 PROC
    mov rax, qword ptr [g_powrprofProcs + 664]
    test rax, rax
    jz eqol_lazy_83
    jmp rax
eqol_lazy_83:
    mov eax, 83
    jmp eqol_lazy_dispatch
eqol_fwd_83 ENDP
PUBLIC eqol_fwd_84
eqol_fwd_84 PROC
    mov rax, qword ptr [g_powrprofProcs + 672]
    test rax, rax
    jz eqol_lazy_84
    jmp rax
eqol_lazy_84:
    mov eax, 84
    jmp eqol_lazy_dispatch
eqol_fwd_84 ENDP
PUBLIC eqol_fwd_85
eqol_fwd_85 PROC
    mov rax, qword ptr [g_powrprofProcs + 680]
    test rax, rax
    jz eqol_lazy_85
    jmp rax
eqol_lazy_85:
    mov eax, 85
    jmp eqol_lazy_dispatch
eqol_fwd_85 ENDP
PUBLIC eqol_fwd_86
eqol_fwd_86 PROC
    mov rax, qword ptr [g_powrprofProcs + 688]
    test rax, rax
    jz eqol_lazy_86
    jmp rax
eqol_lazy_86:
    mov eax, 86
    jmp eqol_lazy_dispatch
eqol_fwd_86 ENDP
PUBLIC eqol_fwd_87
eqol_fwd_87 PROC
    mov rax, qword ptr [g_powrprofProcs + 696]
    test rax, rax
    jz eqol_lazy_87
    jmp rax
eqol_lazy_87:
    mov eax, 87
    jmp eqol_lazy_dispatch
eqol_fwd_87 ENDP
PUBLIC eqol_fwd_88
eqol_fwd_88 PROC
    mov rax, qword ptr [g_powrprofProcs + 704]
    test rax, rax
    jz eqol_lazy_88
    jmp rax
eqol_lazy_88:
    mov eax, 88
    jmp eqol_lazy_dispatch
eqol_fwd_88 ENDP
PUBLIC eqol_fwd_89
eqol_fwd_89 PROC
    mov rax, qword ptr [g_powrprofProcs + 712]
    test rax, rax
    jz eqol_lazy_89
    jmp rax
eqol_lazy_89:
    mov eax, 89
    jmp eqol_lazy_dispatch
eqol_fwd_89 ENDP
PUBLIC eqol_fwd_90
eqol_fwd_90 PROC
    mov rax, qword ptr [g_powrprofProcs + 720]
    test rax, rax
    jz eqol_lazy_90
    jmp rax
eqol_lazy_90:
    mov eax, 90
    jmp eqol_lazy_dispatch
eqol_fwd_90 ENDP
PUBLIC eqol_fwd_91
eqol_fwd_91 PROC
    mov rax, qword ptr [g_powrprofProcs + 728]
    test rax, rax
    jz eqol_lazy_91
    jmp rax
eqol_lazy_91:
    mov eax, 91
    jmp eqol_lazy_dispatch
eqol_fwd_91 ENDP
PUBLIC eqol_fwd_92
eqol_fwd_92 PROC
    mov rax, qword ptr [g_powrprofProcs + 736]
    test rax, rax
    jz eqol_lazy_92
    jmp rax
eqol_lazy_92:
    mov eax, 92
    jmp eqol_lazy_dispatch
eqol_fwd_92 ENDP
PUBLIC eqol_fwd_93
eqol_fwd_93 PROC
    mov rax, qword ptr [g_powrprofProcs + 744]
    test rax, rax
    jz eqol_lazy_93
    jmp rax
eqol_lazy_93:
    mov eax, 93
    jmp eqol_lazy_dispatch
eqol_fwd_93 ENDP
PUBLIC eqol_fwd_94
eqol_fwd_94 PROC
    mov rax, qword ptr [g_powrprofProcs + 752]
    test rax, rax
    jz eqol_lazy_94
    jmp rax
eqol_lazy_94:
    mov eax, 94
    jmp eqol_lazy_dispatch
eqol_fwd_94 ENDP
PUBLIC eqol_fwd_95
eqol_fwd_95 PROC
    mov rax, qword ptr [g_powrprofProcs + 760]
    test rax, rax
    jz eqol_lazy_95
    jmp rax
eqol_lazy_95:
    mov eax, 95
    jmp eqol_lazy_dispatch
eqol_fwd_95 ENDP
PUBLIC eqol_fwd_96
eqol_fwd_96 PROC
    mov rax, qword ptr [g_powrprofProcs + 768]
    test rax, rax
    jz eqol_lazy_96
    jmp rax
eqol_lazy_96:
    mov eax, 96
    jmp eqol_lazy_dispatch
eqol_fwd_96 ENDP
PUBLIC eqol_fwd_97
eqol_fwd_97 PROC
    mov rax, qword ptr [g_powrprofProcs + 776]
    test rax, rax
    jz eqol_lazy_97
    jmp rax
eqol_lazy_97:
    mov eax, 97
    jmp eqol_lazy_dispatch
eqol_fwd_97 ENDP
PUBLIC eqol_fwd_98
eqol_fwd_98 PROC
    mov rax, qword ptr [g_powrprofProcs + 784]
    test rax, rax
    jz eqol_lazy_98
    jmp rax
eqol_lazy_98:
    mov eax, 98
    jmp eqol_lazy_dispatch
eqol_fwd_98 ENDP
PUBLIC eqol_fwd_99
eqol_fwd_99 PROC
    mov rax, qword ptr [g_powrprofProcs + 792]
    test rax, rax
    jz eqol_lazy_99
    jmp rax
eqol_lazy_99:
    mov eax, 99
    jmp eqol_lazy_dispatch
eqol_fwd_99 ENDP
PUBLIC eqol_fwd_100
eqol_fwd_100 PROC
    mov rax, qword ptr [g_powrprofProcs + 800]
    test rax, rax
    jz eqol_lazy_100
    jmp rax
eqol_lazy_100:
    mov eax, 100
    jmp eqol_lazy_dispatch
eqol_fwd_100 ENDP
PUBLIC eqol_fwd_101
eqol_fwd_101 PROC
    mov rax, qword ptr [g_powrprofProcs + 808]
    test rax, rax
    jz eqol_lazy_101
    jmp rax
eqol_lazy_101:
    mov eax, 101
    jmp eqol_lazy_dispatch
eqol_fwd_101 ENDP
PUBLIC eqol_fwd_102
eqol_fwd_102 PROC
    mov rax, qword ptr [g_powrprofProcs + 816]
    test rax, rax
    jz eqol_lazy_102
    jmp rax
eqol_lazy_102:
    mov eax, 102
    jmp eqol_lazy_dispatch
eqol_fwd_102 ENDP
PUBLIC eqol_fwd_103
eqol_fwd_103 PROC
    mov rax, qword ptr [g_powrprofProcs + 824]
    test rax, rax
    jz eqol_lazy_103
    jmp rax
eqol_lazy_103:
    mov eax, 103
    jmp eqol_lazy_dispatch
eqol_fwd_103 ENDP
PUBLIC eqol_fwd_104
eqol_fwd_104 PROC
    mov rax, qword ptr [g_powrprofProcs + 832]
    test rax, rax
    jz eqol_lazy_104
    jmp rax
eqol_lazy_104:
    mov eax, 104
    jmp eqol_lazy_dispatch
eqol_fwd_104 ENDP
PUBLIC eqol_fwd_105
eqol_fwd_105 PROC
    mov rax, qword ptr [g_powrprofProcs + 840]
    test rax, rax
    jz eqol_lazy_105
    jmp rax
eqol_lazy_105:
    mov eax, 105
    jmp eqol_lazy_dispatch
eqol_fwd_105 ENDP
PUBLIC eqol_fwd_106
eqol_fwd_106 PROC
    mov rax, qword ptr [g_powrprofProcs + 848]
    test rax, rax
    jz eqol_lazy_106
    jmp rax
eqol_lazy_106:
    mov eax, 106
    jmp eqol_lazy_dispatch
eqol_fwd_106 ENDP
PUBLIC eqol_fwd_107
eqol_fwd_107 PROC
    mov rax, qword ptr [g_powrprofProcs + 856]
    test rax, rax
    jz eqol_lazy_107
    jmp rax
eqol_lazy_107:
    mov eax, 107
    jmp eqol_lazy_dispatch
eqol_fwd_107 ENDP
PUBLIC eqol_fwd_108
eqol_fwd_108 PROC
    mov rax, qword ptr [g_powrprofProcs + 864]
    test rax, rax
    jz eqol_lazy_108
    jmp rax
eqol_lazy_108:
    mov eax, 108
    jmp eqol_lazy_dispatch
eqol_fwd_108 ENDP
PUBLIC eqol_fwd_109
eqol_fwd_109 PROC
    mov rax, qword ptr [g_powrprofProcs + 872]
    test rax, rax
    jz eqol_lazy_109
    jmp rax
eqol_lazy_109:
    mov eax, 109
    jmp eqol_lazy_dispatch
eqol_fwd_109 ENDP
PUBLIC eqol_fwd_110
eqol_fwd_110 PROC
    mov rax, qword ptr [g_powrprofProcs + 880]
    test rax, rax
    jz eqol_lazy_110
    jmp rax
eqol_lazy_110:
    mov eax, 110
    jmp eqol_lazy_dispatch
eqol_fwd_110 ENDP
PUBLIC eqol_fwd_111
eqol_fwd_111 PROC
    mov rax, qword ptr [g_powrprofProcs + 888]
    test rax, rax
    jz eqol_lazy_111
    jmp rax
eqol_lazy_111:
    mov eax, 111
    jmp eqol_lazy_dispatch
eqol_fwd_111 ENDP
PUBLIC eqol_fwd_112
eqol_fwd_112 PROC
    mov rax, qword ptr [g_powrprofProcs + 896]
    test rax, rax
    jz eqol_lazy_112
    jmp rax
eqol_lazy_112:
    mov eax, 112
    jmp eqol_lazy_dispatch
eqol_fwd_112 ENDP
PUBLIC eqol_fwd_113
eqol_fwd_113 PROC
    mov rax, qword ptr [g_powrprofProcs + 904]
    test rax, rax
    jz eqol_lazy_113
    jmp rax
eqol_lazy_113:
    mov eax, 113
    jmp eqol_lazy_dispatch
eqol_fwd_113 ENDP
PUBLIC eqol_fwd_114
eqol_fwd_114 PROC
    mov rax, qword ptr [g_powrprofProcs + 912]
    test rax, rax
    jz eqol_lazy_114
    jmp rax
eqol_lazy_114:
    mov eax, 114
    jmp eqol_lazy_dispatch
eqol_fwd_114 ENDP
PUBLIC eqol_fwd_115
eqol_fwd_115 PROC
    mov rax, qword ptr [g_powrprofProcs + 920]
    test rax, rax
    jz eqol_lazy_115
    jmp rax
eqol_lazy_115:
    mov eax, 115
    jmp eqol_lazy_dispatch
eqol_fwd_115 ENDP
PUBLIC eqol_fwd_116
eqol_fwd_116 PROC
    mov rax, qword ptr [g_powrprofProcs + 928]
    test rax, rax
    jz eqol_lazy_116
    jmp rax
eqol_lazy_116:
    mov eax, 116
    jmp eqol_lazy_dispatch
eqol_fwd_116 ENDP
PUBLIC eqol_fwd_117
eqol_fwd_117 PROC
    mov rax, qword ptr [g_powrprofProcs + 936]
    test rax, rax
    jz eqol_lazy_117
    jmp rax
eqol_lazy_117:
    mov eax, 117
    jmp eqol_lazy_dispatch
eqol_fwd_117 ENDP
PUBLIC eqol_fwd_118
eqol_fwd_118 PROC
    mov rax, qword ptr [g_powrprofProcs + 944]
    test rax, rax
    jz eqol_lazy_118
    jmp rax
eqol_lazy_118:
    mov eax, 118
    jmp eqol_lazy_dispatch
eqol_fwd_118 ENDP
PUBLIC eqol_fwd_119
eqol_fwd_119 PROC
    mov rax, qword ptr [g_powrprofProcs + 952]
    test rax, rax
    jz eqol_lazy_119
    jmp rax
eqol_lazy_119:
    mov eax, 119
    jmp eqol_lazy_dispatch
eqol_fwd_119 ENDP
PUBLIC eqol_fwd_120
eqol_fwd_120 PROC
    mov rax, qword ptr [g_powrprofProcs + 960]
    test rax, rax
    jz eqol_lazy_120
    jmp rax
eqol_lazy_120:
    mov eax, 120
    jmp eqol_lazy_dispatch
eqol_fwd_120 ENDP
PUBLIC eqol_fwd_121
eqol_fwd_121 PROC
    mov rax, qword ptr [g_powrprofProcs + 968]
    test rax, rax
    jz eqol_lazy_121
    jmp rax
eqol_lazy_121:
    mov eax, 121
    jmp eqol_lazy_dispatch
eqol_fwd_121 ENDP
PUBLIC eqol_fwd_122
eqol_fwd_122 PROC
    mov rax, qword ptr [g_powrprofProcs + 976]
    test rax, rax
    jz eqol_lazy_122
    jmp rax
eqol_lazy_122:
    mov eax, 122
    jmp eqol_lazy_dispatch
eqol_fwd_122 ENDP
PUBLIC eqol_fwd_123
eqol_fwd_123 PROC
    mov rax, qword ptr [g_powrprofProcs + 984]
    test rax, rax
    jz eqol_lazy_123
    jmp rax
eqol_lazy_123:
    mov eax, 123
    jmp eqol_lazy_dispatch
eqol_fwd_123 ENDP
PUBLIC eqol_fwd_124
eqol_fwd_124 PROC
    mov rax, qword ptr [g_powrprofProcs + 992]
    test rax, rax
    jz eqol_lazy_124
    jmp rax
eqol_lazy_124:
    mov eax, 124
    jmp eqol_lazy_dispatch
eqol_fwd_124 ENDP
PUBLIC eqol_fwd_125
eqol_fwd_125 PROC
    mov rax, qword ptr [g_powrprofProcs + 1000]
    test rax, rax
    jz eqol_lazy_125
    jmp rax
eqol_lazy_125:
    mov eax, 125
    jmp eqol_lazy_dispatch
eqol_fwd_125 ENDP
PUBLIC eqol_fwd_126
eqol_fwd_126 PROC
    mov rax, qword ptr [g_powrprofProcs + 1008]
    test rax, rax
    jz eqol_lazy_126
    jmp rax
eqol_lazy_126:
    mov eax, 126
    jmp eqol_lazy_dispatch
eqol_fwd_126 ENDP
PUBLIC eqol_fwd_127
eqol_fwd_127 PROC
    mov rax, qword ptr [g_powrprofProcs + 1016]
    test rax, rax
    jz eqol_lazy_127
    jmp rax
eqol_lazy_127:
    mov eax, 127
    jmp eqol_lazy_dispatch
eqol_fwd_127 ENDP
PUBLIC eqol_fwd_128
eqol_fwd_128 PROC
    mov rax, qword ptr [g_powrprofProcs + 1024]
    test rax, rax
    jz eqol_lazy_128
    jmp rax
eqol_lazy_128:
    mov eax, 128
    jmp eqol_lazy_dispatch
eqol_fwd_128 ENDP
PUBLIC eqol_fwd_129
eqol_fwd_129 PROC
    mov rax, qword ptr [g_powrprofProcs + 1032]
    test rax, rax
    jz eqol_lazy_129
    jmp rax
eqol_lazy_129:
    mov eax, 129
    jmp eqol_lazy_dispatch
eqol_fwd_129 ENDP
PUBLIC eqol_fwd_130
eqol_fwd_130 PROC
    mov rax, qword ptr [g_powrprofProcs + 1040]
    test rax, rax
    jz eqol_lazy_130
    jmp rax
eqol_lazy_130:
    mov eax, 130
    jmp eqol_lazy_dispatch
eqol_fwd_130 ENDP
PUBLIC eqol_fwd_131
eqol_fwd_131 PROC
    mov rax, qword ptr [g_powrprofProcs + 1048]
    test rax, rax
    jz eqol_lazy_131
    jmp rax
eqol_lazy_131:
    mov eax, 131
    jmp eqol_lazy_dispatch
eqol_fwd_131 ENDP
PUBLIC eqol_fwd_132
eqol_fwd_132 PROC
    mov rax, qword ptr [g_powrprofProcs + 1056]
    test rax, rax
    jz eqol_lazy_132
    jmp rax
eqol_lazy_132:
    mov eax, 132
    jmp eqol_lazy_dispatch
eqol_fwd_132 ENDP
PUBLIC eqol_fwd_133
eqol_fwd_133 PROC
    mov rax, qword ptr [g_powrprofProcs + 1064]
    test rax, rax
    jz eqol_lazy_133
    jmp rax
eqol_lazy_133:
    mov eax, 133
    jmp eqol_lazy_dispatch
eqol_fwd_133 ENDP
PUBLIC eqol_fwd_134
eqol_fwd_134 PROC
    mov rax, qword ptr [g_powrprofProcs + 1072]
    test rax, rax
    jz eqol_lazy_134
    jmp rax
eqol_lazy_134:
    mov eax, 134
    jmp eqol_lazy_dispatch
eqol_fwd_134 ENDP
PUBLIC eqol_fwd_135
eqol_fwd_135 PROC
    mov rax, qword ptr [g_powrprofProcs + 1080]
    test rax, rax
    jz eqol_lazy_135
    jmp rax
eqol_lazy_135:
    mov eax, 135
    jmp eqol_lazy_dispatch
eqol_fwd_135 ENDP
PUBLIC eqol_fwd_136
eqol_fwd_136 PROC
    mov rax, qword ptr [g_powrprofProcs + 1088]
    test rax, rax
    jz eqol_lazy_136
    jmp rax
eqol_lazy_136:
    mov eax, 136
    jmp eqol_lazy_dispatch
eqol_fwd_136 ENDP
END
