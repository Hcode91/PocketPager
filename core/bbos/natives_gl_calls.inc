/* PocketPager - GL11Impl and GLUtils natives: unpack the Java arguments and
 * call the renderer. Included by natives_gl.c. For GL11Impl a[0] is `this`. */
static inline float gl_f(uint32_t bits) { float f; memcpy(&f, &bits, 4); return f; }
static inline uint32_t gl_bits(float f) { uint32_t b; memcpy(&b, &f, 4); return b; }
#define FA(i) gl_f(a[i])
#define XA(i) ((float)(int32_t)a[i] / 65536.0f)
#define IA(i) ((int32_t)a[i])
#define GLN(fn, body) NAT(fn) { UNUSED; body; return NAT_OK; }

/* memory behind an array or a Buffer, skipping `off` elements of an array */
static uint8_t *gl_mem(BBVM *vm, ref_t r, uint32_t off, uint32_t *avail) {
    int es = 1;
    const uint8_t *p = nio_data(vm, r, avail, &es);
    if (!p) { *avail = 0; return NULL; }
    uint64_t skip = (uint64_t)off * (uint64_t)es;
    if (skip > *avail) { *avail = 0; return NULL; }
    *avail -= (uint32_t)skip;
    return (uint8_t *)p + skip;
}
enum { K_F, K_X, K_I };
/* names whose fixed-point setters take a plain enum or integer */
static int gl_enum_param(unsigned pname) {
    return pname == 0x2200 || pname == 0x8571 || pname == 0x8572 || (pname >= 0x8580 && pname <= 0x8582) || (pname >= 0x8588 && pname <= 0x858A)
        || (pname >= 0x8590 && pname <= 0x8592) || (pname >= 0x8598 && pname <= 0x859A) || pname == 0x0B65 || (pname >= 0x2800 && pname <= 0x2803)
        || pname == 0x8191 || pname == 0x8B9D;
}
static int gl_read(BBVM *vm, ref_t r, uint32_t off, int kind, float *out, int max) {
    uint32_t avail;
    const uint8_t *p = gl_mem(vm, r, off, &avail);
    int n = 0;
    for (; p && n < max && (uint32_t)(n + 1) * 4 <= avail; n++) {
        int32_t v; memcpy(&v, p + n * 4, 4);
        out[n] = kind == K_F ? gl_f((uint32_t)v) : kind == K_X ? (float)v / 65536.0f : (float)v;
    }
    return n;
}
static void gl_write(BBVM *vm, ref_t r, uint32_t off, int kind, const float *v, int n, int isInt) {
    uint32_t avail;
    uint8_t *p = gl_mem(vm, r, off, &avail);
    Obj *o = vm_obj(vm, r);
    int es = o && o->kind != OK_INST ? vm_elem_size(o->et) : 4;
    for (int i = 0; p && i < n && (uint32_t)(i + 1) * (uint32_t)es <= avail; i++) {
        uint32_t w = kind == K_F ? gl_bits(v[i]) : kind == K_X ? (uint32_t)(int32_t)(isInt ? v[i] : v[i] * 65536.0f) : (uint32_t)(int32_t)v[i];
        if (es == 1) p[i] = v[i] != 0; else memcpy(p + i * es, &w, (size_t)(es < 4 ? es : 4));
    }
}

