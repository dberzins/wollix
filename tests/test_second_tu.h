// test_second_tu.h - the functions tests/test_second_tu.c defines for the
// main test TU, which declares them through this header so both sides see
// one signature.
#ifndef TEST_SECOND_TU_H_
#define TEST_SECOND_TU_H_

// Measures "Hello" as a C string and as the first 5 bytes of a longer
// slice, from the second TU.
void second_tu_measure(WLX_Context *ctx, WLX_Text_Style style,
                       float *out_cstr_w, float *out_cstr_h,
                       float *out_slice_w, float *out_slice_h);

// Records, in this order: "Hello" as a C string, "He" as a slice, then a
// shadow, a glow and a vertical gradient over r.
void second_tu_record(WLX_Context *ctx, WLX_Text_Style style, WLX_Rect r);

// Draws, in this order over r: a rect, an outline of 2, a rounded rect, a
// rounded outline of 3, a line along its diagonal of 4, and all of texture.
void second_tu_draw(WLX_Context *ctx, WLX_Texture texture, WLX_Rect r);

// The frame time, read from the second TU.
float second_tu_frame_time(const WLX_Context *ctx);

#endif // TEST_SECOND_TU_H_
