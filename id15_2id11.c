#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *data;
    size_t size;
    size_t cap;
} Buffer;

static void buf_init(Buffer *b) {
    b->cap = 65536;
    b->size = 0;
    b->data = (uint8_t *)malloc(b->cap);
    if (!b->data) {
        fprintf(stderr, "Error de memoria\n");
        exit(1);
    }
}

static void buf_append(Buffer *b, const void *src, size_t len) {
    if (len == 0) return;
    if (b->size + len > b->cap) {
        while (b->size + len > b->cap) b->cap *= 2;
        b->data = (uint8_t *)realloc(b->data, b->cap);
        if (!b->data) {
            fprintf(stderr, "Error de memoria\n");
            exit(1);
        }
    }
    memcpy(b->data + b->size, src, len);
    b->size += len;
}

static void buf_append_u8(Buffer *b, uint8_t v) { buf_append(b, &v, 1); }

static void buf_append_u16le(Buffer *b, uint16_t v) {
    uint8_t tmp[2] = {(uint8_t)(v & 0xFF), (uint8_t)((v >> 8) & 0xFF)};
    buf_append(b, tmp, 2);
}

static void buf_append_u24le(Buffer *b, uint32_t v) {
    uint8_t tmp[3] = {
        (uint8_t)(v & 0xFF),
        (uint8_t)((v >> 8) & 0xFF),
        (uint8_t)((v >> 16) & 0xFF)
    };
    buf_append(b, tmp, 3);
}

