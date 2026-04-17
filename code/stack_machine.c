// Path: compiler_project/code/stack_machine.c

#define da_append(da, item) \
    do { \
        if ((da)->count >= (da)->capacity) \
        { \
            (da)->capacity *= 2; \
            if ((da)->capacity == 0) \
            { \
                (da)->capacity = 16; \
            } \
            (da)->items = realloc((da)->items, (da)->capacity*sizeof((da)->items[0])); \
        } \
        (da)->items[(da)->count++] = (item); \
    } \
    while (false)

#define da_pop(da) (da)->items[--(da)->count]

//
// --- Stack Machine Instruction Structs ---
//

typedef enum SM_Kind
{
    SM_NONE,
    
    SM_FN,
    SM_FN_END,
    SM_RETURN,

    SM_PUSH,
    SM_ADD,
    SM_SUB,
    SM_MUL,
    SM_DIV,
    SM_MOD,

    SM_LOAD_LOCAL,
    SM_STORE_LOCAL,

    SM_CALL,
    SM_POP,

    SM_CMP_EQ,      // ==
    SM_CMP_NE,      // !=
    SM_CMP_LT,      // <
    SM_CMP_LE,      // <=
    SM_CMP_GT,      // >
    SM_CMP_GE,      // >=

    SM_LOGICAL_AND,  // &&
    SM_LOGICAL_OR,   // ||

    SM_LABEL,        // A jump target — no runtime effect, just marks a position
    SM_JUMP,         // Unconditional jump to a label
    SM_JUMP_IF_ZERO, // Pop top of stack; if 0, jump to label; otherwise continue

    SM_PUSH_STRING,  // Push a string literal onto the stack (for future use in built-in functions)

    SM_LOAD_INDEX,   // pop index, pop base ptr, push *(base + 8*index)
    SM_STORE_INDEX,  // pop value, pop index, pop base ptr, *(base + 8*index) = value
} SM_Kind;

typedef struct SM_Instruction
{
    SM_Kind kind;
    union
    {
        long int_value; // for SM_PUSH
        String fn_name; // for SM_FN
        int slot;       // for SM_LOAD_LOCAL and SM_STORE_LOCAL
        int label_id;   // for SM_LABEL, SM_JUMP, and SM_JUMP_IF_ZERO
        int string_index; // for SM_PUSH_STRING

        struct {
            String name;
            long local_count;
            int param_count;
        } fn_data;      // for SM_FN

        struct {
            String name;
            int arg_count;
        } call_data;    // for SM_CALL
    };
} SM_Instruction;

typedef struct Stack_Machine_Instructions
{
    SM_Instruction *items;
    long count;
    long capacity;
} Stack_Machine_Instructions;

typedef struct String_Table
{
    String *items;
    long count;
    long capacity;
} String_Table;

static String_Table sm_string_table = {0};

//
// --- Label Counter ---
//

static int sm_label_counter = 0;

int make_label(void)
{
    return sm_label_counter++;
}

//
// --- Helper functions to create instructions ---
//

SM_Instruction make_push(long value)
{
    SM_Instruction result = {
        .kind = SM_PUSH,
        .int_value = value,
    };
    return result;
}

SM_Instruction make_add(void)
{
    SM_Instruction result = { .kind = SM_ADD };
    return result;
}

SM_Instruction make_sub(void)
{
    SM_Instruction result = { .kind = SM_SUB };
    return result;
}

SM_Instruction make_mul(void)
{
    SM_Instruction result = { .kind = SM_MUL };
    return result;
}

SM_Instruction make_div(void)
{
    SM_Instruction result = { .kind = SM_DIV };
    return result;
}

SM_Instruction make_mod(void)
{
    SM_Instruction result = { .kind = SM_MOD };
    return result;
}

SM_Instruction make_load_local(int slot)
{
    SM_Instruction result = {
        .kind = SM_LOAD_LOCAL,
        .slot = slot,
    };
    return result;
}

SM_Instruction make_store_local(int slot)
{
    SM_Instruction result = {
        .kind = SM_STORE_LOCAL,
        .slot = slot,
    };
    return result;
}

SM_Instruction make_call(String name, int arg_count)
{
    SM_Instruction result = {
        .kind = SM_CALL,
        .call_data = {
            .name = name,
            .arg_count = arg_count,
        },
    };
    return result;
}

