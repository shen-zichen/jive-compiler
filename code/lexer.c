// Path: compiler_project/code/lexer.c

typedef enum Token_Kind
{
    // SUB_ENUM Kinds
    TOKEN_KEYWORD,          // fn, let, set, if, while, call, return, true, false
    TOKEN_IDENT,            // main, x, my_var, etc
    TOKEN_TYPE,             // int, str, bool

    // SYMBOLS
    TOKEN_PLUS,             // +
    TOKEN_MINUS,            // -
    TOKEN_ASTERISK,         // *
    TOKEN_SLASH,            // /
    TOKEN_MODULO,           // %
    TOKEN_BINARY_AND,       // &
    TOKEN_BINARY_OR,        // |
    TOKEN_BINARY_XOR,       // ^

    TOKEN_EQUAL,            // ==
    TOKEN_NOT_EQUAL,        // !=
    TOKEN_LESS,             // <
    TOKEN_LESS_EQUAL,       // <=
    TOKEN_GREATER,          // >
    TOKEN_GREATER_EQUAL,    // >=

    TOKEN_LOGICAL_AND,      // &&
    TOKEN_LOGICAL_OR,       // ||
    TOKEN_LOGICAL_NOT,      // !
    TOKEN_BITWISE_NOT,      // ~

    TOKEN_OPEN_PAREN,       // (
    TOKEN_CLOSE_PAREN,      // )
    TOKEN_BRACKET_OPEN,     // [
    TOKEN_BRACKET_CLOSE,    // ]
    TOKEN_OPEN_BRACE,       // {
    TOKEN_CLOSE_BRACE,      // }

    TOKEN_COMMA,            // ,
    TOKEN_COLON,            // :
    TOKEN_ARROW,            // ->

    TOKEN_ASSIGN,           // =
    
    TOKEN_INTEGER,          // 42, 100, etc
    TOKEN_STRING,           // "hello", "world", etc

    TOKEN_EOF,              // End of file/input
} Token_Kind;

typedef enum Keyword
{
    KEYWORD_FN,             // fn
    KEYWORD_LET,            // let
    KEYWORD_SET,            // set
    KEYWORD_IF,             // if
    KEYWORD_WHILE,          // while
    KEYWORD_CALL,           // call
    KEYWORD_RETURN,         // return
    KEYWORD_TRUE,           // true
    KEYWORD_FALSE,          // false
    KEYWORD_ELSE,           // else
} Keyword;

String keyword_names[] = {
    str_lit("fn"),
    str_lit("let"),
    str_lit("set"),
    str_lit("if"),
    str_lit("while"),
    str_lit("call"),
    str_lit("return"),
    str_lit("true"),
    str_lit("false"),
    str_lit("else"),
};

typedef enum Type
{
    TYPE_INT,               // int
    TYPE_STR,               // str
    TYPE_BOOL,              // bool
    TYPE_NONE,              // No type specified
} Type;

String type_names[] = {
    str_lit("int"),
    str_lit("str"),
    str_lit("bool"),
    str_lit("none"),
};

typedef struct Jive_Type
{
    Type base;
    int indirection;
} Jive_Type;

Jive_Type make_scalar_type(Type base)
{
    Jive_Type result = 
    {
        .base = base,
        .indirection = 0,
    };
    return result;
}

bool jive_types_equal(Jive_Type a, Jive_Type b)
{
    return a.base == b.base && a.indirection == b.indirection;
}

typedef struct Loc
{
    const char *file_name;
    long line;
    long col;
} Loc;

typedef struct Token
{
    Token_Kind kind;
    String source; // Identifier name is stored here
    Loc loc;

    union
    {
        long int_value;
        Keyword keyword;
        Type type;
    };
} Token;

typedef struct Token_Array
{
    Token *items;  // pointer to array
    long count;    // how many tokens we have
    long capacity; // how many slots allocated
} Token_Array;

// Lexer = the lexer's "working memory"
typedef struct Lexer
{
    String source; // Entire file in memory
    long index;    // current position (which character)
    Loc loc;       // current location (line, column)
} Lexer;
// source: "fn main return 42"
// index = 0 loc line = 1 col = 1
// after reading "fn":
// inde = 3 loc line 1 col 4

// --- Helper functions ---

char peek(Lexer *lexer)
{
    return lexer->source.data[lexer->index];
}

char peek_next(Lexer *lexer)
{
    if (lexer->index + 1 >= lexer->source.count)
    {
        return '\0';
    }
    return lexer->source.data[lexer->index + 1];
}

