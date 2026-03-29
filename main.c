#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "ast/ast.h"
#include "compiler/risc_generator.h"
#include "ast/ast_visualizer.h"
#include "error_handler.h"

extern int parser_init(const char *filename);
extern ASTNode *get_ast_root();

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Использование: %s <файл> [опции]\n", argv[0]);
        fprintf(stderr, "Опции:\n");
        fprintf(stderr, " -ast Показать AST\n");
        return 1;
    }
    
    const char *filename = argv[1];
    bool show_ast = false;
    
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "-ast") == 0) {
            show_ast = true;
        } 
        else {
            fprintf(stderr, "Неизвестная опция: %s\n", argv[i]);
            return 1;
        }
    }
    
    error_init();
    
    if (parser_init(filename) != 0) {
        fprintf(stderr, "Ошибка при разборе файла %s\n", filename);
        error_free();
        return 1;
    }
    
    ASTNode *ast_root = get_ast_root();
    if (!ast_root) {
        fprintf(stderr, "Не удалось построить AST для файла %s\n", filename);
        error_free();
        return 1;
    }

    if (show_ast) {
        printf("# AST:\n");
        visualize_ast(ast_root, stdout);
        printf("\n");
        return 0;
    }

    if (error_has_errors()) {
        fprintf(stderr, "\nКомпиляция прервана из-за ошибок.\n");
        error_print_all(stderr);
        error_free();
        return 1;
    }

    set_risc_generator_filename(filename);
    char *risc_code = generate_risc_code(ast_root);
    
    if (!risc_code) {
        fprintf(stderr, "Ошибка генерации RISC кода\n");
        error_free();
        return 1;
    }

    printf("# @easkarov x @dts256 compiler\n%s\n", risc_code);

    free_risc_code(risc_code);
    error_free();
    return 0;
}
