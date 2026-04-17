// Path: compiler_project/code/parser.c

// Source code -> lexer -> tokens -> parser -> AST -> codegen -> assembly -> asembler (NASM) -> Exectuable

//
// --- Enums ---
//

typedef enum AST_Kind
{
    AST_NONE,
    AST_PROGRAM,

    AST_FN,
    AST_TYPE,
    AST_RETURN,

    AST_INTEGER,
    AST_BINARY_OP,

    AST_IDENT,
    AST_LET,
    AST_SET,

    AST_PARAM,
    AST_CALL,
    AST_CALL_STMT,

    AST_BOOL,     
    AST_IF,        
    AST_WHILE,     

    AST_STRING,

    AST_INDEX
} AST_Kind;

//
// --- Structs and Type Definitions ---
//

typedef struct AST_Node AST_Node;

typedef struct AST_List // Doubly linked list of AST_Nodes
{
    long count;
    AST_Node *first;
    AST_Node *last;
} AST_List;

typedef struct AST_Fn_Data
{
    String name;
    AST_List parameters;
    Jive_Type return_type;
    AST_List body; 
} AST_Fn_Data;

typedef struct Binary_Op_Data
{
    Token_Kind op; // '+', '-', '*', '/', etc.
    AST_Node *lhs;
    AST_Node *rhs;
} Binary_Op_Data;

struct AST_Node
{
    AST_Kind kind;
    AST_Node *prev;
    AST_Node *next; // Used to make nodes into a doubly-linked list

    union // This stores the extra data for the particular kind of node
    {
        AST_List program;           // Data for AST_PROGRAM
        AST_Fn_Data fn;             // Data for AST_FN
        Jive_Type type;             // Data for AST_TYPE
        AST_Node *ret_expr;         // Data for AST_RETURN
        long int_value;             // Data for AST_INTEGER
        Binary_Op_Data binary_op;   // Data for AST_BINARY_OP
        String ident_name;          // Data for AST_IDENT
        String string_value;        // Data for AST_STRING

        struct                      // Data for AST_SET
        {
            String var_name;
            AST_Node *index_expr; // NULL if not an array assignment (e.g. set x = 5), non-NULL if array assignment (e.g. set arr[2] = 5)
            AST_Node *expr;
        } set_stmt;

        struct                      // Data for AST_PARAM
        {
            String param_name;
            Jive_Type param_type;
        } param;

        struct
        {
            String var_name;
            Jive_Type var_type;
            AST_Node *init_expr;
        } let_stmt;

        struct                      // Data for AST_CALL and AST_CALL_STMT (they have the same data, just different semantics)
        {
            String call_name;
            AST_List args;
        } call_data;

        long bool_value;            // Data for AST_BOOL (1 = true, 0 = false)

        struct                      // Data for AST_IF
        {
            AST_Node *condition;    // The boolean expression to test
            AST_List body;          // Statements to execute if true
            AST_List else_body;     // Statements to execute if false (empty if no else)
        } if_stmt;

        struct                      // Data for AST_WHILE
        {
            AST_Node *condition;    // The loop condition expression
            AST_List body;          // Statements to execute each iteration
        } while_stmt;



        struct
        {
            AST_Node *array;        // The array being indexed
            AST_Node *index;        // The index expression
        } index_op;             // Data for AST_INDEX
    };
};

typedef struct Parser
{
    Token_Array tokens;
    long tok_index;
    bool has_error; // Keep track of if we've encountered an error
} Parser;

// We could just return NULL on error, but it might be nice to see
// the partial result that was created before the error ocurred
typedef struct Parse_Result
{
    AST_Node *ast;
    bool success;
} Parse_Result;

//
// --- Helper Functions ---
//