GLN(gl_activeTexture, gles_active_texture(a[1]))
GLN(gl_alphaFunc, gles_alpha_func(a[1], FA(2)))
GLN(gl_alphaFuncx, gles_alpha_func(a[1], XA(2)))
GLN(gl_bindTexture, gles_bind_texture(a[1], a[2]))
GLN(gl_blendFunc, gles_blend_func(a[1], a[2]))
GLN(gl_clear, gles_clear(a[1]))
GLN(gl_clearColor, gles_clear_color(FA(1), FA(2), FA(3), FA(4)))
GLN(gl_clearColorx, gles_clear_color(XA(1), XA(2), XA(3), XA(4)))
GLN(gl_clearDepthf, gles_clear_depth(FA(1)))
GLN(gl_clearDepthx, gles_clear_depth(XA(1)))
GLN(gl_clientActiveTexture, gles_client_active_texture(a[1]))
GLN(gl_color4f, gles_color(FA(1), FA(2), FA(3), FA(4)))
GLN(gl_color4x, gles_color(XA(1), XA(2), XA(3), XA(4)))
GLN(gl_color4ub, gles_color((float)(a[1] & 255) / 255.0f, (float)(a[2] & 255) / 255.0f, (float)(a[3] & 255) / 255.0f, (float)(a[4] & 255) / 255.0f))
GLN(gl_colorMask, gles_color_mask((int)a[1], (int)a[2], (int)a[3], (int)a[4]))
GLN(gl_cullFace, gles_cull_face(a[1]))
GLN(gl_depthFunc, gles_depth_func(a[1]))
GLN(gl_depthMask, gles_depth_mask((int)a[1]))
GLN(gl_depthRangef, gles_depth_range(FA(1), FA(2)))
GLN(gl_depthRangex, gles_depth_range(XA(1), XA(2)))
GLN(gl_disable, gles_enable(a[1], 0))
GLN(gl_enable, gles_enable(a[1], 1))
GLN(gl_disableClientState, gles_client_state(a[1], 0))
GLN(gl_enableClientState, gles_client_state(a[1], 1))
GLN(gl_drawArrays, gles_draw_arrays(a[1], IA(2), IA(3)))
GLN(gl_frontFace, gles_front_face(a[1]))
GLN(gl_frustumf, gles_frustum(FA(1), FA(2), FA(3), FA(4), FA(5), FA(6)))
GLN(gl_frustumx, gles_frustum(XA(1), XA(2), XA(3), XA(4), XA(5), XA(6)))
GLN(gl_orthof, gles_ortho(FA(1), FA(2), FA(3), FA(4), FA(5), FA(6)))
GLN(gl_orthox, gles_ortho(XA(1), XA(2), XA(3), XA(4), XA(5), XA(6)))
GLN(gl_getError, ret[0] = gles_get_error())
GLN(gl_hint, gles_hint(a[1], a[2]))
GLN(gl_lineWidth, gles_line_width(FA(1)))
GLN(gl_lineWidthx, gles_line_width(XA(1)))
GLN(gl_loadIdentity, gles_load_identity())
GLN(gl_matrixMode, gles_matrix_mode(a[1]))
GLN(gl_multiTexCoord4f, gles_multi_tex_coord(a[1], FA(2), FA(3), FA(4), FA(5)))
GLN(gl_multiTexCoord4x, gles_multi_tex_coord(a[1], XA(2), XA(3), XA(4), XA(5)))
GLN(gl_normal3f, gles_normal(FA(1), FA(2), FA(3)))
GLN(gl_normal3x, gles_normal(XA(1), XA(2), XA(3)))
GLN(gl_pixelStorei, gles_pixel_store(a[1], IA(2)))
GLN(gl_pointSize, gles_point_size(FA(1)))
GLN(gl_pointSizex, gles_point_size(XA(1)))
GLN(gl_polygonOffset, gles_polygon_offset(FA(1), FA(2)))
GLN(gl_polygonOffsetx, gles_polygon_offset(XA(1), XA(2)))
GLN(gl_popMatrix, gles_pop_matrix())
GLN(gl_pushMatrix, gles_push_matrix())
GLN(gl_rotatef, gles_rotate(FA(1), FA(2), FA(3), FA(4)))
GLN(gl_rotatex, gles_rotate(XA(1), XA(2), XA(3), XA(4)))
GLN(gl_scalef, gles_scale(FA(1), FA(2), FA(3)))
GLN(gl_scalex, gles_scale(XA(1), XA(2), XA(3)))
GLN(gl_translatef, gles_translate(FA(1), FA(2), FA(3)))
GLN(gl_translatex, gles_translate(XA(1), XA(2), XA(3)))
GLN(gl_scissor, gles_scissor(IA(1), IA(2), IA(3), IA(4)))
GLN(gl_shadeModel, gles_shade_model(a[1]))
GLN(gl_viewport, gles_viewport(IA(1), IA(2), IA(3), IA(4)))
GLN(gl_bindBuffer, gles_bind_buffer(a[1], a[2]))
GLN(gl_isBuffer, ret[0] = (uint32_t)gles_is_buffer(a[1]))
GLN(gl_isEnabled, ret[0] = (uint32_t)gles_is_enabled(a[1]))
GLN(gl_isTexture, ret[0] = (uint32_t)gles_is_texture(a[1]))
GLN(gl_nop, (void)0)
GLN(gl_copyTexImage2D, gles_copy_tex_image(IA(2), a[3], IA(4), IA(5), IA(6), IA(7)))
GLN(gl_copyTexSubImage2D, gles_copy_tex_sub_image(IA(2), IA(3), IA(4), IA(5), IA(6), IA(7), IA(8)))
GLN(gl_drawTexf, gles_draw_tex(FA(1), FA(2), FA(3), FA(4), FA(5)))
GLN(gl_drawTexi, gles_draw_tex((float)IA(1), (float)IA(2), (float)IA(3), (float)IA(4), (float)IA(5)))
GLN(gl_drawTexs, gles_draw_tex((float)(int16_t)a[1], (float)(int16_t)a[2], (float)(int16_t)a[3], (float)(int16_t)a[4], (float)(int16_t)a[5]))
GLN(gl_drawTexx, gles_draw_tex(XA(1), XA(2), XA(3), XA(4), XA(5)))

