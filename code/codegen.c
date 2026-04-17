// Path: compiler_project/code/codegen.c

//
// --- Fixed Assembly Generation Code ---
//

void generate_data_section(FILE *out_file)
{    
    fprintf(out_file, "section .data\n");
    fprintf(out_file, "newline_char: db 10\n");
    fprintf(out_file, "int_buffer: times 20 db 0\n"); 
    for (long i = 0; i < sm_string_table.count; i++)
    {
        String s = sm_string_table.items[i];
        fprintf(out_file, "str_%ld:\n", i);
        fprintf(out_file, "    dq %ld\n", s.count);     // length prefix
        fprintf(out_file, "    db ");
        for (long j = 0; j < s.count; j++)
        {
            unsigned char c = (unsigned char)s.data[j];
            if (j > 0) fprintf(out_file, ", ");
            fprintf(out_file, "%d", c);                 // emit as decimal byte
        }
        fprintf(out_file, "\n");
    }
    fprintf(out_file, "\n");
    fprintf(out_file, "section .text\n");               // back to code section
    fprintf(out_file, "\n");
}

void generate_preamble(FILE *out_file)
{
    fprintf(out_file, "global _start\n");
    fprintf(out_file, "\n");
    fprintf(out_file, "_start:\n");
    fprintf(out_file, "    call main\n");
    fprintf(out_file, "    mov rdi, rax\n");
    fprintf(out_file, "    mov rax, 60\n");
    fprintf(out_file, "    syscall\n");
    fprintf(out_file, "\n");
}

void generate_stack_frame_prologue(FILE *out_file)
{
    fprintf(out_file, "    push rbp\n");
    fprintf(out_file, "    mov rbp, rsp\n");
}

void generate_stack_frame_epilogue(FILE *out_file)
{
    fprintf(out_file, "    mov rsp, rbp\n");
    fprintf(out_file, "    pop rbp\n");
}

void generate_builtins(FILE *out_file)
{
    fprintf(out_file, "\n");
    fprintf(out_file, "; --- Built-in functions ---\n");
    
    // print_nl
    fprintf(out_file, "print_nl:\n");
    fprintf(out_file, "    mov rax, 1\n");
    fprintf(out_file, "    mov rdi, 1\n");
    fprintf(out_file, "    mov rsi, newline_char\n");
    fprintf(out_file, "    mov rdx, 1\n");
    fprintf(out_file, "    syscall\n");
    fprintf(out_file, "    ret\n\n");
    
    // print
    fprintf(out_file, "print:\n");
    fprintf(out_file, "    mov rdx, [rdi]\n");
    fprintf(out_file, "    lea rsi, [rdi + 8]\n");
    fprintf(out_file, "    mov rax, 1\n");
    fprintf(out_file, "    mov rdi, 1\n");
    fprintf(out_file, "    syscall\n");
    fprintf(out_file, "    ret\n\n");
    
    // print_int
    fprintf(out_file, "print_int:\n");
    fprintf(out_file, "    test rdi, rdi\n");
    fprintf(out_file, "    jnz .pi_not_zero\n");
    fprintf(out_file, "    mov byte [int_buffer], '0'\n");
    fprintf(out_file, "    mov rax, 1\n");
    fprintf(out_file, "    mov rdi, 1\n");
    fprintf(out_file, "    mov rsi, int_buffer\n");
    fprintf(out_file, "    mov rdx, 1\n");
    fprintf(out_file, "    syscall\n");
    fprintf(out_file, "    ret\n");
    fprintf(out_file, ".pi_not_zero:\n");
    fprintf(out_file, "    mov rax, rdi\n");
    fprintf(out_file, "    mov r8, 0\n");
    fprintf(out_file, "    test rax, rax\n");
    fprintf(out_file, "    jns .pi_positive\n");
    fprintf(out_file, "    neg rax\n");
    fprintf(out_file, "    mov r8, 1\n");
    fprintf(out_file, ".pi_positive:\n");
    fprintf(out_file, "    mov rcx, int_buffer\n");
    fprintf(out_file, "    add rcx, 20\n");
    fprintf(out_file, "    mov r9, 10\n");
    fprintf(out_file, ".pi_digit_loop:\n");
    fprintf(out_file, "    xor rdx, rdx\n");
    fprintf(out_file, "    div r9\n");
    fprintf(out_file, "    add dl, '0'\n");
    fprintf(out_file, "    dec rcx\n");
    fprintf(out_file, "    mov [rcx], dl\n");
    fprintf(out_file, "    test rax, rax\n");
    fprintf(out_file, "    jnz .pi_digit_loop\n");
    fprintf(out_file, "    test r8, r8\n");
    fprintf(out_file, "    jz .pi_no_minus\n");
    fprintf(out_file, "    dec rcx\n");
    fprintf(out_file, "    mov byte [rcx], '-'\n");
    fprintf(out_file, ".pi_no_minus:\n");
    fprintf(out_file, "    mov rsi, rcx\n");
    fprintf(out_file, "    mov rdx, int_buffer\n");
    fprintf(out_file, "    add rdx, 20\n");
    fprintf(out_file, "    sub rdx, rcx\n");
    fprintf(out_file, "    mov rax, 1\n");
    fprintf(out_file, "    mov rdi, 1\n");
    fprintf(out_file, "    syscall\n");
    fprintf(out_file, "    ret\n");

    // alloc
    fprintf(out_file, "alloc:\n");
    fprintf(out_file, "    shl rdi, 3\n");
    fprintf(out_file, "    mov rsi, rdi\n");
    fprintf(out_file, "    mov rax, 9\n");
    fprintf(out_file, "    mov rdi, 0\n");
    fprintf(out_file, "    mov rdx, 3\n");
    fprintf(out_file, "    mov r10, 34\n");
    fprintf(out_file, "    mov r8, -1\n");
    fprintf(out_file, "    mov r9, 0\n");
    fprintf(out_file, "    syscall\n");
    fprintf(out_file, "    ret\n\n");
}

