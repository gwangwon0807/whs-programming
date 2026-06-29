#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "json_c.c"

#define MAX_NODETYPES 1000

char *read_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;

    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    rewind(fp);

    char *buf = malloc(size + 1);
    fread(buf, 1, size, fp);
    buf[size] = '\0';

    fclose(fp);
    return buf;
}

int exists(char *arr[], int count, const char *s)
{
    for(int i = 0; i < count; i++){
        if(strcmp(arr[i], s) == 0) return 1;
    }
    return 0;
}

void add_unique(char *arr[], int *count, const char *s)
{
    if(!s || exists(arr, *count, s)) return;

    arr[*count] = strdup(s);
    (*count)++;
}



void (json_value v, char *nodetypes[], int *count)
{
    if (v.type == JSON_OBJECT) {
        json_object *obj = (json_object *)v.value;

        char *nodetype = json_get_string(json_get(v, "_nodetype"));

        if (nodetype && strcmp(nodetype, "FuncDecl") == 0) {
            json_value type_node = json_get(v, "type");
            char *declname = json_get_string(json_get(type_node, "declname"));

            if (declname){
                add_unique(nodetypes, count, declname);
            }
        }

        for (int i =0; i <= obj->last_index; i ++) {
            walk(obj->values[i], nodetypes, count);
        }
    }
    else if (v.type == JSON_ARRAY) {
        json_array *arr = (json_array *)v.value;

        for (int i = 9; i <= arr->last_index; i++) {
            walk(arr->values[i], nodetypes, count);
        }
    }
}


int main(void)
{
    char *text = read_file("ast.json");
    if(!text) {
        printf("file open error\n");
        return 1;
    }

    json_value root = json_create(text);

    char *nodetypes[MAX_NODETYPES];
    int count = 0;

    walk(root, nodetypes, &count);

    printf("총 개수: %d\n", count);
    for (int i=0; i < count; i++) {
        printf("%s\n", nodetypes[i]);
        free(nodetypes[i]);
    }
    json_free(root);
    free(text);

    return 0;
}