/* vectors: (…, array, offset) and (…, Buffer) forms */
#define GL_VEC(fn, kind, arr, off, max, call) NAT(fn) { UNUSED; float v[16] = { 0 }; int n = gl_read(vm, a[arr], off, kind, v, max); if (n > 0) { call; } return NAT_OK; }
GL_VEC(gl_fogfv_a, K_F, 2, a[3], 4, gles_fog(a[1], v, n))
GL_VEC(gl_fogfv_b, K_F, 2, 0, 4, gles_fog(a[1], v, n))
GL_VEC(gl_fogxv_a, gl_enum_param(a[1]) ? K_I : K_X, 2, a[3], 4, gles_fog(a[1], v, n))
GL_VEC(gl_fogxv_b, gl_enum_param(a[1]) ? K_I : K_X, 2, 0, 4, gles_fog(a[1], v, n))
GLN(gl_fogf, float v = FA(2); gles_fog(a[1], &v, 1))
GLN(gl_fogx, float v = gl_enum_param(a[1]) ? (float)IA(2) : XA(2); gles_fog(a[1], &v, 1))
GL_VEC(gl_lightModelfv_a, K_F, 2, a[3], 4, gles_light_model(a[1], v, n))
GL_VEC(gl_lightModelfv_b, K_F, 2, 0, 4, gles_light_model(a[1], v, n))
GL_VEC(gl_lightModelxv_a, K_X, 2, a[3], 4, gles_light_model(a[1], v, n))
GL_VEC(gl_lightModelxv_b, K_X, 2, 0, 4, gles_light_model(a[1], v, n))
GLN(gl_lightModelf, float v = FA(2); gles_light_model(a[1], &v, 1))
GLN(gl_lightModelx, float v = XA(2); gles_light_model(a[1], &v, 1))
GL_VEC(gl_lightfv_a, K_F, 3, a[4], 4, gles_light(a[1], a[2], v, n))
GL_VEC(gl_lightfv_b, K_F, 3, 0, 4, gles_light(a[1], a[2], v, n))
GL_VEC(gl_lightxv_a, K_X, 3, a[4], 4, gles_light(a[1], a[2], v, n))
GL_VEC(gl_lightxv_b, K_X, 3, 0, 4, gles_light(a[1], a[2], v, n))
GLN(gl_lightf, float v = FA(3); gles_light(a[1], a[2], &v, 1))
GLN(gl_lightx, float v = XA(3); gles_light(a[1], a[2], &v, 1))
GL_VEC(gl_materialfv_a, K_F, 3, a[4], 4, gles_material(a[1], a[2], v, n))
GL_VEC(gl_materialfv_b, K_F, 3, 0, 4, gles_material(a[1], a[2], v, n))
GL_VEC(gl_materialxv_a, K_X, 3, a[4], 4, gles_material(a[1], a[2], v, n))
GL_VEC(gl_materialxv_b, K_X, 3, 0, 4, gles_material(a[1], a[2], v, n))
GLN(gl_materialf, float v = FA(3); gles_material(a[1], a[2], &v, 1))
GLN(gl_materialx, float v = XA(3); gles_material(a[1], a[2], &v, 1))
GL_VEC(gl_loadMatrixf_a, K_F, 1, a[2], 16, if (n == 16) gles_load_matrix(v))
GL_VEC(gl_loadMatrixf_b, K_F, 1, 0, 16, if (n == 16) gles_load_matrix(v))
GL_VEC(gl_loadMatrixx_a, K_X, 1, a[2], 16, if (n == 16) gles_load_matrix(v))
GL_VEC(gl_loadMatrixx_b, K_X, 1, 0, 16, if (n == 16) gles_load_matrix(v))
GL_VEC(gl_multMatrixf_a, K_F, 1, a[2], 16, if (n == 16) gles_mult_matrix(v))
GL_VEC(gl_multMatrixf_b, K_F, 1, 0, 16, if (n == 16) gles_mult_matrix(v))
GL_VEC(gl_multMatrixx_a, K_X, 1, a[2], 16, if (n == 16) gles_mult_matrix(v))
GL_VEC(gl_multMatrixx_b, K_X, 1, 0, 16, if (n == 16) gles_mult_matrix(v))
GL_VEC(gl_texEnvfv_a, K_F, 3, a[4], 4, gles_tex_env(a[1], a[2], v, n))
GL_VEC(gl_texEnvfv_b, K_F, 3, 0, 4, gles_tex_env(a[1], a[2], v, n))
GL_VEC(gl_texEnvxv_a, gl_enum_param(a[2]) ? K_I : K_X, 3, a[4], 4, gles_tex_env(a[1], a[2], v, n))
GL_VEC(gl_texEnvxv_b, gl_enum_param(a[2]) ? K_I : K_X, 3, 0, 4, gles_tex_env(a[1], a[2], v, n))
GL_VEC(gl_texEnviv_a, a[2] == 0x2201 ? K_I : K_I, 3, a[4], 4, if (a[2] == 0x2201) for (int i = 0; i < n; i++) v[i] /= 2147483647.0f; gles_tex_env(a[1], a[2], v, n))
GL_VEC(gl_texEnviv_b, K_I, 3, 0, 4, if (a[2] == 0x2201) for (int i = 0; i < n; i++) v[i] /= 2147483647.0f; gles_tex_env(a[1], a[2], v, n))
GLN(gl_texEnvf, float v = FA(3); gles_tex_env(a[1], a[2], &v, 1))
GLN(gl_texEnvx, float v = gl_enum_param(a[2]) ? (float)IA(3) : XA(3); gles_tex_env(a[1], a[2], &v, 1))
GLN(gl_texEnvi, float v = (float)IA(3); gles_tex_env(a[1], a[2], &v, 1))
GL_VEC(gl_texParameterfv_a, K_F, 3, a[4], 4, gles_tex_parameter(a[2], v, n))
GL_VEC(gl_texParameterfv_b, K_F, 3, 0, 4, gles_tex_parameter(a[2], v, n))
GL_VEC(gl_texParameteriv_a, K_I, 3, a[4], 4, gles_tex_parameter(a[2], v, n))
GL_VEC(gl_texParameteriv_b, K_I, 3, 0, 4, gles_tex_parameter(a[2], v, n))
GL_VEC(gl_texParameterxv_a, a[2] == 0x8B9D ? K_X : K_I, 3, a[4], 4, gles_tex_parameter(a[2], v, n))
GL_VEC(gl_texParameterxv_b, a[2] == 0x8B9D ? K_X : K_I, 3, 0, 4, gles_tex_parameter(a[2], v, n))
GLN(gl_texParameterf, float v = FA(3); gles_tex_parameter(a[2], &v, 1))
GLN(gl_texParameterx, float v = (float)IA(3); gles_tex_parameter(a[2], &v, 1))
GLN(gl_texParameteri, float v = (float)IA(3); gles_tex_parameter(a[2], &v, 1))
GL_VEC(gl_clipPlanef_a, K_F, 2, a[3], 4, if (n == 4) gles_clip_plane(a[1], v))
GL_VEC(gl_clipPlanef_b, K_F, 2, 0, 4, if (n == 4) gles_clip_plane(a[1], v))
GL_VEC(gl_clipPlanex_a, K_X, 2, a[3], 4, if (n == 4) gles_clip_plane(a[1], v))
GL_VEC(gl_clipPlanex_b, K_X, 2, 0, 4, if (n == 4) gles_clip_plane(a[1], v))
GL_VEC(gl_drawTexfv_a, K_F, 1, a[2], 5, if (n == 5) gles_draw_tex(v[0], v[1], v[2], v[3], v[4]))
GL_VEC(gl_drawTexfv_b, K_F, 1, 0, 5, if (n == 5) gles_draw_tex(v[0], v[1], v[2], v[3], v[4]))
GL_VEC(gl_drawTexiv_a, K_I, 1, a[2], 5, if (n == 5) gles_draw_tex(v[0], v[1], v[2], v[3], v[4]))
GL_VEC(gl_drawTexiv_b, K_I, 1, 0, 5, if (n == 5) gles_draw_tex(v[0], v[1], v[2], v[3], v[4]))
GL_VEC(gl_drawTexxv_a, K_X, 1, a[2], 5, if (n == 5) gles_draw_tex(v[0], v[1], v[2], v[3], v[4]))
GL_VEC(gl_drawTexxv_b, K_X, 1, 0, 5, if (n == 5) gles_draw_tex(v[0], v[1], v[2], v[3], v[4]))
static int gl_draw_texsv(BBVM *vm, ref_t r, uint32_t off) {
    uint32_t avail; const uint8_t *p = gl_mem(vm, r, off, &avail);
    if (!p || avail < 10) return 0;
    int16_t s[5]; memcpy(s, p, 10);
    gles_draw_tex(s[0], s[1], s[2], s[3], s[4]);
    return 1;
}
GLN(gl_drawTexsv_a, gl_draw_texsv(vm, a[1], a[2]))
GLN(gl_drawTexsv_b, gl_draw_texsv(vm, a[1], 0))

