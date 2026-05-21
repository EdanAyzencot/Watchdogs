/********************************************
Author: Edan Ayzencot
Date: 14/09/2025
Reviewer: avichai ogen
********************************************/

#include <stdio.h> /* printf */
#include <string.h> /* strlen */
#include <math.h> /* fabs */

#include "calc.h" /* header declarations */

typedef struct
{
    const char* expr;
    status_t expected_status;
    double expected_value;
    int check_value;
    const char* note;
} test_t;

static int AlmostEqual(double a, double b)
{
    const double eps_abs = 1e-9;
    const double eps_rel = 1e-9;
    double diff = fabs(a - b);
    double mag = fabs(a) + fabs(b) + 1.0;
    if(diff <= eps_abs) 
    { 
        return 1; 
    }
    if(diff <= eps_rel * mag) 
    { 
        return 1;
    }
    return 0;
}

static void RunTest(const test_t* tc, size_t index, size_t* pass_count, size_t* fail_count)
{
    double out_value = 12345.678;
    status_t st = Calculator(tc->expr, &out_value);
    int status_ok = (st == tc->expected_status);
    int value_ok = 1;
    if(tc->check_value && st == SUCCESS)
    {
        value_ok = AlmostEqual(out_value, tc->expected_value);
    }
    if(status_ok && value_ok)
    {
        ++(*pass_count);
        printf("[%02lu] PASS %-24s expr=\"%s\" status=%d", (unsigned long)index, tc->note, tc->expr, (int)st);
        if(st == SUCCESS && tc->check_value)
        {
            printf(" val=%.12g\n", out_value);
        }
        else
        {
            printf("\n");
        }
    }
    else
    {
        ++(*fail_count);
        printf("[%02lu] FAIL %-24s expr=\"%s\"\n", (unsigned long)index, tc->note, tc->expr);
        printf(" got: status=%d", (int)st);
        if(st == SUCCESS)
        { 
            printf(" val=%.12g", out_value); 
        }
        printf("\n");
        printf(" expect: status=%d", (int)tc->expected_status);
        if(tc->check_value && tc->expected_status == SUCCESS)
        {
            printf(" val=%.12g", tc->expected_value);
        }
        printf("\n");
    }
}

int main(void)
{
    size_t i = 0;
    size_t pass_count = 0;
    size_t fail_count = 0;
    const test_t tests[] = {
        {"0", SUCCESS, 0.0, 1, "zero"},
        {"42", SUCCESS, 42.0, 1, "int"},
        {"1.23", SUCCESS, 1.23, 1, "decimal"},
        {".5", SUCCESS, 0.5, 1, "leading dot"},
        {"5.", SYNTAX_ERROR, 0.0, 0, "trailing dot invalid"},
        {"    4", SUCCESS, 4.0, 1, "leading spaces"},
        {"3 \t + \r 5", SUCCESS, 8.0, 1, "inner whitespace"},
        {"7-2   ", SUCCESS, 5.0, 1, "trailing spaces"},
        {"3+4", SUCCESS, 7.0, 1, "plus"},
        {"7-2", SUCCESS, 5.0, 1, "minus"},
        {"2*3", SUCCESS, 6.0, 1, "mult"},
        {"8/4", SUCCESS, 2.0, 1, "div"},
        {"3+5*2/2", SUCCESS, 8.0, 1, "prec/assoc mix"},
        {"4/2*2", SUCCESS, 4.0, 1, "left assoc * /"},
        {"2^3^2", SUCCESS, 512.0, 1, "power right-assoc"},
        {"2^(1+1)", SUCCESS, 4.0, 1, "power with parens"},
        {"(2+3)^2", SUCCESS, 25.0, 1, "parens then power"},
        {"+3", SUCCESS, 3.0, 1, "unary plus start"},
        {"-3", SUCCESS, -3.0, 1, "unary minus start"},
        {"(-3)", SUCCESS, -3.0, 1, "unary minus in ()"},
        {"(+3)", SUCCESS, 3.0, 1, "unary plus in ()"},
        {"-2^2", SUCCESS, -4.0, 1, "unary vs power"},
        {"(2+3)*4", SUCCESS, 20.0, 1, "simple parens"},
        {"((2+3)*((4-1)))", SUCCESS, 15.0, 1, "nested parens"},
        {"(1+2", SYNTAX_ERROR, 0.0, 0, "missing right paren"},
        {"1+2)", SYNTAX_ERROR, 0.0, 0, "extra right paren"},
        {")1+2(", SYNTAX_ERROR, 0.0, 0, "paren order wrong"},
        {"()", SYNTAX_ERROR, 0.0, 0, "empty parens"},
        {"", SYNTAX_ERROR, 0.0, 0, "empty string"},
        {"   ", SYNTAX_ERROR, 0.0, 0, "spaces only"},
        {"3+", SYNTAX_ERROR, 0.0, 0, "dangling plus"},
        {"*3", SYNTAX_ERROR, 0.0, 0, "starts with *"},
        {"/3", SYNTAX_ERROR, 0.0, 0, "starts with /"},
        {"^3", SYNTAX_ERROR, 0.0, 0, "starts with ^"},
        {")3", SYNTAX_ERROR, 0.0, 0, "starts with )"},
        {"2a+3", SYNTAX_ERROR, 0.0, 0, "invalid char"},
        {"1/0", MATH_ERROR, 0.0, 0, "division by zero"},
        {"(2-2)/(1-1)", MATH_ERROR, 0.0, 0, "division by zero deep"},
        {"2*3+4", SUCCESS, 10.0, 1, "mult before plus"},
        {"2+3*4", SUCCESS, 14.0, 1, "mult after plus"},
        {"(2+3)*4^2", SUCCESS, 80.0, 1, "parens then power then mult"},
        {"++3", SYNTAX_ERROR, 0.0, 0, "double unary plus"},
        {"--3", SYNTAX_ERROR, 0.0, 0, "double unary minus"},
        {"3+-2", SUCCESS, 1.0, 1, "binary + then unary - allowed"},
        {"3+ +2", SUCCESS, 5.0, 1, "binary + then unary + allowed"},
        {"3- -2", SUCCESS, 5.0, 1, "binary - then unary - allowed"},
        {"3- +2", SUCCESS, 1.0, 1, "binary - then unary + allowed"},
        {"( -2 )^2", SUCCESS, 4.0, 1, "unary in parens then power"},
        {"( +2 )*3", SUCCESS, 6.0, 1, "unary plus in parens then mult"},
        {"(2)^(3^2)", SUCCESS, 512.0, 1, "explicit right-assoc pow"},
        {"(2^3)^2", SUCCESS, 64.0, 1, "forced left via parens"},
        {"(1+2)*3   ", SUCCESS, 9.0, 1, "accept with trailing spaces"}
    };
    const size_t N = sizeof(tests) / sizeof(tests[0]);
    for(i = 0; i < N; ++i)
    {
        RunTest(&tests[i], i, &pass_count, &fail_count);
    }
    printf("\nSummary: %lu passed, %lu failed, total %lu\n",(unsigned long)pass_count, (unsigned long)fail_count, (unsigned long)N);
    return (fail_count == 0) ? 0 : 1;
}

