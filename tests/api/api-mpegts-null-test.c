/*
 * This file is part of FFmpeg.
 *
 * FFmpeg is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * FFmpeg is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with FFmpeg; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "libavutil/mem.h"
#include "libavformat/avformat.h"

static int read_packet(void *opaque, uint8_t *buf, int buf_size)
{
    int *count = opaque;
    /* A null packet can still carry the start of a discarded PES. */
    static const uint8_t pes[] = { 0, 0, 1, 0xe0, 0, 4, 0x80, 0, 0, 0x42 };

    if (*count == 16)
        return AVERROR_EOF;
    if (buf_size < 188)
        return AVERROR(EINVAL);

    memset(buf, 0xff, 188);
    buf[0] = 0x47;
    buf[1] = 0x5f;
    buf[2] = *count < 8 ? 0xff : 0xfe;
    buf[3] = 0x10 | ((*count)++ & 7);
    memcpy(buf + 4, pes, sizeof(pes));
    return 188;
}

int main(void)
{
    AVFormatContext *fmt = avformat_alloc_context();
    AVPacket *pkt = av_packet_alloc();
    AVIOContext *io = NULL;
    int count = 0, ret = 1;
    uint8_t *buf = av_malloc(4096);

    if (!fmt || !pkt || !buf)
        goto end;
    io = avio_alloc_context(buf, 4096, 0, &count, read_packet, NULL, NULL);
    if (!io)
        goto end;
    fmt->pb = io;
    if (avformat_open_input(&fmt, NULL, av_find_input_format("mpegts"), NULL) < 0)
        goto end;
    if (av_read_frame(fmt, pkt) < 0)
        goto end;
    if (fmt->nb_streams != 1 || fmt->streams[pkt->stream_index]->id != 0x1ffe) {
        fprintf(stderr, "Expected only PID 0x1ffe, got %u streams, first PID %#x\n",
                fmt->nb_streams, fmt->streams[pkt->stream_index]->id);
        goto end;
    }
    if (pkt->size != 1 || pkt->data[0] != 0x42)
        goto end;
    ret = 0;

end:
    av_packet_free(&pkt);
    avformat_close_input(&fmt);
    av_free(io ? io->buffer : buf);
    avio_context_free(&io);
    return ret;
}
