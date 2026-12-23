/* Convert one local MP3 into interleaved signed 16-bit samples. */
#include <stdio.h>
#include <stdlib.h>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#include "minimp3_ex.h"

int main(int argc, char **argv)
{
    mp3dec_t dec;
    mp3dec_file_info_t info = {0};
    if (argc != 3 || mp3dec_load(&dec, argv[1], &info, NULL, NULL))
        return 1;

    FILE *out = fopen(argv[2], "wb");
    if (!out)
    {
        perror(argv[2]);
        free(info.buffer);
        return 1;
    }
    size_t written = fwrite(info.buffer, sizeof(*info.buffer), info.samples, out);
    free(info.buffer);
    if (fclose(out) || written != info.samples)
        return 1;
    printf("%d %d %zu\n", info.hz, info.channels, info.samples);
    return 0;
}
