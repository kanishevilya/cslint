#define _POSIX_C_SOURCE 200809L

#include "ir/cfg_dot.h"

#include <stdlib.h>

#include "ir/cfg.h"

static void write_escaped(FILE *out, const char *text, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        char c = text[i];
        if (c == '"' || c == '\\')
            fputc('\\', out);
        if (c == '\n')
            fputs("\\l", out);
        else
            fputc(c, out);
    }
}

static void write_instr(FILE *out, const IrFunction *fn, const IrInstr *instr)
{
    char *buffer = NULL;
    size_t size = 0;
    FILE *mem = open_memstream(&buffer, &size);
    if (mem == NULL)
        return;
    ir_print_instr(mem, fn, instr);
    fclose(mem);
    write_escaped(out, buffer, size);
    fputs("\\l", out);
    free(buffer);
}

static void write_block(FILE *out, const IrFunction *fn, const BasicBlock *block, bool reachable,
                        int cluster)
{
    fprintf(out, "    f%d_bb%d [label=\"bb%d [%s]\\l", cluster, block->id, block->id,
            block->label ? block->label : "");
    for (size_t i = 0; i < block->instrs.len; i++)
        write_instr(out, fn, block->instrs.items[i]);
    fputc('"', out);
    if (block == fn->entry || block == fn->exit)
        fputs(", style=\"rounded,bold\"", out);
    if (!reachable)
        fputs(", style=filled, fillcolor=\"#e0e0e0\", fontcolor=\"#707070\"", out);
    fputs("];\n", out);
}

static void write_edge(FILE *out, int cluster, const BasicBlock *from, const BasicBlock *to,
                       const char *label, const char *color)
{
    fprintf(out, "    f%d_bb%d -> f%d_bb%d", cluster, from->id, cluster, to->id);
    if (label != NULL)
        fprintf(out, " [label=\"%s\", color=\"%s\", fontcolor=\"%s\"]", label, color, color);
    fputs(";\n", out);
}

static void write_edges(FILE *out, const IrFunction *fn, const BasicBlock *block, int cluster)
{
    const IrInstr *term = ir_terminator(block);
    if (term == NULL)
        return;
    switch (term->op) {
    case IR_JUMP:
        write_edge(out, cluster, block, term->targets[0], NULL, NULL);
        break;
    case IR_BRANCH:
        write_edge(out, cluster, block, term->targets[0], "T", "#2e7d32");
        write_edge(out, cluster, block, term->targets[1], "F", "#c62828");
        break;
    case IR_SWITCH:
        for (size_t i = 0; i < term->cases.len; i++) {
            const SwitchCase *c = &term->cases.items[i];
            char label[48];
            if (c->value_known)
                snprintf(label, sizeof(label), "case %lld", c->value);
            else
                snprintf(label, sizeof(label), "case ?");
            write_edge(out, cluster, block, c->target, label, "#1565c0");
        }
        write_edge(out, cluster, block, term->default_target, "default", "#1565c0");
        break;
    case IR_RETURN:
        write_edge(out, cluster, block, fn->exit, NULL, NULL);
        break;
    default:
        break;
    }
}

void cfg_write_dot_function(FILE *out, const IrFunction *fn, int cluster, Arena *arena)
{
    bool *reachable = cfg_reachable_blocks(fn, arena);
    fprintf(out, "  subgraph cluster_%d {\n", cluster);
    fprintf(out, "    label=\"%s\";\n", fn->name);
    fputs("    node [shape=box, fontname=\"monospace\", fontsize=10];\n", out);
    for (size_t i = 0; i < fn->blocks.len; i++) {
        const BasicBlock *block = fn->blocks.items[i];
        write_block(out, fn, block, reachable[block->id], cluster);
    }
    for (size_t i = 0; i < fn->blocks.len; i++)
        write_edges(out, fn, fn->blocks.items[i], cluster);
    fputs("  }\n", out);
}

void cfg_write_dot_begin(FILE *out)
{
    fputs("digraph cslint {\n", out);
    fputs("  graph [fontname=\"sans-serif\", labeljust=l];\n", out);
    fputs("  edge [fontname=\"sans-serif\", fontsize=10];\n", out);
}

void cfg_write_dot_end(FILE *out)
{
    fputs("}\n", out);
}
