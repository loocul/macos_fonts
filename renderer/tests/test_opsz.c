/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H

static void find_axes(FT_Face face, FT_UInt *num_axes, FT_UInt *opsz_idx, FT_UInt *wght_idx) {
    FT_MM_Var *mm = NULL;
    assert(FT_Get_MM_Var(face, &mm) == 0 && mm != NULL);
    *num_axes = mm->num_axis;
    *opsz_idx = (FT_UInt)-1;
    *wght_idx = (FT_UInt)-1;
    for (FT_UInt i = 0; i < mm->num_axis; i++) {
        if (mm->axis[i].tag == FT_MAKE_TAG('o', 'p', 's', 'z')) *opsz_idx = i;
        if (mm->axis[i].tag == FT_MAKE_TAG('w', 'g', 'h', 't')) *wght_idx = i;
    }
    FT_Done_MM_Var(face->glyph->library, mm);
    assert(*opsz_idx != (FT_UInt)-1);
}

static double read_axis_val(FT_Face face, FT_UInt num_axes, FT_UInt idx) {
    FT_Fixed coords[32];
    assert(num_axes <= 32);
    assert(FT_Get_Var_Design_Coordinates(face, num_axes, coords) == 0);
    return (double)coords[idx] / 65536.0;
}

static void assert_close(double got, double expected, const char *label) {
    if (fabs(got - expected) > 0.01) {
        fprintf(stderr, "FAIL %s: expected %.4f, got %.4f\n", label, expected, got);
        abort();
    }
}

static int run_disabled_check(const char *p_sfns, const char *p_ny) {
    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);

    FT_Face sf = NULL, ny = NULL;
    assert(FT_New_Face(lib, p_sfns, 0, &sf) == 0);
    assert(FT_New_Face(lib, p_ny, 0, &ny) == 0);

    FT_UInt sf_n = 0, sf_opsz = 0, sf_wght = 0;
    FT_UInt ny_n = 0, ny_opsz = 0, ny_wght = 0;
    find_axes(sf, &sf_n, &sf_opsz, &sf_wght);
    find_axes(ny, &ny_n, &ny_opsz, &ny_wght);

    assert(FT_Set_Char_Size(sf, 0, 16 * 64, 72, 72) == 0);
    assert(FT_Set_Char_Size(ny, 0, 16 * 64, 72, 72) == 0);

    assert_close(read_axis_val(sf, sf_n, sf_opsz), 28.0, "MACSMOOTH_OPSZ=0 SFNS default");
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 256.0, "MACSMOOTH_OPSZ=0 NewYork default");

    FT_Done_Face(ny);
    FT_Done_Face(sf);
    FT_Done_FreeType(lib);
    return 0;
}