const char *ast_kind_as_cstr(AST_Kind kind)
{
    switch (kind)
    {
    case AST_NONE:
        return "NONE (ERROR!)";
    case AST_PROGRAM:
        return "PROGRAM";
    case AST_FN:
        return "FN";
    case AST_TYPE:
        return "TYPE";
    case AST_RETURN:
        return "RETURN";
    case AST_INTEGER:
        return "INTEGER";
    case AST_BINARY_OP:
        return "BINARY_OP";
    case AST_IDENT:
        return "IDENT";
    case AST_LET:
        return "LET";
    case AST_SET:
        return "SET";
    case AST_PARAM:
        return "PARAM";
    case AST_CALL:
        return "CALL";
    case AST_CALL_STMT:
        return "CALL_STMT";
    case AST_BOOL:
        return "BOOL";
    case AST_IF:
        return "IF";
    case AST_WHILE:
        return "WHILE";
    case AST_STRING:
        return "STRING";
    case AST_INDEX:
        return "INDEX";
    default:
        return "UNKNOWN (ERROR!)";
    }
}

AST_Node *make_ast_node(AST_Kind kind)
{
    AST_Node *result = calloc(1, sizeof(AST_Node));
    result->kind = kind;
    return result;
}

void report_error(Parser *parser, Token *tok, const char *message)
{
    print_loc(tok->loc);
    printf(": %s", message);
    parser->has_error = true;
}

Token *peek_token(Parser *parser, int offset)
{
    long index = parser->tok_index + offset;
    if (index >= parser->tokens.count)
    {
        Token *EOF_Token = &parser->tokens.items[parser->tokens.count - 1];
        return EOF_Token;
    }
    return &parser->tokens.items[index];
}

Token *expect_token(Parser *parser, Token_Kind expected_kind)
{
    Token *actual = peek_token(parser, 0);

    if (actual->kind != expected_kind)
    {
        report_error(parser, actual, "ERROR: Unexpected token\n");
        printf("ERROR: Expected ");
        print_token_kind(expected_kind);
        printf(", got ");
        print_token_kind(actual->kind);
        printf("\n");
        return actual;
    }

    ++parser->tok_index; // Advance to next token

    return actual;
}

Token *expect_keyword(Parser *parser, Keyword expected_keyword)
{
    Token *actual = expect_token(parser, TOKEN_KEYWORD);
    if (parser->has_error)
        return actual;
    if (actual->keyword != expected_keyword)
    {
        report_error(parser, actual, "ERROR: Unexpected keyword\n");
        printf("Expected keyword %.*s, got ",
               PRINT_STRING(keyword_names[expected_keyword]));
        print_token(*actual);
        printf("\n");
    }
    return actual;
}

void ast_list_append(AST_List *list, AST_Node *node)
{
    // edge case: appending to an empty list (first and last should both point to node)
    if (list->count == 0)
    {
        list->first = node;
        list->last = node;
    }
    else
    {
        // general case: append to end of list and update last pointer
        list->last->next = node; // current last's next is new node
        node->prev = list->last; // new node's prev is current last
        list->last = node;       // update last pointer to new node
    }
    list->count++; // increment count of nodes in list
}

bool is_binop(Token *tok)
{
    switch (tok->kind)
    {
        case TOKEN_PLUS:            case TOKEN_MINUS:
        case TOKEN_ASTERISK:        case TOKEN_SLASH:
        case TOKEN_MODULO:          case TOKEN_BINARY_AND:       
        case TOKEN_BINARY_OR:       case TOKEN_BINARY_XOR:  
        case TOKEN_EQUAL:           case TOKEN_NOT_EQUAL:
        case TOKEN_LESS:            case TOKEN_LESS_EQUAL:       
        case TOKEN_GREATER:         case TOKEN_GREATER_EQUAL:    
        case TOKEN_LOGICAL_AND:     case TOKEN_LOGICAL_OR:
        return true;
    default:
        return false;
    }
}

int get_precedence(Token *tok)
{
    switch (tok->kind)
    {
        case TOKEN_LOGICAL_OR:      return 1;
        case TOKEN_LOGICAL_AND:     return 2;
        case TOKEN_EQUAL:           case TOKEN_NOT_EQUAL:
        case TOKEN_LESS:            case TOKEN_LESS_EQUAL:
        case TOKEN_GREATER:         case TOKEN_GREATER_EQUAL:
                                    return 3;
        case TOKEN_PLUS:            case TOKEN_MINUS:
                                    return 4;
        case TOKEN_ASTERISK:        case TOKEN_SLASH:
        case TOKEN_MODULO:          return 5;
        default:
            return -1; // Not a binary operator
    }
}

