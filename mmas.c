#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define GROUP_SIZE 13
#define MAX_LINE 4096
#define MAX_CLIENTS 512

typedef struct {
    char name[256];
    int value;
} Client;


/*
 * ------------------------------------------------------------
 * Утилиты
 * ------------------------------------------------------------
 */

static void trim(char *s)
{
    char *p = s;

    while (isspace((unsigned char)*p))
        p++;

    if (p != s)
        memmove(s, p, strlen(p) + 1);

    size_t len = strlen(s);

    while (len > 0 &&
           isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
}


/*
 * Получить последнее число 0x... из ASM-строки.
 *
 * Например:
 *
 * 003676a8 04 00 00 00 udf 0x4
 *
 * -> 4
 */
static int get_hex_value(const char *line,
                         unsigned long long *value)
{
    const char *p = line;
    const char *last = NULL;

    while ((p = strstr(p, "0x")) != NULL) {
        last = p;
        p += 2;
    }

    if (!last)
        return 0;

    char *end;

    *value = strtoull(last, &end, 16);

    return end != last;
}


/*
 * Проверка пустой строки.
 */
static int empty_line(const char *s)
{
    while (*s) {
        if (!isspace((unsigned char)*s))
            return 0;
        s++;
    }

    return 1;
}


/*
 * ------------------------------------------------------------
 * Разбор enum ipa_client_type
 * ------------------------------------------------------------
 */

static int parse_enum(const char *filename,
                      Client *clients,
                      int *client_count)
{
    FILE *f = fopen(filename, "r");

    if (!f) {
        perror(filename);
        return 0;
    }

    char line[MAX_LINE];

    int current_value = 0;
    int count = 0;

    while (fgets(line, sizeof(line), f)) {

        trim(line);

        /*
         * Нас интересуют строки вида:
         *
         * IPA_CLIENT_Q6_WAN_CONS = 53,
         *
         * или:
         *
         * IPA_CLIENT_HSIC1_PROD = 0,
         *
         * или:
         *
         * IPA_CLIENT_APPS_LAN_WAN_PROD =
         *     IPA_CLIENT_APPS_WAN_PROD,
         *
         */

        char *comma = strchr(line, ',');

        if (comma)
            *comma = '\0';

        trim(line);

        if (!line[0])
            continue;

        /*
         * Пропускаем всё до первого enum-элемента.
         */
        if (strstr(line, "enum ipa_client_type"))
            continue;

        /*
         * RESERVED PROD / RESERVED CONS из твоей вставки
         * не являются валидными C-идентификаторами.
         *
         * Поэтому для них создаём собственное имя.
         */
        if (strncmp(line, "RESERVED PROD", 13) == 0 ||
            strncmp(line, "RESERVERD PROD", 14) == 0) {

            char *eq = strchr(line, '=');

            if (eq) {
                int v = (int)strtoul(eq + 1, NULL, 0);

                snprintf(clients[count].name,
                         sizeof(clients[count].name),
                         "IPA_CLIENT_RESERVED_PROD_%d",
                         v);

                clients[count].value = v;
                count++;
                current_value = v + 1;
            }

            continue;
        }

        if (strncmp(line, "RESERVED CONS", 13) == 0) {

            char *eq = strchr(line, '=');

            if (eq) {
                int v = (int)strtoul(eq + 1, NULL, 0);

                snprintf(clients[count].name,
                         sizeof(clients[count].name),
                         "IPA_CLIENT_RESERVED_CONS_%d",
                         v);

                clients[count].value = v;
                count++;
                current_value = v + 1;
            }

            continue;
        }

        /*
         * Ищем '='.
         */
        char *eq = strchr(line, '=');

        char name[256];

        if (eq) {

            size_t len = eq - line;

            if (len >= sizeof(name))
                continue;

            memcpy(name, line, len);
            name[len] = '\0';

            trim(name);

            char *rhs = eq + 1;
            trim(rhs);

            /*
             * Числовое значение:
             *
             * NAME = 53
             */
            if (isdigit((unsigned char)rhs[0])) {

                int v = (int)strtoul(rhs, NULL, 0);

                strcpy(clients[count].name, name);
                clients[count].value = v;

                count++;

                current_value = v + 1;
            }

            /*
             * Alias:
             *
             * IPA_CLIENT_APPS_LAN_WAN_PROD =
             *     IPA_CLIENT_APPS_WAN_PROD
             *
             * Здесь отдельный индекс НЕ создаётся.
             *
             * Найдём уже существующее значение.
             */
            else {

                for (int i = 0; i < count; i++) {

                    if (strcmp(clients[i].name, rhs) == 0) {

                        /*
                         * Alias не добавляем как отдельный
                         * элемент, поскольку индекс тот же.
                         */
                        break;
                    }
                }
            }

            continue;
        }

        /*
         * Строка без '=':
         *
         * IPA_CLIENT_HSIC1_PROD
         *
         * Значение берётся автоматически.
         */
        if (strncmp(line, "IPA_CLIENT_", 11) == 0) {

            strcpy(clients[count].name, line);
            clients[count].value = current_value;

            count++;
            current_value++;
        }
    }

    fclose(f);

    *client_count = count;

    return 1;
}


/*
 * ------------------------------------------------------------
 * Вывод значения как C-символа
 * ------------------------------------------------------------
 */

static void print_group(FILE *out,
                        unsigned long long value)
{
    switch (value) {

    case 0:
        fprintf(out, "IPA_v4_9_GROUP_UL_DL");
        break;

    case 1:
        fprintf(out, "IPA_v4_9_GROUP_DL");
        break;

    case 2:
        fprintf(out, "IPA_v4_9_GROUP_DMA");
        break;

    case 3:
        fprintf(out, "IPA_v4_9_GROUP_QDSS");
        break;

    case 4:
        fprintf(out, "IPA_v4_9_GROUP_URLLC");
        break;

    case 5:
        fprintf(out, "IPA_v4_9_GROUP_UC");
        break;

    case 6:
        fprintf(out, "IPA_v4_9_GROUP_DRB_IP");
        break;

    default:
        fprintf(out, "0x%llx", value);
        break;
    }
}


static void print_bool(FILE *out,
                       unsigned long long value)
{
    fprintf(out, "%s", value ? "true" : "false");
}


/*
 * ------------------------------------------------------------
 * Sequencer type
 * ------------------------------------------------------------
 */

static void print_sequencer(FILE *out,
                            unsigned long long v)
{
    switch (v) {

    case 0x00000000:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_DMA_ONLY");
        break;

    case 0x00000002:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_PKT_PROCESS_NO_DEC_UCP");
        break;

    case 0x00000006:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_PKT_PROCESS_NO_DEC_NO_UCP");
        break;

    case 0x00000004:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_2ND_PKT_PROCESS_PASS_NO_DEC_UCP");
        break;

    case 0x00000015:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_2ND_PKT_PROCESS_PASS_DEC_UCP");
        break;

    case 0x00000804:
        fprintf(out,
            "IPA_DPS_HPS_REP_SEQ_TYPE_2PKT_PROC_PASS_NO_DEC_UCP_DMAP");
        break;

    case 0x00000806:
        fprintf(out,
            "IPA_DPS_HPS_REP_SEQ_TYPE_PKT_PROCESS_NO_DEC_NO_UCP_DMAP");
        break;

    case 0x00000020:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_DMA_COMP_DECOMP");
        break;

    case 0x0000000a:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_2ND_PKT_PROCESS_PASS_NO_DEC_2ND_UCP");
        break;

    case 0x0000000c:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_3RD_PKT_PROCESS_PASS_NO_DEC_2ND_UCP");
        break;

    case 0x0000080a:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_2ND_PKT_PROCESS_PASS_NO_DEC_2ND_UCP_DMAP");
        break;

    case 0x0000080c:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_3RD_PKT_PROCESS_PASS_NO_DEC_2ND_UCP_DMAP");
        break;

    case 0xffffffff:
        fprintf(out,
            "IPA_DPS_HPS_SEQ_TYPE_INVALID");
        break;

    default:
        fprintf(out, "0x%llx", v);
        break;
    }
}


/*
 * ------------------------------------------------------------
 * QMB
 * ------------------------------------------------------------
 */

static void print_qmb(FILE *out,
                      unsigned long long v)
{
    switch (v) {

    case 0:
        fprintf(out, "QMB_MASTER_SELECT_DDR");
        break;

    case 1:
        fprintf(out, "QMB_MASTER_SELECT_PCIE");
        break;

    default:
        fprintf(out, "0x%llx", v);
        break;
    }
}


/*
 * ------------------------------------------------------------
 * EE
 * ------------------------------------------------------------
 */

static void print_ee(FILE *out,
                     unsigned long long v)
{
    switch (v) {

    case 0:
        fprintf(out, "IPA_EE_AP");
        break;

    case 1:
        fprintf(out, "IPA_EE_Q6");
        break;

    case 2:
        fprintf(out, "IPA_EE_UC");
        break;

    default:
        fprintf(out, "0x%llx", v);
        break;
    }
}


/*
 * ------------------------------------------------------------
 * Prefetch
 * ------------------------------------------------------------
 */

static void print_prefetch(FILE *out,
                           unsigned long long v)
{
    switch (v) {

    case 0:
        fprintf(out, "GSI_USE_PREFETCH_BUFS");
        break;

    case 1:
        fprintf(out, "GSI_ESCAPE_BUF_ONLY");
        break;

    case 2:
        fprintf(out, "GSI_SMART_PRE_FETCH");
        break;

    case 3:
        fprintf(out, "GSI_FREE_PRE_FETCH");
        break;

    default:
        fprintf(out, "0x%llx", v);
        break;
    }
}


/*
 * ------------------------------------------------------------
 * TX instance
 * ------------------------------------------------------------
 */

static void print_tx(FILE *out,
                     unsigned long long v)
{
    switch (v) {

    case 0:
        fprintf(out, "IPA_TX_INSTANCE_UL");
        break;

    case 1:
        fprintf(out, "IPA_TX_INSTANCE_DL");
        break;

    case 0xff:
        fprintf(out, "IPA_TX_INSTANCE_NA");
        break;

    default:
        fprintf(out, "0x%llx", v);
        break;
    }
}


/*
 * ------------------------------------------------------------
 * MAIN
 * ------------------------------------------------------------
 */

int main(int argc, char **argv)
{
    if (argc != 4) {

        fprintf(stderr,
            "Usage:\n"
            "  %s enum.txt asm.txt output.c\n",
            argv[0]);

        return 1;
    }


    /*
     * Читаем enum.
     */

    Client clients[MAX_CLIENTS];

    int client_count = 0;

    if (!parse_enum(argv[1],
                    clients,
                    &client_count)) {

        return 1;
    }


    printf("Parsed %d enum entries\n",
           client_count);


    FILE *in = fopen(argv[2], "r");

    if (!in) {
        perror(argv[2]);
        return 1;
    }


    FILE *out = fopen(argv[3], "w");

    if (!out) {
        perror(argv[3]);
        fclose(in);
        return 1;
    }


    char lines[GROUP_SIZE][MAX_LINE];

    int count = 0;

    int client_index = 0;

    char line[MAX_LINE];


    while (fgets(line, sizeof(line), in)) {

        /*
         * Пустые строки пропускаем.
         */
        if (empty_line(line))
            continue;


        strcpy(lines[count], line);

        count++;


        if (count != GROUP_SIZE)
            continue;


        /*
         * У нас есть один полный struct.
         */

        if (client_index >= client_count) {

            fprintf(stderr,
                "WARNING: ASM has more groups than enum\n");

            // break;

            client_index = 0;
        }


        unsigned long long v[GROUP_SIZE];

        int valid = 1;


        for (int i = 0; i < GROUP_SIZE; i++) {

            if (!get_hex_value(lines[i], &v[i])) {

                fprintf(stderr,
                    "ERROR: cannot parse line %d "
                    "of client %s\n",
                    i,
                    clients[client_index].name);

                valid = 0;
                break;
            }
        }


        if (!valid) {
            count = 0;
            client_index++;
            continue;
        }


        /*
         * ------------------------------------------------
         * Вывод
         * ------------------------------------------------
         */

        fprintf(out,
            "[%s] = {\n",
            clients[client_index].name);


        /*
         * valid
         */

        fprintf(out, "\t\t");

        print_bool(out, v[0]);

        fprintf(out, ", ");


        /*
         * group_num
         */

        print_group(out, v[1]);

        fprintf(out, ",\n");


        /*
         * support_flt
         */

        fprintf(out, "\t\t");

        print_bool(out, v[2]);

        fprintf(out, ",\n");


        /*
         * sequencer_type
         */

        fprintf(out, "\t\t");

        print_sequencer(out, v[3]);

        fprintf(out, ",\n");


        /*
         * qmb_master_sel
         */

        fprintf(out, "\t\t");

        print_qmb(out, v[4]);

        fprintf(out, ",\n");


        /*
         * ipa_gsi_ep_info
         */

        fprintf(out, "\t\t{ ");

        fprintf(out, "%llu, ", v[5]);
        fprintf(out, "%llu, ", v[6]);
        fprintf(out, "%llu, ", v[7]);
        fprintf(out, "%llu, ", v[8]);


        print_ee(out, v[9]);

        fprintf(out, ", ");

        print_prefetch(out, v[10]);

        fprintf(out, ", %llu },\n\t\t",
                v[11]);


        /*
         * tx_instance
         */

        print_tx(out, v[12]);


        fprintf(out,
            " },\n\n");


        /*
         * Следующий enum element.
         */

        client_index++;

        count = 0;
    }


    fclose(in);
    fclose(out);


    printf("Generated %d structures\n",
           client_index);


    if (client_index != client_count) {

        fprintf(stderr,
            "WARNING: enum entries = %d, "
            "generated structures = %d\n",
            client_count,
            client_index);
    }


    return 0;
}