char advance(Lexer *lexer)
{
    char c = peek(lexer);
    lexer->index++;
    if (c == '\n')
    {
        lexer->loc.line++;
        lexer->loc.col = 1;
    }
    else
    {
        lexer->loc.col++;
    }
    return c;
}

void skip_whitespace(Lexer *lexer)
{
    while (true)
    {
        char c = peek(lexer);
        if (isspace((unsigned char)c))
        {
            advance(lexer);
        }
        else
        {
            break;
        }
    }
}

void skip_comments(Lexer *lexer)
{
    while (true)
    {
        char c = peek(lexer);
        char c_next = peek_next(lexer);
        if (c == '/' && c_next == '/')
        {
            // Skip single-line comment
            while (peek(lexer) != '\n' && peek(lexer) != '\0')
            {
                advance(lexer);
            }
        }
        else
        {
            break;
        }
    }
}

bool is_symbol(char c)
{
    // Check if c is one of the symbols defined in Token_Kind
    switch (c)
    {
        case '+': case '-': case '*': case '/': case '%':
        case '&': case '|': case '^': case '!': case '~':
        case '(': case ')': case '{': case '}': case '[': 
        case ']': case ',': case ':': case '=': case '<': 
        case '>':
            return true;
        default:
            return false;
    }
}

// --- Token handling functions ---

