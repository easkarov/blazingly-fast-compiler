%{
#include "../ast/ast.h"
#include "../parser/parser.tab.h" 
#include <string.h>

int line_num = 1;
int column_num = 1;
char current_line[1024] = "";
int line_len = 0;

void update_column() {
    column_num += yyleng;
}

void update_line() {
    line_num++;
    column_num = 1;
}

void get_token_position(int *line, int *column) {
    if (line) *line = line_num;
    if (column) *column = column_num;
}

int get_current_line() { return line_num; }
int get_current_column() { return column_num; }
%}

%x COMMENT

%%

"if"                  { update_column(); return IF; }
"else"                { update_column(); return ELSE; }
"while"               { update_column(); return WHILE; }
"var"                 { update_column(); return VAR; }
"true"                { update_column(); yylval.ival = 1; return INT_LITERAL; }
"false"               { update_column(); yylval.ival = 0; return INT_LITERAL; }

"&&"                  {update_column(); return AND; }
"||"                  {update_column(); return OR; }

"int"                 { update_column(); return INT; }
"string"              { update_column(); return STRING; }
"boolean"             { update_column(); return INT; }

"print"             { update_column(); return PRINT; }

"=="                  { update_column(); yylval.sval = strdup(yytext); return COMPARE; }
"!="                  { update_column(); yylval.sval = strdup(yytext); return COMPARE; }
"<="                  { update_column(); yylval.sval = strdup(yytext); return COMPARE; }
">="                  { update_column(); yylval.sval = strdup(yytext); return COMPARE; }
"<"                   { update_column(); yylval.sval = strdup(yytext); return COMPARE; }
">"                   { update_column(); yylval.sval = strdup(yytext); return COMPARE; }

"+"                   { update_column(); return '+'; }
"-"                   { update_column(); return '-'; }
"*"                   { update_column(); return '*'; }
"/"                   { update_column(); return '/'; }
"%"                   { update_column(); return '%'; }
"="                   { update_column(); return '='; }
"."                   { update_column(); return '.'; }

"("                   { update_column(); return '('; }
")"                   { update_column(); return ')'; }
"{"                   { update_column(); return '{'; }
"}"                   { update_column(); return '}'; }
";"                   { update_column(); return ';'; }
":"                   { update_column(); return ':'; }
","                   { update_column(); return ','; }


[0-9]+                { update_column(); yylval.ival = atoi(yytext); return INT_LITERAL; }
\"[^\"]*\"            { update_column(); yylval.sval = strdup(yytext); return STRING_LITERAL; }

[a-zA-Z_][a-zA-Z0-9_]* { update_column(); yylval.sval = strdup(yytext); return IDENTIFIER; }

[ \t]+                { update_column(); }
[\r]                  { column_num = 1; }
[\n]                  { update_line(); }

"//".*                { update_column(); }
"/*"                  { update_column(); BEGIN(COMMENT); }
<COMMENT>"*/"         { update_column(); BEGIN(INITIAL); }
<COMMENT>.            { update_column(); }
<COMMENT>\n           { update_line(); }

.                     { update_column(); return UNKNOWN;}

%%

int yywrap(void) {
    return 1;
}