//
// --- Main ASM Generation Function ---
//

bool generate_asm(Stack_Machine_Instructions instructions, FILE *out_file)
{
    generate_data_section(out_file);
    generate_preamble(out_file);

    String current_fn_name = {0};

    for (long i = 0; i < instructions.count; i++)
    {
        SM_Instruction instruction = instructions.items[i];
        switch (instruction.kind)
        {
            case SM_FN:
            {
                current_fn_name = instruction.fn_data.name; // remember for SM_RETURN
                fprintf(out_file, "%.*s:\n", PRINT_STRING(instruction.fn_data.name));
                generate_stack_frame_prologue(out_file);
                fprintf(out_file, "    sub rsp, %ld\n", 8 * instruction.fn_data.local_count);
                for (int param_index = 0; param_index < instruction.fn_data.param_count; param_index++)
                {
                    const char *reg;
                    switch (param_index)
                    {
                        case 0: reg = "rdi"; break;
                        case 1: reg = "rsi"; break;
                        case 2: reg = "rdx"; break;
                        case 3: reg = "rcx"; break;
                        case 4: reg = "r8"; break;
                        case 5: reg = "r9"; break;
                        default:
                            printf("ERROR: More than 6 parameters not supported in this simple code generator.\n");
                            return false;
                    }
                    fprintf(out_file, "    mov [rbp - %d], %s\n", 8 * (param_index + 1), reg);
                }
            } break;
            case SM_PUSH:
            {
                fprintf(out_file, "    push %ld\n", instruction.int_value);
            } break;
            case SM_ADD:
            {
                fprintf(out_file, "    ; ADD\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    add rax, rcx\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_SUB:
            {
                fprintf(out_file, "    ; SUB\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    sub rax, rcx\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_MUL:
            {
                fprintf(out_file, "    ; MUL\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    imul rax, rcx\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_DIV:
            {
                fprintf(out_file, "    ; DIV\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    cqo\n");
                fprintf(out_file, "    idiv rcx\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_MOD:
            {
                fprintf(out_file, "    ; MOD\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    cqo\n");
                fprintf(out_file, "    idiv rcx\n");
                fprintf(out_file, "    push rdx\n");
            } break;

            // SM_RETURN now jumps to the function's epilogue label.
            // Before this change, "return" inside an "if" would just pop rax
            // but keep executing the rest of the function body — wrong!
            // Now it pops the return value and jumps to .fn_end_NAME.
            case SM_RETURN:
            {
                fprintf(out_file, "    ; RETURN\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    jmp .fn_end_%.*s\n", PRINT_STRING(current_fn_name));
            } break;

            // SM_FN_END now emits a .fn_end_NAME label before the
            // epilogue so that SM_RETURN can jump here.
            case SM_FN_END:
            {
                fprintf(out_file, ".fn_end_%.*s:\n", PRINT_STRING(current_fn_name));
                generate_stack_frame_epilogue(out_file);
                fprintf(out_file, "    ret\n");
            } break;

            case SM_LOAD_LOCAL:
            {
                fprintf(out_file, "    ; LOAD_LOCAL %d\n", instruction.slot);
                fprintf(out_file, "    mov rax, [rbp - %d]\n", 8 * (instruction.slot + 1));
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_STORE_LOCAL:
            {
                fprintf(out_file, "    ; STORE_LOCAL %d\n", instruction.slot);
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    mov [rbp - %d], rax\n", 8 * (instruction.slot + 1));
            } break;
            case SM_CALL:
            {
                fprintf(out_file, "    ; CALL %.*s (%d args)\n", 
                    PRINT_STRING(instruction.call_data.name),
                    instruction.call_data.arg_count);

                for (int j = instruction.call_data.arg_count - 1; j >= 0; j--)
                {
                    const char *reg;
                    switch (j)
                    {
                        case 0: reg = "rdi"; break;
                        case 1: reg = "rsi"; break;
                        case 2: reg = "rdx"; break;
                        case 3: reg = "rcx"; break;
                        case 4: reg = "r8"; break;
                        case 5: reg = "r9"; break;
                        default:
                            printf("ERROR: More than 6 arguments not supported.\n");
                            return false;
                    }
                    fprintf(out_file, "    pop %s\n", reg);
                }

                fprintf(out_file, "    call %.*s\n", PRINT_STRING(instruction.call_data.name));
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_POP:
            {
                fprintf(out_file, "    pop rax\n");
            } break;
            case SM_CMP_EQ:
            {
                fprintf(out_file, "    ; CMP_EQ\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    cmp rax, rcx\n");
                fprintf(out_file, "    sete al\n");
                fprintf(out_file, "    movzx rax, al\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_CMP_NE:
            {
                fprintf(out_file, "    ; CMP_NE\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    cmp rax, rcx\n");
                fprintf(out_file, "    setne al\n");
                fprintf(out_file, "    movzx rax, al\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_CMP_LT:
            {
                fprintf(out_file, "    ; CMP_LT\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    cmp rax, rcx\n");
                fprintf(out_file, "    setl al\n");       // setl = set if less (signed)
                fprintf(out_file, "    movzx rax, al\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_CMP_LE:
            {
                fprintf(out_file, "    ; CMP_LE\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    cmp rax, rcx\n");
                fprintf(out_file, "    setle al\n");      // setle = set if less or equal (signed)
                fprintf(out_file, "    movzx rax, al\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_CMP_GT:
            {
                fprintf(out_file, "    ; CMP_GT\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    cmp rax, rcx\n");
                fprintf(out_file, "    setg al\n");       // setg = set if greater (signed)
                fprintf(out_file, "    movzx rax, al\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_CMP_GE:
            {
                fprintf(out_file, "    ; CMP_GE\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    cmp rax, rcx\n");
                fprintf(out_file, "    setge al\n");      // setge = set if greater or equal (signed)
                fprintf(out_file, "    movzx rax, al\n");
                fprintf(out_file, "    push rax\n");
            } break;
            //
            // We normalize both operands to 0/1 first, then combine.
            // This handles edge cases like (2 && 4) where bitwise AND would give 0.
            //
            case SM_LOGICAL_AND:
            {
                fprintf(out_file, "    ; LOGICAL_AND\n");
                fprintf(out_file, "    pop rcx\n");       // right operand
                fprintf(out_file, "    pop rax\n");       // left operand
                fprintf(out_file, "    test rax, rax\n"); // is left non-zero?
                fprintf(out_file, "    setne al\n");      // al = (left != 0) ? 1 : 0
                fprintf(out_file, "    test rcx, rcx\n"); // is right non-zero?
                fprintf(out_file, "    setne cl\n");      // cl = (right != 0) ? 1 : 0
                fprintf(out_file, "    and al, cl\n");    // al = al AND cl
                fprintf(out_file, "    movzx rax, al\n"); // zero-extend to 64-bit
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_LOGICAL_OR:
            {
                fprintf(out_file, "    ; LOGICAL_OR\n");
                fprintf(out_file, "    pop rcx\n");
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    or rax, rcx\n");   // if either is non-zero, result is non-zero
                fprintf(out_file, "    test rax, rax\n"); // normalize to 0 or 1
                fprintf(out_file, "    setne al\n");
                fprintf(out_file, "    movzx rax, al\n");
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_LABEL:
            {
                // Labels are just markers — no executable instruction
                fprintf(out_file, ".L%d:\n", instruction.label_id);
            } break;
            case SM_JUMP:
            {
                fprintf(out_file, "    jmp .L%d\n", instruction.label_id);
            } break;
            case SM_JUMP_IF_ZERO:
            {
                // Pop the condition value; jump if it's zero (false)
                fprintf(out_file, "    ; JUMP_IF_ZERO .L%d\n", instruction.label_id);
                fprintf(out_file, "    pop rax\n");
                fprintf(out_file, "    test rax, rax\n");  // sets ZF if rax == 0
                fprintf(out_file, "    je .L%d\n", instruction.label_id);
            } break;
            case SM_PUSH_STRING:
            {
                fprintf(out_file, "    ; PUSH_STRING #%d\n", instruction.string_index);
                fprintf(out_file, "    mov rax, str_%d\n", instruction.string_index);
                fprintf(out_file, "    push rax\n");
            } break;
            case SM_LOAD_INDEX:
            {
                fprintf(out_file, "    ; LOAD_INDEX\n");
                fprintf(out_file, "    pop rcx\n");              // rcx = index
                fprintf(out_file, "    pop rax\n");              // rax = base pointer
                fprintf(out_file, "    mov rax, [rax + rcx*8]\n"); // rax = *(base + 8*index)
                fprintf(out_file, "    push rax\n");             // push result
            } break;
            case SM_STORE_INDEX:
            {
                fprintf(out_file, "    ; STORE_INDEX\n");
                fprintf(out_file, "    pop rdx\n");                // rdx = value
                fprintf(out_file, "    pop rcx\n");                // rcx = index
                fprintf(out_file, "    pop rax\n");                // rax = base pointer
                fprintf(out_file, "    mov [rax + rcx*8], rdx\n"); // store value at base + 8*index
            } break;
            default:
            {
                printf("ERROR: Encountered unhandled stack machine instruction: %d\n", 
                    instruction.kind);
            } break;
        }
    }
    generate_builtins(out_file);
    return true;
}