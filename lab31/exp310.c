/* Experiment 3.10 - DOS MZ EXE File Loader
   Parses MZ header, loads image, relocates, builds PSP, sets registers */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_IMAGE 30000
#define INPUT_SIZE 128

static unsigned char image[MAX_IMAGE];  /* load image bytes */
static unsigned char psp[256];          /* simulated PSP */
static unsigned long image_size = 0;
static unsigned int file_extent = 0;
static unsigned int header_bytes = 0;
static unsigned int header_paras = 0;

static unsigned int psp_seg = 0x1000;   /* default PSP segment */
static unsigned int load_seg = 0x1010;  /* L = P + 0010h */

static unsigned int e_cblp = 0, e_cp = 0, e_crlc = 0, e_cparhdr = 0;
static unsigned int e_minalloc = 0, e_maxalloc = 0, e_ss = 0, e_sp = 0;
static unsigned int e_csum = 0, e_ip = 0, e_cs = 0, e_lfarlc = 0, e_ovno = 0;

static unsigned int init_cs = 0, init_ip = 0, init_ss = 0, init_sp = 0;
static unsigned int init_ds = 0, init_es = 0;

static int loaded = 0;
static char loaded_name[64];

/* Relocation record for display */
typedef struct {
    unsigned int off;
    unsigned int seg;
    unsigned long idx;
    unsigned int old_w;
    unsigned int new_w;
} RelocInfo;

static RelocInfo relocs[64];
static int reloc_shown = 0;
static int reloc_total = 0;

static unsigned int get16(const unsigned char *b, int off)
{
    return (unsigned int)b[off] | ((unsigned int)b[off + 1] << 8);
}

static unsigned int parse_hex(const char *s)
{
    unsigned int v = 0;
    while (*s != '\0') {
        if (*s >= '0' && *s <= '9') v = v * 16 + (unsigned int)(*s - '0');
        else if (*s >= 'A' && *s <= 'F') v = v * 16 + (unsigned int)(*s - 'A' + 10);
        else if (*s >= 'a' && *s <= 'f') v = v * 16 + (unsigned int)(*s - 'a' + 10);
        else if (*s == 'h' || *s == 'H') break;
        s++;
    }
    return v;
}

static void apply_relocations(FILE *fp, long file_len)
{
    unsigned char rb[4];
    unsigned int o, s;
    unsigned long idx;
    unsigned int w_old, w_new;
    long pos;
    int i;
    int limit;

    reloc_total = (int)e_crlc;
    reloc_shown = 0;

    if (e_crlc == 0) {
        puts("No relocation entries in this EXE (e_crlc = 0).");
        return;
    }

    limit = (e_crlc < 64) ? (int)e_crlc : 64;

    for (i = 0; i < (int)e_crlc; ++i) {
        pos = (long)e_lfarlc + (long)i * 4L;
        if (pos + 4L > file_len) {
            puts("Error: relocation table extends past EOF.");
            return;
        }
        fseek(fp, pos, SEEK_SET);
        fread(rb, 1, 4, fp);

        o = get16(rb, 0);
        s = get16(rb, 2);
        idx = (unsigned long)s * 16UL + (unsigned long)o;

        if (idx + 1UL >= image_size) {
            printf("Error: relocation entry %d target 0x%lX outside image.\n",
                   i + 1, idx);
            continue;
        }

        w_old = (unsigned int)image[idx] | ((unsigned int)image[idx + 1] << 8);
        w_new = (unsigned int)((w_old + load_seg) & 0xFFFFU);

        image[idx] = (unsigned char)(w_new & 0xFF);
        image[idx + 1] = (unsigned char)((w_new >> 8) & 0xFF);

        if (i < limit) {
            relocs[i].off = o;
            relocs[i].seg = s;
            relocs[i].idx = idx;
            relocs[i].old_w = w_old;
            relocs[i].new_w = w_new;
            reloc_shown++;
        }
    }
}

static void build_registers(void)
{
    init_ip = e_ip;
    init_cs = (load_seg + e_cs) & 0xFFFFU;
    init_sp = e_sp;
    init_ss = (load_seg + e_ss) & 0xFFFFU;
    init_ds = psp_seg;
    init_es = psp_seg;
}