const char *op_to_string(Token_Kind kind)
{
    switch (kind)
    {
        case TOKEN_PLUS:            return "+";
        case TOKEN_MINUS:           return "-";
        case TOKEN_ASTERISK:        return "*";
        case TOKEN_SLASH:           return "/";
        case TOKEN_MODULO:          return "%%";
        case TOKEN_BINARY_AND:      return "&";
        case TOKEN_BINARY_OR:       return "|";
        case TOKEN_BINARY_XOR:      return "^";
        case TOKEN_EQUAL:           return "==";
        case TOKEN_NOT_EQUAL:       return "!=";
        case TOKEN_LESS:            return "<";
        case TOKEN_LESS_EQUAL:      return "<=";
        case TOKEN_GREATER:         return ">";
        case TOKEN_GREATER_EQUAL:   return ">=";
        case TOKEN_LOGICAL_AND:     return "&&";
        case TOKEN_LOGICAL_OR:      return "||";
        default:
            return "UNKNOWN_OP";
    }
}

//
// --- Expression Parsing Functions ---
//

AST_Node *parse_primary(Parser *parser);

AST_Node *parse_expr(Parser *parser, int min_prec)
{
    AST_Node *lhs = parse_primary(parser);
    if (parser->has_error) return lhs;

    Token *tok = peek_token(parser, 0);
    while (is_binop(tok) && get_precedence(tok) > min_prec)
    {
        Token op = *tok; // Copy operator token
        expect_token(parser, tok->kind); // Consume operator
        AST_Node *rhs = parse_expr(parser, get_precedence(&op)); // Recurse for right-hand side
        if (parser->has_error) return lhs;

        // Create a new binary operation node
        AST_Node *bin_op_node = make_ast_node(AST_BINARY_OP);
        bin_op_node->binary_op.op = op.kind; // Store the operator kind
        bin_op_node->binary_op.lhs = lhs;
        bin_op_node->binary_op.rhs = rhs;

        lhs = bin_op_node; // The result becomes the new left-hand side
        tok = peek_token(parser, 0); // Check next token
    }
    return lhs;
}