/* names: generate and delete */
static void gl_gen(BBVM *vm, ref_t r, uint32_t off, int n, void (*gen)(int, uint32_t *)) {
    uint32_t avail; uint8_t *p = gl_mem(vm, r, off, &avail);
    if (!p || n <= 0) return;
    if ((uint32_t)n > avail / 4) n = (int)(avail / 4);
    for (int i = 0; i < n; i++) { uint32_t id; gen(1, &id); memcpy(p + i * 4, &id, 4); }
}
static void gl_del(BBVM *vm, ref_t r, uint32_t off, int n, void (*del)(int, const uint32_t *)) {
    uint32_t avail; const uint8_t *p = gl_mem(vm, r, off, &avail);
    if (!p || n <= 0) return;
    if ((uint32_t)n > avail / 4) n = (int)(avail / 4);
    for (int i = 0; i < n; i++) { uint32_t id; memcpy(&id, p + i * 4, 4); del(1, &id); }
}
GLN(gl_genTextures_a, gl_gen(vm, a[2], a[3], IA(1), gles_gen_textures))
GLN(gl_genTextures_b, gl_gen(vm, a[2], 0, IA(1), gles_gen_textures))
GLN(gl_deleteTextures_a, gl_del(vm, a[2], a[3], IA(1), gles_delete_textures))
GLN(gl_deleteTextures_b, gl_del(vm, a[2], 0, IA(1), gles_delete_textures))
GLN(gl_genBuffers_a, gl_gen(vm, a[2], a[3], IA(1), gles_gen_buffers))
GLN(gl_genBuffers_b, gl_gen(vm, a[2], 0, IA(1), gles_gen_buffers))
GLN(gl_deleteBuffers_a, gl_del(vm, a[2], a[3], IA(1), gles_delete_buffers))
GLN(gl_deleteBuffers_b, gl_del(vm, a[2], 0, IA(1), gles_delete_buffers))

/* queries */
static void gl_get(BBVM *vm, unsigned pname, ref_t r, uint32_t off, int kind) {
    float v[16]; int isInt = 1;
    int n = gles_get(pname, v, &isInt);
    if (getenv("BBGLLOG") && !n) fprintf(stderr, "gl: get 0x%x unknown\n", pname);
    if (n) gl_write(vm, r, off, kind, v, n, isInt);
}
GLN(gl_getIntegerv_a, gl_get(vm, a[1], a[2], a[3], K_I))
GLN(gl_getIntegerv_b, gl_get(vm, a[1], a[2], 0, K_I))
GLN(gl_getFloatv_a, gl_get(vm, a[1], a[2], a[3], K_F))
GLN(gl_getFloatv_b, gl_get(vm, a[1], a[2], 0, K_F))
GLN(gl_getFixedv_a, gl_get(vm, a[1], a[2], a[3], K_X))
GLN(gl_getFixedv_b, gl_get(vm, a[1], a[2], 0, K_X))
GLN(gl_getString, const char *s = gles_get_string(a[1]); ret[0] = s ? vm_new_string(vm, s) : 0)
static void gl_get_texenv(BBVM *vm, unsigned pname, ref_t r, uint32_t off, int kind) {
    float v[4]; int n = gles_get_tex_env(pname, v);
    if (n) gl_write(vm, r, off, kind, v, n, pname != 0x2201 && pname != 0x8573 && pname != 0x0D1C);
}
GLN(gl_getTexEnvfv_a, gl_get_texenv(vm, a[2], a[3], a[4], K_F))
GLN(gl_getTexEnvfv_b, gl_get_texenv(vm, a[2], a[3], 0, K_F))
GLN(gl_getTexEnviv_a, gl_get_texenv(vm, a[2], a[3], a[4], K_I))
GLN(gl_getTexEnviv_b, gl_get_texenv(vm, a[2], a[3], 0, K_I))
GLN(gl_getTexParameterfv_a, float v = gles_get_tex_parameter(a[2]); gl_write(vm, a[3], a[4], K_F, &v, 1, 1))
GLN(gl_getTexParameterfv_b, float v = gles_get_tex_parameter(a[2]); gl_write(vm, a[3], 0, K_F, &v, 1, 1))
GLN(gl_getTexParameteriv_a, float v = gles_get_tex_parameter(a[2]); gl_write(vm, a[3], a[4], K_I, &v, 1, 1))
GLN(gl_getTexParameteriv_b, float v = gles_get_tex_parameter(a[2]); gl_write(vm, a[3], 0, K_I, &v, 1, 1))
GLN(gl_getBufferParameteriv_a, float v = (float)gles_buffer_size(a[1]); if (a[2] == 0x8764) gl_write(vm, a[3], a[4], K_I, &v, 1, 1))
GLN(gl_getBufferParameteriv_b, float v = (float)gles_buffer_size(a[1]); if (a[2] == 0x8764) gl_write(vm, a[3], 0, K_I, &v, 1, 1))

