/*
 * exword_decrypt - native replacement for exword_decrypt.exe (macOS/Linux).
 *
 * Decrypts the files of an unpacked CASIO EX-word add-on dictionary, the
 * same way exword_tools' LibraryInstaller does on Windows with MDSR2.dll:
 *
 *   1. ExwordLib.bin (32 bytes, from the add-on's CAB) is decrypted with
 *      the fixed master key "1357913564208642". The result is the
 *      dictionary's 32-byte file key.
 *   2. Every regular file in the dictionary folder is decrypted with that
 *      file key, in place (or into -o OUTDIR).
 *
 * Usage:
 *   exword_decrypt [-o OUTDIR] [-n] ExwordLib.bin DIR_OR_FILE...
 *   exword_decrypt -K ExwordLib.bin          print the file key (hex)
 *   exword_decrypt -e [-o OUTDIR] ExwordLib.bin FILE...   re-encrypt
 */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "mdsr.h"

static const char MAIN_KEY[] = "1357913564208642";

static int g_encrypt = 0, g_dry = 0;
static const char *g_outdir = NULL;

static int read_file(const char *path, uint8_t **buf, size_t *len)
{
    FILE *f = fopen(path, "rb");
    long n;
    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f); return -1;
    }
    *buf = malloc(n ? (size_t)n : 1);
    if (!*buf) { fclose(f); return -1; }
    if (n && fread(*buf, 1, (size_t)n, f) != (size_t)n) { free(*buf); fclose(f); return -1; }
    fclose(f);
    *len = (size_t)n;
    return 0;
}

static int write_file(const char *path, const uint8_t *buf, size_t len)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    if (len && fwrite(buf, 1, len, f) != len) { fclose(f); return -1; }
    return fclose(f);
}

static int load_file_key(const char *keyfile, uint8_t key[32])
{
    uint8_t *buf; size_t len;
    mdsr_ctx ctx;
    if (read_file(keyfile, &buf, &len) != 0) {
        fprintf(stderr, "exword_decrypt: cannot read %s: %s\n", keyfile, strerror(errno));
        return -1;
    }
    if (len < 32) {
        fprintf(stderr, "exword_decrypt: %s is %zu bytes, expected at least 32\n", keyfile, len);
        free(buf); return -1;
    }
    mdsr_init(&ctx, (const uint8_t *)MAIN_KEY, 16);
    mdsr_decrypt(&ctx, buf, key, 32);
    free(buf);
    return 0;
}

static const char *base_name(const char *p)
{
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

static int process_file(const char *path, const mdsr_ctx *ctx)
{
    uint8_t *in, *out;
    size_t len;
    char dest[4096];
    const char *target = path;

    if (g_outdir) {
        if (snprintf(dest, sizeof dest, "%s/%s", g_outdir, base_name(path)) >= (int)sizeof dest) {
            fprintf(stderr, "exword_decrypt: path too long: %s\n", path); return -1;
        }
        target = dest;
    }
    if (g_dry) { printf("would %s %s -> %s\n", g_encrypt ? "encrypt" : "decrypt", path, target); return 0; }
    if (read_file(path, &in, &len) != 0) {
        fprintf(stderr, "exword_decrypt: cannot read %s: %s\n", path, strerror(errno)); return -1;
    }
    out = malloc(len ? len : 1);
    if (!out) { free(in); return -1; }
    if (g_encrypt) mdsr_encrypt(ctx, in, out, len);
    else           mdsr_decrypt(ctx, in, out, len);
    if (write_file(target, out, len) != 0) {
        fprintf(stderr, "exword_decrypt: cannot write %s: %s\n", target, strerror(errno));
        free(in); free(out); return -1;
    }
    printf("%s %s%s%s\n", g_encrypt ? "Encrypted" : "Decrypted", path,
           g_outdir ? " -> " : "", g_outdir ? target : "");
    free(in); free(out);
    return 0;
}

static int process_dir(const char *dir, const mdsr_ctx *ctx)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    int rc = 0;
    if (!d) { fprintf(stderr, "exword_decrypt: cannot open %s: %s\n", dir, strerror(errno)); return -1; }
    while ((e = readdir(d)) != NULL) {
        char p[4096];
        struct stat st;
        if (e->d_name[0] == '.') continue;          /* ., .., .DS_Store etc. */
        if (snprintf(p, sizeof p, "%s/%s", dir, e->d_name) >= (int)sizeof p) continue;
        if (stat(p, &st) != 0 || !S_ISREG(st.st_mode)) continue;   /* files only, like the original */
        if (process_file(p, ctx) != 0) rc = -1;
    }
    closedir(d);
    return rc;
}

static void usage(void)
{
    fprintf(stderr,
        "usage: exword_decrypt [-o OUTDIR] [-n] ExwordLib.bin DIR_OR_FILE...\n"
        "       exword_decrypt -K ExwordLib.bin\n"
        "       exword_decrypt -e [-o OUTDIR] ExwordLib.bin FILE...\n"
        "\n"
        "  Decrypts the unpacked files of a CASIO EX-word add-on dictionary.\n"
        "  Without -o, files are decrypted IN PLACE (as exword_decrypt.exe did).\n"
        "  -o DIR  write results to DIR instead of overwriting\n"
        "  -n      dry run: list what would be done\n"
        "  -K      print the decrypted 32-byte file key in hex and exit\n"
        "  -e      encrypt instead of decrypt\n");
}

int main(int argc, char **argv)
{
    uint8_t key[32];
    mdsr_ctx ctx;
    int c, i, rc = 0, show_key = 0;

    while ((c = getopt(argc, argv, "o:nKeh")) != -1) {
        switch (c) {
        case 'o': g_outdir = optarg; break;
        case 'n': g_dry = 1; break;
        case 'K': show_key = 1; break;
        case 'e': g_encrypt = 1; break;
        default: usage(); return c == 'h' ? 0 : 2;
        }
    }
    if (optind >= argc || (!show_key && optind + 1 >= argc)) { usage(); return 2; }
    if (load_file_key(argv[optind], key) != 0) return 1;
    if (show_key) {
        for (i = 0; i < 32; i++) printf("%02x", key[i]);
        printf("\n");
        return 0;
    }
    if (g_outdir && !g_dry && mkdir(g_outdir, 0777) != 0 && errno != EEXIST) {
        fprintf(stderr, "exword_decrypt: cannot create %s: %s\n", g_outdir, strerror(errno));
        return 1;
    }
    mdsr_init(&ctx, key, 32);
    for (i = optind + 1; i < argc; i++) {
        struct stat st;
        if (stat(argv[i], &st) != 0) {
            fprintf(stderr, "exword_decrypt: %s: %s\n", argv[i], strerror(errno)); rc = 1; continue;
        }
        if (S_ISDIR(st.st_mode)) { if (process_dir(argv[i], &ctx) != 0) rc = 1; }
        else if (process_file(argv[i], &ctx) != 0) rc = 1;
    }
    return rc;
}
