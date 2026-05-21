/********************************************
Author: Edan Ayzencot
Date: 14/09/2025
Reviewer: avichai ogen
********************************************/

#include <stddef.h> /* size_t */
#include <assert.h> /* assert */
#include <stdlib.h> /* malloc */
#include <string.h> /* strlen */
#include <math.h> /* pow */

#include "calc.h" /* header declarations */

#define NUM_OF_CHARS 256
#define LUT_LOCAL_CHECK_SIZE 2

/******************* enums ******************/

typedef enum
{
    EXPECTED_NUM_STATE = 0,
    EXPECTED_OP_STATE,
    ACCEPT_STATE,
    ERROR_STATE,
    COUNT_STATE
} state_t;

typedef enum
{
    NUM_EVENT = 0,
    PLUS_EVENT,
    MINUS_EVENT,
    MULT_EVENT,
    DIV_EVENT,
    POW_EVENT,
    LEFT_PAR_EVENT,
    RIGHT_PAR_EVENT,
    SPACE_EVENT,
    END_EVENT,
    ERROR_EVENT,
    COUNT_EVENT
} event_t;

typedef enum
{
    HANDLE_NUM = 0,
    HANDLE_SPACE,
    HANDLE_END,
    HANDLE_ERROR,
    HANDLE_PLUS,
    HANDLE_MINUS,
    HANDLE_UNARY_MINUS,
    HANDLE_UNARY_PLUS,
    HANDLE_MULT,
    HANDLE_DIV,
    HANDLE_POW,
    HANDLE_LEFT_PAR,
    HANDLE_RIGHT_PAR
} handler_t;

/************************* structs *******************************/

typedef struct
{
    const char* str;
    double* num_stack;
    char* op_stack;
    int num_stack_size;
    int op_stack_size;
    int stack_capacity; /* both stacks same capacity */
    status_t status;
    int second_sign; /* flag - forbids 2 consecutive unary signs */ 
} calc_t;

typedef struct
{
    state_t next;
    handler_t handle;
} transition_t;

/*********************** function pointer typedefs ***********************/

typedef double (*func_apply_ops)(double, double, calc_t*);
typedef void (*func_handler)(calc_t*);
typedef void (*func_free_action)(void*);

/*********************** helper declarations **************************/

static void NotFree(void* ptr); /* one allocation failed */

static double OpAdd(double num1, double num2, calc_t* calc);
static double OpSub(double num1, double num2, calc_t* calc);
static double OpMult(double num1, double num2, calc_t* calc);
static double OpDiv(double num1, double num2, calc_t* calc);
static double OpPow(double num1, double num2, calc_t* calc);

static void UpdateResult(calc_t* calc, int min_prec); /* updates and pops operators while considering priority */
static status_t CalcInit(calc_t* calc, const char* expression);

static void HandleNum(calc_t* calc);
static void HandleSpace(calc_t* calc);
static void HandleEnd(calc_t* calc);
static void HandleError(calc_t* calc);
static void HandlePlus(calc_t* calc);
static void HandleMinus(calc_t* calc);
static void HandleUnaryMinus(calc_t* calc);
static void HandleUnaryPlus(calc_t* calc);
static void HandleMult(calc_t* calc);
static void HandleDiv(calc_t* calc);
static void HandlePow(calc_t* calc);
static void HandleLeftPar(calc_t* calc);
static void HandleRightPar(calc_t* calc);

/************************** LUTS ******************************/

static const func_handler HANDLER[] = {HandleNum, HandleSpace, HandleEnd, HandleError, HandlePlus,
                                 HandleMinus, HandleUnaryMinus, HandleUnaryPlus, HandleMult,
                                 HandleDiv, HandlePow, HandleLeftPar, HandleRightPar};                             
static event_t CHARS[NUM_OF_CHARS];
static signed char OP_INDEX[NUM_OF_CHARS];
static unsigned char PRECEDENCE[NUM_OF_CHARS];
static unsigned char LEFT_PAR[NUM_OF_CHARS];
static unsigned char RIGHT_PAR[NUM_OF_CHARS];
static unsigned char MATCH_PAR_LEFT[NUM_OF_CHARS];

static func_apply_ops APPLY_OPS[] = {OpAdd, OpSub, OpMult, OpDiv, OpPow};

