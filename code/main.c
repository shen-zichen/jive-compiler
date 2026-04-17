// Path: compiler_project/code/main.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
// This is set up for unity build
#include "string.c"
#include "lexer.c"
#include "symbol_table.c"
#include "parser.c"
#include "stack_machine.c"
#include "codegen.c"

typedef struct Options
{
    const char *out_file_name;
    const char *in_file_name;
} Options;

void print_usage(const char *program_name)
{
    printf("Usage: %s input_file.jive [-o output_file.asm]\n", program_name);
}

int main(int arg_count, const char **args)
{
    //
    // Parse command line arguments
    //

    Options options = {
        .out_file_name = "out.asm", // Default output file name
        .in_file_name = NULL,
    };
    int arg_index = 0;
    const char *program_name = args[arg_index++];
    while (arg_index < arg_count)
    {
        const char *arg = args[arg_index++];
        if (strcmp(arg, "-o") == 0) // Set output file name
        {
            if (arg_index < arg_count)
            {
                options.out_file_name = args[arg_index++];
            }
            else
            {
                printf("ERROR: Missing output file name after -o flag.\n");
                return 1; // Exit with error
            }
        }
        else if (options.in_file_name == NULL) // If no flag, set input file name
        {
            options.in_file_name = arg;
        }
        else
        {
            printf("WARNING: Unrecognized command line argument %s\n", arg);
        }
    }
    if (options.in_file_name == NULL)
    {
        printf("ERROR: No input file supplied.\n");
        print_usage(program_name);
        return 1; // Exit with error
    }

    //
    // Step 1 of compilation: Lexical Analysis
    //
    
    Token_Array tokens = lex_file(options.in_file_name);
    bool test_lexer = true;
    if (test_lexer)
    {
        printf("\nLexer output:\n\n");
        print_token_array(tokens);
        printf("\n");
        
    }

    //
    // Step 2 of compilation: Parsing tokens into an Abstract Syntax Tree (AST)
    //
    Parse_Result parse_result = parse_program(tokens);
    if (!parse_result.success)
    {
        printf("ERROR: Failed to parse.\n\n");
        return 1; // Exit with error
    }
    bool test_parser = true;
    if (test_parser)
    {
        printf("\nParser output:\n\n");
        print_ast(parse_result.ast);
        printf("\n");
    }

    //
    // Step 3 of compilation: Generate stack machine instructions from the AST
    //

    Stack_Machine_Instructions sm_instructions = generate_stack_machine_instructions(parse_result.ast);
    if (sm_had_error)
    {
        printf("ERROR: Failed to generate stack machine instructions due to previous errors.\n\n");
        return 1; // Exit with error
    }

    bool test_sm = true;

    if (test_sm)
    {
        printf("\nStack Machine Instructions:\n\n");
        print_stack_machine_instructions(sm_instructions);
        printf("\n");
    }

    //
    // Step 4 of compilation: Generate x86-64 assembly from stack machine instructions  
    //

    FILE *out_file = fopen(options.out_file_name, "w");
    if (!out_file)
    {
        printf("ERROR: Could not open %s for writing.\n\n",
               options.out_file_name);
        return 1; // Exit with error
    }
    generate_asm(sm_instructions, out_file);
    fclose(out_file);
    return 0; // Exit with success
}
