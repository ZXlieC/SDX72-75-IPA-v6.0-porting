#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <strings.h>

#define MAX_LINE 4096

typedef struct {
    char text[MAX_LINE];
    unsigned long long addr;
    unsigned int byte;
    char token3[64];
    char token4[64];
    int valid;
} Line;

static int parse_line(const char *text, Line *l)
{
    char addr[64];
    char byte[64];
    char token3[64];
    char token4[64];

    memset(l, 0, sizeof(*l));
    strncpy(l->text, text, MAX_LINE - 1);

    /*
     * Разбираем:
     *
     * 00369520 ff              ??         FFh
     *         00369521 ff              ??         FFh
     */
    int n = sscanf(text, " %63s %63s %63s %63s",
                   addr, byte, token3, token4);

    if (n != 4)
        return 0;

    char *end;

    l->addr = strtoull(addr, &end, 16);
    if (*end != '\0')
        return 0;

    l->byte = strtoul(byte, &end, 16);
    if (*end != '\0')
        return 0;

    strcpy(l->token3, token3);
    strcpy(l->token4, token4);

    l->valid = 1;

    return 1;
}

static int is_target(const Line *l)
{
    if (!l->valid)
        return 0;

    return l->byte == 0xff &&
           strcmp(l->token3, "??") == 0 &&
           strcasecmp(l->token4, "FFh") == 0;
}

static int is_four_ff(const Line *a,
                      const Line *b,
                      const Line *c,
                      const Line *d)
{
    if (!is_target(a) ||
        !is_target(b) ||
        !is_target(c) ||
        !is_target(d))
        return 0;

    if (b->addr != a->addr + 1)
        return 0;

    if (c->addr != a->addr + 2)
        return 0;

    if (d->addr != a->addr + 3)
        return 0;

    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr,
                "Usage: %s input.txt output.txt\n",
                argv[0]);
        return 1;
    }

    FILE *in = fopen(argv[1], "r");
    if (!in) {
        perror("input");
        return 1;
    }

    FILE *out = fopen(argv[2], "w");
    if (!out) {
        perror("output");
        fclose(in);
        return 1;
    }

    /*
     * Читаем весь файл в память.
     */
    Line *lines = NULL;
    size_t count = 0;
    size_t capacity = 0;

    char buffer[MAX_LINE];

    while (fgets(buffer, sizeof(buffer), in)) {

        if (count >= capacity) {
            capacity = capacity ? capacity * 2 : 4096;

            Line *tmp = realloc(lines, capacity * sizeof(Line));

            if (!tmp) {
                perror("realloc");
                fclose(in);
                fclose(out);
                free(lines);
                return 1;
            }

            lines = tmp;
        }

        parse_line(buffer, &lines[count]);
        count++;
    }

    fclose(in);

    size_t i = 0;
    unsigned long long replaced = 0;

    while (i < count) {

        /*
         * Проверяем текущую строку и следующие 3.
         */
        if (i + 3 < count &&
            is_four_ff(&lines[i],
                       &lines[i + 1],
                       &lines[i + 2],
                       &lines[i + 3])) {

            /*
             * Четыре строки:
             *
             * 00389604 ff ?? FFh
             * 00389605 ff ?? FFh
             * 00389606 ff ?? FFh
             * 00389607 ff ?? FFh
             *
             * превращаются в:
             *
             * 0xffffffff
             */
            fprintf(out, "0xffffffff\n");

            replaced++;

            i += 4;
            continue;
        }

        /*
         * Обычная строка.
         */
        fputs(lines[i].text, out);

        i++;
    }

    fclose(out);
    free(lines);

    printf("Replaced %llu blocks\n", replaced);

    return 0;
}
