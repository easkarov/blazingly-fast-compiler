#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "risc_generator.h"
#include "../ast/ast.h"
#include "../error_handler.h"

extern int get_current_line(void);
extern int get_current_column(void);
extern const char* get_parser_filename(void);

typedef struct {
    char **output;
    size_t output_size;
    size_t output_capacity;
    
    struct Variable {
        char *name;
        char *type;
        int block_level;
        int address;
    } *variables;
    size_t var_count;
    size_t var_capacity;
    
    int temp_counter;
    int label_counter;
    int data_counter;
    int block_level;
    int memory_pos;
    int temp_string_pos;
    
    char current_file[256];
} RISCGenerator;

// Function prototypes
static void register_variable(RISCGenerator *gen, const char *name, const char *type);
static int get_variable_address(RISCGenerator *gen, const char *name);
static void process_variable_declaration(RISCGenerator *gen, ASTNode *node);
static void process_assignment(RISCGenerator *gen, ASTNode *node);
static void process_if_statement(RISCGenerator *gen, ASTNode *node);
static void process_while_loop(RISCGenerator *gen, ASTNode *node);
static void process_print(RISCGenerator *gen, ASTNode *node);
static void evaluate_expression(RISCGenerator *gen, ASTNode *node, const char *target_reg);
static int add_string_literal(RISCGenerator *gen, const char *str);
void process_concat(RISCGenerator *gen, ASTNode *node, const char  *target_reg);
static int concatenate_strings(RISCGenerator *gen, const char *reg1, const char *reg2);
static int is_string_variable(RISCGenerator *gen, const char *name);
static char *get_new_temp(RISCGenerator *gen);
static char *get_new_label(RISCGenerator *gen, const char *prefix);

static char current_filename[256] = "unknown";

void set_risc_generator_filename(const char *filename) {
    if (filename) {
        strncpy(current_filename, filename, sizeof(current_filename) - 1);
        current_filename[sizeof(current_filename) - 1] = '\0';
    } else {
        strcpy(current_filename, "unknown");
    }
}

static RISCGenerator *init_generator(const char *filename) {
    RISCGenerator *gen = (RISCGenerator *)malloc(sizeof(RISCGenerator));
    if (!gen) return NULL;
    
    gen->output = NULL;
    gen->output_size = 0;
    gen->output_capacity = 0;
    
    gen->variables = NULL;
    gen->var_count = 0;
    gen->var_capacity = 0;
    
    gen->temp_counter = 0;
    gen->label_counter = 0;
    gen->data_counter = 0;
    gen->block_level = 0;
    gen->memory_pos = 1000;
    gen->temp_string_pos = 2000;
    
    if (filename) {
        strncpy(gen->current_file, filename, sizeof(gen->current_file) - 1);
        gen->current_file[sizeof(gen->current_file) - 1] = '\0';
    } else {
        strcpy(gen->current_file, "unknown");
    }
    
    error_init();
    return gen;
}

static void free_generator(RISCGenerator *gen) {
    if (!gen) return;
    
    if (gen->output) {
        for (size_t i = 0; i < gen->output_size; i++) {
            free(gen->output[i]);
        }
        free(gen->output);
    }
    
    if (gen->variables) {
        for (size_t i = 0; i < gen->var_count; i++) {
            free(gen->variables[i].name);
            free(gen->variables[i].type);
        }
        free(gen->variables);
    }
    
    free(gen);
}

static void add_output(RISCGenerator *gen, const char *line) {
    if (!gen || !line) return;
    
    if (gen->output_size >= gen->output_capacity) {
        size_t new_capacity = gen->output_capacity == 0 ? 16 : gen->output_capacity * 2;
        char **new_output = (char **)realloc(gen->output, new_capacity * sizeof(char *));
        if (!new_output) return;
        gen->output = new_output;
        gen->output_capacity = new_capacity;
    }
    
    gen->output[gen->output_size] = strdup(line);
    if (!gen->output[gen->output_size]) return;
    gen->output_size++;
}