SM_Instruction make_pop(void)
{
    SM_Instruction result = { .kind = SM_POP };
    return result;
}

SM_Instruction make_cmp(SM_Kind cmp_kind)
{
    SM_Instruction result = { .kind = cmp_kind };
    return result;
}

SM_Instruction make_sm_label(int label_id)
{
    SM_Instruction result = {
        .kind = SM_LABEL,
        .label_id = label_id,
    };
    return result;
}

SM_Instruction make_jump(int label_id)
{
    SM_Instruction result = {
        .kind = SM_JUMP,
        .label_id = label_id,
    };
    return result;
}

SM_Instruction make_jump_if_zero(int label_id)
{
    SM_Instruction result = {
        .kind = SM_JUMP_IF_ZERO,
        .label_id = label_id,
    };
    return result;
}

int add_string_to_table(String s)
{
    int index = (int)sm_string_table.count;
    da_append(&sm_string_table, s);
    return index;
}

SM_Instruction make_push_string(int index)
{
    SM_Instruction result = {
        .kind = SM_PUSH_STRING,
        .string_index = index,
    };
    return result;
}

//
// --- Main SM Instruction Generation Functions ---
//

bool sm_had_error = false; // Global variable to track if an error occurred during SM generation

void generate_sm_for_expr(AST_Node *expr, Stack_Machine_Instructions *instructions, Symbol_Table *table, bool *had_error)
{
    if (*had_error)
    {
        return;
    }

    if (expr->kind == AST_INTEGER)
    {
        da_append(instructions, make_push(expr->int_value));
    }
    else if (expr->kind == AST_STRING)
    {
        int index = add_string_to_table(expr->string_value);
        da_append(instructions, make_push_string(index));
    }
    else if (expr->kind == AST_BOOL)
    {
        da_append(instructions, make_push(expr->bool_value)); // 1 for true, 0 for false
    }
    else if (expr->kind == AST_IDENT)
    {
        Symbol_Data *sym = lookup_symbol(table, expr->ident_name);
        if (sym == NULL)
        {
            printf("ERROR: Variable '%.*s' not found in symbol table during code generation.\n", PRINT_STRING(expr->ident_name));
            *had_error = true;
            return;
        }
        da_append(instructions, make_load_local(sym->variable_slot));
    }
    else if (expr->kind == AST_BINARY_OP)
    {
        generate_sm_for_expr(expr->binary_op.lhs, instructions, table, had_error); // left
        generate_sm_for_expr(expr->binary_op.rhs, instructions, table, had_error); // right
        if (*had_error)
        {
            return;
        }
        // operator
        switch (expr->binary_op.op)
        {
            case TOKEN_PLUS:
                da_append(instructions, make_add());
                break;
            case TOKEN_MINUS:
                da_append(instructions, make_sub());
                break;
            case TOKEN_ASTERISK:
                da_append(instructions, make_mul());
                break;
            case TOKEN_SLASH:
                da_append(instructions, make_div());
                break;
            case TOKEN_MODULO:      
                da_append(instructions, make_mod());
                break;
            // NEW: Comparison operators
            case TOKEN_EQUAL:
                da_append(instructions, make_cmp(SM_CMP_EQ));
                break;
            case TOKEN_NOT_EQUAL:
                da_append(instructions, make_cmp(SM_CMP_NE));
                break;
            case TOKEN_LESS:
                da_append(instructions, make_cmp(SM_CMP_LT));
                break;
            case TOKEN_LESS_EQUAL:
                da_append(instructions, make_cmp(SM_CMP_LE));
                break;
            case TOKEN_GREATER:
                da_append(instructions, make_cmp(SM_CMP_GT));
                break;
            case TOKEN_GREATER_EQUAL:
                da_append(instructions, make_cmp(SM_CMP_GE));
                break;
            // NEW: Logical operators
            case TOKEN_LOGICAL_AND:
                da_append(instructions, make_cmp(SM_LOGICAL_AND));
                break;
            case TOKEN_LOGICAL_OR:
                da_append(instructions, make_cmp(SM_LOGICAL_OR));
                break;
            default:
                printf("ERROR: Unhandled binary operator in code generation: %d\n", expr->binary_op.op);
                break;
        }
    }
    else if (expr->kind == AST_CALL || expr->kind == AST_CALL_STMT)
    {
        // Generate code for each argument expression — pushes values onto stack
        for (AST_Node *arg_node = expr->call_data.args.first; arg_node != NULL; arg_node = arg_node->next)
        {
            generate_sm_for_expr(arg_node, instructions, table, had_error);
            if (*had_error)
            {
                return;
            }
        }
        da_append(instructions, make_call(expr->call_data.call_name, (int)expr->call_data.args.count));
    }
    else if (expr->kind == AST_INDEX)
    {
        // Evaluate the array pointer, then the index, then emit LOAD_INDEX
        generate_sm_for_expr(expr->index_op.array, instructions, table, had_error);
        if (*had_error) return;
        generate_sm_for_expr(expr->index_op.index, instructions, table, had_error);
        if (*had_error) return;
    
        SM_Instruction instr = { .kind = SM_LOAD_INDEX };
        da_append(instructions, instr);
    }
    else
    {
        printf("ERROR: Unhandled expression kind in code generation: %d\n", expr->kind);
    }
}

