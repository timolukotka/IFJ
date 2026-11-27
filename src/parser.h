/**
 * @file parser.h
 * @brief Interface of the IFJ26 parser and compiler pipeline.
 * Project: IFJ26 Compiler
 * @author Matus Heldi <xheldim00>
 */

#ifndef PARSER_H
#define PARSER_H

/*
 * AI prompt: In my C compiler, should I put all parser functions in parser.h
 * or just keep one parse function for main.c and make the rest static?
 */

/*
 * AI prompt: Write a short Doxygen comment for parse that says it reads from
 * stdin, prints IFJcode26 to stdout, and returns our compiler error codes.
 */

/**
 * @brief Runs lexical, syntactic and semantic analysis on stdin and writes
 * IFJcode26 to stdout.
 *
 * @return 0 on success, or compiler error code (1, 2, 3, 4, 5, 6, 7, 10, 99)
 * on failure.
 */

int parse (void);

#endif // PARSER_H
