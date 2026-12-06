TLSALLOC equ 70h
TLSSET   equ 78h
TLSSLOT  equ 80h
TLSIDX   equ 88h
TLSSTART equ 90h
TLSSIZE  equ 98h
VALLOC   equ 0A0h
READY    equ 0B0h
GO       equ 0B8h
STATUS   equ 0C0h
FULLNAME equ 0C8h
DEBUG    equ 528h
PROCA    equ 568h
FLSALLOC equ 570h
FLSSET   equ 578h
FLSFREE  equ 580h
FLSGET   equ 588h
CBFIRST  equ 590h
CBSTUB   equ 598h
FILEHAND equ 5A0h
CLOSEH   equ 5A8h
RTLHASH  equ 5B0h
ENSURE   equ 5B8h
RELEASE  equ 5C0h
GETHEAP  equ 5C8h
RTLALLOC equ 5D0h
RTLFREE  equ 5D8h
PROCDONE equ 5E0h
NATIVETLS equ 5E8h
NATIVERELEASE equ 5F0h
LOADERLOCK equ 5F8h
LOADERUNLOCK equ 600h
LOADERCOOKIE equ 608h

.code

PUBLIC g_mapAttach
PUBLIC g_mapAttachEnd
PUBLIC g_mapUnmap
PUBLIC g_mapUnmapEnd
PUBLIC g_mapThread
PUBLIC g_mapThreadEnd
PUBLIC g_mapThreadImm
PUBLIC g_mapCallback
PUBLIC g_mapCallbackEnd
PUBLIC g_mapCallbackImm

g_mapAttach PROC
    push rbx
    push rsi
    push rdi
    sub rsp, 30h
    mov qword ptr [rcx+0C0h], rcx
    mov qword ptr [rcx+CBFIRST], rcx
    mov rbx, rcx
    mov [rbx+DEBUG+38h], rcx
    mov qword ptr [rbx+0C0h], 0BBh

    mov rax, gs:[17C8h]
    mov [rbx+DEBUG+20h], rax
    mov qword ptr [rbx+STATUS], 21h
    xor ecx, ecx
    call qword ptr [rbx+FLSALLOC]
    mov [rbx+DEBUG], rax
    mov [rbx+68h], eax
    mov ecx, eax
    lea rdx, [rbx+DEBUG+8]
    call qword ptr [rbx+FLSSET]
    mov [rbx+DEBUG+10h], rax
    call qword ptr [rbx+4C8h]
    mov [rbx+DEBUG+18h], rax
    mov ecx, [rbx+DEBUG]
    call qword ptr [rbx+FLSGET]
    mov [rbx+DEBUG+28h], rax
    mov ecx, [rbx+DEBUG]
    call qword ptr [rbx+FLSFREE]

    cmp qword ptr [rbx+NATIVETLS], 0
    je legacy_tls
    xor ecx, ecx
    xor edx, edx
    lea r8, [rbx+LOADERCOOKIE]
    call qword ptr [rbx+LOADERLOCK]
    test eax, eax
    js fail
    mov rcx, [rbx+58h]
    call qword ptr [rbx+NATIVETLS]
    mov [rbx+STATUS], eax
    test eax, eax
    js fail
    mov rcx, [rbx+TLSIDX]
    test rcx, rcx
    je fail
    mov eax, [rcx]
    mov [rbx+TLSSLOT], eax
    mov rdx, gs:[58h]
    test rdx, rdx
    je fail
    cmp eax, [rdx-10h]
    jae fail
    cmp qword ptr [rdx+rax*8], 0
    je fail
    jmp tls_ready
legacy_tls:
    mov qword ptr [rbx+DEBUG+30h], 0A1h
    mov qword ptr [rbx+STATUS], 11h
    mov r10, [rbx+58h]
    movzx eax, word ptr [r10+6Eh]
    test eax, eax
    je tls_fallback
    mov [rbx+TLSSLOT], eax
    mov rcx, [rbx+TLSIDX]
    mov [rcx], eax
    mov rdx, gs:[58h]
    test rdx, rdx
    je tls_seed
    cmp qword ptr [rdx+rax*8], 0
    jne tls_ready
    jmp tls_seed
tls_fallback:
    call qword ptr [rbx+TLSALLOC]
    mov [rbx+DEBUG+10h], rax
    cmp eax, 0FFFFFFFFh
    je fail
    mov [rbx+TLSSLOT], eax
    mov r10, [rbx+58h]
    mov word ptr [r10+6Eh], ax
    mov rcx, [rbx+TLSIDX]
    mov [rcx], eax
