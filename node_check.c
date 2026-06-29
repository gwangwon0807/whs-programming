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
    for (int i = 0; i < count; i++) {
        if (strcmp(arr[i], s) == 0)
            return 1;
    }
    return 0;
}

void add_unique(char *arr[], int *count, const char *s)
{
    if (!s || exists(arr, *count, s)) return;

    arr[*count] = strdup(s);
    (*count)++;
}

void walk(json_value v, char *nodetypes[], int *count)
{
    if (v.type == JSON_OBJECT) {
        json_object *obj = (json_object *)v.value;

        for (int i = 0; i <= obj->last_index; i++) {
            if (strcmp(obj->keys[i], "_nodetype") == 0 &&
                obj->values[i].type == JSON_STRING) {
                add_unique(nodetypes, count, obj->values[i].value);
            }

            walk(obj->values[i], nodetypes, count);
        }
    }
    else if (v.type == JSON_ARRAY) {
        json_array *arr = (json_array *)v.value;

        for (int i = 0; i <= arr->last_index; i++) {
            walk(arr->values[i], nodetypes, count);
        }
    }
}

int main(void)
{
    char *text = read_file("ast.json");
    if (!text) {
        printf("file open error\n");
        return 1;
    }

    json_value root = json_create(text);

    char *nodetypes[MAX_NODETYPES];
    int count = 0;

    walk(root, nodetypes, &count);

    printf("중복 제거된 _nodetype 목록:\n");

    for (int i = 0; i < count; i++) {
        printf("%s\n", nodetypes[i]);
        free(nodetypes[i]);
    }

    json_free(root);
    free(text);

    return 0;
}