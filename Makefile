CC = gcc
CFLAGS = -Wall -g -Wno-unused-function
LOCAL_INCLUDES = -I. -Iast -Icompiler

FLEX = flex
BISON = bison
FLEX_FLAGS = 
BISON_FLAGS = -d

SRCS = main.c \
       ast/ast.c \
       compiler/risc_generator.c \
       ast/ast_visualizer.c \
       error_handler.c \
       parser/parser.tab.c \
       lexer/lex.yy.c

OBJS = $(SRCS:.c=.o)
TARGET = mcompiler

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ -lfl

%.o: %.c
	$(CC) $(CFLAGS) $(LOCAL_INCLUDES) -c $< -o $@

lexer/lex.yy.c: lexer/lexer.l
	$(FLEX) $(FLEX_FLAGS) -o $@ $<

parser/parser.tab.c parser/parser.tab.h: parser/parser.y
	$(BISON) $(BISON_FLAGS) -o parser/parser.tab.c $<

# Явные зависимости
main.o: parser/parser.tab.h error_handler.h ast/ast.h compiler/risc_generator.h
ast/ast.o: ast/ast.h
compiler/risc_generator.o: compiler/risc_generator.h ast/ast.h error_handler.h
ast/ast_visualizer.o: ast/ast_visualizer.h ast/ast.h
error_handler.o: error_handler.h
parser/parser.tab.o: parser/parser.tab.c
lexer/lex.yy.o: lexer/lex.yy.c

clean:
	rm -f $(OBJS) $(TARGET) parser/parser.tab.h parser/parser.tab.c lexer/lex.yy.c
