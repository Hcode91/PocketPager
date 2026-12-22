/* PocketPager - a small software OpenGL ES 1.1 renderer.
 * Fixed-function pipeline: matrix stacks, client arrays and buffer objects,
 * lighting, fog, two texture units, depth/alpha/scissor tests and blending,
 * drawn into a 32-bit ARGB colour buffer with a float depth buffer. */
#ifndef BBOS_GLES1_H
#define BBOS_GLES1_H
#include <stdint.h>
#include <stddef.h>

enum { GLES_ARR_VERTEX, GLES_ARR_NORMAL, GLES_ARR_COLOR, GLES_ARR_TEX0, GLES_ARR_TEX1, GLES_ARR_POINTSIZE, GLES_ARR_COUNT };

void gles_reset(void);
/* colour: ARGB8888, top row first; depth: one float per pixel */
void gles_set_target(uint32_t *color, float *depth, int w, int h);

unsigned gles_get_error(void);
void gles_enable(unsigned cap, int on);
int gles_is_enabled(unsigned cap);
void gles_client_state(unsigned arr, int on);
void gles_active_texture(unsigned unit);
void gles_client_active_texture(unsigned unit);

void gles_matrix_mode(unsigned mode);
void gles_load_identity(void);
void gles_load_matrix(const float *m);
void gles_mult_matrix(const float *m);
void gles_push_matrix(void);
void gles_pop_matrix(void);
void gles_translate(float x, float y, float z);
void gles_rotate(float deg, float x, float y, float z);
void gles_scale(float x, float y, float z);
void gles_frustum(float l, float r, float b, float t, float n, float f);
void gles_ortho(float l, float r, float b, float t, float n, float f);

void gles_viewport(int x, int y, int w, int h);
void gles_scissor(int x, int y, int w, int h);
void gles_depth_range(float n, float f);
void gles_clear_color(float r, float g, float b, float a);
void gles_clear_depth(float d);
void gles_clear(unsigned mask);
void gles_color_mask(int r, int g, int b, int a);
void gles_depth_mask(int on);
void gles_depth_func(unsigned f);
void gles_alpha_func(unsigned f, float ref);
void gles_blend_func(unsigned s, unsigned d);
void gles_cull_face(unsigned mode);
void gles_front_face(unsigned mode);
void gles_shade_model(unsigned mode);
void gles_polygon_offset(float factor, float units);
void gles_point_size(float s);
void gles_line_width(float w);

void gles_color(float r, float g, float b, float a);
void gles_normal(float x, float y, float z);
void gles_multi_tex_coord(unsigned unit, float s, float t, float r, float q);

/* Client arrays. `data` is the client memory (NULL when a buffer object is
 * bound: then `offset` is the offset into it) and `avail` how many bytes
 * of it are readable. */
void gles_pointer(int arr, int size, unsigned type, int stride, const void *data, size_t avail, size_t offset);
void gles_draw_arrays(unsigned mode, int first, int count);
void gles_draw_elements(unsigned mode, int count, unsigned type, const void *idx, size_t avail, size_t offset);

void gles_gen_textures(int n, uint32_t *out);
void gles_delete_textures(int n, const uint32_t *ids);
void gles_bind_texture(unsigned target, unsigned id);
int gles_is_texture(unsigned id);
void gles_tex_image(int level, unsigned internal, int w, int h, unsigned format, unsigned type, const void *px, size_t avail);
void gles_tex_sub_image(int level, int x, int y, int w, int h, unsigned format, unsigned type, const void *px, size_t avail);
void gles_compressed_tex_image(int level, unsigned internal, int w, int h, const void *data, size_t size);
void gles_copy_tex_image(int level, unsigned internal, int x, int y, int w, int h);
void gles_copy_tex_sub_image(int level, int xo, int yo, int x, int y, int w, int h);
/* straight from ARGB8888 pixels, top row first */
void gles_tex_image_argb(int level, int w, int h, const uint32_t *argb, int hasAlpha);
void gles_tex_sub_image_argb(int level, int x, int y, int w, int h, const uint32_t *argb);
void gles_tex_parameter(unsigned pname, const float *v, int n);
float gles_get_tex_parameter(unsigned pname);
void gles_tex_env(unsigned target, unsigned pname, const float *v, int n);
int gles_get_tex_env(unsigned pname, float *out);
void gles_pixel_store(unsigned pname, int v);

void gles_gen_buffers(int n, uint32_t *out);
void gles_delete_buffers(int n, const uint32_t *ids);
void gles_bind_buffer(unsigned target, unsigned id);
int gles_is_buffer(unsigned id);
void gles_buffer_data(unsigned target, size_t size, const void *data, size_t avail);
void gles_buffer_sub_data(unsigned target, size_t off, size_t size, const void *data, size_t avail);
int gles_buffer_size(unsigned target);

void gles_light(unsigned light, unsigned pname, const float *v, int n);
void gles_light_model(unsigned pname, const float *v, int n);
void gles_material(unsigned face, unsigned pname, const float *v, int n);
void gles_fog(unsigned pname, const float *v, int n);
void gles_clip_plane(unsigned plane, const float *eq);

void gles_draw_tex(float x, float y, float z, float w, float h);
void gles_read_pixels(int x, int y, int w, int h, unsigned format, unsigned type, void *out, size_t avail);

/* queries: returns how many values were written (0 = unknown name) */
int gles_get(unsigned pname, float *out, int *isInt);
const char *gles_get_string(unsigned name);
void gles_hint(unsigned target, unsigned mode);

/* helpers for gluLookAt and friends */
void gles_look_at(float ex, float ey, float ez, float cx, float cy, float cz, float ux, float uy, float uz);
void gles_perspective(float fovy, float aspect, float zn, float zf);
#endif