static void register_variable(RISCGenerator *gen, const char *name, const char *type) {
    if (!gen || !name || !type) return;
    
    // Check if variable already exists in current or outer scope
    for (size_t i = 0; i < gen->var_count; i++) {
        if (strcmp(gen->variables[i].name, name) == 0 && 
            gen->variables[i].block_level <= gen->block_level) {
            error_report(ERROR_REDECLARATION, get_current_line(), get_current_column(), 
                        gen->current_file, "Variable '%s' is already declared in this scope", name);
            return;
        }
    }
    
    if (gen->var_count >= gen->var_capacity) {
        size_t new_capacity = gen->var_capacity == 0 ? 8 : gen->var_capacity * 2;
        void *new_vars = realloc(gen->variables, new_capacity * sizeof(*gen->variables));
        if (!new_vars) return;
        gen->variables = new_vars;
        gen->var_capacity = new_capacity;
    }
    
    gen->variables[gen->var_count].name = strdup(name);
    gen->variables[gen->var_count].type = strdup(type);
    gen->variables[gen->var_count].block_level = gen->block_level;
    gen->variables[gen->var_count].address = gen->memory_pos++;
    gen->var_count++;
}

static int get_variable_address(RISCGenerator *gen, const char *name) {
    if (!gen || !name) return -1;
    
    int line = get_current_line();
    int column = get_current_column();
    
    // Find variable in current or outer scopes
    int found = -1;
    int highest_level = -1;
    
    for (size_t i = 0; i < gen->var_count; i++) {
        if (strcmp(gen->variables[i].name, name) == 0 && 
            gen->variables[i].block_level <= gen->block_level) {
            if (gen->variables[i].block_level > highest_level) {
                highest_level = gen->variables[i].block_level;
                found = i;
            }
        }
    }
    
    if (found == -1) {
        error_report(ERROR_UNDEFINED_VARIABLE, line, column, gen->current_file,
                   "Variable '%s' is not defined", name);
        return -1;
    }
    
    return gen->variables[found].address;
}

static char *get_new_temp(RISCGenerator *gen) {
    char temp_name[32];
    snprintf(temp_name, sizeof(temp_name), "__tmp%d", gen->temp_counter++);
    register_variable(gen, temp_name, "int");
    return strdup(temp_name);
}

static char *get_new_label(RISCGenerator *gen, const char *prefix) {
    char label_name[64];
    snprintf(label_name, sizeof(label_name), "__%s_%d", prefix, gen->label_counter++);
    return strdup(label_name);
}

static void process_variable_declaration(RISCGenerator *gen, ASTNode *node) {
    if (!gen || !node) return;
    
    const char *name = node->variable.name;
    const char *type = node->variable.var_type;
    
    register_variable(gen, name, type);
    
    char buffer[256];
    int var_addr = get_variable_address(gen, name);
    
    if (node->variable.initializer) {
        if (node->variable.initializer->type == NODE_LITERAL) {
            if (!error_check_type_compatibility(
                type,
                node->variable.initializer->literal.type,
                "=", get_current_line(), get_current_column(), gen->current_file
            )) {
                return;
            }
        }
        
        evaluate_expression(gen, node->variable.initializer, "x1");
        snprintf(buffer, sizeof(buffer), "li x2, %d", var_addr);
        add_output(gen, buffer);
        add_output(gen, "sw x2, 0, x1");
    } else {
        // Default initialization
        add_output(gen, "li x1, 0");
        snprintf(buffer, sizeof(buffer), "li x2, %d", var_addr);
        add_output(gen, buffer);
        add_output(gen, "sw x2, 0, x1");
    }
}