AST_Node *parse_primary(Parser *parser)
{   
    Token *tok = peek_token(parser, 0);
    if (tok->kind == TOKEN_INTEGER)
    {
        expect_token(parser, TOKEN_INTEGER);
        AST_Node *node = make_ast_node(AST_INTEGER);
        node->int_value = tok->int_value;
        return node;
    }
    // NEW: Handle true/false boolean literals
    else if (tok->kind == TOKEN_KEYWORD && tok->keyword == KEYWORD_TRUE)
    {
        expect_token(parser, TOKEN_KEYWORD); // consume 'true'
        AST_Node *node = make_ast_node(AST_BOOL);
        node->bool_value = 1;
        return node;
    }
    else if (tok->kind == TOKEN_KEYWORD && tok->keyword == KEYWORD_FALSE)
    {
        expect_token(parser, TOKEN_KEYWORD); // consume 'false'
        AST_Node *node = make_ast_node(AST_BOOL);
        node->bool_value = 0;
        return node;
    }
    else if (tok->kind == TOKEN_IDENT)
    {
        expect_token(parser, TOKEN_IDENT);
        String name = tok->source; // Save name before peeking further

        Token *next_tok = peek_token(parser, 0);
        if (next_tok->kind == TOKEN_OPEN_PAREN)
        {
            // This is a function call, not just a variable reference
            AST_Node *call_node = make_ast_node(AST_CALL);
            call_node->call_data.call_name = name;

            expect_token(parser, TOKEN_OPEN_PAREN); // Consume '('
            if (parser->has_error) return call_node;

            while (peek_token(parser, 0)->kind != TOKEN_CLOSE_PAREN)
            {
                AST_Node *arg = parse_expr(parser, 0); // Parse argument expression
                if (parser->has_error) return call_node;
                ast_list_append(&call_node->call_data.args, arg);

                if (peek_token(parser, 0)->kind == TOKEN_COMMA)
                {
                    expect_token(parser, TOKEN_COMMA); // Consume comma
                    if (parser->has_error) return call_node;
                }
                else
                {
                    break; // No more arguments
                }
            }

            expect_token(parser, TOKEN_CLOSE_PAREN); // Consume ')'
            if (parser->has_error) return call_node;

            return call_node;
        }
        else
        {
            // Bare variable reference, possibly followed by [index]...[index] chains
            AST_Node *node = make_ast_node(AST_IDENT);
            node->ident_name = name;
    
            // Wrap in AST_INDEX for each trailing [...]
            while (peek_token(parser, 0)->kind == TOKEN_BRACKET_OPEN)
            {
                expect_token(parser, TOKEN_BRACKET_OPEN);
                AST_Node *index_expr = parse_expr(parser, 0);
                if (parser->has_error) return node;
                expect_token(parser, TOKEN_BRACKET_CLOSE);
                if (parser->has_error) return node;
        
                AST_Node *index_node = make_ast_node(AST_INDEX);
                index_node->index_op.array = node;
                index_node->index_op.index = index_expr;
                node = index_node;          // chain: next iteration wraps again
            }
    
            return node;
        }
    }
    else if (tok->kind == TOKEN_OPEN_PAREN)
    {
        expect_token(parser, TOKEN_OPEN_PAREN);
        AST_Node *expr = parse_expr(parser, 0);
        expect_token(parser, TOKEN_CLOSE_PAREN);
        return expr;
    }
    else if (tok->kind == TOKEN_STRING)
    {
        expect_token(parser, TOKEN_STRING);
        AST_Node *node = make_ast_node(AST_STRING);
        node->string_value = tok->source;
        return node;
    }
    else
    {
        report_error(parser, tok, "ERROR: Expected primary expression\n");
        return make_ast_node(AST_NONE); // Return a none node for error reporting
    }
}

//
// --- Statement Parsing Functions ---
//

AST_Node *parse_return_stmt(Parser *parser);
AST_Node *parse_let_stmt(Parser *parser);
AST_Node *parse_set_stmt(Parser *parser);
AST_Node *parse_call_stmt(Parser *parser);
AST_Node *parse_if_stmt(Parser *parser);
AST_Node *parse_while_stmt(Parser *parser);

// Parses a type annotation like `int`, `[int]`, `[[bool]]`, etc.
// Returns a Jive_Type with the correct base and indirection count.
Jive_Type parse_type(Parser *parser)
{
    int indirection = 0;
    
    // Count leading '['
    while (peek_token(parser, 0)->kind == TOKEN_BRACKET_OPEN)
    {
        expect_token(parser, TOKEN_BRACKET_OPEN);
        indirection++;
    }
    
    // Expect the base type
    Token *type_tok = expect_token(parser, TOKEN_TYPE);
    if (parser->has_error) return make_scalar_type(TYPE_NONE);
    Type base = type_tok->type;
    
    // Expect matching ']' for each '['
    for (int i = 0; i < indirection; i++)
    {
        expect_token(parser, TOKEN_BRACKET_CLOSE);
        if (parser->has_error) return make_scalar_type(TYPE_NONE);
    }
    
    return (Jive_Type)
    { 
        .base = base, 
        .indirection = indirection 
    };
}

// Both parse_block() and parse_if_stmt() use this so we don't duplicate
// the dispatch logic. Returns one parsed statement node.
AST_Node *parse_statement(Parser *parser)
{
    Token *tok = peek_token(parser, 0);

    if (tok->kind == TOKEN_KEYWORD)
    {
        switch (tok->keyword)
        {
            case KEYWORD_RETURN: return parse_return_stmt(parser);
            case KEYWORD_LET:    return parse_let_stmt(parser);
            case KEYWORD_SET:    return parse_set_stmt(parser);
            case KEYWORD_CALL:   return parse_call_stmt(parser);
            case KEYWORD_IF:     return parse_if_stmt(parser);
            case KEYWORD_WHILE:  return parse_while_stmt(parser);
            default:
                report_error(parser, tok, "ERROR: Unexpected keyword in statement\n");
                printf("Got keyword: %.*s\n", PRINT_STRING(tok->source));
                return make_ast_node(AST_NONE);
        }
    }

    report_error(parser, tok, "ERROR: Unexpected token in block\n");
    printf("Got token: ");
    print_token(*tok);
    printf("\n");
    return make_ast_node(AST_NONE);
}

