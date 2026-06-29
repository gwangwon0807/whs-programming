#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "json_c.c"

#define MAX_FUNC 100
#define MAX_ARG 20
#define MAX_NAME 64
#define MAX_TYPE 64

typedef struct {
    char arg_type[MAX_TYPE];
    char arg_name[MAX_NAME];
} FuncArg;

typedef struct {
    char func_type[MAX_TYPE];
    char func_name[MAX_NAME];
    FuncArg args[MAX_ARG];
    int arg_count;
    int is_definition;
    int if_count;
} FuncInfo;

char *read_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    long size;
    char *buf;

    if (!fp) return NULL;

    fseek(fp, 0, SEEK_END);
    size = ftell(fp);
    rewind(fp);

    buf = (char *)malloc(size + 1);
    if (!buf) {
        fclose(fp);
        return NULL;
    }

    fread(buf, 1, size, fp);
    buf[size] = '\0';
    fclose(fp);
    return buf;
}

void safe_copy(char *dst, const char *src, int size)
{
    if (!src) src = "";
    strncpy(dst, src, size - 1);
    dst[size - 1] = '\0';
}

void append_text(char *dst, const char *src, int size)
{
    int len;

    if (!src) return;

    len = (int)strlen(dst);
    if (len >= size - 1) return;

    strncat(dst, src, size - len - 1);
}

void get_base_type(json_value v, char *out, int out_size)
{
    char *nodetype;
    int i;
    json_value names;

    if (v.type != JSON_OBJECT) return;

    nodetype = json_get_string(json_get(v, "_nodetype"));
    if (!nodetype) return;

    if (strcmp(nodetype, "IdentifierType") == 0) {
        names = json_get(v, "names");
        for (i = 0; i < json_len(names); i++) {
            if (i > 0) append_text(out, " ", out_size);
            append_text(out, json_get_string(json_get(names, i)), out_size);
        }
        return;
    }

    if (strcmp(nodetype, "TypeDecl") == 0 ||
        strcmp(nodetype, "PtrDecl") == 0) {
        get_base_type(json_get(v, "type"), out, out_size);
    }
}

void build_type_string(json_value v, char *out, int out_size)
{
    char *nodetype;

    if (v.type != JSON_OBJECT) return;

    nodetype = json_get_string(json_get(v, "_nodetype"));
    if (!nodetype) return;

    if (strcmp(nodetype, "PtrDecl") == 0) {
        build_type_string(json_get(v, "type"), out, out_size);
        append_text(out, "*", out_size);
        return;
    }

    if (strcmp(nodetype, "TypeDecl") == 0) {
        build_type_string(json_get(v, "type"), out, out_size);
        return;
    }

    if (strcmp(nodetype, "IdentifierType") == 0) {
        get_base_type(v, out, out_size);
    }
}

void add_arg(FuncInfo *func, const char *type, const char *name)
{
    if (func->arg_count >= MAX_ARG) return;

    safe_copy(func->args[func->arg_count].arg_type, type, MAX_TYPE);
    safe_copy(func->args[func->arg_count].arg_name, name, MAX_NAME);
    func->arg_count++;
}

void parse_param(json_value param, FuncInfo *func)
{
    char type[MAX_TYPE] = "";
    char *nodetype;
    char *name = "";

    if (param.type != JSON_OBJECT) return;

    nodetype = json_get_string(json_get(param, "_nodetype"));
    if (!nodetype) return;

    if (strcmp(nodetype, "Decl") == 0) {
        name = json_get_string(json_get(param, "name"));
        build_type_string(json_get(param, "type"), type, MAX_TYPE);
    } else if (strcmp(nodetype, "Typename") == 0) {
        build_type_string(json_get(param, "type"), type, MAX_TYPE);
    } else {
        return;
    }

    if (strcmp(type, "void") == 0 && (!name || name[0] == '\0')) return;
    add_arg(func, type, name);
}

int count_if_nodes(json_value v)
{
    int i;
    int count = 0;
    char *nodetype;

    if (v.type == JSON_OBJECT) {
        json_object *obj = (json_object *)v.value;

        nodetype = json_get_string(json_get(v, "_nodetype"));
        if (nodetype && strcmp(nodetype, "If") == 0) {
            count++;
        }

        for (i = 0; i <= obj->last_index; i++) {
            count += count_if_nodes(obj->values[i]);
        }
    } else if (v.type == JSON_ARRAY) {
        json_array *arr = (json_array *)v.value;

        for (i = 0; i <= arr->last_index; i++) {
            count += count_if_nodes(arr->values[i]);
        }
    }

    return count;
}