static void build_psp(void)
{
    unsigned int img_paras;
    unsigned int total_paras;
    int i;

    for (i = 0; i < 256; ++i) psp[i] = 0;

    /* INT 20h at PSP:0000 */
    psp[0] = 0xCD;
    psp[1] = 0x20;

    img_paras = (unsigned int)((image_size + 15UL) / 16UL);
    total_paras = 16U + img_paras + e_minalloc;

    /* PSP:0002 - memory size in paragraphs (word, little-endian) */
    psp[2] = (unsigned char)(total_paras & 0xFF);
    psp[3] = (unsigned char)((total_paras >> 8) & 0xFF);

    /* PSP:0080 command tail length = 0, PSP:0081 = CR */
    psp[0x80] = 0;
    psp[0x81] = 0x0D;
}

static int load_exe(const char *filename)
{
    FILE *fp;
    unsigned char hdr[32];
    long file_len;
    unsigned long i;
    int n;

    fp = fopen(filename, "rb");
    if (fp == NULL) {
        printf("Error: cannot open %s\n", filename);
        return -1;
    }

    fseek(fp, 0L, SEEK_END);
    file_len = ftell(fp);
    fseek(fp, 0L, SEEK_SET);

    if (file_len < 28L) {
        puts("Error: file too small for MZ header.");
        fclose(fp);
        return -1;
    }

    n = (int)fread(hdr, 1, 32, fp);
    if (n < 28) {
        puts("Error: cannot read MZ header.");
        fclose(fp);
        return -1;
    }

    if (hdr[0] != 'M' || hdr[1] != 'Z') {
        if (hdr[0] != 'Z' || hdr[1] != 'M') {
            puts("Error: not an MZ executable (magic is not MZ/ZM).");
            fclose(fp);
            return -1;
        }
    }

    e_cblp = get16(hdr, 0x02);
    e_cp = get16(hdr, 0x04);
    e_crlc = get16(hdr, 0x06);
    e_cparhdr = get16(hdr, 0x08);
    e_minalloc = get16(hdr, 0x0A);
    e_maxalloc = get16(hdr, 0x0C);
    e_ss = get16(hdr, 0x0E);
    e_sp = get16(hdr, 0x10);
    e_csum = get16(hdr, 0x12);
    e_ip = get16(hdr, 0x14);
    e_cs = get16(hdr, 0x16);
    e_lfarlc = get16(hdr, 0x18);
    e_ovno = get16(hdr, 0x1A);

    file_extent = (e_cblp == 0) ? (512U * e_cp)
                                : (512U * (e_cp - 1U) + e_cblp);
    header_paras = e_cparhdr;
    header_bytes = 16U * e_cparhdr;
    image_size = (unsigned long)file_extent - (unsigned long)header_bytes;

    if ((long)file_extent > file_len) {
        printf("Error: declared extent %u exceeds actual file length %ld.\n",
               file_extent, file_len);
        fclose(fp);
        return -1;
    }
    if (image_size == 0UL || image_size > (unsigned long)MAX_IMAGE) {
        printf("Error: invalid load image size %lu (max %d).\n",
               image_size, MAX_IMAGE);
        fclose(fp);
        return -1;
    }

    fseek(fp, (long)header_bytes, SEEK_SET);
    for (i = 0; i < image_size; ++i) {
        int ch = fgetc(fp);
        if (ch == EOF) {
            puts("Error: unexpected EOF in load image.");
            fclose(fp);
            return -1;
        }
        image[i] = (unsigned char)ch;
    }

    load_seg = (psp_seg + 0x10U) & 0xFFFFU;

    apply_relocations(fp, file_len);
    build_registers();
    build_psp();

    strncpy(loaded_name, filename, 63);
    loaded_name[63] = '\0';
    loaded = 1;

    fclose(fp);
    return 0;
}

