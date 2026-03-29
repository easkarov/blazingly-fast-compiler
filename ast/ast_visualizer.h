#ifndef AST_VISUALIZER_H
#define AST_VISUALIZER_H

#include "ast.h"
#include <stdio.h>

/**
 * Визуализирует AST в текстовом виде в указанный файл
 * @param node Корень AST
 * @param output Файл для вывода (например, stdout)
 */
void visualize_ast(ASTNode *node, FILE *output);

#endif /* AST_VISUALIZER_H */ 
