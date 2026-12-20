/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H

typedef struct {
    unsigned int width;
    unsigned int rows;
    int pitch;
    FT_Int left;
    FT_Int top;
    FT_Pos hori_adv;
    unsigned char *buf;
    size_t buf_len;
} snap_t;

static snap_t capture_slot(FT_GlyphSlot slot) {
    snap_t s = {0};
    s.width = slot->bitmap.width;
    s.rows = slot->bitmap.rows;
    s.pitch = slot->bitmap.pitch;
    s.left = slot->bitmap_left;
    s.top = slot->bitmap_top;
    s.hori_adv = slot->metrics.horiAdvance;
    size_t row_bytes = (size_t)(s.pitch < 0 ? -s.pitch : s.pitch);
    s.buf_len = row_bytes * (size_t)s.rows;
    if (s.buf_len > 0 && slot->bitmap.buffer) {
        s.buf = malloc(s.buf_len);
        assert(s.buf != NULL);
        memcpy(s.buf, slot->bitmap.buffer, s.buf_len);
    }
    return s;
}

static void assert_snap_eq(const snap_t *a, const snap_t *b, const char *label, FT_ULong cp) {
    if (a->width != b->width || a->rows != b->rows || a->pitch != b->pitch ||
        a->left != b->left || a->top != b->top || a->hori_adv != b->hori_adv ||
        a->buf_len != b->buf_len ||
        (a->buf_len > 0 && memcmp(a->buf, b->buf, a->buf_len) != 0)) {
        fprintf(stderr, "FAIL %s for U+%04lX: (%ux%u, left=%d top=%d adv=%ld) vs (%ux%u, left=%d top=%d adv=%ld)\n",
                label, cp, a->width, a->rows, a->left, a->top, (long)a->hori_adv,
                b->width, b->rows, b->left, b->top, (long)b->hori_adv);
        abort();
    }
}

int main(void) {
    const char *root = getenv("MACSMOOTH_FONT_ROOT");
    if (!root || !*root) root = "macos_rootfs";
    char path[1024];
    snprintf(path, sizeof(path), "%s/System/Library/Fonts/SFNS.ttf", root);
    if (access(path, R_OK) != 0) {
        printf("SKIP: reference font not found at %s\n", path);
        return 77;
    }

    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);

    FT_Face face = NULL;
    assert(FT_New_Face(lib, path, 0, &face) == 0);
    assert(FT_Set_Pixel_Sizes(face, 0, 26) == 0);

    static const FT_ULong cps[] = {'A', 'H', 'e', 'g', 'm', '0', 'W'};
    for (size_t i = 0; i < sizeof(cps) / sizeof(cps[0]); i++) {
        FT_ULong cp = cps[i];
        FT_UInt gid = FT_Get_Char_Index(face, cp);
        assert(gid != 0);

        /* 1. FT_Load_Char with FT_LOAD_RENDER */
        assert(FT_Load_Char(face, cp, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
        snap_t s_char = capture_slot(face->glyph);
        assert(s_char.width > 0 && s_char.rows > 0);

        /* 2. FT_Load_Glyph with FT_LOAD_RENDER */
        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) == 0);
        snap_t s_glyph = capture_slot(face->glyph);

        /* 3. FT_Load_Glyph (outline) + manual FT_Render_Glyph */
        assert(FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING) == 0);
        assert(face->glyph->format == FT_GLYPH_FORMAT_OUTLINE);
        assert(FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0);
        snap_t s_split = capture_slot(face->glyph);

        assert_snap_eq(&s_char, &s_glyph, "Load_Char vs Load_Glyph", cp);
        assert_snap_eq(&s_glyph, &s_split, "Load_Glyph(RENDER) vs Load+Render", cp);

        free(s_char.buf);
        free(s_glyph.buf);
        free(s_split.buf);
    }

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    printf("PASS: test_reentrancy\n");
    return 0;
}
