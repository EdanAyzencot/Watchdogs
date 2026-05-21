/********************************************
Author: Edan Ayzencot
Date: 14/09/2025
Reviewer: avichai ogen
********************************************/

#ifndef __CALCULATOR_H__
#define __CALCULATOR_H__

typedef enum
{
    SUCCESS = 0,
    ALLOCATION_ERROR,
    MATH_ERROR,
    SYNTAX_ERROR
} status_t; 

/* Calculator receives a string representing a mathematical expression and returns it's result.
@param expr - the mathematical expression.
@param result - where the result will be saved.
@return the status of the execution.
@error if expr or result is NULL, undefined beheivor accours.
@error if malloc failed, ALLOCATION_ERROR will be returned.
@error if expression contains invalid math operations, MATH_ERROR will be returned.
@error if expression contains invalid syntax, SYNTAX_ERROR will be returned.
@time complexity - O(n), space complexity - O(n). */
status_t Calculator(const char* expr, double* result);

#endif /*__CALCULATOR_H__*/