/* client arrays: from a Buffer, or an offset into the bound buffer object */
static void gl_pointer_buf(BBVM *vm, int arr, int size, unsigned type, int stride, ref_t buf) {
    uint32_t avail; const uint8_t *p = gl_mem(vm, buf, 0, &avail);
    gles_pointer(arr, size, type, stride, p ? p : (const uint8_t *)"", p ? avail : 0, 0);
}
GLN(gl_vertexPointer_b, gl_pointer_buf(vm, GLES_ARR_VERTEX, IA(1), a[2], IA(3), a[4]))
GLN(gl_vertexPointer_o, gles_pointer(GLES_ARR_VERTEX, IA(1), a[2], IA(3), NULL, 0, a[4]))
GLN(gl_colorPointer_b, gl_pointer_buf(vm, GLES_ARR_COLOR, IA(1), a[2], IA(3), a[4]))
GLN(gl_colorPointer_o, gles_pointer(GLES_ARR_COLOR, IA(1), a[2], IA(3), NULL, 0, a[4]))
GLN(gl_texCoordPointer_b, gl_pointer_buf(vm, GLES_ARR_TEX0, IA(1), a[2], IA(3), a[4]))
GLN(gl_texCoordPointer_o, gles_pointer(GLES_ARR_TEX0, IA(1), a[2], IA(3), NULL, 0, a[4]))
GLN(gl_normalPointer_b, gl_pointer_buf(vm, GLES_ARR_NORMAL, 3, a[1], IA(2), a[3]))
GLN(gl_normalPointer_o, gles_pointer(GLES_ARR_NORMAL, 3, a[1], IA(2), NULL, 0, a[3]))
GLN(gl_pointSizePointer_b, gl_pointer_buf(vm, GLES_ARR_POINTSIZE, 1, a[1], IA(2), a[3]))
GLN(gl_pointSizePointer_o, gles_pointer(GLES_ARR_POINTSIZE, 1, a[1], IA(2), NULL, 0, a[3]))
NAT(gl_drawElements_b) {
    UNUSED;
    uint32_t avail; const uint8_t *p = gl_mem(vm, a[4], 0, &avail);
    if (p) gles_draw_elements(a[1], IA(2), a[3], p, avail, 0);
    return NAT_OK;
}
GLN(gl_drawElements_o, gles_draw_elements(a[1], IA(2), a[3], NULL, 0, a[4]))
NAT(gl_bufferData) {       /* (target, size, Buffer, usage) */
    UNUSED;
    uint32_t avail = 0; const uint8_t *p = a[3] ? gl_mem(vm, a[3], 0, &avail) : NULL;
    gles_buffer_data(a[1], a[2], p, avail);
    return NAT_OK;
}
NAT(gl_bufferSubData) {    /* (target, offset, size, Buffer) */
    UNUSED;
    uint32_t avail = 0; const uint8_t *p = gl_mem(vm, a[4], 0, &avail);
    gles_buffer_sub_data(a[1], a[2], a[3], p, avail);
    return NAT_OK;
}

/* textures */
static int g_glTexLog;
NAT(gl_texImage2D) {       /* (target, level, internal, w, h, border, format, type, Buffer) */
    UNUSED;
    uint32_t avail = 0; const uint8_t *p = a[9] ? gl_mem(vm, a[9], 0, &avail) : NULL;
    if (getenv("BBGLLOG") && g_glTexLog++ < 200) fprintf(stderr, "gl: texImage level %d %dx%d format 0x%x type 0x%x data %u\n", IA(2), IA(4), IA(5), a[7], a[8], avail);
    gles_tex_image(IA(2), a[3], IA(4), IA(5), a[7], a[8], p, avail);
    return NAT_OK;
}
NAT(gl_texSubImage2D) {    /* (target, level, x, y, w, h, format, type, Buffer) */
    UNUSED;
    uint32_t avail = 0; const uint8_t *p = gl_mem(vm, a[9], 0, &avail);
    gles_tex_sub_image(IA(2), IA(3), IA(4), IA(5), IA(6), a[7], a[8], p, avail);
    return NAT_OK;
}
NAT(gl_compressedTexImage2D) {   /* (target, level, internal, w, h, border, size, Buffer) */
    UNUSED;
    uint32_t avail = 0; const uint8_t *p = gl_mem(vm, a[8], 0, &avail);
    if (getenv("BBGLLOG") && g_glTexLog++ < 200) {
        Obj *bo = vm_obj(vm, a[8]);
        fprintf(stderr, "gl: compressedTexImage level %d %dx%d format 0x%x size %d | %s pos %u limit %u cap %u off %u arr %x root %x avail %u first %02x %02x %02x %02x\n", IA(2), IA(4), IA(5), a[3], IA(7),
                bo && bo->cls ? bo->cls->full : "?", bo ? bo->d[0] : 0, bo ? bo->d[1] : 0, bo ? bo->d[2] : 0, bo ? bo->d[3] : 0, bo ? bo->d[0xc] : 0, bo ? bo->d[0xd] : 0, avail,
                p && avail > 3 ? p[0] : 0, p && avail > 3 ? p[1] : 0, p && avail > 3 ? p[2] : 0, p && avail > 3 ? p[3] : 0);
    }
    if (p) gles_compressed_tex_image(IA(2), a[3], IA(4), IA(5), p, (uint32_t)IA(7) < avail ? (uint32_t)IA(7) : avail);
    return NAT_OK;
}
NAT(gl_readPixels) {       /* (x, y, w, h, format, type, Buffer) */
    UNUSED;
    uint32_t avail = 0; uint8_t *p = gl_mem(vm, a[7], 0, &avail);
    if (p) gles_read_pixels(IA(1), IA(2), IA(3), IA(4), a[5], a[6], p, avail);
    return NAT_OK;
}