tls_seed:
    mov qword ptr [rbx+STATUS], 12h
    call qword ptr [rbx+GETHEAP]
    mov rcx, rax
    xor edx, edx
    mov r8, [rbx+TLSSIZE]
    add r8, 8
    xor r9d, r9d
    call qword ptr [rbx+RTLALLOC]
    mov [rbx+0A8h], rax
    test rax, rax
    je fail
    mov [rax], rax
    lea rdi, [rax+8]
    mov rdx, rdi
    mov rsi, [rbx+TLSSTART]
    mov rcx, [rbx+TLSSIZE]
    rep movsb
    mov rax, [rbx+0A8h]
    add rax, 8
    mov qword ptr [rbx+STATUS], 13h
    call qword ptr [rbx+ENSURE]
    mov [rbx+DEBUG+8], rax
    mov qword ptr [rbx+STATUS], 0BBh
tls_ready:
    mov qword ptr [rbx+DEBUG+30h], 0A2h

    mov qword ptr [rbx+READY], 1
waitready:
    cmp qword ptr [rbx+GO], 0
    je waitready

    mov rcx, [rbx+28h]
    mov edx, [rbx+30h]
    mov r8, [rbx+0]
    call qword ptr [rbx+38h]
    mov qword ptr [rbx+DEBUG+38h], rax
    mov qword ptr [rbx+DEBUG+8], 3333h

    mov rcx, [rbx+0]
    lea rdx, [rbx+FULLNAME]
    mov r8, [rbx+18h]
    xor r9d, r9d
    mov qword ptr [rsp+20h], 0
    call qword ptr [rbx+10h]
    mov [rbx+STATUS], eax
    cmp dword ptr [rbx+STATUS], 0
    js fail

    cmp qword ptr [rbx+NATIVETLS], 0
    jne slot_published
    mov r11, [rbx+58h]
    mov ax, [rbx+TLSSLOT]
    mov word ptr [r11+6Eh], ax
slot_published:

    mov rcx, [rbx+0]
    mov edx, 1
    xor r8d, r8d
    call qword ptr [rbx+CBSTUB]
    mov qword ptr [rbx+DEBUG+8], 1234h

    mov qword ptr [rbx+PROCDONE], 1
    mov rax, [rbx+PROCA]
    test rax, rax
    je no_proc
    mov dword ptr [rax], 1
no_proc:
    mov qword ptr [rbx+DEBUG+30h], 1111h
    mov rcx, [rbx+0]
    mov edx, 1
    xor r8d, r8d
    call qword ptr [rbx+8]
    mov [rbx+DEBUG+30h], rax
    xor eax, 1
    jmp done
fail:
    mov eax, 2
done:
    cmp qword ptr [rbx+LOADERCOOKIE], 0
    je attach_unlocked
    mov [rsp+20h], eax
    xor ecx, ecx
    mov rdx, [rbx+LOADERCOOKIE]
    call qword ptr [rbx+LOADERUNLOCK]
    mov qword ptr [rbx+LOADERCOOKIE], 0
    mov eax, [rsp+20h]
attach_unlocked:
    add rsp, 30h
    pop rdi
    pop rsi
    pop rbx
    ret

g_mapAttach ENDP
g_mapAttachEnd LABEL BYTE

PUBLIC g_mapHelper
PUBLIC g_mapHelperEnd
PUBLIC g_mapHelperEnsure
PUBLIC g_mapHelperRelease
g_mapHelper PROC

g_mapHelperEnsure LABEL BYTE
    push r12
    push r13
    push r14
    push r15
    sub rsp, 28h
    mov r13, rax
    mov r12, gs:[58h]
    xor r14d, r14d
    test r12, r12
    je et_alloc
    mov r14d, [r12-10h]
    mov ecx, [rbx+TLSSLOT]
    cmp ecx, r14d
    jb et_store
et_alloc:
    mov ecx, [rbx+TLSSLOT]
    lea r15d, [rcx+1]
    cmp r15d, r14d
    jae et_cap1
    mov r15d, r14d
et_cap1:
    cmp r15d, 40h
    jae et_cap2
    mov r15d, 40h
et_cap2:
    lea r8, [r15*8+10h]
    mov [rsp+20h], r8
    call qword ptr [rbx+GETHEAP]
    mov rcx, rax
    xor edx, edx
    mov r8, [rsp+20h]
    xor r9d, r9d
    call qword ptr [rbx+RTLALLOC]
    test rax, rax
    jne et_have
    mov qword ptr [rbx+DEBUG+30h], 0DEADh
    xor ecx, ecx
    mov edx, [rsp+20h]
    mov r8d, 3000h
    mov r9d, 4
    call qword ptr [rbx+VALLOC]
    test rax, rax
    je et_done
et_have:
    mov r15, rax
    mov eax, [rbx+TLSSLOT]
    inc eax
    cmp eax, r14d
    jae et_cap3
    mov eax, r14d
