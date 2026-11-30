#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s input.txt output.txt\n", argv[0]);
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

    char line[8192];
    unsigned long long line_number = 0;

    while (fgets(line, sizeof(line), in)) {
        line_number++;

        if (line_number >= 1935001 &&
            line_number <= 1985353) {
            fputs(line, out);
        }

        if (line_number > 1985353)
            break;
    }

    fclose(in);
    fclose(out);

    printf("Copied lines 1935001-1985353\n");

    return 0;
}