Token lex_identifier_or_keyword(Lexer *lexer)
{
    // Initialize token
    Token token = {0};
    char *start = lexer->source.data + lexer->index;
    long length = 0;
    char c = peek(lexer);
    token.loc = lexer->loc; // Set token location to the start of the identifier/keyword

    // Read characters until we find a non-identifier-or-keyword character
    while (isalnum((unsigned char)c) || c == '_')
    {
        advance(lexer);
        length++;
        c = peek(lexer);
    }

    token.source.data = start;
    token.source.count = length;

    // --- KEYWORD CHECKING ---
    // fn
    if (length == 2 && strings_match(token.source, str_lit("fn")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_FN;
        return token;
    }
    // let
    if (length == 3 && strings_match(token.source, str_lit("let")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_LET;
        return token;
    }
    // set
    if (length == 3 && strings_match(token.source, str_lit("set")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_SET;
        return token;
    }
    // if
    if (length == 2 && strings_match(token.source, str_lit("if")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_IF;
        return token;
    }
    // while
    if (length == 5 && strings_match(token.source, str_lit("while")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_WHILE;
        return token;
    }
    // call
    if (length == 4 && strings_match(token.source, str_lit("call")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_CALL;
        return token;
    }
    // return
    if (length == 6 && strings_match(token.source, str_lit("return")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_RETURN;
        return token;
    }
    // true
    if (length == 4 && strings_match(token.source, str_lit("true")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_TRUE;
        return token;
    }
    // false
    if (length == 5 && strings_match(token.source, str_lit("false")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_FALSE;
        return token;
    }

    // --- TYPE CHECKING ---
    // int
    if (length == 3 && strings_match(token.source, str_lit("int")))
    {
        token.kind = TOKEN_TYPE;
        token.type = TYPE_INT;
        return token;
    }
    // str
    if (length == 3 && strings_match(token.source, str_lit("str")))
    {
        token.kind = TOKEN_TYPE;
        token.type = TYPE_STR;
        return token;
    }
    // bool
    if (length == 4 && strings_match(token.source, str_lit("bool")))
    {
        token.kind = TOKEN_TYPE;
        token.type = TYPE_BOOL;
        return token;
    }
    // else
    if (length == 4 && strings_match(token.source, str_lit("else")))
    {
        token.kind = TOKEN_KEYWORD;
        token.keyword = KEYWORD_ELSE;
        return token;
    }
    token.kind = TOKEN_IDENT;
    return token;
}

Token lex_number(Lexer *lexer)
{
    // Initialize token
    Token token = {0};
    char *start = lexer->source.data + lexer->index;
    long length = 0;
    char c = peek(lexer);
    token.loc = lexer->loc; // Set token location to the start of the identifier/keyword

    while (isdigit((unsigned char)c))
    {
        advance(lexer);
        length++;
        c = peek(lexer);
    }
    
    token.kind = TOKEN_INTEGER;
    token.int_value = strtol(start, NULL, 10); // Convert string to long
    token.source.data = start;
    token.source.count = length;
    return token;
}

Token lex_string(Lexer *lexer)
{
    Token token = {0};
    token.loc = lexer->loc;        // location of opening quote
    advance(lexer);                // consume opening "

    char *buffer = malloc(lexer->source.count);
    long write_pos = 0;

    while (peek(lexer) != '"' && peek(lexer) != '\0')
    {
        char c = peek(lexer);
        if (c == '\\')
        {
            advance(lexer);        // consume backslash
            char next = peek(lexer);
            char translated;
            switch (next)
            {
                case 'n':  translated = '\n'; break;
                case '\\': translated = '\\'; break;
                case '"':  translated = '"';  break;
                default:
                    fprintf(stderr, "Error: Unknown escape sequence \\%c\n", next);
                    exit(1);
            }
            buffer[write_pos++] = translated;
            advance(lexer);        // consume the escape char
        }
        else
        {
            buffer[write_pos++] = c;
            advance(lexer);
        }
    }

    if (peek(lexer) != '"')
    {
        fprintf(stderr, "Error: Unterminated string literal\n");
        exit(1);
    }
    advance(lexer);                // consume closing "

    token.kind = TOKEN_STRING;
    token.source.data = buffer;
    token.source.count = write_pos;
    return token;
}

Token lex_symbol(Lexer *lexer)
{
    // Initialize token
    Token token = {0};
    char *start = lexer->source.data + lexer->index;
    char c = peek(lexer);
    token.loc = lexer->loc;

    // Read two-character-symbols first (e.g. ==, !=, <=, >=, &&, ||, ->)
    char next = peek_next(lexer);
    Token_Kind two_char_kind = -1;

    if      (c == '=' && next == '=') two_char_kind = TOKEN_EQUAL;
    else if (c == '!' && next == '=') two_char_kind = TOKEN_NOT_EQUAL;
    else if (c == '<' && next == '=') two_char_kind = TOKEN_LESS_EQUAL;
    else if (c == '>' && next == '=') two_char_kind = TOKEN_GREATER_EQUAL;
    else if (c == '&' && next == '&') two_char_kind = TOKEN_LOGICAL_AND;
    else if (c == '|' && next == '|') two_char_kind = TOKEN_LOGICAL_OR;
    else if (c == '-' && next == '>') two_char_kind = TOKEN_ARROW;

    if (two_char_kind != -1)
    {
        advance(lexer);
        advance(lexer);
        token.kind = two_char_kind;
        token.source.data = start;
        token.source.count = 2;
        return token;
    }

    // Single-character symbols
    Token_Kind single_char_kind;
    switch (c)
    {
        case '+': single_char_kind = TOKEN_PLUS;          break;
        case '-': single_char_kind = TOKEN_MINUS;         break;
        case '*': single_char_kind = TOKEN_ASTERISK;      break;
        case '/': single_char_kind = TOKEN_SLASH;         break;
        case '%': single_char_kind = TOKEN_MODULO;        break;
        case '&': single_char_kind = TOKEN_BINARY_AND;    break;
        case '|': single_char_kind = TOKEN_BINARY_OR;     break;
        case '^': single_char_kind = TOKEN_BINARY_XOR;    break;
        case '!': single_char_kind = TOKEN_LOGICAL_NOT;   break;
        case '~': single_char_kind = TOKEN_BITWISE_NOT;   break;
        case '(': single_char_kind = TOKEN_OPEN_PAREN;    break;
        case ')': single_char_kind = TOKEN_CLOSE_PAREN;   break;
        case '{': single_char_kind = TOKEN_OPEN_BRACE;    break;
        case '}': single_char_kind = TOKEN_CLOSE_BRACE;   break;
        case '[': single_char_kind = TOKEN_BRACKET_OPEN;  break;
        case ']': single_char_kind = TOKEN_BRACKET_CLOSE; break;
        case ',': single_char_kind = TOKEN_COMMA;         break;
        case ':': single_char_kind = TOKEN_COLON;         break;
        case '=': single_char_kind = TOKEN_ASSIGN;        break;
        case '<': single_char_kind = TOKEN_LESS;          break;
        case '>': single_char_kind = TOKEN_GREATER;       break;
        default:
            fprintf(stderr, "Error: Unidentified character '%c'\n", c);
            exit(1);
    }

    advance(lexer);
    token.kind = single_char_kind;
    token.source.data = start;
    token.source.count = 1;
    return token;
}


// --- Token array handling functions ---

void token_array_append(Token_Array *arr, Token token)
{
    if (arr->count >= arr->capacity)
    {
        arr->capacity = arr->capacity == 0 ? 16 : arr->capacity << 1;
        arr->items = realloc(arr->items, arr->capacity * sizeof(Token));
        if (!arr->items)
        {
            fprintf(stderr, "Error: Failed to allocate memory for tokens\n");
            exit(1);
        }
    }
    arr->items[arr->count++] = token;
}

Token next_token(Lexer *lexer)
{
    // This is a naive implementation, please improve it as needed

    // We assume there is only one whitespace or newline between tokens for in-class demo purposes
    // Hint: please skip all whitespace and comments before trying to find the next token
    // Hint: Directly accessing lexer->source.data[lexer->index] works here,
    // but a helper function like peek_char(lexer) would:
    // - Improve readability
    // - Centralize bounds checking
    // - Make lookahead operations easier
    long start_index;
    while (true)
    {
        start_index = lexer->index;
        skip_whitespace(lexer);
        skip_comments(lexer);
        if (lexer->index == start_index)
        {
            break; // No more whitespace/comments to skip
        }
    }

    Token token = {0};
    // You will need to update token.source, token.loc in your implementation
    // For now, we assume in the jive file, there will only be keywords, identifiers, numbers, and EOF
    char c = peek(lexer);

    if (c == '\0')
    {
        token.loc = lexer->loc;
        token.kind = TOKEN_EOF;
        return token;
    }

    if (isalpha((unsigned char)c) || c == '_')
    {
        // Identifier or keyword
        return lex_identifier_or_keyword(lexer);
    }

    if (is_symbol(c))
    {
        return lex_symbol(lexer);
    }

    if (isdigit((unsigned char)c))
    {
        return lex_number(lexer);
    }

    if (c == '"')
    {
        return lex_string(lexer);
    }

    // simplified the unknown character case for in-class demo purposes
    advance(lexer);
    token.kind = TOKEN_EOF;
    return token;
}

// --- Token printing functions ---

void print_token(Token token)
{
    // Print location
    char location[256];
    snprintf(location, sizeof(location), "%s:%ld:%ld",
             token.loc.file_name, token.loc.line, token.loc.col);
    printf("%-50s ", location);

    // Print token kind and value
    switch (token.kind)
    {
        case TOKEN_KEYWORD:
            printf("%-12s %.*s\n", "KEYWORD", PRINT_STRING(token.source));
            break;
        case TOKEN_TYPE:
            printf("%-12s %.*s\n", "TYPE", PRINT_STRING(token.source));
            break;
        case TOKEN_IDENT:
            printf("%-12s %.*s\n", "IDENTIFIER", PRINT_STRING(token.source));
            break;
        case TOKEN_INTEGER:
            printf("%-12s %.*s\n", "INTEGER", PRINT_STRING(token.source));
            break;
        case TOKEN_STRING:
            printf("%-12s %.*s\n", "STRING", PRINT_STRING(token.source));
            break;
        case TOKEN_EOF:
            printf("EOF\n");
            break;
        default:
            // Symbols and operators — just print the source text
            printf("%.*s\n", PRINT_STRING(token.source));
            break;
    }
}

void print_token_array(Token_Array tokens)
{
    for (long i = 0; i < tokens.count; i++)
    {
        print_token(tokens.items[i]);
    }
}

void print_loc(Loc loc)
{
    printf("%s:%ld:%ld", loc.file_name, loc.line, loc.col);
}

void print_token_kind(Token_Kind kind)
{
    switch (kind)
    {
    case TOKEN_KEYWORD:
        printf("KEYWORD");
        break;
    case TOKEN_TYPE:
        printf("TYPE");
        break;
    case TOKEN_IDENT:
        printf("IDENTIFIER");
        break;
    case TOKEN_INTEGER:
        printf("INTEGER");
        break;
    case TOKEN_STRING:
        printf("STRING");
        break;
    case TOKEN_EOF:
        printf("EOF");
        break;
    case TOKEN_OPEN_PAREN:
        printf("(");
        break;
    case TOKEN_CLOSE_PAREN:
        printf(")");
        break;
    default:
        // Symbols and operators — just print the source text
        printf("SYMBOL/OPERATOR");
        break;
    }
}

// --- Main lexing function ---

Token_Array lex_file(const char *file_name)
{
    Token_Array result = {0};
    FILE *file = fopen(file_name, "r");
    if (!file)
    {
        fprintf(stderr, "Error: Could not open file '%s'\n", file_name);
        return result;
    }

    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    char *buffer = malloc(file_size + 1);
    if (!buffer)
    {
        fprintf(stderr, "Error: Could not allocate memory for file buffer\n");
        fclose(file);
        return result;
    }

    fread(buffer, 1, file_size, file);
    buffer[file_size] = '\0';

    Lexer lexer = {
        .source = {.data = buffer, .count = file_size},
        .index = 0,
        .loc = {.file_name = file_name, .line = 1, .col = 1},
    };

    while (true)
    {
        Token token = next_token(&lexer);
        token_array_append(&result, token);
        if (token.kind == TOKEN_EOF)
        {
            break;
        }
    }

    fclose(file);

    // free(buffer);
    return result;
}