et_cap3:
    cmp eax, 40h
    jae et_count
    mov eax, 40h
et_count:
    mov [r15], eax
    mov [r15+8], rax
    lea r12, [r15+10h]
    xor eax, eax
    mov rdi, r12
    mov ecx, [r15]
    rep stosq
    test r14d, r14d
    je et_set
    mov rsi, gs:[58h]
    mov rdi, r12
    mov ecx, r14d
    rep movsq
et_set:
    mov gs:[58h], r12
    mov ecx, [rbx+TLSSLOT]
et_store:
    mov [r12+rcx*8], r13
    mov rax, r13
et_done:
    add rsp, 28h
    pop r15
    pop r14
    pop r13
    pop r12
    ret

g_mapHelperRelease LABEL BYTE
    mov ecx, [rbx+TLSSLOT]
    mov rdx, gs:[58h]
    test rdx, rdx
    je rt_none
    cmp ecx, [rdx-10h]
    jae rt_none
    mov rax, [rdx+rcx*8]
    test rax, rax
    je rt_none
    mov qword ptr [rdx+rcx*8], 0
    mov rax, [rax-8]
    ret
rt_none:
    xor eax, eax
    ret
g_mapHelper ENDP
g_mapHelperEnd LABEL BYTE

g_mapUnmap PROC
    push rbx
    sub rsp, 20h
    mov rbx, rcx
    cmp qword ptr [rbx+NATIVETLS], 0
    je unmap_detach
    xor ecx, ecx
    xor edx, edx
    lea r8, [rbx+LOADERCOOKIE]
    call qword ptr [rbx+LOADERLOCK]
    test eax, eax
    js unmap_exit
unmap_detach:
    mov qword ptr [rbx+PROCDONE], 0

    mov rcx, [rbx+0]
    xor edx, edx
    xor r8d, r8d
    call qword ptr [rbx+8]

    cmp qword ptr [rbx+NATIVETLS], 0
    je unmap_unlink
    mov rcx, [rbx+0]
    xor edx, edx
    xor r8d, r8d
    call qword ptr [rbx+CBSTUB]
    mov rcx, [rbx+58h]
    xor edx, edx
    call qword ptr [rbx+NATIVERELEASE]
    test eax, eax
    js unmap_unlock
unmap_unlink:

    mov r11, [rbx+58h]
    lea rdi, [r11]
    call unlink_pair
    lea rdi, [r11+10h]
    call unlink_pair
    lea rdi, [r11+20h]
    call unlink_pair
    mov rax, [r11+70h]
    mov rdx, [r11+78h]
    mov [rax+8], rdx
    mov [rdx], rax

    mov rcx, [rbx+28h]
    call qword ptr [rbx+40h]

    mov rcx, [rbx+0]
    lea rdx, [rbx+8]
    lea r8, [rbx+18h]
    xor r9d, r9d
    call qword ptr [rbx+20h]

    mov rcx, [rbx+0]
    xor edx, edx
    mov r8d, 8000h
    call qword ptr [rbx+48h]

unmap_unlock:
    cmp qword ptr [rbx+LOADERCOOKIE], 0
    je unmap_exit
    xor ecx, ecx
    mov rdx, [rbx+LOADERCOOKIE]
    call qword ptr [rbx+LOADERUNLOCK]
    mov qword ptr [rbx+LOADERCOOKIE], 0

unmap_exit:
    xor ecx, ecx
    call qword ptr [rbx+50h]
unlink_pair:
    mov rax, [rdi]
    mov rdx, [rdi+8]
    mov [rdx], rax
    mov [rax+8], rdx
    ret
g_mapUnmap ENDP
g_mapUnmapEnd LABEL BYTE

TLSGET  equ 4D0h
ORIG    equ 4E8h

g_mapThread PROC
    push rbx
    db 48h, 0BBh
g_mapThreadImm LABEL QWORD
    dq 0DEADBEEFDEADBEEFh
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    sub rsp, 30h
    mov r12, rcx
    mov r14d, edx
    mov r15, r8
    cmp qword ptr [rbx+NATIVETLS], 0
    je legacy_thread
    cmp edx, 2
    je native_thread_check
    cmp edx, 3
    jne native_thread_call
native_thread_check:
    cmp qword ptr [rbx+PROCDONE], 0
    je thread_done
native_thread_call:
    call qword ptr [rbx+8]
    jmp thread_done
legacy_thread:
    cmp edx, 2
    je thread_attach
    cmp edx, 3
    je thread_detach
    mov rcx, r12
    mov edx, r14d
    mov r8, r15
    call qword ptr [rbx+8]
    jmp thread_done
thread_attach:
    cmp qword ptr [rbx+READY], 0
    je thread_done