int main(int argc, char **argv) {
    const char *root = getenv("MACSMOOTH_FONT_ROOT");
    if (!root || !*root) root = "macos_rootfs";

    char p_sfns[1024], p_ny[1024];
    snprintf(p_sfns, sizeof(p_sfns), "%s/System/Library/Fonts/SFNS.ttf", root);
    snprintf(p_ny, sizeof(p_ny), "%s/System/Library/Fonts/NewYork.ttf", root);

    if (argc == 2 && strcmp(argv[1], "--check-disabled") == 0) {
        return run_disabled_check(p_sfns, p_ny);
    }

    char p_arabic[1024], p_india[1024];
    snprintf(p_arabic, sizeof(p_arabic), "%s/System/Library/Fonts/SFArabic.ttf", root);
    snprintf(p_india, sizeof(p_india), "%s/System/Library/Fonts/SFIndia.ttc", root);
    if (access(p_sfns, R_OK) != 0 || access(p_ny, R_OK) != 0 ||
        access(p_arabic, R_OK) != 0 || access(p_india, R_OK) != 0) {
        printf("SKIP: reference fonts not found under %s\n", root);
        return 77;
    }

    FT_Library lib = NULL;
    assert(FT_Init_FreeType(&lib) == 0);

    FT_Face sf = NULL, ny = NULL;
    assert(FT_New_Face(lib, p_sfns, 0, &sf) == 0);
    assert(FT_New_Face(lib, p_ny, 0, &ny) == 0);

    FT_UInt sf_n = 0, sf_opsz = 0, sf_wght = 0;
    FT_UInt ny_n = 0, ny_opsz = 0, ny_wght = 0;
    find_axes(sf, &sf_n, &sf_opsz, &sf_wght);
    find_axes(ny, &ny_n, &ny_opsz, &ny_wght);
    assert(sf_wght != (FT_UInt)-1);

    /* Case 1: 16pt@72dpi -> logical 12pt -> clamped to SFNS min 17.0, NewYork 12.0 */
    assert(FT_Set_Char_Size(sf, 0, 16 * 64, 72, 72) == 0);
    assert(FT_Set_Char_Size(ny, 0, 16 * 64, 72, 72) == 0);
    assert_close(read_axis_val(sf, sf_n, sf_opsz), 17.0, "SFNS 16@72 -> 17.0");
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 12.0, "NewYork 16@72 -> 12.0");

    /* Case 2: 72dpi is 96-DPI-scaled, explicit non-72 DPI is raw pt, pixel sizes are ignored */
    assert(FT_Set_Char_Size(sf, 0, 48 * 64, 72, 72) == 0);
    assert(FT_Set_Char_Size(ny, 0, 48 * 64, 72, 72) == 0);
    assert_close(read_axis_val(sf, sf_n, sf_opsz), 36.0, "SFNS 48@72 -> 36.0");
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 36.0, "NewYork 48@72 -> 36.0");
    assert(FT_Set_Char_Size(ny, 0, 48 * 64, 96, 96) == 0);
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 48.0, "NewYork 48@96 -> 48.0");
    assert(FT_Set_Char_Size(ny, 0, 48 * 64, 144, 144) == 0);
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 48.0, "NewYork 48@144 -> 48.0");
    assert(FT_Set_Char_Size(ny, 0, 48 * 64, 0, 0) == 0);
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 36.0, "NewYork FT_Set_Char_Size dpi=0 -> 36.0");
    FT_Face ny_px = NULL;
    assert(FT_New_Face(lib, p_ny, 0, &ny_px) == 0);
    assert(FT_Set_Pixel_Sizes(ny_px, 0, 48) == 0);
    assert_close(read_axis_val(ny_px, ny_n, ny_opsz), 256.0,
                 "NewYork FT_Set_Pixel_Sizes 48 ignored");
    FT_Done_Face(ny_px);
    FT_Face ny_req0 = NULL;
    assert(FT_New_Face(lib, p_ny, 0, &ny_req0) == 0);
    FT_Size_RequestRec req0 = {
        .type = FT_SIZE_REQUEST_TYPE_NOMINAL,
        .width = 0,
        .height = 48 * 64,
        .horiResolution = 0,
        .vertResolution = 0,
    };
    assert(FT_Request_Size(ny_req0, &req0) == 0);
    assert_close(read_axis_val(ny_req0, ny_n, ny_opsz), 256.0,
                 "NewYork FT_Request_Size dpi=0 ignored");
    FT_Done_Face(ny_req0);

    /* Case 3: 24pt@192dpi -> logical 24pt -> 24.0 on both (and FT_Request_Size) */
    FT_Size_RequestRec req = {
        .type = FT_SIZE_REQUEST_TYPE_NOMINAL,
        .width = 0,
        .height = 24 * 64,
        .horiResolution = 192,
        .vertResolution = 192,
    };
    assert(FT_Request_Size(sf, &req) == 0);
    assert(FT_Set_Char_Size(ny, 0, 24 * 64, 192, 192) == 0);
    assert_close(read_axis_val(sf, sf_n, sf_opsz), 24.0, "SFNS FT_Request_Size 24@192 -> 24.0");
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 24.0, "NewYork 24@192 -> 24.0");

    /* Case 4: 2048pt@72dpi metric probe ignored (keeps 24.0 on existing, 256.0 on fresh NewYork) */
    assert(FT_Set_Char_Size(sf, 0, 2048 * 64, 72, 72) == 0);
    assert_close(read_axis_val(sf, sf_n, sf_opsz), 24.0, "SFNS 2048@72 probe ignored");
    FT_Face ny_fresh = NULL;
    assert(FT_New_Face(lib, p_ny, 0, &ny_fresh) == 0);
    assert(FT_Set_Char_Size(ny_fresh, 0, 2048 * 64, 72, 72) == 0);
    assert_close(read_axis_val(ny_fresh, ny_n, ny_opsz), 256.0, "NewYork fresh 2048@72 ignored");
    FT_Done_Face(ny_fresh);

    /* Case 5: non-opsz wght=700 preserved alongside auto opsz */
    FT_Face sf_wght_face = NULL;
    assert(FT_New_Face(lib, p_sfns, 0, &sf_wght_face) == 0);
    FT_Fixed coords[32];
    assert(FT_Get_Var_Design_Coordinates(sf_wght_face, sf_n, coords) == 0);
    coords[sf_wght] = 700 << 16;
    assert(FT_Set_Var_Design_Coordinates(sf_wght_face, sf_n, coords) == 0);
    assert(FT_Set_Char_Size(sf_wght_face, 0, 16 * 64, 72, 72) == 0);
    assert_close(read_axis_val(sf_wght_face, sf_n, sf_opsz), 17.0, "SFNS wght=700 auto opsz -> 17.0");
    assert_close(read_axis_val(sf_wght_face, sf_n, sf_wght), 700.0, "SFNS wght=700 preserved");
    FT_Done_Face(sf_wght_face);

    /* Case 6: caller-explicit opsz=42.0 not clobbered */
    assert(FT_Get_Var_Design_Coordinates(sf, sf_n, coords) == 0);
    coords[sf_opsz] = 42 << 16;
    assert(FT_Set_Var_Design_Coordinates(sf, sf_n, coords) == 0);
    assert(FT_Set_Char_Size(sf, 0, 16 * 64, 72, 72) == 0);
    assert_close(read_axis_val(sf, sf_n, sf_opsz), 42.0, "SFNS caller opsz=42.0 preserved");

    /* Case 7: reset coords=NULL resumes auto-binding */
    assert(FT_Set_Var_Design_Coordinates(sf, 0, NULL) == 0);
    assert(FT_Set_Char_Size(sf, 0, 16 * 64, 72, 72) == 0);
    assert_close(read_axis_val(sf, sf_n, sf_opsz), 17.0, "SFNS reset NULL resumes auto opsz");

    /* Case 7b: FT_Set_MM_Design_Coordinates (succeeds only on Type 1 MM drivers; safe no-op otherwise) */
    FT_Long mm_coords[32] = {0};
    for (FT_UInt i = 0; i < sf_n; i++) mm_coords[i] = coords[i] >> 16;
    mm_coords[sf_opsz] = 44;
    if (FT_Set_MM_Design_Coordinates(sf, sf_n, mm_coords) == 0) {
        assert(FT_Set_Char_Size(sf, 0, 16 * 64, 72, 72) == 0);
        assert_close(read_axis_val(sf, sf_n, sf_opsz), 44.0, "SFNS MM coords opsz=44 preserved");
        assert(FT_Set_MM_Design_Coordinates(sf, 0, NULL) == 0);
        assert(FT_Set_Char_Size(sf, 0, 48 * 64, 72, 72) == 0);
        assert_close(read_axis_val(sf, sf_n, sf_opsz), 36.0, "SFNS MM reset NULL resumes auto opsz");
    }

    /* Verify blend coordinates override + NULL reset as well */
    FT_Fixed blend[32] = {0};
    assert(FT_Set_Var_Blend_Coordinates(ny, ny_n, blend) == 0);
    assert(FT_Set_Char_Size(ny, 0, 48 * 64, 72, 72) == 0);
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 256.0, "NewYork blend coords blocks auto opsz");
    assert(FT_Set_Var_Blend_Coordinates(ny, 0, NULL) == 0);
    assert(FT_Set_Char_Size(ny, 0, 48 * 64, 72, 72) == 0);
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 36.0, "NewYork blend NULL resumes auto opsz");

    /* A caller resetting the auto-assigned value to the axis default is preserved. */
    FT_Fixed reset_coords[32];
    assert(FT_Get_Var_Design_Coordinates(ny, ny_n, reset_coords) == 0);
    reset_coords[ny_opsz] = 256 << 16;
    assert(FT_Set_Var_Design_Coordinates(ny, ny_n, reset_coords) == 0);
    assert(FT_Set_Char_Size(ny, 0, 48 * 64, 72, 72) == 0);
    assert_close(read_axis_val(ny, ny_n, ny_opsz), 256.0,
                 "NewYork caller reset to default opsz preserved");

    /* Case 9: FT_Set_Named_Instance clears stale caller opsz override and resets on idx=0 */
    assert(FT_Get_Var_Design_Coordinates(sf, sf_n, coords) == 0);
    coords[sf_opsz] = 42 << 16;
    assert(FT_Set_Var_Design_Coordinates(sf, sf_n, coords) == 0);
    assert(FT_Set_Char_Size(sf, 0, 16 * 64, 72, 72) == 0);
    assert_close(read_axis_val(sf, sf_n, sf_opsz), 42.0, "SFNS explicit opsz=42 before named inst");

    assert(FT_Set_Named_Instance(sf, 6) == 0);
    assert(FT_Set_Char_Size(sf, 0, 16 * 64, 72, 72) == 0);
    assert_close(read_axis_val(sf, sf_n, sf_opsz), 17.0, "SFNS inst 6 resumes auto opsz -> 17.0");
    assert_close(read_axis_val(sf, sf_n, sf_wght), 590.0, "SFNS inst 6 preserves wght=590");

    assert(FT_Get_Var_Design_Coordinates(sf, sf_n, coords) == 0);
    coords[sf_opsz] = 42 << 16;
    assert(FT_Set_Var_Design_Coordinates(sf, sf_n, coords) == 0);
    assert(FT_Set_Named_Instance(sf, 0) == 0);
    assert(FT_Set_Char_Size(sf, 0, 48 * 64, 72, 72) == 0);
    assert_close(read_axis_val(sf, sf_n, sf_opsz), 36.0, "SFNS inst 0 resets auto opsz -> 36.0");
    assert_close(read_axis_val(sf, sf_n, sf_wght), 400.0, "SFNS inst 0 resets wght -> 400");

    /* Case 10: Multi-script variable opsz binding (SFArabic [17..80] & CFF2 SFIndia [17..28]) */
    FT_Face ar = NULL, ind = NULL;
    assert(FT_New_Face(lib, p_arabic, 0, &ar) == 0);
    assert(FT_New_Face(lib, p_india, 0, &ind) == 0);
    FT_UInt ar_n = 0, ar_opsz = 0, ar_wght = 0;
    FT_UInt ind_n = 0, ind_opsz = 0, ind_wght = 0;
    find_axes(ar, &ar_n, &ar_opsz, &ar_wght);
    find_axes(ind, &ind_n, &ind_opsz, &ind_wght);
    assert(FT_Set_Char_Size(ar, 0, 16 * 64, 72, 72) == 0);
    assert(FT_Set_Char_Size(ind, 0, 16 * 64, 72, 72) == 0);
    assert_close(read_axis_val(ar, ar_n, ar_opsz), 17.0, "SFArabic 16@72 -> 17.0");
    assert_close(read_axis_val(ind, ind_n, ind_opsz), 17.0, "SFIndia 16@72 -> 17.0");
    assert(FT_Set_Char_Size(ar, 0, 48 * 64, 72, 72) == 0);
    assert(FT_Set_Char_Size(ind, 0, 48 * 64, 72, 72) == 0);
    assert_close(read_axis_val(ar, ar_n, ar_opsz), 36.0, "SFArabic 48@72 -> 36.0");
    assert_close(read_axis_val(ind, ind_n, ind_opsz), 28.0, "SFIndia 48@72 clamped -> 28.0");
    FT_Done_Face(ind);
    FT_Done_Face(ar);

    FT_Done_Face(ny);
    FT_Done_Face(sf);
    FT_Done_FreeType(lib);

    /* Case 8: MACSMOOTH_OPSZ=0 via fork+exec keeps default opsz (28.0 / 256.0) */
    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        setenv("MACSMOOTH_OPSZ", "0", 1);
        execl(argv[0], argv[0], "--check-disabled", NULL);
        _exit(127);
    }
    int st = 0;
    assert(waitpid(pid, &st, 0) == pid);
    assert(WIFEXITED(st) && WEXITSTATUS(st) == 0);

    printf("PASS: test_opsz (10/10 cases)\n");
    return 0;
}