// Handles one statement node and appends SM instructions.
// Both the function body loop and if/while bodies call this recursively.
void generate_sm_for_stmt(AST_Node *stmt, Stack_Machine_Instructions *result, Symbol_Table *table, bool *had_error)
{
    if (*had_error) return;

    if (stmt->kind == AST_LET)
    {
        int slot = get_next_variable_slot();
        bool inserted = insert_symbol(table, stmt->let_stmt.var_name, 
            (Symbol_Data)
            {
                .variable_slot = slot,
                .type = stmt->let_stmt.var_type
            });
        if (!inserted)
        {
            printf("ERROR: Variable '%.*s' already declared.\n", PRINT_STRING(stmt->let_stmt.var_name));
            *had_error = true;
            return;
        }
        if (stmt->let_stmt.init_expr != NULL)
        {
            generate_sm_for_expr(stmt->let_stmt.init_expr, result, table, had_error);
            if (*had_error) return;
            da_append(result, make_store_local(slot));
        }
    }
    else if (stmt->kind == AST_SET)
    {
        Symbol_Data *sym = lookup_symbol(table, stmt->set_stmt.var_name);
        if (sym == NULL)
        {
            printf("ERROR: Variable '%.*s' not found for assignment.\n", PRINT_STRING(stmt->set_stmt.var_name));
            *had_error = true;
            return;
        }
    
        if (stmt->set_stmt.index_expr != NULL)
        {
            // set arr[i] = value
            // SM sequence: push base, push index, push value, STORE_INDEX
            da_append(result, make_load_local(sym->variable_slot));  // base pointer
            generate_sm_for_expr(stmt->set_stmt.index_expr, result, table, had_error);
            if (*had_error) return;
            generate_sm_for_expr(stmt->set_stmt.expr, result, table, had_error);
            if (*had_error) return;
        
            SM_Instruction instr = { .kind = SM_STORE_INDEX };
            da_append(result, instr);
        }
        else
        {
            // set x = value  (plain)
            generate_sm_for_expr(stmt->set_stmt.expr, result, table, had_error);
            if (*had_error) return;
            da_append(result, make_store_local(sym->variable_slot));
        }
    }
    else if (stmt->kind == AST_RETURN)
    {
        generate_sm_for_expr(stmt->ret_expr, result, table, had_error);
        if (*had_error) return;
        SM_Instruction return_instr = { .kind = SM_RETURN };
        da_append(result, return_instr);
    }
    else if (stmt->kind == AST_CALL_STMT)
    {
        generate_sm_for_expr(stmt, result, table, had_error);
        if (*had_error) return;
        da_append(result, make_pop()); // discard return value
    }
    else if (stmt->kind == AST_IF)
    {
        // If without else: just jump over the body on false
        // If with else:   jump to else on false; after body, jump over else
        bool has_else = (stmt->if_stmt.else_body.first != NULL);
        int else_label = make_label();
        int end_label = has_else ? make_label() : else_label;  // reuse if no else

        generate_sm_for_expr(stmt->if_stmt.condition, result, table, had_error);
        if (*had_error) return;

        da_append(result, make_jump_if_zero(else_label));

        // Then body
        for (AST_Node *s = stmt->if_stmt.body.first; s != NULL; s = s->next)
        {
            generate_sm_for_stmt(s, result, table, had_error);
            if (*had_error) return;
        }

        if (has_else)
        {
            // Jump past the else block
            da_append(result, make_jump(end_label));
            da_append(result, make_sm_label(else_label));

            // Else body
            for (AST_Node *s = stmt->if_stmt.else_body.first; s != NULL; s = s->next)
            {
                generate_sm_for_stmt(s, result, table, had_error);
                if (*had_error) return;
            }

            da_append(result, make_sm_label(end_label));
        }
        else
        {
            // No else: just the end label
            da_append(result, make_sm_label(else_label));
        }
    }
    else if (stmt->kind == AST_WHILE)
    {
        //   LABEL start_label          -- loop begins here
        //   <eval condition>
        //   JUMP_IF_ZERO end_label     -- if condition is false, exit loop
        //   <body statements>
        //   JUMP start_label           -- jump back to re-test condition
        //   LABEL end_label            -- loop exit point
        int start_label = make_label();
        int end_label = make_label();

        da_append(result, make_sm_label(start_label));

        generate_sm_for_expr(stmt->while_stmt.condition, result, table, had_error);
        if (*had_error) return;

        da_append(result, make_jump_if_zero(end_label));

        for (AST_Node *s = stmt->while_stmt.body.first; s != NULL; s = s->next)
        {
            generate_sm_for_stmt(s, result, table, had_error);
            if (*had_error) return;
        }

        da_append(result, make_jump(start_label));
        da_append(result, make_sm_label(end_label));
    }
    else
    {
        printf("ERROR: Unhandled statement kind in function body during code generation: %d\n", stmt->kind);
    }
}