static const transition_t FSMTable[COUNT_STATE][COUNT_EVENT] = 
{
    /* expected num */
    {
      {EXPECTED_OP_STATE, HANDLE_NUM},
      {EXPECTED_NUM_STATE, HANDLE_UNARY_PLUS}, /* did not read a number yet */
      {EXPECTED_NUM_STATE, HANDLE_UNARY_MINUS},/* did not read a number yet */
      {ERROR_STATE, HANDLE_ERROR}, /* mult not valid, cannot be in beginning yet */
      {ERROR_STATE, HANDLE_ERROR}, /* div not valid, cannot be in beginning yet */
      {ERROR_STATE, HANDLE_ERROR}, /* pow not valid in beginning yet */
      {EXPECTED_NUM_STATE, HANDLE_LEFT_PAR}, /* left par allowed in beginning */
      {ERROR_STATE, HANDLE_ERROR}, /* right par not allowed in beginning */
      {EXPECTED_NUM_STATE, HANDLE_SPACE},
      {ERROR_STATE, HANDLE_ERROR}, /* str cannot end if end is not an operand */
      {ERROR_STATE, HANDLE_ERROR} /* invalid input */
    },
    
    /* expected op */
    {
      {ERROR_STATE, HANDLE_ERROR}, /* 2 operands in a row, not valid */
      {EXPECTED_NUM_STATE, HANDLE_PLUS},
      {EXPECTED_NUM_STATE, HANDLE_MINUS},
      {EXPECTED_NUM_STATE, HANDLE_MULT},
      {EXPECTED_NUM_STATE, HANDLE_DIV},
      {EXPECTED_NUM_STATE, HANDLE_POW},
      {ERROR_STATE, HANDLE_ERROR},
      {EXPECTED_OP_STATE, HANDLE_RIGHT_PAR},
      {EXPECTED_OP_STATE, HANDLE_SPACE},
      {ACCEPT_STATE, HANDLE_END},
      {ERROR_STATE, HANDLE_ERROR} /* invalid input */
    },
    
    /* expected to finish (accept state) */
    {
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END},
      {ACCEPT_STATE, HANDLE_END}
    },
    
    /* expected invalid input */ 
    {
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR},
      {ERROR_STATE, HANDLE_ERROR}
    }
};

/******************* implementation *********************/

status_t Calculator(const char* expression, double* out_result)
{
    calc_t calc_obj = {0};
    calc_t* calc = &calc_obj;
    event_t event = 0;
    state_t state = 0;
    int check_valid = 0; /* flag */
    int stacks_condition = 0; /* flag */
    int final_condition = 0; /* flag */
    transition_t transition = FSMTable[0][0];
    const status_t check_stacks[LUT_LOCAL_CHECK_SIZE] = {SYNTAX_ERROR, SUCCESS};
    assert(NULL != expression);
    assert(NULL != out_result);
    
    calc->status = CalcInit(calc, expression);
    
    check_valid = (SUCCESS == calc->status);
    state = (EXPECTED_NUM_STATE * check_valid + ERROR_STATE * (1 - check_valid));
    
    while(ERROR_STATE != state && ACCEPT_STATE != state)
    {
          event = CHARS[(unsigned char)*calc->str]; 
          
          transition = FSMTable[state][event];
          HANDLER[transition.handle](calc);
          check_valid = (SUCCESS == calc->status);
          state = (state_t)(transition.next * check_valid + ERROR_STATE * (1 - check_valid));
    }
    
    stacks_condition = (1 == calc->op_stack_size) && (1 == calc->num_stack_size) && ('#' == calc->op_stack[0]);
    check_valid = (SUCCESS == calc->status);
    calc->status = (status_t)(check_stacks[stacks_condition] * check_valid + calc->status * (1 - check_valid));
    
    final_condition = (SUCCESS == calc->status);
    *out_result = calc->num_stack[0] * final_condition + *out_result * (1 - final_condition);
    
    free(calc->op_stack);
    free(calc->num_stack);
    return calc->status;
} 

/**************** helpers *****************************/

static void NotFree(void* ptr)
{
    (void)ptr;
}

static double OpAdd(double num1, double num2, calc_t* calc)
{
    (void)calc;
    return num1 + num2;
}

static double OpSub(double num1, double num2, calc_t* calc)
{
    (void)calc;
    return num1 - num2;
}

static double OpMult(double num1, double num2, calc_t* calc)
{
    (void)calc;
    return num1 * num2;
}

