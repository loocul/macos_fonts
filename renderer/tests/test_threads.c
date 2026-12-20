/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#define NUM_THREADS 8
#define NUM_ITERS 300

static char g_fonts[5][1024];

static void *worker(void *arg) {
    int tid = *(int *)arg;
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);

    for (int iter = 0; iter < NUM_ITERS; iter++) {
        const char *fpath = g_fonts[(tid + iter) % 5];
        FT_Face face = NULL;
        assert(FT_New_Face(lib, fpath, 0, &face) == 0);
        assert(FT_Set_Pixel_Sizes(face, 0, (FT_UInt)(20 + (iter % 15))) == 0);

        static const FT_ULong cps[] = {'A', 'g', 'm', '0', 0xF8FFUL};
        for (size_t k = 0; k < sizeof(cps) / sizeof(cps[0]); k++) {
            FT_ULong cp = cps[k];
            FT_Load_Char(face, cp, FT_LOAD_NO_HINTING | FT_LOAD_RENDER);
            FT_UInt gid = FT_Get_Char_Index(face, cp);
            if (gid != 0) {
                FT_Load_Glyph(face, gid, FT_LOAD_NO_HINTING | FT_LOAD_RENDER);
            }
        }
        FT_Done_Face(face);
    }

    FT_Done_FreeType(lib);
    return NULL;
}

int main(void) {
    const char *root = getenv("MACSMOOTH_FONT_ROOT");
    if (!root || !*root) root = "macos_rootfs";

    snprintf(g_fonts[0], sizeof(g_fonts[0]), "%s/System/Library/Fonts/SFNS.ttf", root);
    snprintf(g_fonts[1], sizeof(g_fonts[1]), "%s/System/Library/Fonts/NewYork.ttf", root);
    snprintf(g_fonts[2], sizeof(g_fonts[2]), "%s/System/Library/Fonts/Menlo.ttc", root);
    snprintf(g_fonts[3], sizeof(g_fonts[3]),
             "%s/System/Applications/Utilities/Terminal.app/Contents/Resources/Fonts/SF-Mono-Regular.otf",
             root);
    snprintf(g_fonts[4], sizeof(g_fonts[4]), "%s/System/Library/Fonts/LastResort.otf", root);
    for (int i = 0; i < 5; i++) {
        if (access(g_fonts[i], R_OK) != 0) {
            printf("SKIP: reference font not found at %s\n", g_fonts[i]);
            return 77;
        }
    }

    pthread_t threads[NUM_THREADS];
    int tids[NUM_THREADS];
    for (int i = 0; i < NUM_THREADS; i++) {
        tids[i] = i;
        assert(pthread_create(&threads[i], NULL, worker, &tids[i]) == 0);
    }
    for (int i = 0; i < NUM_THREADS; i++) {
        assert(pthread_join(threads[i], NULL) == 0);
    }

    printf("PASS: test_threads (%d threads x %d iters)\n", NUM_THREADS, NUM_ITERS);
    return 0;
}
