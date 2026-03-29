%{
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "../ast/ast.h"


extern int yylex();
extern int yyparse();
extern void yyerror(const char* s);
extern FILE* yyin;

extern int get_current_line(void);
extern int get_current_column(void);
extern void get_token_position(int *line, int *column);


static char current_filename[256] = "";


void set_parser_filename(const char* filename) {
    if (filename) {
        strncpy(current_filename, filename, sizeof(current_filename) - 1);
        current_filename[sizeof(current_filename) - 1] = '\0';
    } else {
        strcpy(current_filename, "unknown");
    }
}

const char* get_parser_filename(void) {
    return current_filename;
}

extern ASTNode* ast_root;
%}


%union{
   int ival;
   char* sval;
   ASTNode* node;
}

%token <ival> INT_LITERAL
%token <sval> IDENTIFIER STRING_LITERAL COMPARE

%token IF ELSE WHILE VAR
%token PRINT
%token AND OR
%token INT STRING
%token UNKNOWN

%type <node> program operation_list operation declaration
%type <node> expr print_opr if_opr while_opr block_stmt
%type <node> assignment

%right '='
%left OR
%left AND
%left COMPARE
%left '+' '-'
%left '*' '/' '%'
%left '.'

%start program

%%

program
    : operation_list  { ast_root = $1; }
    ;

operation_list
    : operation_list operation 
    { 
        $$ = $1; 
        if ($2) { add_child($$, $2); }
    }
    | operation 
    { 
        $$ = create_program_node(); 
        if ($1) { add_child($$, $1); }
    }
    ;

operation
    : declaration ';'    { $$ = $1; }
    | assignment ';'     { $$ = $1; }
    | print_opr ';'      { $$ = $1; }
    | if_opr             { $$ = $1; }
    | while_opr          { $$ = $1; }
    | block_stmt         { $$ = $1; }
    ;

declaration
    :  VAR IDENTIFIER  ':' INT '=' expr
    { 
        $$ = create_variable_declaration_with_init($2, "int", $6);
        free($2);
    }
    | VAR IDENTIFIER  ':' STRING '=' expr
    { 
        $$ = create_variable_declaration_with_init($2, "string", $6);
        free($2);
    }
    ;

assignment
    : IDENTIFIER '=' expr 
    { 
        $$ = create_assignment_node($1, $3);
        free($1);
    }
    ;

print_opr
    : PRINT '(' expr ')'
    { 
        $$ = create_print_node($3);
    }
    ;

if_opr
    : IF '(' expr ')' operation
    { 
        $$ = create_if_node($3, $5, NULL);
    }
    | IF '(' expr ')' operation ELSE operation
    { 
        $$ = create_if_node($3, $5, $7);
    }
    ;

while_opr
    : WHILE '(' expr ')' operation
    { 
        $$ = create_while_node($3, $5);
    }
    ;

block_stmt
    : '{' operation_list '}'
    { 
        $$ = create_block_node();
        // Копируем дочерние узлы из operation_list в block
        if ($2 && ($2->type == NODE_PROGRAM || $2->type == NODE_BLOCK)) {
            NodeList* children = &$2->block.children;
            for (size_t i = 0; i < children->size; i++) {
                add_child($$, children->items[i]);
            }
            // Очищаем родительский узел, но не его детей (они теперь принадлежат новому блоку)
            children->size = 0;
            free_node($2);
        }
    }
    ;

expr
    : expr '+' expr
    { 
        $$ = create_binary_operation("+", $1, $3);
    }
    | expr '-' expr
    { 
        $$ = create_binary_operation("-", $1, $3);
    }
    | expr '*' expr
    { 
        $$ = create_binary_operation("*", $1, $3);
    }
    | expr '/' expr
    { 
        $$ = create_binary_operation("/", $1, $3);
    }
    | expr '%' expr
    { 
        $$ = create_binary_operation("%", $1, $3);
    }
    | expr '.' expr
    { 
        $$ = create_binary_operation(".", $1, $3);
    }
    | expr COMPARE expr
    { 
        $$ = create_binary_operation($2, $1, $3);
        free($2);
    }
    | expr AND expr
    { 
        $$ = create_binary_operation("and", $1, $3);
    }
    | expr OR expr
    { 
        $$ = create_binary_operation("or", $1, $3);
    }
    | '(' expr ')'
    { 
        $$ = $2;
    }
    | INT_LITERAL
    { 
        $$ = create_literal_int($1);
    }
    | STRING_LITERAL
    { 
        $$ = create_literal_string($1);
        free($1);
    }
    | IDENTIFIER
    { 
        $$ = create_identifier_node($1);
        free($1);
    }
    ;

%%

void yyerror(const char* s) {
    fprintf(stderr, "Ошибка при парсинге на %s:%d:%d: %s\n", 
            current_filename, get_current_line(), get_current_column(), s);
    exit(1);
}

int parser_init(const char* filename) {
    FILE* input_file = fopen(filename, "r");
    if (!input_file) {
        fprintf(stderr, "Не открыть файл: %s\n", filename);
        return 1;
    }
    yyin = input_file;
    
    set_parser_filename(filename);
    
    yyparse();
    
    fclose(input_file);
    
    return 0;
}

ASTNode* get_ast_root() {
    return ast_root;
}

