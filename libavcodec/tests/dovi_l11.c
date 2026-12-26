/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include <string.h>

#include "libavcodec/avcodec.h"
#include "libavcodec/dovi_rpu.h"
#include "libavutil/avassert.h"
#include "libavutil/mem.h"

int main(void)
{
    AVDOVIMetadata *m = av_dovi_metadata_alloc(NULL);
    AVDOVIDataMapping *map;
    AVDOVIDmData *ext;

    av_assert0(m);
    *av_dovi_get_header(m) = (AVDOVIRpuDataHeader) {
        .rpu_type = 2, .rpu_format = 18, .vdr_rpu_profile = 1,
        .coef_log2_denom = 13, .bl_bit_depth = 10, .el_bit_depth = 10,
        .vdr_bit_depth = 12, .disable_residual_flag = 1,
    };
    map = av_dovi_get_mapping(m);
    map->num_x_partitions = map->num_y_partitions = 1;
    map->nlq_method_idc = AV_DOVI_NLQ_NONE;
    for (int c = 0; c < 3; c++) {
        map->curves[c].num_pivots = 2;
        map->curves[c].pivots[1] = 1023;
        map->curves[c].poly_order[0] = 1;
        map->curves[c].poly_coef[0][1] = 8192;
    }
    *av_dovi_get_color(m) = ff_dovi_color_default;
    m->num_ext_blocks = 2;
    *av_dovi_get_ext(m, 0) = (AVDOVIDmData) { .level = 254, .l254 = { 0, 2 } };
    ext = av_dovi_get_ext(m, 1);
    ext->level = 11;
    ext->l11.content_type = 1;

    for (int byte = 0; byte < 32; byte++) {
        DOVIContext enc = { .cfg.dv_profile = 8 }, dec = { .cfg.dv_profile = 8 };
        AVDOVIMetadata *parsed = NULL;
        const AVDOVIDmData *dm;
        uint8_t *buf, *rpu;
        int size;

        ext->l11.whitepoint = byte & 15;
        ext->l11.reference_mode_flag = byte >> 4;
        av_assert0(ff_dovi_rpu_generate(&enc, m, 0, &buf, &size) == 0);
        /* The decoder consumes unescaped data with a NAL prefix. */
        rpu = av_mallocz(1 + size + AV_INPUT_BUFFER_PADDING_SIZE);
        av_assert0(rpu);
        rpu[0] = 25;
        memcpy(rpu + 1, buf, size);
        av_assert0(ff_dovi_rpu_parse(&dec, rpu, size + 1, AV_EF_EXPLODE) == 0);
        av_assert0(ff_dovi_get_metadata(&dec, &parsed) > 0);
        dm = av_dovi_find_level(parsed, 11);
        /* Pin the packed byte independently of the round trip. */
        av_assert0(dm && dm->dvbridge_original_length == 4);
        av_assert0(!memcmp(dm->dvbridge_original_bytes, (uint8_t[]){ 1, byte, 0, 0 }, 4));
        av_assert0(dm->l11.content_type == 1 && dm->l11.whitepoint == (byte & 15));
        av_assert0(dm->l11.reference_mode_flag == byte >> 4);
        av_free(parsed);
        av_free(rpu);
        av_free(buf);
        ff_dovi_ctx_unref(&dec);
        ff_dovi_ctx_unref(&enc);
    }
    av_free(m);
    return 0;
}
