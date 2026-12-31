#include <libavformat/avformat.h>
#include <libavutil/mem.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

static const unsigned char wave[] = {
    'R','I','F','F',40,0,0,0,'W','A','V','E',
    'f','m','t',' ',16,0,0,0,1,0,1,0,0x40,0x1f,0,0,
    0x40,0x1f,0,0,1,0,8,0,'d','a','t','a',4,0,0,0,128,129,130,131
};
static int mem_read(void *opaque, uint8_t *dst, int size)
{
    size_t *offset = opaque;
    size_t remaining = sizeof wave - *offset;
    if (!remaining) return AVERROR_EOF;
    if ((size_t)size > remaining) size = (int)remaining;
    memcpy(dst, wave + *offset, size);
    *offset += size;
    return size;
}
int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    const int custom = !strcmp(argv[1], "null");
    AVFormatContext *input = NULL;
    AVIOContext *io = NULL;
    size_t offset = 0;
    const char *name = "fixture.wav";
    if (custom) {
        input = avformat_alloc_context();
        uint8_t *buffer = av_malloc(4096);
        if (!input || !buffer) return 2;
        io = avio_alloc_context(buffer, 4096, 0, &offset, mem_read, NULL, NULL);
        if (!io) return 2;
        input->pb = io;
        input->flags |= AVFMT_FLAG_CUSTOM_IO;
        name = NULL;
    } else {
        FILE *f = fopen(name, "wb");
        if (!f || fwrite(wave, 1, sizeof wave, f) != sizeof wave || fclose(f)) return 2;
    }
    int result = avformat_open_input(&input, name, NULL, NULL);
    if (result < 0 || !input || input->nb_streams != 1) return 1;
    AVPacket *packet = av_packet_alloc();
    if (!packet || av_read_frame(input, packet) < 0 || packet->size != 4 ||
        memcmp(packet->data, wave + sizeof wave - 4, 4)) return 1;
    av_packet_free(&packet);
    avformat_close_input(&input);
    if (io) { av_freep(&io->buffer); avio_context_free(&io); }
    printf("PASS %s: demux and correct PCM packet\n", argv[1]);
    return 0;
}