static void process_node(RISCGenerator *gen, ASTNode *node) {
    if (!gen || !node) {
        add_output(gen, "# Warning: NULL node detected!");
        return;
    }
    
    char buffer[1024];
    switch (node->type) {
        case NODE_PROGRAM:
            gen->block_level = 0;
            for (size_t i = 0; i < node->block.children.size; i++) {
                process_node(gen, node->block.children.items[i]);
            }
            break;
            
        case NODE_VARIABLE_DECLARATION:
            process_variable_declaration(gen, node);
            break;
            
        case NODE_ASSIGNMENT:
            process_assignment(gen, node);
            break;
            
        case NODE_IF_STATEMENT:
            process_if_statement(gen, node);
            break;
            
        case NODE_WHILE_LOOP:
            process_while_loop(gen, node);
            break;
            
        case NODE_BLOCK: {
            int prev_block_level = gen->block_level;
            gen->block_level++;
            
            for (size_t i = 0; i < node->block.children.size; i++) {
                process_node(gen, node->block.children.items[i]);
            }
            
            gen->block_level = prev_block_level;
            break;
        }
            
        case NODE_PRINT:
            process_print(gen, node);
            break;
            
        default:
            snprintf(buffer, sizeof(buffer), "Warning: Unknown node type %d", node->type);
            add_output(gen, buffer);
            break;
    }
}

