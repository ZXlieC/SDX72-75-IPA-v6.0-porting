#include <stdio.h>

#define GROUP_SIZE 13
#define MAX_LINE 8192

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s input.txt output.txt\n", argv[0]);
        return 1;
    }

    FILE *in = fopen(argv[1], "r");
    if (!in) {
        perror("fopen input");
        return 1;
    }

    FILE *out = fopen(argv[2], "w");
    if (!out) {
        perror("fopen output");
        fclose(in);
        return 1;
    }

    char line[MAX_LINE];
    unsigned long long line_number = 0;
    unsigned long long group = 0;

    while (fgets(line, sizeof(line), in)) {

        fputs(line, out);

        line_number++;

        if (line_number % GROUP_SIZE == 0) {
            fprintf(out, "\n");
            group++;
        }
    }

    fclose(in);
    fclose(out);

    printf("Created %llu groups of %d lines\n",
           group, GROUP_SIZE);

    return 0;
}