Stack_Machine_Instructions generate_stack_machine_instructions(AST_Node *ast)
{
    Stack_Machine_Instructions result = {0};
    bool had_error = false;

    // Reset label counter for fresh compilation
    sm_label_counter = 0;
    sm_string_table.count = 0; // Clear string table for fresh compilation

    // Walk the AST and generate instructions for each node
    for (AST_Node *fn_node = ast->program.first; fn_node != NULL; fn_node = fn_node->next)
    {
        // Reset slot counter for each new function
        reset_variable_slots();

        // Create a new symbol table for this function
        Symbol_Table table = make_symbol_table(16);

        // Insert parameters into the symbol table first — they get slots 0, 1, 2...
        for (AST_Node *param_node = fn_node->fn.parameters.first; param_node != NULL; param_node = param_node->next)
        {
            if (param_node->kind != AST_PARAM)
            {
                printf("ERROR: Expected parameter node in function parameter list, but got kind: %d\n", param_node->kind);
                had_error = true;
                break;
            }
            int slot = get_next_variable_slot();
            bool inserted = insert_symbol(&table, param_node->param.param_name, 
                (Symbol_Data)
                {
                    .variable_slot = slot,
                    .type = param_node->param.param_type
                });
            if (!inserted)
            {
                printf("ERROR: Parameter name '%.*s' already declared in function '%.*s'.\n", 
                    PRINT_STRING(param_node->param.param_name), 
                    PRINT_STRING(fn_node->fn.name));
                had_error = true;
                break;
            }
        }
        if (had_error)
        {
            sm_had_error = true;
            return result;
        }

        // Emit SM_FN instruction at the start of the function
        long fn_instr_index = result.count;
        SM_Instruction fn_start = {
            .kind = SM_FN,
            .fn_data = {
                .name = fn_node->fn.name,
                .local_count = 0,    // will be patched later
                .param_count = 0,    // will be patched later
            },
        };
        da_append(&result, fn_start);

        // Generate instructions for each statement in the function body
        // Now using the factored-out generate_sm_for_stmt
        for (AST_Node *body_node = fn_node->fn.body.first; body_node != NULL; body_node = body_node->next)
        {
            generate_sm_for_stmt(body_node, &result, &table, &had_error);
            if (had_error)
            {
                sm_had_error = true;
                return result;
            }
        }

        // Patch the SM_FN instruction with the correct counts
        result.items[fn_instr_index].fn_data.local_count = next_variable_slot;
        result.items[fn_instr_index].fn_data.param_count = (int)fn_node->fn.parameters.count;

        SM_Instruction fn_end = { .kind = SM_FN_END };
        da_append(&result, fn_end);

        free_symbol_table(&table);
    }

    return result;
}

//
// --- Stack Machine Simulation ---
//

typedef struct Stack
{
    long *items;
    long count;
    long capacity;
} Stack;