/* GLUtils (static: a[0] is the GL object where there is one) */
extern uint32_t *bbg_bitmap_argb(BBVM *vm, ref_t bmp, ref_t rect, int *w, int *h, int *hasAlpha);
GLN(glu_isSupported, ret[0] = 1)
GLN(glu_isSupportedVersion, ret[0] = 1)
static int glu_tex_bitmap(BBVM *vm, int level, ref_t bmp, ref_t rect, int sub, int x, int y) {
    int w, h, hasA;
    uint32_t *px = bbg_bitmap_argb(vm, bmp, rect, &w, &h, &hasA);
    if (!px) return 0;
    if (getenv("BBGLLOG") && g_glTexLog++ < 200) fprintf(stderr, "gl: texImage from a bitmap level %d %dx%d alpha %d\n", level, w, h, hasA);
    if (sub) gles_tex_sub_image_argb(level, x, y, w, h, px); else gles_tex_image_argb(level, w, h, px, hasA);
    free(px);
    return 1;
}
GLN(glu_texImage2D_3, glu_tex_bitmap(vm, IA(2), a[4], a[5], 0, 0, 0))            /* (GL, target, level, format, Bitmap, XYRect) */
GLN(glu_texImage2D_4, glu_tex_bitmap(vm, IA(2), a[5], a[6], 0, 0, 0))            /* (GL, target, level, format, type, Bitmap, XYRect) */
GLN(glu_texSubImage2D, glu_tex_bitmap(vm, IA(2), a[7], a[8], 1, IA(3), IA(4)))   /* (GL, target, level, x, y, format, type, Bitmap, XYRect) */
GLN(glu_perspective, gles_perspective(FA(1), FA(2), FA(3), FA(4)))
GLN(glu_lookAt, gles_look_at(FA(1), FA(2), FA(3), FA(4), FA(5), FA(6), FA(7), FA(8), FA(9)))
static void glu_mul4(const float *m, const float *v, float *o) {
    for (int i = 0; i < 4; i++) o[i] = m[i] * v[0] + m[4 + i] * v[1] + m[8 + i] * v[2] + m[12 + i] * v[3];
}
NAT(glu_project) {         /* (x, y, z, float[] model, float[] proj, int[] viewport, float[] win) */
    UNUSED;
    float mv[16], pr[16], vp[4], in[4] = { FA(0), FA(1), FA(2), 1 }, e[4], c[4];
    if (gl_read(vm, a[3], 0, K_F, mv, 16) != 16 || gl_read(vm, a[4], 0, K_F, pr, 16) != 16 || gl_read(vm, a[5], 0, K_I, vp, 4) != 4) { ret[0] = 0; return NAT_OK; }
    glu_mul4(mv, in, e); glu_mul4(pr, e, c);
    if (c[3] == 0) { ret[0] = 0; return NAT_OK; }
    float out[3] = { vp[0] + (c[0] / c[3] * 0.5f + 0.5f) * vp[2], vp[1] + (c[1] / c[3] * 0.5f + 0.5f) * vp[3], c[2] / c[3] * 0.5f + 0.5f };
    gl_write(vm, a[6], 0, K_F, out, 3, 0);
    ret[0] = 1;
    return NAT_OK;
}