static double OpDiv(double num1, double num2, calc_t* calc)
{
    int dem_check = 0; /* flag */
    int check_status = 0; /* flag */
    double dem = 0.0;
    const double add_if_zero[LUT_LOCAL_CHECK_SIZE] = {0.0, 1.0};
    const status_t update_status[LUT_LOCAL_CHECK_SIZE] = {SUCCESS, MATH_ERROR};
    assert(NULL != calc);
    
    dem_check = (0.0 == num2);
    dem = add_if_zero[dem_check] + num2;
    check_status = (SUCCESS == calc->status);
    calc->status = (status_t)(update_status[dem_check] * check_status + calc->status * (1 - check_status));
    return num1 / dem;
}

static double OpPow(double num1, double num2, calc_t* calc)
{
    (void)calc;
    return pow(num1, num2);    
}

static void UpdateResult(calc_t* calc, int min_prec)
{
    char op = 0;
    double num1 = 0.0; 
    double num2 = 0.0;
    double result = 0.0;
    int index = 0;
    assert(NULL != calc);
    
    while(SUCCESS == calc->status
          && 1 < calc->op_stack_size
          && 1 < calc->num_stack_size
          && 0 == LEFT_PAR[(unsigned char)calc->op_stack[calc->op_stack_size - 1]]
          && PRECEDENCE[(unsigned char)calc->op_stack[calc->op_stack_size - 1]] >= (unsigned char)min_prec)
    { 
         op = calc->op_stack[--calc->op_stack_size];
         num1 = calc->num_stack[--calc->num_stack_size];
         num2 = calc->num_stack[--calc->num_stack_size];
         
         index = OP_INDEX[(unsigned char)op];
         result = APPLY_OPS[index](num2, num1, calc);
         calc->num_stack[calc->num_stack_size] = result;
         ++calc->num_stack_size; 
    }
}

static status_t CalcInit(calc_t* calc, const char* expression)
{
    size_t i = 0;
    size_t length_str = 0;
    int check_num = 0; /* flag */
    int check_op = 0; /* flag */
    int check_fail = 0; /* flag */
    const status_t final_status[LUT_LOCAL_CHECK_SIZE] = { ALLOCATION_ERROR, SUCCESS };
    func_free_action free_action[LUT_LOCAL_CHECK_SIZE] = {NotFree, free};
    assert(NULL != calc);
    assert(NULL != expression);

    for(i = 0; i < NUM_OF_CHARS; ++i)
    {
        CHARS[i] = ERROR_EVENT;
        OP_INDEX[i] = -1;
        PRECEDENCE[i] = 0;
        LEFT_PAR[i] = 0;
        RIGHT_PAR[i] = 0;
        MATCH_PAR_LEFT[i] = 0;
    }

    for(i = '0'; i <= '9'; ++i)
    {
        CHARS[i] = NUM_EVENT;
    }

    CHARS[(unsigned char)'-'] = MINUS_EVENT;
    CHARS[(unsigned char)'+'] = PLUS_EVENT;
    CHARS[(unsigned char)'*'] = MULT_EVENT;
    CHARS[(unsigned char)'/'] = DIV_EVENT;
    CHARS[(unsigned char)'^'] = POW_EVENT;
    CHARS[(unsigned char)'('] = LEFT_PAR_EVENT;
    CHARS[(unsigned char)')'] = RIGHT_PAR_EVENT;
    CHARS[(unsigned char)'{'] = LEFT_PAR_EVENT;
    CHARS[(unsigned char)'}'] = RIGHT_PAR_EVENT;
    CHARS[(unsigned char)'['] = LEFT_PAR_EVENT;
    CHARS[(unsigned char)']'] = RIGHT_PAR_EVENT;
    CHARS[(unsigned char)'.'] = NUM_EVENT;
    CHARS[(unsigned char)' '] = SPACE_EVENT;
    CHARS[(unsigned char)'\t'] = SPACE_EVENT;
    CHARS[(unsigned char)'\r'] = SPACE_EVENT;
    CHARS[(unsigned char)'\n'] = SPACE_EVENT;
    CHARS[(unsigned char)'\v'] = SPACE_EVENT;
    CHARS[(unsigned char)'\0'] = END_EVENT;

    OP_INDEX[(unsigned char)'+'] = 0;
    OP_INDEX[(unsigned char)'-'] = 1;
    OP_INDEX[(unsigned char)'*'] = 2;
    OP_INDEX[(unsigned char)'/'] = 3;
    OP_INDEX[(unsigned char)'^'] = 4;

    PRECEDENCE[(unsigned char)'#'] = 0;
    PRECEDENCE[(unsigned char)'('] = 0;
    PRECEDENCE[(unsigned char)'{'] = 0;
    PRECEDENCE[(unsigned char)'['] = 0;
    PRECEDENCE[(unsigned char)'+'] = 1;
    PRECEDENCE[(unsigned char)'-'] = 1;
    PRECEDENCE[(unsigned char)'*'] = 2;
    PRECEDENCE[(unsigned char)'/'] = 2;
    PRECEDENCE[(unsigned char)'^'] = 3;
    
    LEFT_PAR[(unsigned char)'('] = 1;
    LEFT_PAR[(unsigned char)'{'] = 1;
    LEFT_PAR[(unsigned char)'['] = 1;
    
    RIGHT_PAR[(unsigned char)')'] = 1;
    RIGHT_PAR[(unsigned char)'}'] = 1;
    RIGHT_PAR[(unsigned char)']'] = 1;
    
    MATCH_PAR_LEFT[(unsigned char)')'] = '(';
    MATCH_PAR_LEFT[(unsigned char)'}'] = '{';
    MATCH_PAR_LEFT[(unsigned char)']'] = '['; 

    length_str = strlen(expression) + 1;

    calc->num_stack = (double*)malloc(length_str * sizeof(double));
    calc->op_stack = (char*)malloc(length_str * sizeof(char));

    check_num  = (NULL != calc->num_stack);
    check_op  = (NULL != calc->op_stack);
    check_fail = 1 - (check_num & check_op);

    free_action[(check_fail)](calc->op_stack);
    free_action[(check_fail)](calc->num_stack);
    
    calc->str = expression;
    calc->num_stack_size = 0;
    calc->op_stack_size = 1;
    calc->op_stack[0] = '#';
    calc->stack_capacity = length_str;
    calc->status = final_status[!check_fail];
    calc->second_sign = 0;

    return calc->status;
}

