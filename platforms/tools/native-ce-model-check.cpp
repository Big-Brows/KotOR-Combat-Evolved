#include <cstdio>
#include <cstring>

FILE* K1OpenNativeModel(FILE* input);

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    FILE* raw = fopen(argv[2], "rb");
    FILE* input = fopen(argv[1], "rb");
    if (!raw || !input) return 2;
    FILE* a = K1OpenNativeModel(input);
    input = fopen(argv[1], "rb");
    if (!a || !input) return 3;
    FILE* b = K1OpenNativeModel(input);
    if (!b || fseek(a, 37, SEEK_SET) || ftell(b) != 0) return 4;
    if (fseek(a, 0, SEEK_SET) || K1OpenNativeModel(raw) != raw) return 5;
    int next;
    do {
        next = fgetc(raw);
        if (fgetc(a) != next || fgetc(b) != next) return 6;
    } while (next != EOF);
    const bool error = ferror(a) || ferror(b) || ferror(raw);
    fclose(a);
    fclose(b);
    fclose(raw);
    return error ? 7 : 0;
}
