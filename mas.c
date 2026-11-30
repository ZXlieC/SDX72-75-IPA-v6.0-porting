#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define GROUP_SIZE 13
#define MAX_LINE 4096

static const char *names[GROUP_SIZE] = {
    "valid",
    "group_num",
    "support_flt",
    "sequencer_type",
    "qmb_master_sel",
    "ipa_ep_num",
    "ipa_gsi_chan_num",
    "ipa_if_tlv",
    "ipa_if_aos",
    "ee",
    "prefetch_mode",
    "prefetch_threshold",
    "tx_instance"
};


/*
 * IPA sequencer types
 */
typedef struct {
    unsigned long long value;
    const char *name;
} SequencerType;


static const SequencerType sequencer_types[] = {

    {
        0x00000000,
        "IPA_DPS_HPS_SEQ_TYPE_DMA_ONLY"
    },

    {
        0x00000002,
        "IPA_DPS_HPS_SEQ_TYPE_PKT_PROCESS_NO_DEC_UCP"
    },

    {
        0x00000006,
        "IPA_DPS_HPS_SEQ_TYPE_PKT_PROCESS_NO_DEC_NO_UCP"
    },

    {
        0x00000004,
        "IPA_DPS_HPS_SEQ_TYPE_2ND_PKT_PROCESS_PASS_NO_DEC_UCP"
    },

    {
        0x00000015,
        "IPA_DPS_HPS_SEQ_TYPE_2ND_PKT_PROCESS_PASS_DEC_UCP"
    },

    {
        0x00000804,
        "IPA_DPS_HPS_REP_SEQ_TYPE_2PKT_PROC_PASS_NO_DEC_UCP_DMAP"
    },

    {
        0x00000806,
        "IPA_DPS_HPS_REP_SEQ_TYPE_PKT_PROCESS_NO_DEC_NO_UCP_DMAP"
    },

    {
        0x00000020,
        "IPA_DPS_HPS_SEQ_TYPE_DMA_COMP_DECOMP"
    },

    {
        0x0000000a,
        "IPA_DPS_HPS_SEQ_TYPE_2ND_PKT_PROCESS_PASS_NO_DEC_2ND_UCP"
    },

    {
        0x0000000c,
        "IPA_DPS_HPS_SEQ_TYPE_3RD_PKT_PROCESS_PASS_NO_DEC_2ND_UCP"
    },

    {
        0x0000080a,
        "IPA_DPS_HPS_SEQ_TYPE_2ND_PKT_PROCESS_PASS_NO_DEC_2ND_UCP_DMAP"
    },

    {
        0x0000080c,
        "IPA_DPS_HPS_SEQ_TYPE_3RD_PKT_PROCESS_PASS_NO_DEC_2ND_UCP_DMAP"
    },

    {
        0xFFFFFFFF,
        "IPA_DPS_HPS_SEQ_TYPE_INVALID"
    }
};


#define SEQUENCER_TYPE_COUNT \
    (sizeof(sequencer_types) / sizeof(sequencer_types[0]))


/*
 * Получить имя sequencer_type по значению.
 */
static const char *get_sequencer_name(unsigned long long value)
{
    for (size_t i = 0; i < SEQUENCER_TYPE_COUNT; i++) {

        if (sequencer_types[i].value == value)
            return sequencer_types[i].name;
    }

    return NULL;
}


/*
 * Ищем последнее значение 0x... в строке.
 *
 * Например:
 *
 * 003676a8 04 00 00 00 udf 0x4
 *
 * получим:
 *
 * 0x4
 */
static int get_value(const char *line,
                     char *value,
                     size_t size)
{
    const char *p = line;
    const char *last = NULL;

    while ((p = strstr(p, "0x")) != NULL) {
        last = p;
        p += 2;
    }

    if (!last)
        return 0;

    size_t i = 0;

    while (last[i] &&
           !isspace((unsigned char)last[i]) &&
           i < size - 1) {

        value[i] = last[i];
        i++;
    }

    value[i] = '\0';

    return i > 0;
}


/*
 * Преобразовать строку hex в число.
 */
static unsigned long long parse_hex(const char *value)
{
    return strtoull(value, NULL, 16);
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


    char lines[GROUP_SIZE][MAX_LINE];

    int count = 0;

    unsigned long long group = 0;


    while (fgets(lines[count],
                 MAX_LINE,
                 in)) {


        /*
         * Пропускаем пустые строки.
         */
        if (lines[count][0] == '\n' ||
            lines[count][0] == '\r') {

            continue;
        }


        count++;


        /*
         * Получили 13 строк.
         */
        if (count == GROUP_SIZE) {

            group++;


            fprintf(out,
                    "/* group %llu */\n",
                    group);


            for (int i = 0;
                 i < GROUP_SIZE;
                 i++) {


                char value[128];


                if (!get_value(lines[i],
                               value,
                               sizeof(value))) {

                    fprintf(out,
                            "        %s\n",
                            names[i]);

                    continue;
                }


                /*
                 * Специальная обработка
                 * sequencer_type.
                 */
                if (i == 3) {

                    unsigned long long v =
                        parse_hex(value);


                    const char *seq_name =
                        get_sequencer_name(v);


                    if (seq_name) {

                        fprintf(out,
                                "        sequencer_type = %s\n",
                                seq_name);

                    } else {

                        fprintf(out,
                                "        sequencer_type = %s\n",
                                value);
                    }

                    continue;
                }


                /*
                 * Обычное поле.
                 */
                fprintf(out,
                        "        %s = %s\n",
                        names[i],
                        value);
            }


            fprintf(out, "\n");


            count = 0;
        }
    }


    /*
     * Обработка неполной последней группы.
     */
    if (count > 0) {

        group++;

        fprintf(out,
                "/* incomplete group %llu (%d lines) */\n",
                group,
                count);


        for (int i = 0; i < count; i++) {

            char value[128];


            if (!get_value(lines[i],
                           value,
                           sizeof(value))) {

                fprintf(out,
                        "        %s\n",
                        names[i]);

                continue;
            }


            if (i == 3) {

                unsigned long long v =
                    parse_hex(value);


                const char *seq_name =
                    get_sequencer_name(v);


                if (seq_name) {

                    fprintf(out,
                            "        sequencer_type = %s\n",
                            seq_name);

                } else {

                    fprintf(out,
                            "        sequencer_type = %s\n",
                            value);
                }

            } else {

                fprintf(out,
                        "        %s = %s\n",
                        names[i],
                        value);
            }
        }

        fprintf(out, "\n");
    }


    fclose(in);
    fclose(out);


    printf("Processed %llu groups\n",
           group);


    return 0;
}