static void HandleNum(calc_t* calc)
{
    double final_value = 0.0;
    size_t advance_str = 0;
    char* end_str = NULL; /*end pointer after strtod */
    int end_dot = 0; /* flag */
    int has_digits = 0; /* flag */
    int good_num = 0; /* flag */
    int status = 0; /* flag */
    const status_t status_good[LUT_LOCAL_CHECK_SIZE] = {SYNTAX_ERROR, SUCCESS};
    assert(NULL != calc);

    final_value = strtod(calc->str, &end_str);
    has_digits = (end_str != calc->str);
    end_dot = ((end_str > calc->str) && ('.' == end_str[-1]));
    good_num = has_digits & (1 - end_dot);
    
    status = (SUCCESS == calc->status);
    calc->status = (status_t)(status_good[good_num] * status + calc->status * (1 - status));
    
    calc->num_stack[calc->num_stack_size] = final_value * (double)good_num + calc->num_stack[calc->num_stack_size] * (double)(1 - good_num);    
    calc->num_stack_size = calc->num_stack_size + good_num;
    
    advance_str = (size_t)(end_str - calc->str);
    calc->str = calc->str + advance_str * good_num;
    calc->second_sign = calc->second_sign * (1 - good_num);
}

static void HandlePlus(calc_t* calc)
{
    int check_status = 0; /* flag */
    assert(NULL != calc);
    
    UpdateResult(calc, 1);
    check_status = (SUCCESS == calc->status);
    calc->op_stack[calc->op_stack_size] = '+';
    calc->op_stack_size = calc->op_stack_size + check_status;
    calc->second_sign = calc->second_sign * (1 - check_status);
    calc->str = calc->str + check_status;
}

static void HandleMinus(calc_t* calc)
{
    int check_status = 0; /* flag */
    assert(NULL != calc);
    
    UpdateResult(calc, 1);
    check_status = (SUCCESS == calc->status);
    calc->op_stack[calc->op_stack_size] = '-';
    calc->op_stack_size = calc->op_stack_size + check_status;
    calc->second_sign = calc->second_sign * (1 - check_status);
    calc->str = calc->str + check_status;
}

static void HandleUnaryPlus(calc_t* calc)
{
    int valid_sign = 0; /* flag */
    int check_status = 0; /* flag */
    static const status_t status_valid[LUT_LOCAL_CHECK_SIZE] = { SYNTAX_ERROR, SUCCESS };
    assert(NULL != calc);
    
    valid_sign = (0 == calc->second_sign);
    check_status = (SUCCESS == calc->status);
    
    calc->num_stack[calc->num_stack_size] = 0.0;
    calc->num_stack_size = calc->num_stack_size + valid_sign;
    calc->op_stack[calc->op_stack_size] = '+';
    calc->op_stack_size = calc->op_stack_size + valid_sign;
    calc->second_sign = valid_sign + calc->second_sign * (1 - valid_sign);
    calc->status = check_status * status_valid[valid_sign] + (1 - check_status) * calc->status;
    ++calc->str;
}