AST_List parse_block(Parser *parser)
{
    AST_List result = {0};

    expect_token(parser, TOKEN_OPEN_BRACE);
    if (parser->has_error) return result;

    Token *tok = peek_token(parser, 0);
    while (tok->kind != TOKEN_CLOSE_BRACE && tok->kind != TOKEN_EOF)
    {
        AST_Node *stmt = parse_statement(parser);
        if (parser->has_error) return result;
        ast_list_append(&result, stmt);
        tok = peek_token(parser, 0);
    }
    expect_token(parser, TOKEN_CLOSE_BRACE);
    return result;
}

AST_Node *parse_fn_def(Parser *parser)
{
    AST_Node *result = make_ast_node(AST_FN);

    expect_keyword(parser, KEYWORD_FN);
    if (parser->has_error) return result;

    Token *name = expect_token(parser, TOKEN_IDENT);
    if (parser->has_error) return result;

    expect_token(parser, TOKEN_OPEN_PAREN);
    if (parser->has_error) return result;

    while (peek_token(parser, 0)->kind != TOKEN_CLOSE_PAREN)
    {
        Token *param_name = expect_token(parser, TOKEN_IDENT);
        if (parser->has_error) return result;

        expect_token(parser, TOKEN_COLON);
        if (parser->has_error) return result;

        Jive_Type param_type = parse_type(parser);
        if (parser->has_error) return result;

        // Add this parameter to the function's parameter list
        AST_Node *param_node = make_ast_node(AST_PARAM);
        param_node->param.param_name = param_name->source;
        param_node->param.param_type = param_type;
        ast_list_append(&result->fn.parameters, param_node);

        // Check for comma or closing parenthesis
        Token *next_tok = peek_token(parser, 0);
        if (next_tok->kind == TOKEN_COMMA)
        {
            expect_token(parser, TOKEN_COMMA); // Consume comma and continue loop
            if (parser->has_error) return result;
        }
        else if (next_tok->kind != TOKEN_CLOSE_PAREN)
        {
            report_error(parser, next_tok, "ERROR: Expected ',' or ')' in parameter list\n");
            printf("Got token: ");
            print_token(*next_tok);
            printf("\n");
            return result;
        }
    }
    
    expect_token(parser, TOKEN_CLOSE_PAREN);
    if (parser->has_error) return result;

    // Check for ->
    Jive_Type return_type = make_scalar_type(TYPE_NONE); // Default return type is none (void)
    Token *maybe_arrow = peek_token(parser, 0);

    if (maybe_arrow->kind == TOKEN_ARROW)
    {
        ++parser->tok_index; // Advance past arrow

        return_type = parse_type(parser);
        if (parser->has_error) return result;
    }

    AST_List body = parse_block(parser);
    if (parser->has_error) return result;

    result->fn.name = name->source;
    result->fn.return_type = return_type;
    result->fn.body = body;

    return result;
}


AST_Node *parse_let_stmt(Parser *parser)
{
    AST_Node *result = make_ast_node(AST_LET);

    expect_keyword(parser, KEYWORD_LET);
    if (parser->has_error) return result;

    Token *name = expect_token(parser, TOKEN_IDENT);
    if (parser->has_error) return result;

    expect_token(parser, TOKEN_COLON);
    if (parser->has_error) return result;

    Jive_Type var_type = parse_type(parser);
    if (parser->has_error) return result;

    result->let_stmt.var_name = name->source;
    result->let_stmt.var_type = var_type;
    result->let_stmt.init_expr = NULL;

    Token *maybe_equal = peek_token(parser, 0);
    if (maybe_equal->kind == TOKEN_ASSIGN)
    {
        ++parser->tok_index; // Advance past '='
        result->let_stmt.init_expr = parse_expr(parser, 0);
        if (parser->has_error) return result;
    }
    return result;
}