void fill_func_info(json_value decl, FuncInfo *func, int is_definition)
{
    json_value func_decl;
    json_value args;
    char *func_name;
    int i;

    memset(func, 0, sizeof(*func));
    func->is_definition = is_definition;

    func_name = json_get_string(json_get(decl, "name"));
    safe_copy(func->func_name, func_name, MAX_NAME);

    func_decl = json_get(decl, "type");
    build_type_string(json_get(func_decl, "type"), func->func_type, MAX_TYPE);

    args = json_get(func_decl, "args");
    if (args.type != JSON_OBJECT) return;

    args = json_get(args, "params");
    if (args.type != JSON_ARRAY) return;

    for (i = 0; i < json_len(args); i++) {
        parse_param(json_get(args, i), func);
    }
}

int same_func(const FuncInfo *a, const FuncInfo *b)
{
    int i;

    if (strcmp(a->func_name, b->func_name) != 0) return 0;
    if (strcmp(a->func_type, b->func_type) != 0) return 0;
    if (a->arg_count != b->arg_count) return 0;

    for (i = 0; i < a->arg_count; i++) {
        if (strcmp(a->args[i].arg_type, b->args[i].arg_type) != 0) return 0;
        if (strcmp(a->args[i].arg_name, b->args[i].arg_name) != 0) return 0;
    }

    return 1;
}

void add_func(FuncInfo funcs[], int *func_count, const FuncInfo *candidate)
{
    int i;

    for (i = 0; i < *func_count; i++) {
        if (!same_func(&funcs[i], candidate)) continue;
        if (candidate->is_definition) funcs[i].is_definition = 1;
        return;
    }

    if (*func_count >= MAX_FUNC) return;
    funcs[*func_count] = *candidate;
    (*func_count)++;
}

void assemble_func(json_value v, FuncInfo funcs[], int *func_count)
{
    int i;
    char *nodetype;

    if (v.type == JSON_OBJECT) {
        json_object *obj = (json_object *)v.value;
        FuncInfo temp;
        json_value decl;
        json_value type_node;
        char *type_nodetype;

        nodetype = json_get_string(json_get(v, "_nodetype"));

        if (nodetype && strcmp(nodetype, "FuncDef") == 0) {
            decl = json_get(v, "decl");
            fill_func_info(decl, &temp, 1);
            temp.if_count = count_if_nodes(json_get(v, "body"));
            add_func(funcs, func_count, &temp);
        } else if (nodetype && strcmp(nodetype, "Decl") == 0) {
            type_node = json_get(v, "type");
            type_nodetype = json_get_string(json_get(type_node, "_nodetype"));
            if (type_nodetype && strcmp(type_nodetype, "FuncDecl") == 0) {
                fill_func_info(v, &temp, 0);
                add_func(funcs, func_count, &temp);
            }
        }

        for (i = 0; i <= obj->last_index; i++) {
            assemble_func(obj->values[i], funcs, func_count);
        }
    } else if (v.type == JSON_ARRAY) {
        json_array *arr = (json_array *)v.value;
        for (i = 0; i <= arr->last_index; i++) {
            assemble_func(arr->values[i], funcs, func_count);
        }
    }
}

void print_func(const FuncInfo funcs[], int func_count)
{
    int i;
    int j;

    for (i = 0; i < func_count; i++) {
        printf("%s %s(", funcs[i].func_type, funcs[i].func_name);

        for (j = 0; j < funcs[i].arg_count; j++) {
            if (j > 0) printf(", ");
            printf("%s", funcs[i].args[j].arg_type);
            if (funcs[i].args[j].arg_name[0] != '\0') {
                printf(" %s", funcs[i].args[j].arg_name);
            }
        }

        printf(")");
        if (funcs[i].is_definition) {
            printf(" [definition, if=%d]", funcs[i].if_count);
        } else {
            printf(" [declaration, if=%d]", funcs[i].if_count);
        }
        printf("\n");
    }
}

int main(void)
{
    char *text = read_file("ast.json");
    json_value root;
    FuncInfo funcs[MAX_FUNC];
    int func_count = 0;

    if (!text) {
        printf("file open error\n");
        return 1;
    }

    root = json_create(text);
    assemble_func(root, funcs, &func_count);
    print_func(funcs, func_count);

    json_free(root);
    free(text);
    return 0;
}
