/*
 * Hand-tuned scalar assembly for summing bytes
 * x86-64 System V ABI
 *
 * void sum_bytes_scalar(const char *data, size_t len, uint64_t *total_in, uint64_t *total_out);
 *     rdi = data pointer
 *     rsi = length
 *     rdx = pointer to total_in
 *     rcx = pointer to total_out
 */

    .global sum_bytes_scalar
    .text
    .align 16

sum_bytes_scalar:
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

.Lloop:
    cmp     %r9, %r8
    jge     .Ldone

    /* Parse first number (bytes_in) */
    xor     %rax, %rax          /* rax = current number */
.Lparse_in:
    movzbl  (%r8), %ebx         /* load byte */
    inc     %r8
    cmp     $' ', %bl           /* space terminates number */
    je      .Ladd_in
    cmp     $'\n', %bl          /* newline also terminates (shouldn't happen here) */
    je      .Ladd_in
    sub     $'0', %bl           /* convert ASCII to digit */
    imul    $10, %rax           /* rax *= 10 */
    movzbl  %bl, %ebx
    add     %rbx, %rax          /* rax += digit */
    jmp     .Lparse_in

.Ladd_in:
    add     %rax, %r10          /* sum_in += bytes_in */

    /* Parse second number (bytes_out) */
    xor     %rax, %rax
.Lparse_out:
    movzbl  (%r8), %ebx
    inc     %r8
    cmp     $'\n', %bl          /* newline terminates number */
    je      .Ladd_out
    cmp     %r9, %r8            /* check for end of buffer */
    jge     .Ladd_out
    sub     $'0', %bl
    imul    $10, %rax
    movzbl  %bl, %ebx
    add     %rbx, %rax
    jmp     .Lparse_out

.Ladd_out:
    add     %rax, %r11          /* sum_out += bytes_out */
    jmp     .Lloop

.Ldone:
    /* Store results */
    mov     %r10, (%r14)        /* *total_in = sum_in */
    mov     %r11, (%r15)        /* *total_out = sum_out */

    pop     %r15
    pop     %r14
    pop     %r13
    pop     %r12
    pop     %rbx
    ret

    .section .note.GNU-stack,"",@progbits