static void HandleUnaryMinus(calc_t* calc)
{
    int valid_sign = 0; /* flag */
    int check_status = 0; /* flag */
    static const status_t status_valid[LUT_LOCAL_CHECK_SIZE] = { SYNTAX_ERROR, SUCCESS };
    assert(NULL != calc);
    
    valid_sign = (0 == calc->second_sign);
    check_status = (SUCCESS == calc->status);
    
    calc->num_stack[calc->num_stack_size] = 0.0;
    calc->num_stack_size = calc->num_stack_size + valid_sign;
    calc->op_stack[calc->op_stack_size] = '-';
    calc->op_stack_size = calc->op_stack_size + valid_sign;
    calc->second_sign = valid_sign + calc->second_sign * (1 - valid_sign);
    calc->status = check_status * status_valid[valid_sign] + calc->status * (1 - check_status);
    ++calc->str;
}

static void HandleMult(calc_t* calc)
{
    int check_status = 0; /* flag */
    assert(NULL != calc);
    
    UpdateResult(calc, 2);
    check_status = (SUCCESS == calc->status);
    calc->op_stack[calc->op_stack_size] = '*';
    calc->op_stack_size = calc->op_stack_size + check_status;
    calc->str = calc->str + check_status;
}

static void HandleDiv(calc_t* calc)
{
    int check_status = 0; /* flag */
    assert(NULL != calc);
    
    UpdateResult(calc, 2);
    check_status = (SUCCESS == calc->status);
    calc->op_stack[calc->op_stack_size] = '/';
    calc->op_stack_size = calc->op_stack_size + check_status;
    calc->str = calc->str + check_status;
}

static void HandlePow(calc_t* calc)
{
    int check_status = 0; /* flag */
    assert(NULL != calc);
    
    UpdateResult(calc, (int)PRECEDENCE[(unsigned char)'^'] + 1);
    check_status = (SUCCESS == calc->status);
    calc->op_stack[calc->op_stack_size] = '^';
    calc->op_stack_size = calc->op_stack_size + check_status;
    calc->str = calc->str + check_status;
}

static void HandleLeftPar(calc_t* calc)
{
    assert(NULL != calc);
    calc->op_stack[calc->op_stack_size] = *calc->str;
    ++calc->op_stack_size;
    calc->second_sign = 0;
    ++calc->str;
}

static void HandleRightPar(calc_t* calc)
{
    char top_stack = 0;
    int right_par = 0; 
    int index = 0; 
    int check_top = 0; /* flag */
    int valid_par = 0; /* flag */
    int check_status = 0; /* flag */
    int check_top_stack = 0; /* flag */
    const status_t status_condition[LUT_LOCAL_CHECK_SIZE] = {SYNTAX_ERROR, SUCCESS};
    assert(NULL != calc);
    
    right_par = *calc->str;
    while(1 < calc->op_stack_size
          && 1 < calc->num_stack_size
          && SUCCESS == calc->status
          && 0 == LEFT_PAR[(unsigned char)calc->op_stack[calc->op_stack_size - 1]])
    {
        UpdateResult(calc, 1);
    }
    
    check_top_stack = (0 < calc->op_stack_size);
    index = (calc->op_stack_size - 1) * check_top_stack; 
    top_stack = calc->op_stack[index];
    
    check_top = (top_stack == MATCH_PAR_LEFT[(unsigned char)right_par]); 
    valid_par = check_top_stack & check_top;
    calc->op_stack_size = calc->op_stack_size - valid_par;
    
    check_status = (SUCCESS == calc->status);
    calc->status = status_condition[valid_par] * check_status + calc->status * (1 - check_status);
    calc->second_sign = 1;
    ++calc->str;   
}

static void HandleSpace(calc_t* calc)
{
    assert(NULL != calc);
    ++calc->str;
}

static void HandleEnd(calc_t* calc)
{
    assert(NULL != calc);
    UpdateResult(calc, 1);
}

static void HandleError(calc_t* calc)
{
    assert(NULL != calc);
    calc->status = SYNTAX_ERROR;
}