long simulate_stack_machine(Stack_Machine_Instructions *instructions)
{
    Stack stack_ = {0};
    Stack *stack = &stack_;

    for (long ip = 0; ip < instructions->count; ++ip)
    {
        SM_Instruction instruction = instructions->items[ip];
        switch (instruction.kind)
        {
            case SM_PUSH:
            {
                da_append(stack, instruction.int_value);
            } break;
            case SM_ADD:
            {
                long b = da_pop(stack);
                long a = da_pop(stack);
                long result = a + b;
                da_append(stack, result);
            } break;
            case SM_SUB:
            {
                long b = da_pop(stack);
                long a = da_pop(stack);
                long result = a - b;
                da_append(stack, result);
            } break;
            case SM_MUL:
            {
                long b = da_pop(stack);
                long a = da_pop(stack);
                long result = a * b;
                da_append(stack, result);
            } break;
            case SM_DIV:
            {
                long b = da_pop(stack);
                long a = da_pop(stack);
                long result = a / b;
                da_append(stack, result);
            } break;
            case SM_MOD:
            {
                long b = da_pop(stack);
                long a = da_pop(stack);
                long result = a % b;
                da_append(stack, result);
            } break;
            default:
            {
                printf("ERROR: Encountered unhandled stack machine instruction: %d\n", 
                    instruction.kind);
            } break;
        }
    }
   return stack->items[0];
}

//
// --- Printing Functions ---
//

void print_stack_machine_instruction(SM_Instruction instruction)
{
    switch (instruction.kind)
    {
        case SM_FN:
            printf("FN %.*s (local_count: %ld)\n", 
                PRINT_STRING(instruction.fn_data.name), 
                instruction.fn_data.local_count);
            break;
        case SM_FN_END:
            printf("FN_END\n");
            break;
        case SM_RETURN:
            printf("RETURN\n");
            break;
        case SM_PUSH:
            printf("PUSH %ld\n", instruction.int_value);
            break;
        case SM_ADD:
            printf("ADD\n");
            break;
        case SM_SUB:
            printf("SUB\n");
            break;
        case SM_MUL:
            printf("MUL\n");
            break;
        case SM_DIV:
            printf("DIV\n");
            break;
        case SM_MOD:
            printf("MOD\n");
            break;
        case SM_LOAD_LOCAL:
            printf("LOAD_LOCAL %d\n", instruction.slot);
            break;
        case SM_STORE_LOCAL:
            printf("STORE_LOCAL %d\n", instruction.slot);
            break;
        case SM_CALL:
            printf("CALL %.*s (arg_count: %d)\n", 
                PRINT_STRING(instruction.call_data.name), 
                instruction.call_data.arg_count);
            break;  
        case SM_POP:
            printf("POP\n");
            break;
        case SM_CMP_EQ:
            printf("CMP_EQ\n");
            break;
        case SM_CMP_NE:
            printf("CMP_NE\n");
            break;
        case SM_CMP_LT:
            printf("CMP_LT\n");
            break;
        case SM_CMP_LE:
            printf("CMP_LE\n");
            break;
        case SM_CMP_GT:
            printf("CMP_GT\n");
            break;
        case SM_CMP_GE:
            printf("CMP_GE\n");
            break;
        case SM_LOGICAL_AND:
            printf("LOGICAL_AND\n");
            break;
        case SM_LOGICAL_OR:
            printf("LOGICAL_OR\n");
            break;
        case SM_LABEL:
            printf("LABEL .L%d\n", instruction.label_id);
            break;
        case SM_JUMP:
            printf("JUMP .L%d\n", instruction.label_id);
            break;
        case SM_JUMP_IF_ZERO:
            printf("JUMP_IF_ZERO .L%d\n", instruction.label_id);
            break;
        case SM_PUSH_STRING:
            printf("PUSH_STRING #%d\n", instruction.string_index);
            break;
        case SM_LOAD_INDEX:
            printf("LOAD_INDEX\n");
            break;
        case SM_STORE_INDEX:
            printf("STORE_INDEX\n");
            break;
        default:
            printf("UNKNOWN INSTRUCTION: %d\n", instruction.kind);
    }
}

void print_stack_machine_instructions(Stack_Machine_Instructions instructions)
{
    for (long i = 0; i < instructions.count; i++)
    {
        print_stack_machine_instruction(instructions.items[i]);
    }
}