static void escribir_bloque_id11(Buffer *out, uint16_t p0_ts, uint16_t p1_ts, uint16_t pausa_ms,
                                 const uint8_t *bits, size_t num_bits) {
    uint32_t num_bytes = (num_bits == 0) ? 0 : (uint32_t)((num_bits + 7) / 8);
    uint8_t used_bits = (num_bits == 0) ? 8 : (uint8_t)(num_bits % 8);
    if (used_bits == 0) used_bits = 8;

    buf_append_u8(out, 0x11);
    buf_append_u16le(out, 0); /* Pilot pulse length (T-states) */
    buf_append_u16le(out, 0); /* Sync 1 pulse length (T-states) */
    buf_append_u16le(out, 0); /* Sync 2 pulse length (T-states) */
    buf_append_u16le(out, p0_ts); /* Zero bit pulse length */
    buf_append_u16le(out, p1_ts); /* One bit pulse length */
    buf_append_u16le(out, 0); /* Pilot tone length (pulses) */
    buf_append_u8(out, used_bits); /* Used bits in last byte */
    buf_append_u16le(out, pausa_ms); /* Pause after block (ms) */
    buf_append_u24le(out, num_bytes);/* Data length */

    size_t i;
    for (i = 0; i < num_bits; i += 8) {
        uint8_t byte_val = 0;
        size_t bit_idx;
        for (bit_idx = 0; bit_idx < 8 && (i + bit_idx) < num_bits; bit_idx++) {
            byte_val |= (uint8_t)(bits[i + bit_idx] << (7 - bit_idx));
        }
        buf_append_u8(out, byte_val);
    }
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <entrada.tzx> <salida.tzx>\n", argv[0]);
        return 1;
    }

    FILE *f = fopen(argv[1], "rb");
    if (!f) {
        perror("No se pudo abrir el archivo de entrada");
        return 1;
    }

    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (file_size < 10) {
        fprintf(stderr, "Archivo demasiado pequeño.\n");
        fclose(f);
        return 1;
    }

    uint8_t *data = (uint8_t *)malloc((size_t)file_size);
    if (!data || fread(data, 1, (size_t)file_size, f) != (size_t)file_size) {
        fprintf(stderr, "Error leyendo el archivo.\n");
        fclose(f);
        free(data);
        return 1;
    }
    fclose(f);

    if (memcmp(data, "ZXTape!\x1a", 8) != 0) {
        fprintf(stderr, "El archivo no tiene una cabecera TZX válida.\n");
        free(data);
        return 1;
    }

    Buffer out_tzx;
    buf_init(&out_tzx);
    buf_append(&out_tzx, data, 10);

    size_t pos = 10;
    int bloque_num = 0;

    while (pos < (size_t)file_size) {
        uint8_t block_id = data[pos++];

        if (block_id == 0x15) {
            bloque_num++;
            uint16_t tstates_sample = (uint16_t)(data[pos] | (data[pos + 1] << 8));
            uint16_t pausa_ms = (uint16_t)(data[pos + 2] | (data[pos + 3] << 8));
            uint8_t used_bits = data[pos + 4];
            uint32_t length = (uint32_t)data[pos + 5] |
                              ((uint32_t)data[pos + 6] << 8) |
                              ((uint32_t)data[pos + 7] << 16);
            const uint8_t *raw = data + pos + 8;
            pos += 8 + length;

            size_t total_bits = (size_t)(length - 1) * 8 + used_bits;
            uint32_t *pulsos = (uint32_t *)malloc(total_bits * sizeof(uint32_t));
            size_t num_pulsos = 0;

            uint8_t bit_actual = (raw[0] >> 7) & 1;
            uint32_t cont = 0;

            size_t i;
            for (i = 0; i < total_bits; i++) {
                uint8_t b = (raw[i / 8] >> (7 - (i % 8))) & 1;
                if (b == bit_actual) {
                    cont++;
                } else {
                    pulsos[num_pulsos++] = cont;
                    bit_actual = b;
                    cont = 1;
                }
            }
            pulsos[num_pulsos++] = cont;

            uint8_t *bits_id11 = (uint8_t *)malloc(num_pulsos);
            size_t num_bits_id11 = 0;
            size_t duplicados = 0;
            i = 0;
            while (i < num_pulsos) {
                uint32_t p_a = pulsos[i];
                if (p_a > 4) break;

                if (i + 1 < num_pulsos && pulsos[i + 1] <= 4) {
                    uint32_t p_b = pulsos[i + 1];
                    if (p_a == 1 && p_b == 1) {
                        bits_id11[num_bits_id11++] = 0;
                        i += 2;
                        continue;
                    } else if (p_a == 2 && p_b == 2) {
                        bits_id11[num_bits_id11++] = 1;
                        i += 2;
                        continue;
                    }
                }

                if (p_a == 1) {
                    bits_id11[num_bits_id11++] = 0;
                    duplicados++;
                } else if (p_a == 2) {
                    bits_id11[num_bits_id11++] = 1;
                    duplicados++;
                }
                i += 1;
            }

            escribir_bloque_id11(&out_tzx, tstates_sample, (uint16_t)(2 * tstates_sample),
                                 pausa_ms, bits_id11, num_bits_id11);

            //printf("[Bloque %d] ID 15 -> 1x ID 11: %zu bits (%zu bytes) | Pulsos duplicados: %zu | Pausa: %u ms\n",
            printf("[Bloque %d] ID 15 -> 1x ID 11: %lu bits (%lu bytes) | Pulsos duplicados: %lu | Pausa: %u ms\n",
                   bloque_num, num_bits_id11, num_bits_id11 / 8, duplicados, pausa_ms);

            free(pulsos);
            free(bits_id11);

        } else if (block_id == 0x20) {
            buf_append_u8(&out_tzx, block_id);
            buf_append(&out_tzx, data + pos, 2);
            pos += 2;
        } else if (block_id == 0x30) {
            uint8_t txt_len = data[pos];
            buf_append_u8(&out_tzx, block_id);
            buf_append(&out_tzx, data + pos, 1 + (size_t)txt_len);
            pos += 1 + (size_t)txt_len;
        } else {
            //fprintf(stderr, "Bloque no soportado 0x%02X en offset 0x%zX.\n", block_id, pos - 1);
            fprintf(stderr, "Bloque no soportado 0x%02X en offset 0x%lX.\n", block_id, pos - 1);
            free(data);
            free(out_tzx.data);
            return 1;
        }
    }

    FILE *fout = fopen(argv[2], "wb");
    if (!fout) {
        perror("No se pudo crear el archivo de salida");
        free(data);
        free(out_tzx.data);
        return 1;
    }
    fwrite(out_tzx.data, 1, out_tzx.size, fout);
    fclose(fout);

    printf("\nGuardado correctamente en: %s\n", argv[2]);
    free(data);
    free(out_tzx.data);
    return 0;
}

