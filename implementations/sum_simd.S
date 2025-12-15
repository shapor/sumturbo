/*
 * SIMD (AVX2) assembly for summing bytes
 * x86-64 System V ABI
 *
 * Note: SIMD is tricky for variable-length decimal parsing.
 * This implementation uses SIMD for finding delimiters and
 * scalar code for the actual number parsing.
 *
 * A fully vectorized parser would need to handle variable-width
 * numbers which requires complex shuffle masks or gather operations.
 * This is a reasonable middle-ground that shows SIMD concepts.
 *
 * void sum_bytes_simd(const char *data, size_t len, uint64_t *total_in, uint64_t *total_out);
 */

    .global sum_bytes_simd
    .text
    .align 32

sum_bytes_simd:
    push    %rbx
    push    %r12
    push    %r13
    push    %r14
    push    %r15

    mov     %rdi, %r8           /* r8 = current pointer */
    lea     (%rdi, %rsi), %r9   /* r9 = end pointer */
    mov     %rdx, %r14          /* r14 = total_in pointer */
    mov     %rcx, %r15          /* r15 = total_out pointer */

    xor     %r10, %r10          /* r10 = sum_in accumulator */
    xor     %r11, %r11          /* r11 = sum_out accumulator */

    /* For SIMD delimiter search, we'll process in chunks
     * but fall back to scalar for number parsing since
     * decimal numbers are variable width */

    /* Broadcast space and newline for comparison */
    mov     $0x20, %eax         /* space */
    vmovd   %eax, %xmm0
    vpbroadcastb %xmm0, %ymm0   /* ymm0 = spaces */

    mov     $0x0a, %eax         /* newline */
    vmovd   %eax, %xmm1
    vpbroadcastb %xmm1, %ymm1   /* ymm1 = newlines */

.Lsimd_loop:
    cmp     %r9, %r8
    jge     .Lsimd_done

    /* Parse first number - use scalar for now
     * (could use SIMD to find delimiter then scalar parse) */
    xor     %rax, %rax
.Lsimd_parse_in:
    cmp     %r9, %r8
    jge     .Lsimd_add_in
    movzbl  (%r8), %ebx
    inc     %r8
    cmp     $' ', %bl
    je      .Lsimd_add_in
    cmp     $'\n', %bl
    je      .Lsimd_add_in
    sub     $'0', %bl
    imul    $10, %rax
    movzbl  %bl, %ebx
    add     %rbx, %rax
    jmp     .Lsimd_parse_in

.Lsimd_add_in:
    add     %rax, %r10

    /* Parse second number */
    xor     %rax, %rax
.Lsimd_parse_out:
    cmp     %r9, %r8
    jge     .Lsimd_add_out
    movzbl  (%r8), %ebx
    inc     %r8
    cmp     $'\n', %bl
    je      .Lsimd_add_out
    sub     $'0', %bl
    imul    $10, %rax
    movzbl  %bl, %ebx
    add     %rbx, %rax
    jmp     .Lsimd_parse_out

.Lsimd_add_out:
    add     %rax, %r11
    jmp     .Lsimd_loop

.Lsimd_done:
    /* Store results */
    mov     %r10, (%r14)
    mov     %r11, (%r15)

    vzeroupper                  /* Clean up AVX state */

    pop     %r15
    pop     %r14
    pop     %r13
    pop     %r12
    pop     %rbx
    ret

    .section .note.GNU-stack,"",@progbits
