#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "assembler.h"
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

void little_endian(uint8_t *out, uint32_t value, size_t width) {
    for (size_t i = 0; i < width; ++i) out[i] = (uint8_t)(value >> (8 * i));
}

/* Commit only a fully written image. Concurrent invocations get different temporary files. */
static FILE *open_output(const PathChar *path, PathChar **temporary_path) {
#ifdef _WIN32
    size_t length = wcslen(path) + 48;
    PathChar *temp = resize(NULL, length, sizeof(*temp));
    FILE *file = NULL;
    for (int attempt = 0; attempt < 100; ++attempt) {
        swprintf(temp, length, L"%ls.%lu.%d.tmp", path, (unsigned long)GetCurrentProcessId(), attempt);
        HANDLE h = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS) continue;
            fail("cannot create temporary output (Windows error %lu)", (unsigned long)GetLastError());
        }
        /* Transfer ownership of the handle to the C stream. */
        int fd = _open_osfhandle((intptr_t)h, _O_BINARY);
        if (fd >= 0) file = _fdopen(fd, "wb");
        if (!file) {
            if (fd < 0) CloseHandle(h); else _close(fd);
            DeleteFileW(temp);
            fail("cannot open output stream");
        }
        break;
    }
    if (!file) fail("cannot create temporary output");
#else
    size_t length = strlen(path) + sizeof(".XXXXXX");
    PathChar *temp = resize(NULL, length, 1);
    snprintf(temp, length, "%s.XXXXXX", path);
    int fd = mkstemp(temp);
    if (fd < 0) fail("cannot create temporary output: %s", strerror(errno));
    FILE *file = fdopen(fd, "wb");
    if (!file) { close(fd); unlink(temp); fail("cannot open output stream"); }
#endif
    *temporary_path = temp;
    return file;
}

static void finish_output(FILE *file, PathChar *temp, const PathChar *path, bool ok) {
    if (fclose(file) != 0) ok = false;
#ifdef _WIN32
    if (!ok || !MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(temp);
        fail("cannot save output file");
    }
#else
    if (!ok || rename(temp, path) != 0) {
        remove(temp);
        fail("cannot save output file");
    }
#endif
    free(temp);
}

void write_binary(const PathChar *path, const uint8_t *image, size_t size) {
    PathChar *temp;
    FILE *file = open_output(path, &temp);
    bool ok = fwrite(image, 1, size, file) == size;
    finish_output(file, temp, path, ok);
}

static void list_bytes(FILE *file, const uint8_t *image, uint32_t addr, uint32_t size,
                       const char *source) {
    while (size) {
        unsigned count = size < 4 ? size : 4;
        uint32_t word = 0;
        for (unsigned i = 0; i < count; ++i)
            word |= (uint32_t)image[addr - LOAD_ADDRESS + i] << (8 * i);
        fprintf(file, "%08" PRIX32 "  %0*" PRIX32 "  %s\n", addr, (int)(2*count), word, source);
        addr += count;
        size -= count;
        source = "";
    }
}

void write_listing(const PathChar *path, Assembly *a, const uint8_t *image) {
    PathChar *temp;
    FILE *file = open_output(path, &temp);
    const char regions[] = "TDB";
    for (Section section = TEXT; section < SECTION_COUNT; ++section) {
        for (size_t i = 0; i < a->count; ++i) {
            const Line *line = &a->lines[i];
            if (line->section != section || !line->size) continue;
            uint32_t addr = a->base[section] + line->offset;
            if (section == BSS)
                fprintf(file, "%08" PRIX32 "  --------  %s  [%" PRIu32 " bytes]\n",
                        addr, line->original, line->size);
            else list_bytes(file, image, addr, line->size, line->original);
        }
        if (section == TEXT) {
            uint32_t end = LOAD_ADDRESS + a->length[TEXT];
            list_bytes(file, image, end, a->base[DATA] - end, "(padding)");
        }
    }
    fputs("\nSYMBOLS\n", file);
    for (size_t i = 0; i < a->symbol_count; ++i) {
        Symbol *sym = &a->symbols[i];
        char region = '=';
        if (sym->kind == LABEL) region = regions[sym->definition->section];
        else if (sym->kind == IMAGE_START) region = 'T';
        else if (sym->kind == DATA_START) region = 'D';
        else if (sym->kind == BSS_START || sym->kind == BSS_END) region = 'B';
        fprintf(file, "%-20s %08" PRIX32 " %c%s\n", sym->name, symbol_value(a, sym).bits,
                region, sym->global ? " G" : "");
    }
    finish_output(file, temp, path, !ferror(file));
}