static void show_header(void)
{
    printf("\nLoaded file: %s\n", loaded_name);
    puts("--- MZ Header Fields ---");
    printf("e_magic   = 5A4Dh (MZ)\n");
    printf("e_cblp    = %04Xh (%u bytes in last page)\n", e_cblp, e_cblp);
    printf("e_cp      = %04Xh (%u pages of 512 bytes)\n", e_cp, e_cp);
    printf("e_crlc    = %04Xh (%u relocations)\n", e_crlc, e_crlc);
    printf("e_cparhdr = %04Xh (%u paragraphs = %u bytes)\n",
           e_cparhdr, e_cparhdr, header_bytes);
    printf("e_minalloc= %04Xh (%u extra paragraphs)\n", e_minalloc, e_minalloc);
    printf("e_maxalloc= %04Xh (%u paragraphs max)\n", e_maxalloc, e_maxalloc);
    printf("e_ss      = %04Xh\n", e_ss);
    printf("e_sp      = %04Xh\n", e_sp);
    printf("e_csum    = %04Xh\n", e_csum);
    printf("e_ip      = %04Xh\n", e_ip);
    printf("e_cs      = %04Xh\n", e_cs);
    printf("e_lfarlc  = %04Xh (first relocation file offset)\n", e_lfarlc);
    printf("e_ovno    = %04Xh\n", e_ovno);

    printf("\n--- Size Calculations ---\n");
    printf("File extent F = %u bytes (0x%Xh)\n", file_extent, file_extent);
    printf("Header size H = 16 * e_cparhdr = %u bytes (0x%Xh)\n",
           header_bytes, header_bytes);
    printf("Load image I = F - H = %lu bytes (0x%lXh)\n", image_size, image_size);
    printf("Image paragraphs = ceil(I/16) = %lu\n",
           (image_size + 15UL) / 16UL);
    printf("PSP = %04Xh (%u paragraphs = 256 bytes)\n", psp_seg, 16U);
    printf("Load segment L = P + 0010h = %04Xh\n", load_seg);
    printf("Physical PSP base   = %05lXh\n", (unsigned long)psp_seg * 16UL);
    printf("Physical image base = %05lXh\n", (unsigned long)load_seg * 16UL);
    printf("Min total paragraphs = 16 + %lu + %u = %lu\n\n",
           (image_size + 15UL) / 16UL, e_minalloc,
           16UL + (image_size + 15UL) / 16UL + (unsigned long)e_minalloc);
}

static void show_mem(void)
{
    int i;
    unsigned long img_paras;
    unsigned long total_paras;
    unsigned long phys;

    if (!loaded) {
        puts("Nothing loaded yet. Use load(hello.exe).");
        return;
    }

    img_paras = (image_size + 15UL) / 16UL;
    total_paras = 16UL + img_paras + (unsigned long)e_minalloc;

    puts("\n--- Simulated Memory Layout ---");
    printf("PSP segment     : %04Xh   physical %05lXh..%05lXh (256 bytes)\n",
           psp_seg, (unsigned long)psp_seg * 16UL,
           (unsigned long)psp_seg * 16UL + 255UL);
    printf("Load image      : %04X:0000 .. %04X:%04lX\n",
           load_seg, load_seg, image_size - 1UL);
    phys = (unsigned long)load_seg * 16UL;
    printf("                  physical %05lXh..%05lXh (%lu bytes)\n",
           phys, phys + image_size - 1UL, image_size);
    printf("Extra allocation: %lu paragraphs (%u bytes)\n",
           (unsigned long)e_minalloc, e_minalloc * 16U);
    printf("Total allocated : %lu paragraphs (%lu bytes)\n",
           total_paras, total_paras * 16UL);

    printf("\nPSP first 32 bytes:");
    for (i = 0; i < 32; ++i) {
        if (i % 16 == 0) printf("\n  %04X: ", i);
        printf("%02X ", psp[i]);
    }
    putchar('\n');

    printf("\nLoad image first 32 bytes:");
    for (i = 0; i < 32 && (unsigned long)i < image_size; ++i) {
        if (i % 16 == 0) printf("\n  %04X: ", i);
        printf("%02X ", image[i]);
    }
    putchar('\n');
    puts("");
}

static void show_reloc(void)
{
    int i;

    if (!loaded) {
        puts("Nothing loaded yet. Use load(hello.exe).");
        return;
    }

    printf("\nRelocation entries: total %d", reloc_total);
    if (reloc_total > reloc_shown) printf(" (showing first %d)", reloc_shown);
    puts("");
    if (reloc_shown == 0) {
        puts("(none)");
        return;
    }

    puts("Entry  Rel.Seg:Off   Image idx   File off   Old word   New word   Memory addr");
    puts("------------------------------------------------------------------------------");
    for (i = 0; i < reloc_shown; ++i) {
        printf("  %d    %04X:%04X      %04lXh       %04lXh      %04Xh      %04Xh     %04X:%04X\n",
               i + 1, relocs[i].seg, relocs[i].off, relocs[i].idx,
               (unsigned long)header_bytes + relocs[i].idx,
               relocs[i].old_w, relocs[i].new_w,
               (load_seg + relocs[i].seg) & 0xFFFFU, relocs[i].off);
    }
    puts("");
}