static void evaluate_expression(RISCGenerator *gen, ASTNode *node, const char *target_reg) {
    char buffer[128];
    
    switch (node->type) {
        case NODE_BINARY_OPERATION: {
            char left_reg[8], right_reg[8];
            if (strcmp(target_reg, "x1") == 0) {
                strcpy(left_reg, "x3");
                strcpy(right_reg, "x4");
            } else {
                strcpy(left_reg, "x1");
                strcpy(right_reg, "x2");
            }
            
            evaluate_expression(gen, node->binary_op.left, left_reg);
            evaluate_expression(gen, node->binary_op.right, right_reg);
            
            const char *op = node->binary_op.op_type;
            snprintf(buffer, sizeof(buffer), "# %s", op);
            add_output(gen, buffer);
            
            if (strcmp(op, "+") == 0) {
                snprintf(buffer, sizeof(buffer), "add %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, "-") == 0) {
                snprintf(buffer, sizeof(buffer), "sub %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, "*") == 0) {
                snprintf(buffer, sizeof(buffer), "mul %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, "/") == 0) {
                snprintf(buffer, sizeof(buffer), "div %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, "%") == 0) {
                snprintf(buffer, sizeof(buffer), "rem %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, "<") == 0) {
                snprintf(buffer, sizeof(buffer), "slt %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, ">") == 0) {
                snprintf(buffer, sizeof(buffer), "slt %s, %s, %s", target_reg, right_reg, left_reg);
            } else if (strcmp(op, "==") == 0) {
                snprintf(buffer, sizeof(buffer), "seq %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, "!=") == 0) {
                snprintf(buffer, sizeof(buffer), "sne %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, "and") == 0) {
                snprintf(buffer, sizeof(buffer), "and %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, "or") == 0) {
                snprintf(buffer, sizeof(buffer), "or %s, %s, %s", target_reg, left_reg, right_reg);
            } else if (strcmp(op, ".") == 0) {
                process_concat(gen, node, target_reg);
                return;
            }
            add_output(gen, buffer);
            break;
        }
            
        case NODE_LITERAL:
            if (strcmp(node->literal.type, "int") == 0) {
                snprintf(buffer, sizeof(buffer), "li %s, %d", target_reg, node->literal.int_value);
            } else if (strcmp(node->literal.type, "string") == 0) {
                int str_id = add_string_literal(gen, node->literal.string_value);
                snprintf(buffer, sizeof(buffer), "li %s, %d", target_reg, str_id);
            }
            
            add_output(gen, buffer);
            break;
            
        case NODE_IDENTIFIER: {
            int var_addr = get_variable_address(gen, node->identifier.name);
            if (var_addr != -1) {
                snprintf(buffer, sizeof(buffer), "li x2, %d", var_addr);
                add_output(gen, buffer);
                add_output(gen, "lw x31, x2, 0");
                snprintf(buffer, sizeof(buffer), "add %s, x31, x0", target_reg);
                add_output(gen, buffer);
            }
            break;
        }
            
        default:
            snprintf(buffer, sizeof(buffer), "# Warning: Unknown expression type %d", node->type);
            add_output(gen, buffer);
            break;
    }
}

void process_concat(RISCGenerator *gen, ASTNode *node, const char *target_reg) {
    char buffer[128];
    evaluate_expression(gen, node->binary_op.left, "x5");
    evaluate_expression(gen, node->binary_op.right, "x6");
    int new_addr = concatenate_strings(gen, "x5", "x6");
    snprintf(buffer, sizeof(buffer), "li %s, %d", target_reg, new_addr);
    add_output(gen, buffer);
}

static int concatenate_strings(RISCGenerator *gen, const char *reg1, const char *reg2) {
    char buffer[128];
    int result_addr = gen->memory_pos;
    char* first_loop_label = get_new_label(gen, "copy_first");
    char* second_loop_label = get_new_label(gen, "copy_second");
    char* first_done_label = get_new_label(gen, "first_done");
    char* second_done_label = get_new_label(gen, "second_done");
    add_output(gen, "# String concatenation");
    snprintf(buffer, sizeof(buffer), "add x3, %s, x0", reg1);
    add_output(gen, buffer);
    snprintf(buffer, sizeof(buffer), "add x4, %s, x0", reg2);
    add_output(gen, buffer);
    add_output(gen, "# Copy first string");
    snprintf(buffer, sizeof(buffer), "li x2, %d", result_addr);
    add_output(gen, buffer);
    snprintf(buffer, sizeof(buffer), "%s:", first_loop_label);
    add_output(gen, buffer);
    add_output(gen, "lw x1, x3, 0");
    add_output(gen, "sw x2, 0, x1");
    add_output(gen, "addi x2, x2, 1");
    add_output(gen, "addi x3, x3, 1");
    snprintf(buffer, sizeof(buffer), "lw x1, x3, 0");
    add_output(gen, buffer);
    snprintf(buffer, sizeof(buffer), "bne x1, x0, %s", first_loop_label);
    add_output(gen, buffer);
    snprintf(buffer, sizeof(buffer), "%s:", first_done_label);
    add_output(gen, buffer);
    snprintf(buffer, sizeof(buffer), "%s:", second_loop_label);
    add_output(gen, buffer);
    add_output(gen, "lw x1, x4, 0");
    add_output(gen, "sw x2, 0, x1");
    snprintf(buffer, sizeof(buffer), "beq x1, x0, %s", second_done_label);
    add_output(gen, buffer);
    add_output(gen, "addi x2, x2, 1");
    add_output(gen, "addi x4, x4, 1");
    snprintf(buffer, sizeof(buffer), "jal x0, %s", second_loop_label);
    add_output(gen, buffer);
    snprintf(buffer, sizeof(buffer), "%s:", second_done_label);
    add_output(gen, buffer);
    gen->memory_pos = result_addr + 100;
    free(first_loop_label);
    free(second_loop_label);
    free(first_done_label);
    free(second_done_label);
    return result_addr;
}

static int add_string_literal(RISCGenerator *gen, const char *str) {
    if (!str) return -1;
    int str_addr = gen->memory_pos;
    char buffer[128];
    const char *start = str;
    if (*start == '"') start++;
    snprintf(buffer, sizeof(buffer), "li x2, %d", str_addr);
    add_output(gen, buffer);
    for (const char *p = start; *p && *p != '"'; p++) {
        snprintf(buffer, sizeof(buffer), "li x1, %d", *p);
        add_output(gen, buffer);
        add_output(gen, "sw x2, 0, x1");
        add_output(gen, "addi x2, x2, 1");
    }
    add_output(gen, "li x1, 0");
    add_output(gen, "sw x2, 0, x1");
    gen->memory_pos = str_addr + strlen(str) + 10;
    return str_addr;
}

static int is_string_variable(RISCGenerator *gen, const char *name) {
    for (size_t i = 0; i < gen->var_count; i++) {
        if (strcmp(gen->variables[i].name, name) == 0) {
            return strcmp(gen->variables[i].type, "string") == 0;
        }
    }
    return 0;
}

static void process_assignment(RISCGenerator *gen, ASTNode *node) {
    if (!gen || !node) return;
    
    const char *target = node->assignment.target;
    int var_addr = get_variable_address(gen, target);
    if (var_addr == -1) return;
    
    char buffer[128];
    evaluate_expression(gen, node->assignment.value, "x1");
    snprintf(buffer, sizeof(buffer), "li x2, %d", var_addr);
    add_output(gen, buffer);
    add_output(gen, "sw x2, 0, x1");
}

static void process_print(RISCGenerator *gen, ASTNode *node) {
    if (!gen || !node || !node->print.expression) {
        add_output(gen, "# Warning: Invalid print statement");
        return;
    }
    add_output(gen, "# Print (");
    
    char buffer[128];
    evaluate_expression(gen, node->print.expression, "x1");
    
    add_output(gen, "# )");
    
    if ((node->print.expression->type == NODE_LITERAL && 
         strcmp(node->print.expression->literal.type, "string") == 0) ||
        (node->print.expression->type == NODE_IDENTIFIER && 
         is_string_variable(gen, node->print.expression->identifier.name))) {
        // String printing
        char *print_loop_label = get_new_label(gen, "print_loop");
        char *print_done_label = get_new_label(gen, "print_done");
        
        snprintf(buffer, sizeof(buffer), "%s:", print_loop_label);
        add_output(gen, buffer);
        add_output(gen, "lw x2, x1, 0");
        snprintf(buffer, sizeof(buffer), "beq x2, x0, %s", print_done_label);
        add_output(gen, buffer);
        add_output(gen, "ewrite x2");
        add_output(gen, "addi x1, x1, 1");
        snprintf(buffer, sizeof(buffer), "jal x0, %s", print_loop_label);
        add_output(gen, buffer);
        snprintf(buffer, sizeof(buffer), "%s:", print_done_label);
        add_output(gen, buffer);
        
        free(print_loop_label);
        free(print_done_label);
    } else {
        // Integer printing
        add_output(gen, "addi x10, x0, 10");
        add_output(gen, "addi x11, x0, 1023");
        add_output(gen, "addi x12, x1, 0");
        add_output(gen, "addi x13, x0, 0");
        add_output(gen, "addi x14, x11, 0");
        
        char *producer_loop_label = get_new_label(gen, "producer_loop");
        char *after_minus_label = get_new_label(gen, "after_minus");
        
        snprintf(buffer, sizeof(buffer), "bge x12, x0, %s", producer_loop_label);
        add_output(gen, buffer);
        add_output(gen, "addi x13, x0, 1");
        add_output(gen, "sub x12, x0, x12");
        
        snprintf(buffer, sizeof(buffer), "%s:", producer_loop_label);
        add_output(gen, buffer);
        add_output(gen, "div x15, x12, x10");
        add_output(gen, "rem x16, x12, x10");
        add_output(gen, "addi x31, x16, 48");
        add_output(gen, "sw x14, 0, x31");
        add_output(gen, "addi x14, x14, -1");
        add_output(gen, "addi x12, x15, 0");
        snprintf(buffer, sizeof(buffer), "bne x12, x0, %s", producer_loop_label);
        add_output(gen, buffer);
        
        snprintf(buffer, sizeof(buffer), "beq x13, x0, %s", after_minus_label);
        add_output(gen, buffer);
        add_output(gen, "addi x31, x0, 45");
        add_output(gen, "ewrite x31");
        
        snprintf(buffer, sizeof(buffer), "%s:", after_minus_label);
        add_output(gen, buffer);
        add_output(gen, "addi x14, x14, 1");
        add_output(gen, "lw x31, x14, 0");
        
        add_output(gen, "ewrite x31");
        snprintf(buffer, sizeof(buffer), "bne x14, x11, %s", after_minus_label);
        add_output(gen, buffer);
        
        free(producer_loop_label);
        free(after_minus_label);
    }
    
    add_output(gen, "li x2, 10");
    add_output(gen, "ewrite x2");
}

static void process_if_statement(RISCGenerator *gen, ASTNode *node) {
    if (!gen || !node) return;
    char buffer[256];
    char *else_label = get_new_label(gen, "else");
    char *end_label = get_new_label(gen, "endif");
    
    evaluate_expression(gen, node->if_stmt.condition, "x1");
    snprintf(buffer, sizeof(buffer), "beq x1, x0, %s", else_label);
    add_output(gen, buffer);
    
    int prev_block_level = gen->block_level;
    gen->block_level++;
    process_node(gen, node->if_stmt.then_branch);
    gen->block_level = prev_block_level;
    
    snprintf(buffer, sizeof(buffer), "jal x0, %s", end_label);
    add_output(gen, buffer);
    snprintf(buffer, sizeof(buffer), "%s:", else_label);
    add_output(gen, buffer);
    
    if (node->if_stmt.else_branch) {
        int prev_block_level_else = gen->block_level;
        gen->block_level++;
        process_node(gen, node->if_stmt.else_branch);
        gen->block_level = prev_block_level_else;
    }
    
    snprintf(buffer, sizeof(buffer), "%s:", end_label);
    add_output(gen, buffer);
    
    free(else_label);
    free(end_label);
}

static void process_while_loop(RISCGenerator *gen, ASTNode *node) {
    if (!gen || !node) return;
    
    char buffer[256];
    char *loop_label = get_new_label(gen, "while");
    char *end_label = get_new_label(gen, "endwhile");
    
    snprintf(buffer, sizeof(buffer), "%s:", loop_label);
    add_output(gen, buffer);
    
    evaluate_expression(gen, node->while_loop.condition, "x1");
    snprintf(buffer, sizeof(buffer), "beq x1, x0, %s", end_label);
    add_output(gen, buffer);
    
    int prev_block_level = gen->block_level;
    gen->block_level++;
    process_node(gen, node->while_loop.body);
    gen->block_level = prev_block_level;
    
    snprintf(buffer, sizeof(buffer), "jal x0, %s", loop_label);
    add_output(gen, buffer);
    snprintf(buffer, sizeof(buffer), "%s:", end_label);
    add_output(gen, buffer);
    
    free(loop_label);
    free(end_label);
}

char *generate_risc_code(ASTNode *ast_root) {
    if (!ast_root) return NULL;
    if (error_is_critical()) {
        fprintf(stderr, "Critical errors found. Code generation aborted.\n");
        return NULL;
    }
    
    RISCGenerator *gen = init_generator(current_filename);
    if (!gen) return NULL;
    
    process_node(gen, ast_root);
    
    if (error_is_critical()) {
        fprintf(stderr, "Critical errors found during code generation. Output aborted.\n");
        free_generator(gen);
        return NULL;
    }
    
    add_output(gen, "ebreak");
    
    size_t total_length = 0;
    for (size_t i = 0; i < gen->output_size; i++) {
        total_length += strlen(gen->output[i]) + 1;
    }
    
    char *result = (char *)malloc(total_length + 1);
    if (!result) {
        free_generator(gen);
        return NULL;
    }
    
    result[0] = '\0';
    for (size_t i = 0; i < gen->output_size; i++) {
        strcat(result, gen->output[i]);
        strcat(result, "\n");
    }
    
    free_generator(gen);
    return result;
}

void free_risc_code(char *code) {
    free(code);
}

