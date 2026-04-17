// Path: compiler_project/code/string.c

typedef struct String
{
    char *data;
    long count;
} String;

// A macro is TEXT REPLACEMENT done Before compilation
// define MAX 100
// int x = MAX;
// preprocessor: int x = 100;

#define PRINT_STRING(s) (int)(s).count, (s).data
// %.*s
// printf("Hello: %s\n", "world");
// printf("Hello: %.*s\n", length, pointer);
// String s = {.data = "hello", .count = 5};
// printf("Text: %.*s\n", PRINT_STRING(s));
// printf("Text: %.*s\n", (int)(s).count, (s).data);

#define str_lit(s) (String){(char *)(s), sizeof(s) - 1}
// str_lit("hello}")
// (String){...}
//          (char *)(s)
//          sizeof(s) - 1 = 5
// {data: "hello", count: 5}

// String s = str_list("hello");
// String s = {.data = hello, .count = 5};

char strings_match(String s1, String s2)
{
    if (s1.count != s2.count)
    {
        return 0;
    }
    for (long i = 0; i < s1.count; i++)
    {
        if (s1.data[i] != s2.data[i])
        {
            return 0;
        }
    }
    return 1;
}