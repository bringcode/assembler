#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "assembler.h"
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#define PATH_LITERAL(s) L##s
#define OPEN_FILE _wfopen
#define PATH_COMPARE wcscmp
#define PATH_LENGTH wcslen
#define SAME_PATH _wcsicmp
static bool same_file(FILE *input, const wchar_t *output) {
    HANDLE h = CreateFileW(output, FILE_READ_ATTRIBUTES,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION x, y;
    bool ok = GetFileInformationByHandle((HANDLE)_get_osfhandle(_fileno(input)), &x) &&
              GetFileInformationByHandle(h, &y);
    CloseHandle(h);
    return ok && x.dwVolumeSerialNumber == y.dwVolumeSerialNumber &&
           x.nFileIndexHigh == y.nFileIndexHigh && x.nFileIndexLow == y.nFileIndexLow;
}
#else
#include <sys/stat.h>
#include <unistd.h>
#define PATH_LITERAL(s) s
#define OPEN_FILE fopen
#define PATH_COMPARE strcmp
#define PATH_LENGTH strlen
#define SAME_PATH strcmp
static bool same_file(FILE *input, const char *output) {
    struct stat x, y;
    return fstat(fileno(input), &x) == 0 && stat(output, &y) == 0 &&
           x.st_dev == y.st_dev && x.st_ino == y.st_ino;
}
#endif

static PathChar *with_extension(const PathChar *path, const PathChar *ext) {
    size_t n = PATH_LENGTH(path), start = 0, cut = n;
    for (size_t i = 0; i < n; ++i) {
        if (path[i] == '/' || path[i] == '\\') { start = i + 1; cut = n; }
        if (path[i] == '.' && i > start) cut = i;
    }
    size_t suffix = PATH_LENGTH(ext) + 1;
    PathChar *result = resize(NULL, cut + suffix, sizeof(*path));
    memcpy(result, path, cut * sizeof(*path));
    memcpy(result + cut, ext, suffix * sizeof(*path));
    return result;
}

#ifdef _WIN32
int wmain(int argc, wchar_t **argv) {
#else
int main(int argc, char **argv) {
#endif
    Assembly assembly = {0};
    bool list = false;
    const PathChar *source = NULL, *output = NULL;
    for (int i = 1; i < argc; ++i) {
        if (PATH_COMPARE(argv[i], PATH_LITERAL("--list")) == 0) list = true;
        else if (PATH_COMPARE(argv[i], PATH_LITERAL("--jal-a0")) == 0) assembly.jal_a0 = true;
        else if (PATH_COMPARE(argv[i], PATH_LITERAL("-o")) == 0 && i+1 < argc && !output)
            output = argv[++i];
        else if (argv[i][0] == '-') fail("unknown or incomplete option");
        else if (!source) source = argv[i];
        else if (!output) output = argv[i];
        else fail("too many paths");
    }
    if (!source) fail("usage: assembler [--list] [--jal-a0] SOURCE.s [-o OUTPUT.bin]");
#ifdef _WIN32
    int bytes = WideCharToMultiByte(CP_UTF8, 0, source, -1, NULL, 0, NULL, NULL);
    if (!bytes) fail("invalid input path");
    char *utf8 = resize(NULL, (size_t)bytes, 1);
    WideCharToMultiByte(CP_UTF8, 0, source, -1, utf8, bytes, NULL, NULL);
    input_name = utf8;
#else
    input_name = source;
#endif
    PathChar *default_output = output ? NULL : with_extension(source, PATH_LITERAL(".bin"));
    if (!output) output = default_output;
    PathChar *listing = list ? with_extension(output, PATH_LITERAL(".lst")) : NULL;
    FILE *input = OPEN_FILE(source, PATH_LITERAL("rb"));
    if (!input) fail("cannot open source file");
    if (same_file(input, output)) fail("input and output refer to the same file");
    if (listing && (SAME_PATH(listing, output) == 0 || same_file(input, listing)))
        fail("listing path conflicts with binary or source");
    read_source(&assembly, input);
    fclose(input);
    size_t size;
    uint8_t *image = assemble(&assembly, &size);
    if (listing) write_listing(listing, &assembly, image);
    write_binary(output, image, size);
    printf("Wrote %zu bytes (load at 0x%08x).\n", size, (unsigned)LOAD_ADDRESS);
    free(image);
    free_assembly(&assembly);
    free(listing);
    free(default_output);
#ifdef _WIN32
    free(utf8);
#endif
    return EXIT_SUCCESS;
}