AST_Node *parse_set_stmt(Parser *parser)
{
    AST_Node *result = make_ast_node(AST_SET);

    expect_keyword(parser, KEYWORD_SET);
    if (parser->has_error) return result;

    Token *name = expect_token(parser, TOKEN_IDENT);
    if (parser->has_error) return result;

    result->set_stmt.var_name = name->source;
    result->set_stmt.index_expr = NULL;   // default: plain set

    // Check if this is an indexed set: set arr[i] = ...
    if (peek_token(parser, 0)->kind == TOKEN_BRACKET_OPEN)
    {
        expect_token(parser, TOKEN_BRACKET_OPEN);
        result->set_stmt.index_expr = parse_expr(parser, 0);
        if (parser->has_error) return result;
        expect_token(parser, TOKEN_BRACKET_CLOSE);
        if (parser->has_error) return result;
    }

    expect_token(parser, TOKEN_ASSIGN);
    if (parser->has_error) return result;

    result->set_stmt.expr = parse_expr(parser, 0);
    if (parser->has_error) return result;

    return result;
}

AST_Node *parse_return_stmt(Parser *parser)
{
    AST_Node *result = make_ast_node(AST_RETURN);
    expect_keyword(parser, KEYWORD_RETURN);
    if (parser->has_error) return result;

    result->ret_expr = parse_expr(parser, 0);
    if (parser->has_error) return result;

    return result;
}

AST_Node *parse_call_stmt(Parser *parser)
{
    AST_Node *result = make_ast_node(AST_CALL_STMT);

    expect_keyword(parser, KEYWORD_CALL);
    if (parser->has_error) return result;

    Token *name = expect_token(parser, TOKEN_IDENT);
    if (parser->has_error) return result;

    result->call_data.call_name = name->source;

    expect_token(parser, TOKEN_OPEN_PAREN);
    if (parser->has_error) return result;

    while (peek_token(parser, 0)->kind != TOKEN_CLOSE_PAREN)
    {
        AST_Node *arg = parse_expr(parser, 0); // Parse argument expression
        if (parser->has_error) return result;
        ast_list_append(&result->call_data.args, arg);

        if (peek_token(parser, 0)->kind == TOKEN_COMMA)
        {
            expect_token(parser, TOKEN_COMMA); // Consume comma
            if (parser->has_error) return result;
        }
        else
        {
            break; // No more arguments
        }
    }

    expect_token(parser, TOKEN_CLOSE_PAREN);
    if (parser->has_error) return result;

    return result;
}

// Supports two forms:
//   if <expr> <single_statement>         e.g.  if n <= 1 return n
//   if <expr> { <statements> }           e.g.  if x == 0 { set y = 1 }
AST_Node *parse_if_stmt(Parser *parser)
{
    AST_Node *result = make_ast_node(AST_IF);

    expect_keyword(parser, KEYWORD_IF);
    if (parser->has_error) return result;

    result->if_stmt.condition = parse_expr(parser, 0);
    if (parser->has_error) return result;

    // Parse the if-body (block or single statement)
    Token *next = peek_token(parser, 0);
    if (next->kind == TOKEN_OPEN_BRACE)
    {
        result->if_stmt.body = parse_block(parser);
    }
    else
    {
        result->if_stmt.body = (AST_List){0};
        AST_Node *stmt = parse_statement(parser);
        if (parser->has_error) return result;
        ast_list_append(&result->if_stmt.body, stmt);
    }
    if (parser->has_error) return result;

    // NEW: Optional else clause
    result->if_stmt.else_body = (AST_List){0};
    Token *maybe_else = peek_token(parser, 0);
    if (maybe_else->kind == TOKEN_KEYWORD && maybe_else->keyword == KEYWORD_ELSE)
    {
        expect_token(parser, TOKEN_KEYWORD); // consume 'else'
        
        Token *after_else = peek_token(parser, 0);
        if (after_else->kind == TOKEN_OPEN_BRACE)
        {
            result->if_stmt.else_body = parse_block(parser);
        }
        else
        {
            AST_Node *stmt = parse_statement(parser);
            if (parser->has_error) return result;
            ast_list_append(&result->if_stmt.else_body, stmt);
        }
    }

    return result;
}