#define GL11 "net.rim.device.internal.opengles.GL11Impl."
#define GLU "net.rim.device.api.opengles.GLUtils."
#define GL_CALL_ENTRIES \
    { GL11 "glActiveTexture", gl_activeTexture }, { GL11 "glAlphaFunc", gl_alphaFunc }, { GL11 "glAlphaFuncx", gl_alphaFuncx }, \
    { GL11 "glBindTexture", gl_bindTexture }, { GL11 "glBlendFunc", gl_blendFunc }, { GL11 "glClear", gl_clear }, \
    { GL11 "glClearColor", gl_clearColor }, { GL11 "glClearColorx", gl_clearColorx }, { GL11 "glClearDepthf", gl_clearDepthf }, \
    { GL11 "glClearDepthx", gl_clearDepthx }, { GL11 "glClearStencil", gl_nop }, { GL11 "glClientActiveTexture", gl_clientActiveTexture }, \
    { GL11 "glColor4f", gl_color4f }, { GL11 "glColor4x", gl_color4x }, { GL11 "glColor4ub", gl_color4ub }, { GL11 "glColorMask", gl_colorMask }, \
    { GL11 "glColorPointer(IIILjava.nio.Buffer;)", gl_colorPointer_b }, { GL11 "glColorPointer(IIII)", gl_colorPointer_o }, \
    { GL11 "glCompressedTexImage2D", gl_compressedTexImage2D }, { GL11 "glCompressedTexSubImage2D", gl_nop }, \
    { GL11 "glCopyTexImage2D", gl_copyTexImage2D }, { GL11 "glCopyTexSubImage2D", gl_copyTexSubImage2D }, { GL11 "glCullFace", gl_cullFace }, \
    { GL11 "glDeleteTextures(I[II)", gl_deleteTextures_a }, { GL11 "glDeleteTextures(ILjava.nio.IntBuffer;)", gl_deleteTextures_b }, \
    { GL11 "glDepthFunc", gl_depthFunc }, { GL11 "glDepthMask", gl_depthMask }, { GL11 "glDepthRangef", gl_depthRangef }, \
    { GL11 "glDepthRangex", gl_depthRangex }, { GL11 "glDisable", gl_disable }, { GL11 "glDisableClientState", gl_disableClientState }, \
    { GL11 "glDrawArrays", gl_drawArrays }, { GL11 "glDrawElements(IIILjava.nio.Buffer;)", gl_drawElements_b }, { GL11 "glDrawElements(IIII)", gl_drawElements_o }, \
    { GL11 "glEnable", gl_enable }, { GL11 "glEnableClientState", gl_enableClientState }, { GL11 "glFinish", gl_nop }, { GL11 "glFlush", gl_nop }, \
    { GL11 "glFogf", gl_fogf }, { GL11 "glFogfv(I[FI)", gl_fogfv_a }, { GL11 "glFogfv(ILjava.nio.FloatBuffer;)", gl_fogfv_b }, \
    { GL11 "glFogx", gl_fogx }, { GL11 "glFogxv(I[II)", gl_fogxv_a }, { GL11 "glFogxv(ILjava.nio.IntBuffer;)", gl_fogxv_b }, \
    { GL11 "glFrontFace", gl_frontFace }, { GL11 "glFrustumf", gl_frustumf }, { GL11 "glFrustumx", gl_frustumx }, \
    { GL11 "glGenTextures(I[II)", gl_genTextures_a }, { GL11 "glGenTextures(ILjava.nio.IntBuffer;)", gl_genTextures_b }, \
    { GL11 "glGetError", gl_getError }, { GL11 "glGetIntegerv(I[II)", gl_getIntegerv_a }, { GL11 "glGetIntegerv(ILjava.nio.IntBuffer;)", gl_getIntegerv_b }, \
    { GL11 "glGetString", gl_getString }, { GL11 "glHint", gl_hint }, \
    { GL11 "glLightModelf", gl_lightModelf }, { GL11 "glLightModelfv(I[FI)", gl_lightModelfv_a }, { GL11 "glLightModelfv(ILjava.nio.FloatBuffer;)", gl_lightModelfv_b }, \
    { GL11 "glLightModelx", gl_lightModelx }, { GL11 "glLightModelxv(I[II)", gl_lightModelxv_a }, { GL11 "glLightModelxv(ILjava.nio.IntBuffer;)", gl_lightModelxv_b }, \
    { GL11 "glLightf", gl_lightf }, { GL11 "glLightfv(II[FI)", gl_lightfv_a }, { GL11 "glLightfv(IILjava.nio.FloatBuffer;)", gl_lightfv_b }, \
    { GL11 "glLightx", gl_lightx }, { GL11 "glLightxv(II[II)", gl_lightxv_a }, { GL11 "glLightxv(IILjava.nio.IntBuffer;)", gl_lightxv_b }, \
    { GL11 "glLineWidth", gl_lineWidth }, { GL11 "glLineWidthx", gl_lineWidthx }, { GL11 "glLoadIdentity", gl_loadIdentity }, \
    { GL11 "glLoadMatrixf([FI)", gl_loadMatrixf_a }, { GL11 "glLoadMatrixf(Ljava.nio.FloatBuffer;)", gl_loadMatrixf_b }, \
    { GL11 "glLoadMatrixx([II)", gl_loadMatrixx_a }, { GL11 "glLoadMatrixx(Ljava.nio.IntBuffer;)", gl_loadMatrixx_b }, { GL11 "glLogicOp", gl_nop }, \
    { GL11 "glMaterialf", gl_materialf }, { GL11 "glMaterialfv(II[FI)", gl_materialfv_a }, { GL11 "glMaterialfv(IILjava.nio.FloatBuffer;)", gl_materialfv_b }, \
    { GL11 "glMaterialx", gl_materialx }, { GL11 "glMaterialxv(II[II)", gl_materialxv_a }, { GL11 "glMaterialxv(IILjava.nio.IntBuffer;)", gl_materialxv_b }, \
    { GL11 "glMatrixMode", gl_matrixMode }, { GL11 "glMultMatrixf([FI)", gl_multMatrixf_a }, { GL11 "glMultMatrixf(Ljava.nio.FloatBuffer;)", gl_multMatrixf_b }, \
    { GL11 "glMultMatrixx([II)", gl_multMatrixx_a }, { GL11 "glMultMatrixx(Ljava.nio.IntBuffer;)", gl_multMatrixx_b }, \
    { GL11 "glMultiTexCoord4f", gl_multiTexCoord4f }, { GL11 "glMultiTexCoord4x", gl_multiTexCoord4x }, { GL11 "glNormal3f", gl_normal3f }, { GL11 "glNormal3x", gl_normal3x }, \
    { GL11 "glNormalPointer(IILjava.nio.Buffer;)", gl_normalPointer_b }, { GL11 "glNormalPointer(III)", gl_normalPointer_o }, \
    { GL11 "glOrthof", gl_orthof }, { GL11 "glOrthox", gl_orthox }, { GL11 "glPixelStorei", gl_pixelStorei }, { GL11 "glPointSize", gl_pointSize }, \
    { GL11 "glPointSizex", gl_pointSizex }, { GL11 "glPolygonOffset", gl_polygonOffset }, { GL11 "glPolygonOffsetx", gl_polygonOffsetx }, \
    { GL11 "glPopMatrix", gl_popMatrix }, { GL11 "glPushMatrix", gl_pushMatrix }, { GL11 "glReadPixels", gl_readPixels }, \
    { GL11 "glRotatef", gl_rotatef }, { GL11 "glRotatex", gl_rotatex }, { GL11 "glSampleCoverage", gl_nop }, { GL11 "glSampleCoveragex", gl_nop }, \
    { GL11 "glScalef", gl_scalef }, { GL11 "glScalex", gl_scalex }, { GL11 "glScissor", gl_scissor }, { GL11 "glShadeModel", gl_shadeModel }, \
    { GL11 "glStencilFunc", gl_nop }, { GL11 "glStencilMask", gl_nop }, { GL11 "glStencilOp", gl_nop }, \
    { GL11 "glTexCoordPointer(IIILjava.nio.Buffer;)", gl_texCoordPointer_b }, { GL11 "glTexCoordPointer(IIII)", gl_texCoordPointer_o }, \
    { GL11 "glTexEnvf", gl_texEnvf }, { GL11 "glTexEnvfv(II[FI)", gl_texEnvfv_a }, { GL11 "glTexEnvfv(IILjava.nio.FloatBuffer;)", gl_texEnvfv_b }, \
    { GL11 "glTexEnvx", gl_texEnvx }, { GL11 "glTexEnvxv(II[II)", gl_texEnvxv_a }, { GL11 "glTexEnvxv(IILjava.nio.IntBuffer;)", gl_texEnvxv_b }, \
    { GL11 "glTexEnvi", gl_texEnvi }, { GL11 "glTexEnviv(II[II)", gl_texEnviv_a }, { GL11 "glTexEnviv(IILjava.nio.IntBuffer;)", gl_texEnviv_b }, \
    { GL11 "glTexImage2D", gl_texImage2D }, { GL11 "glTexSubImage2D", gl_texSubImage2D }, \
    { GL11 "glTexParameterf", gl_texParameterf }, { GL11 "glTexParameterx", gl_texParameterx }, { GL11 "glTexParameteri", gl_texParameteri }, \
    { GL11 "glTexParameterfv(II[FI)", gl_texParameterfv_a }, { GL11 "glTexParameterfv(IILjava.nio.FloatBuffer;)", gl_texParameterfv_b }, \
    { GL11 "glTexParameteriv(II[II)", gl_texParameteriv_a }, { GL11 "glTexParameteriv(IILjava.nio.IntBuffer;)", gl_texParameteriv_b }, \
    { GL11 "glTexParameterxv(II[II)", gl_texParameterxv_a }, { GL11 "glTexParameterxv(IILjava.nio.IntBuffer;)", gl_texParameterxv_b }, \
    { GL11 "glTranslatef", gl_translatef }, { GL11 "glTranslatex", gl_translatex }, \
    { GL11 "glVertexPointer(IIILjava.nio.Buffer;)", gl_vertexPointer_b }, { GL11 "glVertexPointer(IIII)", gl_vertexPointer_o }, { GL11 "glViewport", gl_viewport }, \
    { GL11 "glGenBuffers(I[II)", gl_genBuffers_a }, { GL11 "glGenBuffers(ILjava.nio.IntBuffer;)", gl_genBuffers_b }, { GL11 "glBindBuffer", gl_bindBuffer }, \
    { GL11 "glBufferData", gl_bufferData }, { GL11 "glBufferSubData", gl_bufferSubData }, \
    { GL11 "glDeleteBuffers(I[II)", gl_deleteBuffers_a }, { GL11 "glDeleteBuffers(ILjava.nio.IntBuffer;)", gl_deleteBuffers_b }, \
    { GL11 "glClipPlanef(I[FI)", gl_clipPlanef_a }, { GL11 "glClipPlanef(ILjava.nio.FloatBuffer;)", gl_clipPlanef_b }, \
    { GL11 "glClipPlanex(I[II)", gl_clipPlanex_a }, { GL11 "glClipPlanex(ILjava.nio.IntBuffer;)", gl_clipPlanex_b }, \
    { GL11 "glGetFloatv(I[FI)", gl_getFloatv_a }, { GL11 "glGetFloatv(ILjava.nio.FloatBuffer;)", gl_getFloatv_b }, \
    { GL11 "glGetBooleanv(I[ZI)", gl_getIntegerv_a }, { GL11 "glGetBooleanv(ILjava.nio.IntBuffer;)", gl_getIntegerv_b }, \
    { GL11 "glGetFixedv(I[II)", gl_getFixedv_a }, { GL11 "glGetFixedv(ILjava.nio.IntBuffer;)", gl_getFixedv_b }, \
    { GL11 "glGetBufferParameteriv(II[II)", gl_getBufferParameteriv_a }, { GL11 "glGetBufferParameteriv(IILjava.nio.IntBuffer;)", gl_getBufferParameteriv_b }, \
    { GL11 "glGetTexEnvfv(II[FI)", gl_getTexEnvfv_a }, { GL11 "glGetTexEnvfv(IILjava.nio.FloatBuffer;)", gl_getTexEnvfv_b }, \
    { GL11 "glGetTexEnviv(II[II)", gl_getTexEnviv_a }, { GL11 "glGetTexEnviv(IILjava.nio.IntBuffer;)", gl_getTexEnviv_b }, \
    { GL11 "glGetTexParameterfv(II[FI)", gl_getTexParameterfv_a }, { GL11 "glGetTexParameterfv(IILjava.nio.FloatBuffer;)", gl_getTexParameterfv_b }, \
    { GL11 "glGetTexParameteriv(II[II)", gl_getTexParameteriv_a }, { GL11 "glGetTexParameteriv(IILjava.nio.IntBuffer;)", gl_getTexParameteriv_b }, \
    { GL11 "glIsBuffer", gl_isBuffer }, { GL11 "glIsEnabled", gl_isEnabled }, { GL11 "glIsTexture", gl_isTexture }, \
    { GL11 "glPointParameterf", gl_nop }, { GL11 "glPointParameterx", gl_nop }, { GL11 "glPointParameterfv", gl_nop }, { GL11 "glPointParameterxv", gl_nop }, \
    { GL11 "glPointSizePointerOES(IILjava.nio.Buffer;)", gl_pointSizePointer_b }, { GL11 "glPointSizePointerOES(III)", gl_pointSizePointer_o }, \
    { GL11 "glDrawTexfOES", gl_drawTexf }, { GL11 "glDrawTexsOES", gl_drawTexs }, { GL11 "glDrawTexiOES", gl_drawTexi }, { GL11 "glDrawTexxOES", gl_drawTexx }, \
    { GL11 "glDrawTexfvOES([FI)", gl_drawTexfv_a }, { GL11 "glDrawTexfvOES(Ljava.nio.FloatBuffer;)", gl_drawTexfv_b }, \
    { GL11 "glDrawTexsvOES([SI)", gl_drawTexsv_a }, { GL11 "glDrawTexsvOES(Ljava.nio.ShortBuffer;)", gl_drawTexsv_b }, \
    { GL11 "glDrawTexivOES([II)", gl_drawTexiv_a }, { GL11 "glDrawTexivOES(Ljava.nio.IntBuffer;)", gl_drawTexiv_b }, \
    { GL11 "glDrawTexxvOES([II)", gl_drawTexxv_a }, { GL11 "glDrawTexxvOES(Ljava.nio.IntBuffer;)", gl_drawTexxv_b }, \
    { GL11 "glCurrentPaletteMatrixOES", gl_nop }, { GL11 "glLoadPaletteFromModelViewMatrixOES", gl_nop }, \
    { GL11 "glMatrixIndexPointerOES", gl_nop }, { GL11 "glWeightPointerOES", gl_nop }, \
    { GLU "isSupported()", glu_isSupported }, { GLU "isSupported(I)", glu_isSupportedVersion }, \
    { GLU "glTexImage2D(Ljavax.microedition.khronos.opengles.GL;IIILnet.rim.device.api.system.Bitmap;Lnet.rim.device.api.ui.XYRect;)", glu_texImage2D_3 }, \
    { GLU "glTexImage2D(Ljavax.microedition.khronos.opengles.GL;IIIILnet.rim.device.api.system.Bitmap;Lnet.rim.device.api.ui.XYRect;)", glu_texImage2D_4 }, \
    { GLU "glTexSubImage2D(Ljavax.microedition.khronos.opengles.GL;IIIIIILnet.rim.device.api.system.Bitmap;Lnet.rim.device.api.ui.XYRect;)", glu_texSubImage2D }, \
    { GLU "gluPerspective", glu_perspective }, { GLU "gluLookAt", glu_lookAt }, { GLU "gluProject", glu_project },