thread_seed:
    call qword ptr [rbx+GETHEAP]
    mov rcx, rax
    xor edx, edx
    mov r8, [rbx+TLSSIZE]
    add r8, 8
    xor r9d, r9d
    call qword ptr [rbx+RTLALLOC]
    test rax, rax
    je thread_fail
    mov [rax], rax
    lea r13, [rax+8]
    mov rdi, r13
    mov rsi, [rbx+TLSSTART]
    mov rcx, [rbx+TLSSIZE]
    rep movsb
    mov rax, r13
    call qword ptr [rbx+ENSURE]
    test rax, rax
    je thread_fail
    cmp qword ptr [rbx+PROCDONE], 0
    je thread_done
    lea r10, [rbx+ORIG]
attach_callback:
    test r10, r10
    je attach_entry
    mov rax, [r10]
    test rax, rax
    je attach_entry
    mov [rsp+20h], r10
    mov rcx, r12
    mov edx, 2
    xor r8d, r8d
    call rax
    mov r10, [rsp+20h]
    add r10, 8
    jmp attach_callback
attach_entry:
    mov rcx, r12
    mov edx, 2
    mov r8, r15
    call qword ptr [rbx+8]
    jmp thread_done
thread_detach:
    cmp qword ptr [rbx+PROCDONE], 0
    je thread_done
    mov rcx, r12
    mov edx, 3
    mov r8, r15
    call qword ptr [rbx+8]
    lea r10, [rbx+ORIG]
detach_callback:
    test r10, r10
    je detach_free
    mov rax, [r10]
    test rax, rax
    je detach_free
    mov [rsp+20h], r10
    mov rcx, r12
    mov edx, 3
    xor r8d, r8d
    call rax
    mov r10, [rsp+20h]
    add r10, 8
    jmp detach_callback
detach_free:
    call qword ptr [rbx+RELEASE]
    test rax, rax
    je thread_done
    mov r8, rax
    call qword ptr [rbx+GETHEAP]
    mov rcx, rax
    xor edx, edx
    call qword ptr [rbx+RTLFREE]
    jmp thread_done
thread_fail:
    xor eax, eax
thread_done:
    add rsp, 30h
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbx
    ret
g_mapThread ENDP
g_mapThreadEnd LABEL BYTE

g_mapCallback PROC
    push rbx
    db 48h, 0BBh
g_mapCallbackImm LABEL QWORD
    dq 0DEADBEEFDEADBEEFh
    mov qword ptr [rbx+CBFIRST], 0CAFEh
    mov qword ptr [rbx+DEBUG], 0CCh
    mov qword ptr [rbx+DEBUG+18h], rcx
    mov qword ptr [rbx+DEBUG+20h], rdx
    push rsi
    push rdi
    push r12
    push r13
    push r14
    sub rsp, 28h
    mov r12, rcx
    mov r13d, edx
    cmp qword ptr [rbx+NATIVETLS], 0
    je legacy_callback
    cmp edx, 2
    je native_callback_check
    cmp edx, 3
    jne callbacks
native_callback_check:
    cmp qword ptr [rbx+PROCDONE], 0
    je cb_ret
    jmp callbacks
legacy_callback:
    cmp edx, 3
    jne cb_attach_check
    cmp qword ptr [rbx+PROCDONE], 0
    je cb_ret
cb_attach_check:
    cmp edx, 2
    jne callbacks
    cmp qword ptr [rbx+READY], 0
    je cb_ret
cb_seed_start:
    call qword ptr [rbx+GETHEAP]
    mov rcx, rax
    xor edx, edx
    mov r8, [rbx+TLSSIZE]
    add r8, 8
    xor r9d, r9d
    call qword ptr [rbx+RTLALLOC]
    test rax, rax
    je callbacks
    mov [rax], rax
    lea r14, [rax+8]
    mov [rbx+DEBUG], r14
    mov rdi, r14
    mov rsi, [rbx+TLSSTART]
    mov rcx, [rbx+TLSSIZE]
    rep movsb
    mov rax, r14
    call qword ptr [rbx+ENSURE]
    mov [rbx+DEBUG+8], rax
    test rax, rax
    je cb_ret
    cmp qword ptr [rbx+PROCDONE], 0
    je cb_ret
callbacks:
    lea rdi, [rbx+ORIG]
cb_loop:
    mov rax, [rdi]
    test rax, rax
    je cb_done
    mov rcx, r12
    mov edx, r13d
    xor r8d, r8d
    call rax
    add rdi, 8
    jmp cb_loop
cb_done:
cb_ret:
    add rsp, 28h
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbx
    ret
g_mapCallback ENDP
g_mapCallbackEnd LABEL BYTE

end