// Form: while <expr> { <statements> }
AST_Node *parse_while_stmt(Parser *parser)
{
    AST_Node *result = make_ast_node(AST_WHILE);

    expect_keyword(parser, KEYWORD_WHILE);
    if (parser->has_error) return result;

    // Parse the loop condition
    result->while_stmt.condition = parse_expr(parser, 0);
    if (parser->has_error) return result;

    // Parse the loop body (always a block for while)
    result->while_stmt.body = parse_block(parser);
    if (parser->has_error) return result;

    return result;
}

Parse_Result parse_program(Token_Array tokens)
{
    Parse_Result result = {
        .ast = make_ast_node(AST_PROGRAM),
        .success = true,
    };

    Parser parser = {
        .tokens = tokens,
        .tok_index = 0,
    };
    
    while (parser.tok_index < tokens.count)
    {
        Token *tok = peek_token(&parser, 0);
        if (tok->kind == TOKEN_EOF) break;
        
        AST_Node *fn_def = parse_fn_def(&parser);
        ast_list_append(&result.ast->program, fn_def);
        if (parser.has_error) break;
    }
    result.success = !parser.has_error;
    return result;
}

//
// --- Printing Functions ---
//

void print_jive_type(Jive_Type t)
{
    for (int i = 0; i < t.indirection; i++) printf("[");
    printf("%.*s", PRINT_STRING(type_names[t.base]));
    for (int i = 0; i < t.indirection; i++) printf("]");
}