static void show_regs(void)
{
    if (!loaded) {
        puts("Nothing loaded yet. Use load(hello.exe).");
        return;
    }

    puts("\n--- Initial CPU Registers ---");
    printf("CS:IP = %04X:%04X  (physical %05lXh)\n",
           init_cs, init_ip,
           (unsigned long)init_cs * 16UL + (unsigned long)init_ip);
    printf("SS:SP = %04X:%04X  (physical %05lXh)\n",
           init_ss, init_sp,
           (unsigned long)init_ss * 16UL + (unsigned long)init_sp);
    printf("DS    = %04X  (PSP segment)\n", init_ds);
    printf("ES    = %04X  (PSP segment)\n", init_es);
    printf("AX=0000  BX=0000  CX=0000  DX=0000\n");
    puts("PSP:0000 = CD 20 (INT 20h termination vector)");
    puts("PSP:0080 = 00 0D (empty command tail)");
    puts("");
}

static void show_demo(void)
{
    puts("\n--- Worked Relocation Example from Slides (L = 2410h, H = 0040h) ---");
    puts("Entry  Rel.Seg:Off   Image idx   File off   Old word   New word");
    puts("---------------------------------------------------------------");
    puts("  1      0003:0006      0036h      0076h      000Ah      241Ah");
    puts("  2      0004:0012      0052h      0092h      0004h      2414h");
    puts("");
    puts("Entry 1: i = 3*16 + 6 = 54 = 0036h; file offset = 0040h + 0036h = 0076h;");
    puts("         new = (000Ah + 2410h) mod 2^16 = 241Ah at 2413:0006 (phys 24136h).");
    puts("Entry 2: i = 4*16 + 18 = 82 = 0052h; file offset = 0040h + 0052h = 0092h;");
    puts("         new = (0004h + 2410h) mod 2^16 = 2414h.");
    puts("");
}

static void show_help(void)
{
    puts("Commands:");
    puts(" load(filename)   - load and relocate an MZ EXE (e.g. load(hello.exe))");
    puts(" setseg(hex)      - set PSP segment (e.g. setseg(1000)); reload relocations");
    puts(" show             - show memory layout, PSP, first image bytes");
    puts(" reloc            - show relocation entries (old/new words, addresses)");
    puts(" regs             - show initial CPU registers");
    puts(" demo             - show the slide worked relocation example");
    puts(" run              - execute the loaded EXE via DOS to display name");
    puts(" help             - show commands");
    puts(" exit             - quit");
}

int main(void)
{
    char line[INPUT_SIZE];
    char fname[64];
    unsigned int seg;
    int used, scanned;

    puts("Experiment 3.10 - DOS MZ EXE Loader");
    puts("Default PSP segment: 1000h (load segment L = 1010h)");
    show_help();

    for (;;) {
        printf("cmd>");
        if (fgets(line, sizeof(line), stdin) == NULL) break;
        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "exit") == 0) {
            break;
        } else if (strcmp(line, "help") == 0) {
            show_help();
        } else if (strcmp(line, "show") == 0) {
            show_mem();
        } else if (strcmp(line, "reloc") == 0) {
            show_reloc();
        } else if (strcmp(line, "regs") == 0) {
            show_regs();
        } else if (strcmp(line, "demo") == 0) {
            show_demo();
        } else if (strcmp(line, "run") == 0) {
            if (!loaded) {
                puts("Nothing loaded yet.");
            } else {
                printf("Executing %s via DOS...\n", loaded_name);
                system(loaded_name);
            }
        } else if (strncmp(line, "load(", 5) == 0) {
            used = 0;
            scanned = sscanf(line, "load(%63[^)]) %n", fname, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                if (load_exe(fname) == 0) {
                    show_header();
                }
            } else {
                puts("Usage: load(hello.exe)");
            }
        } else if (strncmp(line, "setseg(", 7) == 0) {
            used = 0;
            scanned = sscanf(line, "setseg(%31[^)]) %n", fname, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                seg = parse_hex(fname);
                if (seg == 0) {
                    puts("Error: segment must be non-zero.");
                } else {
                    psp_seg = seg & 0xFFFFU;
                    load_seg = (psp_seg + 0x10U) & 0xFFFFU;
                    printf("PSP segment set to %04Xh, load segment L = %04Xh\n",
                           psp_seg, load_seg);
                    if (loaded) {
                        if (load_exe(loaded_name) == 0) {
                            puts("Re-loaded and re-applied relocations with new L.");
                            show_regs();
                        }
                    }
                }
            } else {
                puts("Usage: setseg(1000)   (hexadecimal)");
            }
        } else if (line[0] != '\0') {
            puts("Unknown command. Type help.");
        }
    }

    puts("Simulation finished.");
    return 0;
}