void print_ast_with_indent(AST_Node *node, int depth)
{
    switch (node->kind)
    {
    case AST_NONE:
    {
        printf("%*sAST_NONE (ERROR!)\n", 2 * depth, "");
    }
    break;
    case AST_PROGRAM:
    {
        printf("%*sprogram\n", 2 * depth, "");
        for (AST_Node *fn_node = node->program.first; fn_node != NULL; fn_node = fn_node->next)
        {
            print_ast_with_indent(fn_node, depth + 1);
        }
    }
    break;
    case AST_FN:
    {
        printf("%*sfn %.*s(", 2 * depth, "", PRINT_STRING(node->fn.name));
        for (AST_Node *param = node->fn.parameters.first; param != NULL; param = param->next)
        {
            printf("%.*s: %.*s", PRINT_STRING(param->param.param_name),
                   PRINT_STRING(type_names[param->param.param_type.base]));
            if (param->next != NULL) printf(", ");
        }
        printf(")\n");
        for (AST_Node *body_node = node->fn.body.first; body_node != NULL;
             body_node = body_node->next)
        {
            print_ast_with_indent(body_node, depth + 1);
        }
    }
    break;
    case AST_TYPE:
    {
        printf("%*stype %.*s\n", 2 * depth, "", PRINT_STRING(type_names[node->type.base]));
    }
    break;
    case AST_RETURN:
    {
        printf("%*sreturn\n", 2 * depth, "");
        if (node->ret_expr != NULL)
        {
            print_ast_with_indent(node->ret_expr, depth + 1);
        }
    }
    break;
    case AST_INTEGER:
    {
        printf("%*sinteger %ld\n", 2 * depth, "", node->int_value);
    }
    break;
    case AST_BINARY_OP:
    {
        printf("%*sBinary Operation: %s\n", 2 * depth, "", op_to_string(node->binary_op.op));
        print_ast_with_indent(node->binary_op.lhs, depth + 1);
        print_ast_with_indent(node->binary_op.rhs, depth + 1);
    }
    break;
    case AST_IDENT:
    {
        printf("%*sident %.*s\n", 2 * depth, "", PRINT_STRING(node->ident_name));
    }
    break;
    case AST_LET:
    {
        printf("%*slet %.*s: ", 2 * depth, "",
            PRINT_STRING(node->let_stmt.var_name));
        print_jive_type(node->let_stmt.var_type);
        printf("\n");
        if (node->let_stmt.init_expr != NULL)
            print_ast_with_indent(node->let_stmt.init_expr, depth + 1);
    }
    break;
    case AST_SET:
    {
        if (node->set_stmt.index_expr != NULL)
        {
            printf("%*sset %.*s[...]\n", 2 * depth, "", PRINT_STRING(node->set_stmt.var_name));
            printf("%*sindex:\n", 2 * (depth + 1), "");
            print_ast_with_indent(node->set_stmt.index_expr, depth + 2);
            printf("%*svalue:\n", 2 * (depth + 1), "");
            print_ast_with_indent(node->set_stmt.expr, depth + 2);
        }
        else
        {
            printf("%*sset %.*s\n", 2 * depth, "", PRINT_STRING(node->set_stmt.var_name));
            print_ast_with_indent(node->set_stmt.expr, depth + 1);
        }
    }
    break;
    case AST_PARAM:
    {
        printf("%*sparam %.*s: %.*s\n", 2 * depth, "",
               PRINT_STRING(node->param.param_name),
               PRINT_STRING(type_names[node->param.param_type.base]));
    }
    break;
    case AST_CALL:
    {
        printf("%*scall %.*s\n", 2 * depth, "", PRINT_STRING(node->call_data.call_name));
        for (AST_Node *arg_node = node->call_data.args.first; arg_node != NULL; arg_node = arg_node->next)
        {
            print_ast_with_indent(arg_node, depth + 1);
        }
    }
    break;
    case AST_CALL_STMT:
    {
        printf("%*scall_stmt %.*s\n", 2 * depth, "", PRINT_STRING(node->call_data.call_name));
        for (AST_Node *arg_node = node->call_data.args.first; arg_node != NULL; arg_node = arg_node->next)
        {
            print_ast_with_indent(arg_node, depth + 1);
        }
    }
    break;
    case AST_BOOL:
    {
        printf("%*sbool %s\n", 2 * depth, "", node->bool_value ? "true" : "false");
    }
    break;
    case AST_IF:
    {
        printf("%*sif\n", 2 * depth, "");
        printf("%*scondition:\n", 2 * (depth + 1), "");
        print_ast_with_indent(node->if_stmt.condition, depth + 2);
        printf("%*sbody:\n", 2 * (depth + 1), "");
        for (AST_Node *s = node->if_stmt.body.first; s != NULL; s = s->next)
        {
            print_ast_with_indent(s, depth + 2);
        }
        if (node->if_stmt.else_body.first != NULL)
        {
            printf("%*selse:\n", 2 * (depth + 1), "");
            for (AST_Node *s = node->if_stmt.else_body.first; s != NULL; s = s->next)
            {
                print_ast_with_indent(s, depth + 2);
            }
        }
    }
    break;
    case AST_WHILE:
    {
        printf("%*swhile\n", 2 * depth, "");
        printf("%*scondition:\n", 2 * (depth + 1), "");
        print_ast_with_indent(node->while_stmt.condition, depth + 2);
        printf("%*sbody:\n", 2 * (depth + 1), "");
        for (AST_Node *s = node->while_stmt.body.first; s != NULL; s = s->next)
        {
            print_ast_with_indent(s, depth + 2);
        }
    }
    break;
    case AST_STRING:
    {
        printf("%*sstring \"%.*s\"\n", 2 * depth, "", PRINT_STRING(node->string_value));
    }
    break;
    case AST_INDEX:
    {
        printf("%*sindex\n", 2 * depth, "");
        printf("%*sarray:\n", 2 * (depth + 1), "");
        print_ast_with_indent(node->index_op.array, depth + 2);
        printf("%*sindex:\n", 2 * (depth + 1), "");
        print_ast_with_indent(node->index_op.index, depth + 2);
    }
    break; 
    default:
    {
        printf("%*sUNHANDLED AST_KIND: %d\n", 2 * depth, "", node->kind);
    }
    break;
    }
}

void print_ast(AST_Node *node)
{
    print_ast_with_indent(node, 0);
}