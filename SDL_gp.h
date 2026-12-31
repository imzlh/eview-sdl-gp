/**
 * https://github.com/n67094/SDL_gp
 *
 * # License
 *
 * Copyright (c) 2026 nsix. All rights reserved. (n67094@proton.me)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef SDL_GP_H_
#define SDL_GP_H_

#include <SDL3/SDL.h>

#include <float.h>
#include <math.h>

// Resource limits
// ----------------------------------------------------------------------------

#ifndef SDL_GP_PATH_MAX
#define SDL_GP_PATH_MAX 512
#endif

// Max texture dimension in pixels
#ifndef SDL_GP_TEXTURE_SIZE_MAX
#define SDL_GP_TEXTURE_SIZE_MAX (16 * 1024 * 1024) // 16 mb
#endif

// Max number of images that can be loaded at the same time
#ifndef SDL_GP_IMAGE_MAX
#define SDL_GP_IMAGE_MAX 64
#endif

// Max number of shaders that can be loaded at the same time
#ifndef SDL_GP_SHADER_MAX
#define SDL_GP_SHADER_MAX 8
#endif

// Max number of pipelines that can be created at the same time
#ifndef SDL_GP_PIPELINE_MAX
#define SDL_GP_PIPELINE_MAX 16
#endif

// ----------------------------------------------------------------------------
// Limits
// ----------------------------------------------------------------------------

// Max number of painters state that can be used simultaneously (per frame)
#ifndef SDL_GP_STATE_MAX
#define SDL_GP_STATE_MAX 16
#endif

// Max number of textures that can be bound at the same time (per draw call)
#ifndef SDL_GP_TEXTURE_SLOTS_MAX
#define SDL_GP_TEXTURE_SLOTS_MAX 4
#endif

// Max number of transforms that can be pushed at the same time (per frame)
#ifndef SDL_GP_TRANSFORMS_MAX
#define SDL_GP_TRANSFORMS_MAX 64
#endif

// Max number of float (4-bytes) uniforms that can be set in a shader
#ifndef SDL_GP_UNIFORM_FLOATS_MAX
#define SDL_GP_UNIFORM_FLOATS_MAX 64
#endif

// Maximum stops evaluated by one gradient fragment invocation. SDL_gp accepts
// larger stop arrays and splits them into non-overlapping draws.
#ifndef SDL_GP_GRADIENT_STOPS_MAX
#define SDL_GP_GRADIENT_STOPS_MAX 8
#endif

// Max number of commands that are looked back and batched together for
// optimization
#ifndef SDL_GP_OPTIMIZER_DEPTH
#define SDL_GP_OPTIMIZER_DEPTH 8
#endif

// ----------------------------------------------------------------------------
// Global Definitions and Utilities
// ----------------------------------------------------------------------------

#define SDL_GP_INVALID_ID 0
#define SDL_GP_IMPOSSIBLE_ID 0xFFFFFFFF

// Get a default value if the provided value is 0
#define SDL_GP_DEFAULT(val, def) (((val) == 0) ? (def) : (val))
#define SDL_GP_UNUSED(x) (void)(x)

// Get the offset of an element in a structure
#define SDL_GP_OFFSET_OF(TYPE, ELEMENT) ((size_t)&(((TYPE *)0)->ELEMENT))

#if defined(_MSC_VER)
#define INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define SDL_GP_INLINE static inline __attribute((always_inline))
#else
#define INLINE
#endif

#if defined(_WIN32) && defined(SDL_GP_DLL)
#if defined(SDL_GP_IMPLEMENTATION)
#define SDL_GP_API_DECL __declspec(dllexport)
#else
#define SDL_GP_API_DECL __declspec(dllimport)
#endif
#else
#define SDL_GP_API_DECL extern
#endif

#ifdef __cplusplus
extern "C"
{
#endif

  // ----------------------------------------------------------------------------
  // Public API
  // ----------------------------------------------------------------------------

  // Error handling (Public)
  // ----------------------------------------------------------------------------

  typedef enum SDL_GPError
  {
    SDL_GP_ERROR_NONE = 0,
    SDL_GP_ERROR_SETUP_IMAGE_FAILED,
    SDL_GP_ERROR_FLUSH_IMAGE_FAILED,
    SDL_GP_ERROR_CREATE_IMAGE_FAILED,
    SDL_GP_ERROR_CREATE_SHADER_FAILED,
    SDL_GP_ERROR_CREATE_PIPELINE_FAILED,
    SDL_GP_ERROR_CREATE_COMMON_SHADER_FAILED,
    SDL_GP_ERROR_CREATE_WHITE_TEXTURE_FAILED,
    SDL_GP_ERROR_CREATE_TRANSFER_BUFFER_FAILED,
    SDL_GP_ERROR_CREATE_VERTEX_BUFFER_FAILED,
    SDL_GP_ERROR_CREATE_COMMON_PIPELINE_FAILED,
    SDL_GP_ERROR_ALLOC_FAILED,
    SDL_GP_ERROR_UNIFORMS_FULL,
    SDL_GP_ERROR_VERTICES_FULL,
    SDL_GP_ERROR_COMMANDS_FULL,
    SDL_GP_ERROR_FLUSH_FAILED,
    SDL_GP_ERROR_ACQUIRE_COMMAND_BUFFER_FAILED,
    SDL_GP_ERROR_ACQUIRE_SWAPCHAIN_TEXTURE_FAILED,
    SDL_GP_ERROR_POOL_FULL,
    SDL_GP_ERROR_POOL_INVALID_SLOT,
    SDL_GP_ERROR_GRADIENT_UNAVAILABLE,
    SDL_GP_ERROR_PATTERN_UNAVAILABLE,
    SDL_GP_ERROR_INVALID_ARGUMENT,
    SDL_GP_ERROR_ALREADY_INITIALIZED,
    SDL_GP_ERROR_UNSUPPORTED_TARGET_FORMAT,
  } SDL_GPError;

  // Get the last error that occurred in SDL_gp. Returns SDL_GP_ERROR_NONE if no
  // error has occurred.
  SDL_GP_API_DECL SDL_GPError SDL_GPGetLastError(void);

  // Get a human-readable string describing an SDL_GPError value. Returns
  // "Unknown error" if the error value is not recognized.
  SDL_GP_API_DECL const char *SDL_GPGetErrorMessage(SDL_GPError error);

  // Pool (Public for users who want to re-use it as-is for other resources).
  // ----------------------------------------------------------------------------
  // The pool is a simple resource management system.
  //
  // The pool work like this, there is a fixed number of slots (defined at pool
  // creation) that can be acquired and released. Each slot has an incrementing
  // generation counter, which is used to generate unique ids for each slot.
  //
  // When a slot is released, its generation counter is incremented, so that any
  // ids generated from that slot will be invalid until the slot is acquired
  // again.

#define SDL_GP_POOL_INVALID_SLOT -1
#define SDL_GP_POOL_SLOT_SHIFT 16
#define SDL_GP_POOL_SLOT_MASK ((1 << SDL_GP_POOL_SLOT_SHIFT) - 1)

  typedef struct SDL_GPPool
  {
    size_t
        size; // total number of slots in the pool (counting the invalid slot)
    Uint32 *counters;   // incrementing generation counters for each slot
    int *free_stack;    // stack of free slots
    int free_stack_top; // index of the top of the free queue
    bool *acquired;     // acquired[i] is true while slot i is in use
  } SDL_GPPool;

  // Create a pool with the specified number of slots (not counting the invalid
  // slot).
  SDL_GP_API_DECL SDL_GPPool *SDL_GPCreatePool(size_t number_of_slots);

  // Destroy a pool and free its resources.
  SDL_GP_API_DECL void SDL_GPDestroyPool(SDL_GPPool *resource);

  // Acquire a slot from the pool and return its index. Returns
  // SDL_GP_POOL_INVALID_SLOT if no more slots are available.
  SDL_GP_API_DECL int SDL_GPAcquirePoolSlot(SDL_GPPool *resource);

  // Release a slot back to the pool, making it available for future
  // acquisitions. Returns false if the slot is out of range or not acquired.
  SDL_GP_API_DECL bool SDL_GPReleasePoolSlot(SDL_GPPool *resource,
                                             int slot_index);

  // Generate a unique id for a slot in the pool using its index and generation
  // counter.
  SDL_GP_API_DECL Uint32 SDL_GPGeneratePoolID(SDL_GPPool *resource,
                                              int slot_index);

  // Extract the slot index from a generated id.
  SDL_GP_API_DECL int SDL_GPPoolIDToSlot(SDL_GPPool *pool, Uint32 id);

  // Check if a generated id is valid for the current state of the pool.
  SDL_GP_API_DECL bool SDL_GPPoolIsValidID(SDL_GPPool *pool, Uint32 id);

  // Image (Public)
  // ----------------------------------------------------------------------------
  //
  // An image is a wrapper around a GPU texture, with some additional metadata
  // (width and height). The image creation function will create a GPU texture
  // from an SDL_Surface and upload the surface pixels to the GPU texture.
  //
  // NOTE: The surface will be converted to the configured color target format
  // if needed.

  typedef enum
  {
    SDL_GP_SAMPLER_POINT_CLAMP = 0,
    SDL_GP_SAMPLER_POINT_WRAP,
    SDL_GP_SAMPLER_LINEAR_CLAMP,
    SDL_GP_SAMPLER_LINEAR_WRAP,
    SDL_GP_SAMPLER_SIZE,
  } SDL_GPSampler;

  typedef struct SDL_GPImage
  {
    Uint32 id;
  } SDL_GPImage;

  typedef void (*SDL_GPImagePixelsReleaseCallback)(void *userdata);

  // Create an image from an SDL_Surface. Returns an invalid image if creation
  // failed, use SDL_GPGetLastError() to get more information about the error.
  SDL_GP_API_DECL SDL_GPImage SDL_GPCreateImage(SDL_Surface *surface);

  // Create an image while borrowing its source pixels. On success, ownership
  // of userdata transfers to SDL_gp and release_callback runs after the pixels
  // are copied to the transfer buffer, or if the pending image is destroyed or
  // SDL_gp shuts down first. The callback is not called on failure. The surface
  // wrapper may be destroyed after this call, but its pixel storage must remain
  // valid until the callback runs. Callbacks must not throw or re-enter SDL_gp.
  SDL_GP_API_DECL SDL_GPImage SDL_GPCreateImageBorrowed(
      SDL_Surface *surface,
      SDL_GPImagePixelsReleaseCallback release_callback,
      void *userdata);

  // Create an empty image that can be used as both a sampler and a color
  // render target. The image uses the configured color target format; its
  // contents are undefined until written or cleared by a render pass.
  SDL_GP_API_DECL SDL_GPImage SDL_GPCreateRenderImage(int width, int height);

  // Destroy an image and free its resources.
  SDL_GP_API_DECL void SDL_GPDestroyImage(SDL_GPImage image);

  // Get the GPU texture associated with an image. Returns NULL if the image is
  // invalid.
  SDL_GP_API_DECL SDL_GPUTexture *SDL_GPGetImageGPUTexture(SDL_GPImage image);

  // Get the width of an image in pixels. Returns 0 if the image is invalid.
  SDL_GP_API_DECL int SDL_GPGetImageWidth(SDL_GPImage image);

  // Get the height of an image in pixels. Returns 0 if the image is invalid.
  SDL_GP_API_DECL int SDL_GPGetImageHeight(SDL_GPImage image);

  // Shader (Public)
  // ----------------------------------------------------------------------------

  typedef struct SDL_GPShader
  {
    Uint32 id;
  } SDL_GPShader;

  typedef struct SDL_GPShaderDesc
  {
    // Vertex shader description
    size_t code_size;
    const Uint8 *code;
    const char *entrypoint;
    SDL_GPUShaderStage stage;
    SDL_GPUShaderFormat format;
    Uint32 num_samplers;
    Uint32 num_storage_textures;
    Uint32 num_storage_buffers;
    Uint32 num_uniform_buffers;
  } SDL_GPShaderDesc;

  // Create a shader from vertex and fragment shader descriptions. Returns an
  // invalid shader if creation failed, Use SDL_GPGetLastError() to get more
  // information about the error.
  SDL_GP_API_DECL SDL_GPShader SDL_GPCreateShader(const SDL_GPShaderDesc *desc);

  // Get the SDL shader associated with a SDL_gp shader. Returns NULL if the
  // shader is invalid.
  SDL_GP_API_DECL SDL_GPUShader *SDL_GPGetGPUShader(SDL_GPShader shader);

  // Destroy a shader and free its resources.
  SDL_GP_API_DECL void SDL_GPDestroyShader(SDL_GPShader shader);

  // Pipeline (Public)
  // ----------------------------------------------------------------------------

  typedef enum
  {
    SDL_GP_BLENDMODE_NONE = 0,
    SDL_GP_BLENDMODE_BLEND,
    SDL_GP_BLENDMODE_BLEND_PREMULTIPLIED,
    SDL_GP_BLENDMODE_ADD,
    SDL_GP_BLENDMODE_ADD_PREMULTIPLIED,
    SDL_GP_BLENDMODE_MOD,
    SDL_GP_BLENDMODE_MUL,
    SDL_GP_BLENDMODE_SIZE,
  } SDL_GPBlendMode;

  typedef enum
  {
    SDL_GP_PRIMITIVE_TRIANGLES      = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
    SDL_GP_PRIMITIVE_TRIANGLE_STRIP = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
    SDL_GP_PRIMITIVE_LINES          = SDL_GPU_PRIMITIVETYPE_LINELIST,
    SDL_GP_PRIMITIVE_LINE_STRIP     = SDL_GPU_PRIMITIVETYPE_LINESTRIP,
    SDL_GP_PRIMITIVE_POINTS         = SDL_GPU_PRIMITIVETYPE_POINTLIST,
    SDL_GP_PRIMITIVE_SIZE           = 5,
  } SDL_GPPrimitiveType;

  typedef struct SDL_GPPipeline
  {
    Uint32 id;
  } SDL_GPPipeline;

  // Create a graphics pipeline, Returns an invalid pipeline if creation failed,
  // Use SDL_GPGetLastError() to get more information about the error.
  SDL_GP_API_DECL SDL_GPPipeline
  SDL_GPCreatePipeline(SDL_GPShader shader_vert,
                       SDL_GPShader shader_frag,
                       SDL_GPPrimitiveType primitive_type,
                       SDL_GPBlendMode blend_mode);

  // Destroy a graphics pipeline and free its resources.
  SDL_GP_API_DECL void SDL_GPDestroyPipeline(SDL_GPPipeline pipeline);

  // Get the GPU graphics pipeline associated with a SDL_gp pipeline. Returns
  // NULL if the pipeline is invalid.
  SDL_GP_API_DECL SDL_GPUGraphicsPipeline *
  SDL_GPGetGPUPipeline(SDL_GPPipeline pipeline);

  // Painter (Public)
  // ----------------------------------------------------------------------------

  typedef enum
  {
    SDL_GP_UNIFORM_SLOT_VS = 0,
    SDL_GP_UNIFORM_SLOT_FS = 0
  } SDL_GPUniformSlot;

  typedef struct SDL_GPVec2
  {
    float x, y;
  } SDL_GPVec2;

  typedef SDL_GPVec2 SDL_GPPoint;

  typedef struct SDL_GPLine
  {
    SDL_GPPoint a, b;
  } SDL_GPLine;

  typedef struct SDL_GPTriangle
  {
    SDL_GPPoint a, b, c;
  } SDL_GPTriangle;

  typedef struct SDL_GPISize
  {
    int w, h;
  } SDL_GPISize;

  typedef struct SDL_GPIRect
  {
    int x, y, w, h;
  } SDL_GPIRect;

  typedef struct SDL_GPRect
  {
    float x, y, w, h;
  } SDL_GPRect;

  typedef struct SDL_GPTexturedRect
  {
    SDL_GPRect dst;
    SDL_GPRect src;
  } SDL_GPTexturedRect;

  typedef struct SDL_GPMat2x3
  {
    float m00, m01, m02;
    float m10, m11, m12;
  } SDL_GPMat2x3;

// Create an immutable 2x3 matrix
#define SDL_GPCreateMat2x3(m00, m01, m02, m10, m11, m12)                       \
  ((const SDL_GPMat2x3){ m00, m01, m02, m10, m11, m12 })

// Create an immutable identity 2x3 matrix
#define SDL_GPCreateMat2x3Identity()                                           \
  ((const SDL_GPMat2x3){ 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f })

  typedef struct SDL_GPVertex
  {
    SDL_GPVec2 position;
    SDL_GPVec2 texcoord;
    SDL_Color color;
  } SDL_GPVertex;

  typedef enum SDL_GPGradientType
  {
    SDL_GP_GRADIENT_LINEAR = 0,
    SDL_GP_GRADIENT_RADIAL = 1,
  } SDL_GPGradientType;

  typedef struct SDL_GPGradientStop
  {
    float offset;
    float r, g, b, a;
  } SDL_GPGradientStop;

  typedef struct SDL_GPGradient
  {
    SDL_GPGradientType type;
    float x0, y0, r0;
    float x1, y1, r1;
    const SDL_GPGradientStop *stops;
    Uint32 stop_count;
  } SDL_GPGradient;

  typedef struct SDL_GPPattern
  {
    float width;
    float height;
    Uint32 repeat_x;
    Uint32 repeat_y;
  } SDL_GPPattern;

  typedef union SDL_GPUniformData
  {
    float floats[SDL_GP_UNIFORM_FLOATS_MAX];
    uint8_t bytes[SDL_GP_UNIFORM_FLOATS_MAX * sizeof(float)];
  } SDL_GPUniformData;

  typedef struct SDL_GPUniform
  {
    Uint16 vs_size;
    Uint16 fs_size;
    SDL_GPUniformData data;
  } SDL_GPUniform;

  typedef struct SDL_GPTextureUniform
  {
    Uint32 count;
    SDL_GPImage images[SDL_GP_TEXTURE_SLOTS_MAX];
    SDL_GPUSampler *samplers[SDL_GP_TEXTURE_SLOTS_MAX];
  } SDL_GPTextureUniform;

  typedef struct SDL_GPState
  {
    SDL_GPMat2x3 projection;
    SDL_GPMat2x3 transform;
    SDL_GPMat2x3 mvp;
    SDL_GPTextureUniform texture;
    SDL_GPUniform uniform;
    SDL_GPPipeline pipeline;
    SDL_GPBlendMode blend_mode;
    SDL_GPISize frame_size;
    SDL_GPIRect viewport;
    SDL_GPIRect scissor;
    SDL_Color color;
    float thickness;
    Uint32 base_uniform;
    Uint32 base_vertex;
    Uint32 base_command;
  } SDL_GPState;

  typedef struct SDL_GPDesc
  {
    Uint32 max_vertices;
    Uint32 max_commands;
    SDL_Window *window;
    SDL_GPUDevice *gpu_device;
    SDL_GPUTextureFormat color_target_format;
  } SDL_GPDesc;

  // Setup this thread's SDL_GP context. Every SDL_gp call for this context,
  // including shutdown, must stay on the setup thread. Each thread may own one
  // independent context and GPU device; image IDs are local to that context.
  // window may be NULL for offscreen rendering. A zero/INVALID target format
  // defaults to the window swapchain format when a window is supplied, or
  // RGBA8 when rendering without a window. The configured format must support
  // sampled color targets and be RGBA8 or BGRA8 (linear or sRGB). A second
  // setup on an already initialized thread fails without aborting. Returns
  // false on failure;
  // use SDL_GPGetLastError() for details.
  SDL_GP_API_DECL bool SDL_GPSetup(const SDL_GPDesc *desc);

  // Shutdown this thread's context before exiting the thread or destroying its
  // GPU device. Thread-local storage does not automatically release resources.
  SDL_GP_API_DECL void SDL_GPShutdown(void);

  // Begin recording draw calls after SDL_GPSetup. This establishes painter
  // state only; a command buffer and swapchain texture are not required until
  // flushing. An offscreen pass may precede swapchain acquisition. Record
  // sequential targets as Begin -> draw -> FlushTarget -> End, then start the
  // next pass; each pass may flush into the same command buffer. Balance every
  // successful Begin with End before submitting the command buffer.
  // If return false then an error occurred and the frame should be skipped,
  // use SDL_GPGetLastError() to get more information about the error.
  SDL_GP_API_DECL bool SDL_GPBegin(int width, int height);

  // Flush to a target with the configured color format. With a window, target
  // dimensions are taken from the window's pixel size; without one, the size
  // passed to SDL_GPBegin is used. Returns false on failure.
  SDL_GP_API_DECL bool SDL_GPFlush(SDL_GPUCommandBuffer *cmd_buffer,
                                   SDL_GPUTexture *texture);

  // Flush to a texture with the configured color format. target_width and
  // target_height are explicit pixel dimensions and must match the texture.
  // The target must support color-target usage. This works with or without a
  // window and scales viewport/scissor coordinates to the target dimensions.
  SDL_GP_API_DECL bool SDL_GPFlushTarget(SDL_GPUCommandBuffer *cmd_buffer,
                                         SDL_GPUTexture *texture,
                                         int target_width,
                                         int target_height);

  // End recording draw calls for the current frame.
  SDL_GP_API_DECL void SDL_GPEnd(void);

  // Set the coordinate space boundaries in the current viewport.
  SDL_GP_API_DECL void
  SDL_GPSetProjection(float left, float right, float bottom, float top);

  // Reset the projection to the default coordinate space, which is the
  // coordinate of the current viewport.
  SDL_GP_API_DECL void SDL_GPResetProjection(void);

  // Save the current transform matrix on the transform stack. To be pop later
  // with SDL_GPPopTransform.
  SDL_GP_API_DECL void SDL_GPPushTransform(void);

  // Restore the transform matrix from the top of the transform stack.
  SDL_GP_API_DECL void SDL_GPPopTransform(void);

  // Set the current transform matrix to identity (no transformation).
  SDL_GP_API_DECL void SDL_GPResetTransform(void);

  // Set the current affine transform in Canvas-style coefficients.
  // The matrix maps (x, y) to (a*x + c*y + e, b*x + d*y + f).
  SDL_GP_API_DECL void SDL_GPSetTransform(float a, float b, float c,
                                           float d, float e, float f);

  // Right-multiply the current affine transform by Canvas-style coefficients.
  SDL_GP_API_DECL void SDL_GPTransform(float a, float b, float c,
                                        float d, float e, float f);

  // Translates the 2D coordinates space.
  SDL_GP_API_DECL void SDL_GPTranslate(float x, float y);

  // Rotates the 2D coordinate space around the origin.
  SDL_GP_API_DECL void SDL_GPRotate(float angle);

  // Rotates the 2D coordinate space around a point.
  SDL_GP_API_DECL void SDL_GPRotateAt(float angle, float ax, float ay);

  // Scales the 2D coordinate space around the origin.
  SDL_GP_API_DECL void SDL_GPScale(float sx, float sy);

  // Scales the 2D coordinate space around a point.
  SDL_GP_API_DECL void SDL_GPScaleAt(float sx, float sy, float ax, float ay);

  // Set the current graphics pipeline.
  SDL_GP_API_DECL void SDL_GPSetPipeline(SDL_GPPipeline pipeline);

  // Reset the graphics pipeline to the default pipeline builtin pipeline.
  SDL_GP_API_DECL void SDL_GPResetPipeline(void);

  // Set uniform data for the current pipeline.
  SDL_GP_API_DECL void SDL_GPSetUniform(const void *vs_data,
                                        size_t vs_size,
                                        const void *fs_data,
                                        size_t fs_size);

  // Reset uniform data to the default state (current state color).
  SDL_GP_API_DECL void SDL_GPResetUniform(void);

  // Set the current blend mode.
  SDL_GP_API_DECL void SDL_GPSetBlendMode(SDL_GPBlendMode blend_mode);

  // Reset the current blend mode to the default blend mode (no blending).
  SDL_GP_API_DECL void SDL_GPResetBlendMode(void);

  // Sets current color.
  SDL_GP_API_DECL void SDL_GPSetColor(SDL_Color color);

  // Gets current color.
  SDL_GP_API_DECL SDL_Color SDL_GPGetColor(void);

  // Reset current color to the default color (white).
  SDL_GP_API_DECL void SDL_GPResetColor(void);

  // Sets current bound image in a texture channel.
  SDL_GP_API_DECL void SDL_GPSetImage(int channel, SDL_GPImage image);

  // Remove current bound image from a texture channel (no texture).
  SDL_GP_API_DECL void SDL_GPUnsetImage(int channel);

  // Reset current bound image in a texture channel to the default (white
  // texture).
  SDL_GP_API_DECL void SDL_GPResetImage(int channel);

  // Set current bound sampler in a texture channel.
  SDL_GP_API_DECL void SDL_GPSetSampler(int channel, SDL_GPUSampler *sampler);

  // Remove current bound sampler from a texture channel (no sampler).
  SDL_GP_API_DECL void SDL_GPUnsetSampler(int channel);

  // Reset current bound sampler in a texture channel to default (nearest
  // sampler).
  SDL_GP_API_DECL void SDL_GPResetSampler(int channel);

  // Set the screen are to draw to.
  SDL_GP_API_DECL void SDL_GPViewport(int x, int y, int w, int h);

  // Reset the viewport to default (0, 0, width, height).
  SDL_GP_API_DECL void SDL_GPResetViewport(void);

  // Set the clipping rectangle in the viewport.
  SDL_GP_API_DECL void SDL_GPScissor(int x, int y, int w, int h);

  // Reset the clipping rectangle to default (viewport bounds).
  SDL_GP_API_DECL void SDL_GPResetScissor(void);

  // Reset all state to default.
  SDL_GP_API_DECL void SDL_GPResetState(void);

  // Clear the current viewport with the current color.
  SDL_GP_API_DECL void SDL_GPClear(void);

  // Draw any primitive.
  SDL_GP_API_DECL void SDL_GPDraw(SDL_GPPrimitiveType primitive_type,
                                  const SDL_GPVertex *vertices,
                                  Uint32 vertices_count);

  // Draw a triangle list shaded by a linear or two-circle radial gradient.
  // Vertex positions are transformed as usual; texcoord carries the
  // gradient-local coordinate interpolated by the rasterizer. Stop offsets
  // must be finite, ordered, and within [0, 1]. The stop count is not limited
  // by SDL_GP_GRADIENT_STOPS_MAX; that constant is the per-draw shader batch.
  SDL_GP_API_DECL bool
  SDL_GPDrawGradientTriangles(const SDL_GPGradient *gradient,
                              const SDL_GPVertex *vertices,
                              Uint32 vertices_count);

  // Draw a triangle list textured by a repeating or bounded image pattern.
  // Vertex texcoords are in source-image pixel coordinates.
  SDL_GP_API_DECL bool
  SDL_GPDrawPatternTriangles(const SDL_GPPattern *pattern, int channel,
                             const SDL_GPVertex *vertices,
                             Uint32 vertices_count);

  // Draw points in batch.
  SDL_GP_API_DECL void SDL_GPDrawPoints(const SDL_GPPoint *points,
                                        Uint32 count);

  // Draw a single point.
  SDL_GP_API_DECL void SDL_GPDrawPoint(SDL_GPPoint point);

  // Draw lines in batch.
  SDL_GP_API_DECL void SDL_GPDrawLines(const SDL_GPLine *lines, Uint32 count);

  // Draw a single line.
  SDL_GP_API_DECL void SDL_GPDrawLine(SDL_GPLine line);

  // Draw a stip of lines.
  SDL_GP_API_DECL void SDL_GPDrawLinesStrip(const SDL_GPVec2 *points,
                                            Uint32 count);

  // Draw triangles in batch.
  SDL_GP_API_DECL void
  SDL_GPDrawFilledTriangles(const SDL_GPTriangle *triangles, Uint32 count);

  // Draw a single triangle.
  SDL_GP_API_DECL void SDL_GPDrawFilledTriangle(SDL_GPTriangle triangle);

  // Draw a strip of triangles.
  SDL_GP_API_DECL void SDL_GPDrawFilledTrianglesStrip(const SDL_GPVec2 *points,
                                                      Uint32 count);

  // Draw rectangles in batch.
  SDL_GP_API_DECL void SDL_GPDrawFilledRects(const SDL_GPRect *rects,
                                             Uint32 count);

  // Draw a single rectangle.
  SDL_GP_API_DECL void SDL_GPDrawFilledRect(SDL_GPRect rect);

  // Draw textured rectangles in batch.
  SDL_GP_API_DECL void SDL_GPDrawTexturedRects(int channel,
                                               const SDL_GPTexturedRect *rects,
                                               Uint32 count);

  // Draw a single textured rectangle.
  SDL_GP_API_DECL void SDL_GPDrawTexturedRect(int channel,
                                              SDL_GPTexturedRect rect);

#ifdef __cplusplus
} // extern "C"
#endif

#endif // SDL_GP_H_

// ----------------------------------------------------------------------------
// Implementation and internal API
// ----------------------------------------------------------------------------

#ifdef SDL_GP_IMPLEMENTATION
#define _SDL_GP_INIT_COOKIE 0xC0DED1ED

// Mutable recorder state is private to the calling thread. Keep this macro
// usable by both the C11 implementation translation unit and C++ consumers.
#if defined(__cplusplus)
#define SDL_GP_THREAD_LOCAL thread_local
#else
#define SDL_GP_THREAD_LOCAL _Thread_local
#endif

// Asserts that the caller is between SDL_GPBegin() and SDL_GPEnd()
#define _SDL_GP_ASSERT_BEGIN()                                                \
  SDL_assert(_gp.current_state > 0                                            \
             && "must be called between SDL_GPBegin() and SDL_GPEnd()")

// Error handling (Private)
// ----------------------------------------------------------------------------

static SDL_GP_THREAD_LOCAL SDL_GPError _last_error = SDL_GP_ERROR_NONE;

static void
_SDL_GPSetError(SDL_GPError error)
{
  SDL_LogError(
      SDL_LOG_CATEGORY_VIDEO, "SDL_gp error: %s", SDL_GPGetErrorMessage(error));
  _last_error = error;
}

SDL_GPError
SDL_GPGetLastError()
{
  return _last_error;
}

const char *
SDL_GPGetErrorMessage(SDL_GPError error)
{
  switch (error) {
  case SDL_GP_ERROR_NONE:
    return "No error";
  case SDL_GP_ERROR_SETUP_IMAGE_FAILED:
    return "Failed to setup image resources";
  case SDL_GP_ERROR_FLUSH_IMAGE_FAILED:
    return "Failed to flush image resources";
  case SDL_GP_ERROR_CREATE_IMAGE_FAILED:
    return "Failed to create image";
  case SDL_GP_ERROR_CREATE_SHADER_FAILED:
    return "Failed to create shader";
  case SDL_GP_ERROR_CREATE_PIPELINE_FAILED:
    return "Failed to create pipeline";
  case SDL_GP_ERROR_CREATE_COMMON_SHADER_FAILED:
    return "Failed to create common shader";
  case SDL_GP_ERROR_CREATE_WHITE_TEXTURE_FAILED:
    return "Failed to create white texture";
  case SDL_GP_ERROR_CREATE_TRANSFER_BUFFER_FAILED:
    return "Failed to create transfer buffer";
  case SDL_GP_ERROR_CREATE_VERTEX_BUFFER_FAILED:
    return "Failed to create vertex buffer";
  case SDL_GP_ERROR_CREATE_COMMON_PIPELINE_FAILED:
    return "Failed to create common pipeline";
  case SDL_GP_ERROR_ALLOC_FAILED:
    return "Failed to allocate memory";
  case SDL_GP_ERROR_UNIFORMS_FULL:
    return "Painter uniforms are full";
  case SDL_GP_ERROR_VERTICES_FULL:
    return "Painter vertices are full";
  case SDL_GP_ERROR_COMMANDS_FULL:
    return "Painter commands are full";
  case SDL_GP_ERROR_FLUSH_FAILED:
    return "Failed to flush painter";
  case SDL_GP_ERROR_ACQUIRE_COMMAND_BUFFER_FAILED:
    return "Failed to acquire GPU command buffer";
  case SDL_GP_ERROR_ACQUIRE_SWAPCHAIN_TEXTURE_FAILED:
    return "Failed to acquire swapchain texture";
  case SDL_GP_ERROR_POOL_FULL:
    return "Resource pool is full";
  case SDL_GP_ERROR_POOL_INVALID_SLOT:
    return "Pool slot is out of range or not acquired";
  case SDL_GP_ERROR_GRADIENT_UNAVAILABLE:
    return "Gradient shaders are unavailable for this GPU backend";
  case SDL_GP_ERROR_PATTERN_UNAVAILABLE:
    return "Pattern shaders are unavailable for this GPU backend";
  case SDL_GP_ERROR_INVALID_ARGUMENT:
    return "Invalid SDL_gp setup argument";
  case SDL_GP_ERROR_ALREADY_INITIALIZED:
    return "SDL_gp already has a context on this thread";
  case SDL_GP_ERROR_UNSUPPORTED_TARGET_FORMAT:
    return "Unsupported color target format";
  default:
    return "Unknown error";
  }
}

// Pool (Private)
// ----------------------------------------------------------------------------

SDL_GPPool *
SDL_GPCreatePool(size_t number_of_slots)
{
  if (number_of_slots > SDL_GP_POOL_SLOT_MASK + 1) {
    _SDL_GPSetError(SDL_GP_ERROR_POOL_FULL);
    return NULL;
  }

  SDL_GPPool *pool = (SDL_GPPool *)SDL_malloc(sizeof(SDL_GPPool));
  if (!pool) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    return NULL;
  }

  pool->size           = number_of_slots;
  pool->free_stack_top = 0;
  pool->counters       = (Uint32 *)SDL_malloc(pool->size * sizeof(Uint32));
  if (!pool->counters) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    SDL_free(pool);
    return NULL;
  }
  pool->free_stack = (int *)SDL_malloc(pool->size * sizeof(int));
  if (!pool->free_stack) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    SDL_free(pool->counters);
    SDL_free(pool);
    return NULL;
  }
  pool->acquired = (bool *)SDL_calloc(pool->size, sizeof(bool));
  if (!pool->acquired) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    SDL_free(pool->free_stack);
    SDL_free(pool->counters);
    SDL_free(pool);
    return NULL;
  }

  for (int i = (int)pool->size - 1; i >= 0; --i) {
    pool->free_stack[pool->free_stack_top++] = i;
    pool->counters[i]                        = 0;
  }

  return pool;
}

void
SDL_GPDestroyPool(SDL_GPPool *pool)
{
  SDL_free(pool->counters);
  SDL_free(pool->free_stack);
  SDL_free(pool->acquired);
  SDL_free(pool);
}

int
SDL_GPAcquirePoolSlot(SDL_GPPool *pool)
{
  SDL_assert(pool);
  SDL_assert(pool->free_stack);

  if (pool->free_stack_top > 0) {
    int slot = pool->free_stack[--pool->free_stack_top]; // Get a slot from the
                                                         // free queue
    pool->acquired[slot] = true;
    return slot;
  } else {
    _SDL_GPSetError(SDL_GP_ERROR_POOL_FULL);
    return SDL_GP_POOL_INVALID_SLOT; // No more slots available
  }
}

bool
SDL_GPReleasePoolSlot(SDL_GPPool *pool, int slot)
{
  SDL_assert(pool);
  SDL_assert(pool->free_stack);

  if (slot < 0 || (size_t)slot >= pool->size || !pool->acquired[slot]) {
    _SDL_GPSetError(SDL_GP_ERROR_POOL_INVALID_SLOT);
    return false;
  }

  pool->acquired[slot]                     = false;
  pool->free_stack[pool->free_stack_top++] = slot;
  pool->counters[slot]++; // Increment the generation counter for the released
                          // slot

  SDL_assert(pool->free_stack_top <= (int)pool->size);
  return true;
}

Uint32
SDL_GPGeneratePoolID(SDL_GPPool *pool, int slot)
{
  SDL_assert(pool);
  SDL_assert(pool->counters);

  if (slot < 0 || (size_t)slot >= pool->size || !pool->acquired[slot]) {
    _SDL_GPSetError(SDL_GP_ERROR_POOL_INVALID_SLOT);
    return SDL_GP_INVALID_ID;
  }

  Uint32 counter = ++pool->counters[slot]; // increment generation
  if ((counter & 0xFFFF) == 0) {
    counter = ++pool->counters[slot]; // skip generation 0 on wrap
  }

  Uint32 id
      = (counter << SDL_GP_POOL_SLOT_SHIFT) | (slot & SDL_GP_POOL_SLOT_MASK);

  return id;
}

bool
SDL_GPPoolIsValidID(SDL_GPPool *pool, Uint32 id)
{
  int slot = (int)(id & SDL_GP_POOL_SLOT_MASK);

  return id != SDL_GP_INVALID_ID && slot < (int)pool->size
         && (id >> SDL_GP_POOL_SLOT_SHIFT) == (pool->counters[slot] & 0xFFFF);
}

int
SDL_GPPoolIDToSlot(SDL_GPPool *pool, Uint32 id)
{
  SDL_assert(pool);
  SDL_assert(id != SDL_GP_INVALID_ID);
  if (!SDL_GPPoolIsValidID(pool, id)) {
    _SDL_GPSetError(SDL_GP_ERROR_POOL_INVALID_SLOT);
    return SDL_GP_POOL_INVALID_SLOT;
  }

  int slot_index = (int)(id & SDL_GP_POOL_SLOT_MASK);
  return slot_index;
}

// Image (Private)
// ----------------------------------------------------------------------------

// Reserved image slot for the default texture (white texture).
#define _SDL_GP_RESERVED_IMAGE 1

// Upload storage grows with pending images instead of reserving 16 MiB per device.
#define _SDL_GP_TEXTURE_TRANSFER_INITIAL_SIZE (64 * 1024)
#define _SDL_GP_TEXTURE_TRANSFER_RETAIN_MAX (4 * 1024 * 1024)

typedef struct _SDL_GPImage
{
  SDL_GPUTexture *texture;
  Uint32 width;
  Uint32 height;
  bool is_destroyed;
} _SDL_GPImage;

typedef struct _SDL_GPImagePending
{
  void *pixels;
  Uint32 pitch;
  Uint32 source_pitch;
  Uint32 width;
  Uint32 height;
  int slot;
  SDL_Surface *converted_surface;
  SDL_GPImagePixelsReleaseCallback release_callback;
  void *release_userdata;
} _SDL_GPImagePending;

typedef enum _SDL_GPImageUploadMode
{
  SDL_GP_IMAGE_UPLOAD_TIGHT,
  SDL_GP_IMAGE_UPLOAD_STRIDED,
  SDL_GP_IMAGE_UPLOAD_D3D12,
} _SDL_GPImageUploadMode;

typedef struct _SDL_GIImageContext
{
  Uint32 initialized;
  _SDL_GPImage *images;
  _SDL_GPImagePending
      upload_pending[SDL_GP_IMAGE_MAX
                     + _SDL_GP_RESERVED_IMAGE]; // Images to be uploaded
  size_t upload_pending_count;
  Uint32 destroy_pending[SDL_GP_IMAGE_MAX
                         + _SDL_GP_RESERVED_IMAGE]; // Images to be destroyed
  size_t destroy_pending_count;
  SDL_GPPool *pool;
  SDL_GPUTransferBuffer *texture_transfer_buffer;
  size_t texture_transfer_buffer_size;
  SDL_GPUDevice *gpu_device;
  SDL_GPUTextureFormat color_target_format;
  _SDL_GPImageUploadMode upload_mode;
} _SDL_GPImageContext;

static SDL_GP_THREAD_LOCAL _SDL_GPImageContext _img_ctx = { 0 };

static void
_SDL_GPImageReleasePendingPixels(_SDL_GPImagePending *pending)
{
  const bool owned_surface = pending->converted_surface != NULL;
  if (owned_surface) {
    SDL_DestroySurface(pending->converted_surface);
    pending->converted_surface = NULL;
  }
  if (pending->release_callback != NULL) {
    pending->release_callback(pending->release_userdata);
    pending->release_callback = NULL;
    pending->release_userdata = NULL;
  } else if (!owned_surface) {
    SDL_free(pending->pixels);
  }
  pending->pixels = NULL;
}

// Setup image resources management.
static bool
_SDL_GPImageSetup(SDL_GPUDevice *gpu_device,
                  SDL_GPUTextureFormat color_target_format)
{
  SDL_assert(_img_ctx.initialized == 0);
  SDL_assert(gpu_device);

  _img_ctx.initialized = _SDL_GP_INIT_COOKIE;

  _img_ctx.gpu_device          = gpu_device;
  _img_ctx.color_target_format = color_target_format;
  const char *driver = SDL_GetGPUDeviceDriver(gpu_device);
  if (driver != NULL && SDL_strcmp(driver, "direct3d12") == 0) {
    _img_ctx.upload_mode = SDL_GP_IMAGE_UPLOAD_D3D12;
  } else if (driver != NULL && SDL_strcmp(driver, "vulkan") == 0) {
    _img_ctx.upload_mode = SDL_GP_IMAGE_UPLOAD_STRIDED;
  } else {
    // SDL 3.2.10 Metal ignores the row length, so unknown drivers stay tight.
    _img_ctx.upload_mode = SDL_GP_IMAGE_UPLOAD_TIGHT;
  }

  // + 1 for the white image
  _img_ctx.pool = SDL_GPCreatePool(SDL_GP_IMAGE_MAX + _SDL_GP_RESERVED_IMAGE);

  _img_ctx.images = (_SDL_GPImage *)SDL_malloc(
      (SDL_GP_IMAGE_MAX + _SDL_GP_RESERVED_IMAGE) * sizeof(_SDL_GPImage));
  if (!_img_ctx.pool || !_img_ctx.images) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    return false;
  }

  SDL_GPUTransferBufferCreateInfo transfer_buffer_create_info
      = { .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
          .size  = SDL_min(SDL_GP_TEXTURE_SIZE_MAX,
                           _SDL_GP_TEXTURE_TRANSFER_INITIAL_SIZE) };

  _img_ctx.texture_transfer_buffer
      = SDL_CreateGPUTransferBuffer(gpu_device, &transfer_buffer_create_info);
  if (!_img_ctx.texture_transfer_buffer) {
    _SDL_GPSetError(SDL_GP_ERROR_SETUP_IMAGE_FAILED);
    return false;
  }
  _img_ctx.texture_transfer_buffer_size = transfer_buffer_create_info.size;

  return true;
}

// Flush the image to the GPU. This will upload any pending images to the GPU.
// The texture transfer buffer will automatically be resized if needed.
// Returns false if an error occurred, use SDL_GPGetLastError() to get more
// information about the error.
static void
_SDL_GPImageFlush(SDL_GPUCommandBuffer *cmd_buffer)
{
  if (_img_ctx.upload_pending_count == 0) {
    return;
  }

  struct _SDL_GPImageUploadLayout
  {
    size_t offset;
    Uint32 pitch;
  } layouts[SDL_GP_IMAGE_MAX + _SDL_GP_RESERVED_IMAGE];
  const size_t offset_alignment
      = _img_ctx.upload_mode == SDL_GP_IMAGE_UPLOAD_D3D12 ? 512 : 4;
  size_t total_size             = 0;
  for (size_t i = 0; i < _img_ctx.upload_pending_count; ++i) {
    _SDL_GPImagePending *pending = &_img_ctx.upload_pending[i];
    size_t pitch = pending->pitch;
    if (_img_ctx.upload_mode == SDL_GP_IMAGE_UPLOAD_D3D12) {
      if (pitch > SDL_SIZE_MAX - 255) {
        _SDL_GPSetError(SDL_GP_ERROR_FLUSH_IMAGE_FAILED);
        return;
      }
      pitch = (pitch + 255) & ~(size_t)255;
    }
    if (pitch > SDL_MAX_UINT32 || pitch % sizeof(Uint32) != 0
        || total_size > SDL_SIZE_MAX - (offset_alignment - 1)) {
      _SDL_GPSetError(SDL_GP_ERROR_FLUSH_IMAGE_FAILED);
      return;
    }
    total_size = (total_size + offset_alignment - 1)
                 & ~(offset_alignment - 1);
    if (pending->height != 0
        && pitch > (SDL_SIZE_MAX - total_size) / pending->height) {
      _SDL_GPSetError(SDL_GP_ERROR_FLUSH_IMAGE_FAILED);
      return;
    }
    layouts[i] = (struct _SDL_GPImageUploadLayout){
      .offset = total_size,
      .pitch  = (Uint32)pitch,
    };
    total_size += pitch * pending->height;
  }
  if (total_size > SDL_MAX_UINT32) {
    _SDL_GPSetError(SDL_GP_ERROR_FLUSH_IMAGE_FAILED);
    return;
  }

  // If the total size of pending images exceeds the transfer buffer size, we
  // need to cycle the transfer buffer to a larger size. We will double the size
  // of the transfer buffer until it is large enough to hold all pending images
  SDL_GPUTransferBuffer *upload_buffer = _img_ctx.texture_transfer_buffer;
  bool replace_upload_buffer           = false;
  bool temporary_upload_buffer         = false;
  size_t upload_buffer_size            = _img_ctx.texture_transfer_buffer_size;
  if (total_size > upload_buffer_size) {
    size_t new_size = upload_buffer_size;
    if (new_size == 0) {
      new_size = SDL_min(SDL_GP_TEXTURE_SIZE_MAX,
                         _SDL_GP_TEXTURE_TRANSFER_INITIAL_SIZE);
    }
    while (new_size < total_size) {
      if (new_size > SDL_MAX_UINT32 / 2) {
        new_size = SDL_MAX_UINT32;
      } else {
        new_size *= 2;
      }
    }

    if (new_size <= _SDL_GP_TEXTURE_TRANSFER_RETAIN_MAX) {
      SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                  "Total size of pending images (%zu) exceeds transfer buffer "
                  "size (%zu), cycling transfer buffer",
                  total_size,
                  upload_buffer_size);
    } else {
      SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION,
                   "Large image upload batch (%zu bytes) uses a transient "
                   "transfer buffer",
                   total_size);
    }

    SDL_GPUTransferBufferCreateInfo transfer_buffer_create_info
        = { .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
            .size  = (Uint32)new_size };

    upload_buffer = SDL_CreateGPUTransferBuffer(
        _img_ctx.gpu_device, &transfer_buffer_create_info);
    if (!upload_buffer) {
      _SDL_GPSetError(SDL_GP_ERROR_FLUSH_IMAGE_FAILED);
      return;
    }
    replace_upload_buffer = new_size <= _SDL_GP_TEXTURE_TRANSFER_RETAIN_MAX;
    temporary_upload_buffer = !replace_upload_buffer;
    upload_buffer_size = new_size;
  }

  Uint8 *texture_transfer_ptr = (Uint8 *)SDL_MapGPUTransferBuffer(
      _img_ctx.gpu_device, upload_buffer, true);
  if (texture_transfer_ptr == NULL) {
    if (replace_upload_buffer || temporary_upload_buffer) {
      SDL_ReleaseGPUTransferBuffer(_img_ctx.gpu_device, upload_buffer);
    }
    _SDL_GPSetError(SDL_GP_ERROR_FLUSH_IMAGE_FAILED);
    return;
  }

  // SDL requires transfer buffers to be unmapped before upload commands are
  // encoded into a copy pass. Fill the whole buffer first, then unmap it.
  for (size_t i = 0; i < _img_ctx.upload_pending_count; ++i) {
    _SDL_GPImagePending *pending = &_img_ctx.upload_pending[i];
    const struct _SDL_GPImageUploadLayout *layout = &layouts[i];
    const size_t active_row_bytes = (size_t)pending->width * sizeof(Uint32);
    const size_t size = (size_t)layout->pitch * pending->height;
    if (pending->release_callback == NULL && pending->pitch == layout->pitch) {
      SDL_memcpy(texture_transfer_ptr + layout->offset, pending->pixels, size);
    } else {
      for (Uint32 row = 0; row < pending->height; ++row) {
        Uint8 *destination_row = texture_transfer_ptr + layout->offset
                                 + (size_t)layout->pitch * row;
        SDL_memset(destination_row + active_row_bytes,
                   0,
                   layout->pitch - active_row_bytes);
        SDL_memcpy(destination_row,
                   (const Uint8 *)pending->pixels
                       + (size_t)pending->source_pitch * row,
                   active_row_bytes);
      }
    }

  }
  SDL_UnmapGPUTransferBuffer(_img_ctx.gpu_device, upload_buffer);

  SDL_GPUCopyPass *copy_pass = SDL_BeginGPUCopyPass(cmd_buffer);
  if (copy_pass == NULL) {
    if (replace_upload_buffer || temporary_upload_buffer) {
      SDL_ReleaseGPUTransferBuffer(_img_ctx.gpu_device, upload_buffer);
    }
    _SDL_GPSetError(SDL_GP_ERROR_FLUSH_IMAGE_FAILED);
    return;
  }

  for (size_t i = 0; i < _img_ctx.upload_pending_count; ++i) {
    _SDL_GPImagePending *pending = &_img_ctx.upload_pending[i];
    const struct _SDL_GPImageUploadLayout *layout = &layouts[i];
    SDL_GPUTextureTransferInfo transfer_info = {
      .transfer_buffer = upload_buffer,
      .offset          = (Uint32)layout->offset,
      .pixels_per_row  = layout->pitch / sizeof(Uint32),
      .rows_per_layer  = pending->height,
    };

    SDL_GPUTextureRegion region = {
      .texture = _img_ctx.images[pending->slot].texture,
      .w       = pending->width,
      .h       = pending->height,
      .d       = 1,
    };

    SDL_UploadToGPUTexture(copy_pass, &transfer_info, &region, false);

    _SDL_GPImageReleasePendingPixels(pending);
  }

  SDL_EndGPUCopyPass(copy_pass);

  if (replace_upload_buffer) {
    SDL_ReleaseGPUTransferBuffer(_img_ctx.gpu_device,
                                 _img_ctx.texture_transfer_buffer);
    _img_ctx.texture_transfer_buffer      = upload_buffer;
    _img_ctx.texture_transfer_buffer_size = upload_buffer_size;
  } else if (temporary_upload_buffer) {
    SDL_ReleaseGPUTransferBuffer(_img_ctx.gpu_device, upload_buffer);
  }

  _img_ctx.upload_pending_count = 0;
}

static void
_SDL_GPImageFlushPendingDestroys()
{
  if (_img_ctx.pool == NULL) {
    _img_ctx.destroy_pending_count = 0;
    return;
  }

  for (size_t i = 0; i < _img_ctx.destroy_pending_count; ++i) {
    int slot = _img_ctx.destroy_pending[i];

    // Remove the image from upload_pending if it exists
    for (size_t p = 0; p < _img_ctx.upload_pending_count; ++p) {
      if (_img_ctx.upload_pending[p].slot == slot) {
        _SDL_GPImageReleasePendingPixels(&_img_ctx.upload_pending[p]);
        _img_ctx.upload_pending[p]
            = _img_ctx.upload_pending[--_img_ctx.upload_pending_count];
        --p;
      }
    }

    // Destroy the image
    SDL_ReleaseGPUTexture(_img_ctx.gpu_device, _img_ctx.images[slot].texture);
    _img_ctx.images[slot] = (_SDL_GPImage){ 0 };
    SDL_GPReleasePoolSlot(_img_ctx.pool, slot);
  }

  _img_ctx.destroy_pending_count = 0;
}

// Shutdown image resources management and free resources.
static void
_SDL_GPImageShutdown()
{
  if (_img_ctx.initialized != _SDL_GP_INIT_COOKIE) {
    return;
  }
  _img_ctx.initialized = 0;

  _SDL_GPImageFlushPendingDestroys();

  // Free pixels of images that were never uploaded
  for (size_t i = 0; i < _img_ctx.upload_pending_count; ++i) {
    _SDL_GPImageReleasePendingPixels(&_img_ctx.upload_pending[i]);
  }
  _img_ctx.upload_pending_count = 0;

  if (_img_ctx.pool != NULL) {
    SDL_GPDestroyPool(_img_ctx.pool);
    _img_ctx.pool = NULL;
  }

  SDL_free(_img_ctx.images);
  _img_ctx.images = NULL;

  if (_img_ctx.texture_transfer_buffer != NULL) {
    SDL_ReleaseGPUTransferBuffer(_img_ctx.gpu_device,
                                 _img_ctx.texture_transfer_buffer);
    _img_ctx.texture_transfer_buffer = NULL;
  }
}

static SDL_GPImage
_SDL_GPCreateImage(SDL_Surface *surface,
                   SDL_GPImagePixelsReleaseCallback release_callback,
                   void *release_userdata)
{
  SDL_assert(_img_ctx.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(_img_ctx.pool);
  SDL_assert(surface);

  SDL_Surface *inner_surface = surface;

  SDL_GPUTextureFormat texture_format = _img_ctx.color_target_format;
  SDL_PixelFormat pixel_format = SDL_PIXELFORMAT_UNKNOWN;
  switch (texture_format) {
  case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:
  case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB:
    pixel_format = SDL_PIXELFORMAT_RGBA32;
    break;
  case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:
  case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:
    pixel_format = SDL_PIXELFORMAT_BGRA32;
    break;
  default:
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }

  // Convert the surface to the configured color target format if needed.

  bool converted = false;
  if (surface->format != pixel_format) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "Converting image pixel format from %s to %s",
                SDL_GetPixelFormatName(surface->format),
                SDL_GetPixelFormatName(pixel_format));

    inner_surface = SDL_ConvertSurface(surface, pixel_format);

    if (inner_surface == NULL) {
      _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
      return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
    }

    converted = true;
  }

  SDL_GPUTextureCreateInfo texture_create_info
      = { .type                 = SDL_GPU_TEXTURETYPE_2D,
          .format               = texture_format,
          .width                = (Uint32)inner_surface->w,
          .height               = (Uint32)inner_surface->h,
          .layer_count_or_depth = 1,
          .num_levels           = 1,
          .usage                = SDL_GPU_TEXTUREUSAGE_SAMPLER };

  SDL_GPUTexture *texture
      = SDL_CreateGPUTexture(_img_ctx.gpu_device, &texture_create_info);

  if (texture == NULL) {
    if (converted) {
      SDL_DestroySurface(inner_surface);
    }
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }

  // Allocate image from resource

  int slot = SDL_GPAcquirePoolSlot(_img_ctx.pool);
  if (slot == SDL_GP_POOL_INVALID_SLOT) {
    if (converted) {
      SDL_DestroySurface(inner_surface);
    }
    SDL_ReleaseGPUTexture(_img_ctx.gpu_device, texture);
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }

  // Create a pending image to be flushed later

  if (inner_surface->w <= 0 || inner_surface->h <= 0
      || (size_t)inner_surface->w > SDL_SIZE_MAX / sizeof(Uint32)
      || inner_surface->pitch < 0 || inner_surface->pixels == NULL) {
    if (converted) {
      SDL_DestroySurface(inner_surface);
    }
    SDL_ReleaseGPUTexture(_img_ctx.gpu_device, texture);
    SDL_GPReleasePoolSlot(_img_ctx.pool, slot);
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }

  const size_t row_bytes = (size_t)inner_surface->w * sizeof(Uint32);
  if (row_bytes > SDL_MAX_UINT32
      || (size_t)inner_surface->pitch < row_bytes) {
    if (converted) {
      SDL_DestroySurface(inner_surface);
    }
    SDL_ReleaseGPUTexture(_img_ctx.gpu_device, texture);
    SDL_GPReleasePoolSlot(_img_ctx.pool, slot);
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }

  const Uint32 upload_pitch
      = _img_ctx.upload_mode != SDL_GP_IMAGE_UPLOAD_TIGHT
                && (Uint32)inner_surface->pitch % sizeof(Uint32) == 0
            ? (Uint32)inner_surface->pitch
            : (Uint32)row_bytes;
  if ((size_t)upload_pitch > SDL_SIZE_MAX / (size_t)inner_surface->h) {
    if (converted) {
      SDL_DestroySurface(inner_surface);
    }
    SDL_ReleaseGPUTexture(_img_ctx.gpu_device, texture);
    SDL_GPReleasePoolSlot(_img_ctx.pool, slot);
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }
  size_t size = (size_t)upload_pitch * (size_t)inner_surface->h;

  void *pixels_copy = NULL;
  Uint32 source_pitch = upload_pitch;
  SDL_Surface *pending_surface = NULL;
  // A converted tight surface already owns a private staging copy.
  if (release_callback == NULL && converted && upload_pitch == row_bytes
      && (Uint32)inner_surface->pitch == upload_pitch) {
    pixels_copy = inner_surface->pixels;
    pending_surface = inner_surface;
  } else if (release_callback == NULL) {
    pixels_copy = SDL_malloc(size);
    if (pixels_copy == NULL) {
      if (converted) {
        SDL_DestroySurface(inner_surface);
      }
      SDL_ReleaseGPUTexture(_img_ctx.gpu_device, texture);
      SDL_GPReleasePoolSlot(_img_ctx.pool, slot);
      _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
      return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
    }
    if (upload_pitch == row_bytes
        && (Uint32)inner_surface->pitch == upload_pitch) {
      SDL_memcpy(pixels_copy, inner_surface->pixels, size);
    } else {
      for (int row = 0; row < inner_surface->h; ++row) {
        SDL_memcpy((Uint8 *)pixels_copy + (size_t)upload_pitch * row,
                   (const Uint8 *)inner_surface->pixels
                       + (size_t)inner_surface->pitch * row,
                   row_bytes);
        SDL_memset((Uint8 *)pixels_copy + (size_t)upload_pitch * row
                       + row_bytes,
                   0,
                   upload_pitch - row_bytes);
      }
    }
  } else {
    pixels_copy = inner_surface->pixels;
    source_pitch = (Uint32)inner_surface->pitch;
    if (converted) pending_surface = inner_surface;
  }

  _img_ctx.images[slot] = (_SDL_GPImage){
    .texture = texture,
    .width   = (Uint32)inner_surface->w,
    .height  = (Uint32)inner_surface->h,
  };

  _img_ctx.upload_pending[_img_ctx.upload_pending_count++]
      = (_SDL_GPImagePending){
          .pixels             = pixels_copy,
          .pitch              = upload_pitch,
          .source_pitch       = source_pitch,
          .width              = (Uint32)inner_surface->w,
          .height             = (Uint32)inner_surface->h,
          .slot               = slot,
          .converted_surface  = pending_surface,
          .release_callback   = release_callback,
          .release_userdata   = release_userdata,
        };

  // Pending uploads own retained converted surfaces until copied or retired.

  if (converted && pending_surface == NULL) {
    SDL_DestroySurface(inner_surface);
  }

  return (SDL_GPImage){ .id = SDL_GPGeneratePoolID(_img_ctx.pool, slot) };
}

SDL_GPImage
SDL_GPCreateImage(SDL_Surface *surface)
{
  return _SDL_GPCreateImage(surface, NULL, NULL);
}

SDL_GPImage
SDL_GPCreateImageBorrowed(SDL_Surface *surface,
                          SDL_GPImagePixelsReleaseCallback release_callback,
                          void *userdata)
{
  if (release_callback == NULL) {
    _SDL_GPSetError(SDL_GP_ERROR_INVALID_ARGUMENT);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }
  return _SDL_GPCreateImage(surface, release_callback, userdata);
}

SDL_GPImage
SDL_GPCreateRenderImage(int width, int height)
{
  SDL_assert(_img_ctx.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(_img_ctx.pool);

  if (width <= 0 || height <= 0) {
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }

  SDL_GPUTextureCreateInfo texture_create_info
      = { .type                 = SDL_GPU_TEXTURETYPE_2D,
          .format               = _img_ctx.color_target_format,
          .width                = (Uint32)width,
          .height               = (Uint32)height,
          .layer_count_or_depth = 1,
          .num_levels           = 1,
          .usage                = SDL_GPU_TEXTUREUSAGE_SAMPLER
                                  | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET };

  SDL_GPUTexture *texture
      = SDL_CreateGPUTexture(_img_ctx.gpu_device, &texture_create_info);
  if (!texture) {
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }

  int slot = SDL_GPAcquirePoolSlot(_img_ctx.pool);
  if (slot == SDL_GP_POOL_INVALID_SLOT) {
    SDL_ReleaseGPUTexture(_img_ctx.gpu_device, texture);
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_IMAGE_FAILED);
    return (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }

  _img_ctx.images[slot] = (_SDL_GPImage){
    .texture = texture,
    .width = (Uint32)width,
    .height = (Uint32)height,
  };
  return (SDL_GPImage){ .id = SDL_GPGeneratePoolID(_img_ctx.pool, slot) };
}

void
SDL_GPDestroyImage(SDL_GPImage image)
{
  SDL_assert(_img_ctx.initialized == _SDL_GP_INIT_COOKIE);

  // Check if the image is valid before destroying it (avoid double free)
  if (SDL_GPPoolIsValidID(_img_ctx.pool, image.id) == false) {
    return;
  }

  int slot = SDL_GPPoolIDToSlot(_img_ctx.pool, image.id);

  // Already queued (double destroy before the flush)
  if (_img_ctx.images[slot].is_destroyed) {
    return;
  }

  // Destroying an image add it to the pending destroy queue that will be
  // flushed later
  _img_ctx.images[slot].is_destroyed                         = true;
  _img_ctx.destroy_pending[_img_ctx.destroy_pending_count++] = slot;
}

SDL_GPUTexture *
SDL_GPGetImageGPUTexture(SDL_GPImage image)
{
  SDL_assert(_img_ctx.initialized == _SDL_GP_INIT_COOKIE);

  if (SDL_GPPoolIsValidID(_img_ctx.pool, image.id) == false) {
    return NULL;
  }

  int slot = SDL_GPPoolIDToSlot(_img_ctx.pool, image.id);
  return _img_ctx.images[slot].texture;
}

int
SDL_GPGetImageWidth(SDL_GPImage image)
{
  SDL_assert(_img_ctx.initialized == _SDL_GP_INIT_COOKIE);

  if (SDL_GPPoolIsValidID(_img_ctx.pool, image.id) == false) {
    return 0;
  }

  int slot = SDL_GPPoolIDToSlot(_img_ctx.pool, image.id);
  return _img_ctx.images[slot].width;
}

int
SDL_GPGetImageHeight(SDL_GPImage image)
{
  SDL_assert(_img_ctx.initialized == _SDL_GP_INIT_COOKIE);

  if (SDL_GPPoolIsValidID(_img_ctx.pool, image.id) == false) {
    return 0;
  }

  int slot = SDL_GPPoolIDToSlot(_img_ctx.pool, image.id);
  return _img_ctx.images[slot].height;
};

// Shader (Private)
// ----------------------------------------------------------------------------

// Reserved shader slot for the default fragment and vertex shaders.
#define _SDL_GP_RESERVED_SHADER 2

typedef struct _SDL_GPShader
{
  SDL_GPUShader *sdl_shader;
} _SDL_GPShader;

typedef struct _SDL_GPShaderContext
{
  Uint32 initialized;
  _SDL_GPShader *shader;
  SDL_GPPool *pool;
  SDL_GPUDevice *gpu_device;
} _SDL_GPShaderContext;

static SDL_GP_THREAD_LOCAL _SDL_GPShaderContext _shader_ctx = { 0 };

// Setup shader resources management.
static bool
_SDL_GPShaderSetup(SDL_GPUDevice *gpu_device)
{
  SDL_assert(_shader_ctx.initialized == 0);
  SDL_assert(gpu_device);

  _shader_ctx.initialized = _SDL_GP_INIT_COOKIE;
  _shader_ctx.gpu_device  = gpu_device;

  _shader_ctx.pool
      = SDL_GPCreatePool(SDL_GP_SHADER_MAX + _SDL_GP_RESERVED_SHADER);
  _shader_ctx.shader = (_SDL_GPShader *)SDL_malloc(
      (SDL_GP_SHADER_MAX + _SDL_GP_RESERVED_SHADER) * sizeof(_SDL_GPShader));
  if (!_shader_ctx.pool || !_shader_ctx.shader) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    return false;
  }
  return true;
}

// Shutdown shader resources management and free resources.
static void
_SDL_GPShaderShutdown()
{
  if (_shader_ctx.initialized != _SDL_GP_INIT_COOKIE) {
    return;
  }
  _shader_ctx.initialized = 0;

  if (_shader_ctx.pool != NULL) {
    SDL_GPDestroyPool(_shader_ctx.pool);
    _shader_ctx.pool = NULL;
  }

  SDL_free(_shader_ctx.shader);
  _shader_ctx.shader = NULL;
}

SDL_GPShader
SDL_GPCreateShader(const SDL_GPShaderDesc *desc)
{
  SDL_assert(_shader_ctx.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(desc);

  SDL_GPUShaderCreateInfo vert_shader_create_info = {
    .code_size            = desc->code_size,
    .code                 = desc->code,
    .entrypoint           = desc->entrypoint,
    .format               = desc->format,
    .stage                = desc->stage,
    .num_samplers         = desc->num_samplers,
    .num_storage_textures = desc->num_storage_textures,
    .num_storage_buffers  = desc->num_storage_buffers,
    .num_uniform_buffers  = desc->num_uniform_buffers,
  };

  // Create the shader from the bytecode
  SDL_GPUShader *sdl_shader
      = SDL_CreateGPUShader(_shader_ctx.gpu_device, &vert_shader_create_info);

  if (!sdl_shader) {
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_SHADER_FAILED);
    return (SDL_GPShader){ .id = SDL_GP_INVALID_ID };
  }

  int slot = SDL_GPAcquirePoolSlot(_shader_ctx.pool);
  if (slot == SDL_GP_POOL_INVALID_SLOT) {
    SDL_ReleaseGPUShader(_shader_ctx.gpu_device, sdl_shader);
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_SHADER_FAILED);
    return (SDL_GPShader){ .id = SDL_GP_INVALID_ID };
  }

  _shader_ctx.shader[slot] = (_SDL_GPShader){
    .sdl_shader = sdl_shader,
  };

  return (SDL_GPShader){ .id = SDL_GPGeneratePoolID(_shader_ctx.pool, slot) };
}

void
SDL_GPDestroyShader(SDL_GPShader shader)
{
  SDL_assert(_shader_ctx.initialized == _SDL_GP_INIT_COOKIE);

  // Check if the shader is valid before destroying it (avoid double free)
  if (SDL_GPPoolIsValidID(_shader_ctx.pool, shader.id) == false) {
    return;
  }

  if (shader.id == SDL_GP_INVALID_ID) {
    return;
  }

  int slot = SDL_GPPoolIDToSlot(_shader_ctx.pool, shader.id);

  _SDL_GPShader inner_shader = _shader_ctx.shader[slot];

  SDL_ReleaseGPUShader(_shader_ctx.gpu_device, inner_shader.sdl_shader);

  SDL_GPReleasePoolSlot(_shader_ctx.pool, slot);

  _shader_ctx.shader[slot] = (_SDL_GPShader){
    .sdl_shader = NULL,
  };
}

SDL_GPUShader *
SDL_GPGetGPUShader(SDL_GPShader shader)
{
  SDL_assert(_shader_ctx.initialized == _SDL_GP_INIT_COOKIE);

  if (SDL_GPPoolIsValidID(_shader_ctx.pool, shader.id) == false) {
    return NULL;
  }

  if (shader.id == SDL_GP_INVALID_ID) {
    return NULL;
  }

  int slot = SDL_GPPoolIDToSlot(_shader_ctx.pool, shader.id);
  return _shader_ctx.shader[slot].sdl_shader;
}

// Pipeline (Private)
// ----------------------------------------------------------------------------

// Reserved pipeline slot for the default pipeline.
#define _SDL_GP_RESERVED_PIPELINE 8

typedef struct _SDL_GPPipeline
{
  SDL_GPUGraphicsPipeline *pipeline;
} _SDL_GPPipeline;

typedef struct _SDL_GPPipelineContext
{
  Uint32 initialized;
  _SDL_GPPipeline *pipelines;
  SDL_GPPool *pool;
  SDL_GPUDevice *gpu_device;
  SDL_GPUTextureFormat color_target_format;
} _SDL_GPPipelineContext;

static SDL_GP_THREAD_LOCAL _SDL_GPPipelineContext _pipeline_ctx = { 0 };

// Setup pipeline resources management.
static bool
_SDL_GPPipelineSetup(SDL_GPUDevice *gpu_device,
                     SDL_GPUTextureFormat color_target_format)
{
  SDL_assert(_pipeline_ctx.initialized == 0);
  SDL_assert(gpu_device);

  _pipeline_ctx.initialized        = _SDL_GP_INIT_COOKIE;
  _pipeline_ctx.gpu_device         = gpu_device;
  _pipeline_ctx.color_target_format = color_target_format;

  _pipeline_ctx.pool
      = SDL_GPCreatePool(SDL_GP_PIPELINE_MAX + _SDL_GP_RESERVED_PIPELINE);
  _pipeline_ctx.pipelines = (_SDL_GPPipeline *)SDL_malloc(
      (SDL_GP_PIPELINE_MAX + _SDL_GP_RESERVED_PIPELINE)
      * sizeof(_SDL_GPPipeline));
  if (!_pipeline_ctx.pool || !_pipeline_ctx.pipelines) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    return false;
  }
  return true;
}

// Shutdown pipeline resources management and free resources.
static void
_SDL_GPPipelineShutdown()
{
  if (_pipeline_ctx.initialized != _SDL_GP_INIT_COOKIE) {
    return;
  }
  _pipeline_ctx.initialized = 0;

  if (_pipeline_ctx.pool != NULL) {
    SDL_GPDestroyPool(_pipeline_ctx.pool);
    _pipeline_ctx.pool = NULL;
  }

  SDL_free(_pipeline_ctx.pipelines);
  _pipeline_ctx.pipelines = NULL;
}

static SDL_GPUColorTargetBlendState
_SDL_GPPipelineBlendState(SDL_GPBlendMode blend_mode)
{
  SDL_GPUColorTargetBlendState blend;

  SDL_memset(&blend, 0, sizeof(SDL_GPUColorTargetBlendState));

  switch (blend_mode) {
  case SDL_GP_BLENDMODE_BLEND:
    blend.enable_blend          = true;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.color_blend_op        = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.alpha_blend_op        = SDL_GPU_BLENDOP_ADD;
    break;
  case SDL_GP_BLENDMODE_BLEND_PREMULTIPLIED:
    blend.enable_blend          = true;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.color_blend_op        = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.alpha_blend_op        = SDL_GPU_BLENDOP_ADD;
    break;
  case SDL_GP_BLENDMODE_ADD:
    blend.enable_blend          = true;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.color_blend_op        = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.alpha_blend_op        = SDL_GPU_BLENDOP_ADD;
    break;
  case SDL_GP_BLENDMODE_ADD_PREMULTIPLIED:
    blend.enable_blend          = true;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.color_blend_op        = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.alpha_blend_op        = SDL_GPU_BLENDOP_ADD;
    break;
  case SDL_GP_BLENDMODE_MOD:
    blend.enable_blend          = true;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR;
    blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    blend.color_blend_op        = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.alpha_blend_op        = SDL_GPU_BLENDOP_ADD;
    break;
  case SDL_GP_BLENDMODE_MUL:
    blend.enable_blend          = true;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR;
    blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.color_blend_op        = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_DST_ALPHA;
    blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.alpha_blend_op        = SDL_GPU_BLENDOP_ADD;
    break;
  default: // SDL_GP_BLENDMODE_NONE
    blend.enable_blend          = false;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    blend.color_blend_op        = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    blend.alpha_blend_op        = SDL_GPU_BLENDOP_ADD;
    break;
  }

  return blend;
}

SDL_GPPipeline
SDL_GPCreatePipeline(SDL_GPShader shader_vert,
                     SDL_GPShader shader_frag,
                     SDL_GPPrimitiveType primitive_type,
                     SDL_GPBlendMode blend_mode)
{
  SDL_assert(_pipeline_ctx.initialized == _SDL_GP_INIT_COOKIE);

  SDL_GPUVertexBufferDescription vertex_buffer_description[1] = { {
      .slot               = 0,
      .pitch              = sizeof(SDL_GPVertex),
      .input_rate         = SDL_GPU_VERTEXINPUTRATE_VERTEX,
      .instance_step_rate = 0,
  } };

  SDL_GPUVertexAttribute vertex_attributes[2]
      = { { .location    = 0,
            .buffer_slot = 0,
            .format      = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
            .offset      = (Uint32)SDL_GP_OFFSET_OF(SDL_GPVertex, position) },
          { .location    = 1,
            .buffer_slot = 0,
            .format      = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM,
            .offset      = (Uint32)SDL_GP_OFFSET_OF(SDL_GPVertex, color) } };

  SDL_GPUVertexInputState vertex_input_state = {
    .vertex_buffer_descriptions = vertex_buffer_description,
    .num_vertex_buffers         = 1,
    .vertex_attributes          = vertex_attributes,
    .num_vertex_attributes      = 2,
  };

  SDL_GPUColorTargetBlendState blend_state
      = _SDL_GPPipelineBlendState(blend_mode);

  SDL_GPUColorTargetDescription color_target_description[1]
      = { { .format = _pipeline_ctx.color_target_format,
            .blend_state = blend_state } };

  SDL_GPUGraphicsPipelineTargetInfo target_info = {
    .color_target_descriptions = color_target_description,
    .num_color_targets         = 1,
  };

  SDL_GPUGraphicsPipelineCreateInfo pipeline_create_info = {
    .vertex_shader      = SDL_GPGetGPUShader(shader_vert),
    .fragment_shader    = SDL_GPGetGPUShader(shader_frag),
    .vertex_input_state = vertex_input_state,
    .primitive_type     = (SDL_GPUPrimitiveType)primitive_type,
    .target_info        = target_info,
  };

  SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(
      _pipeline_ctx.gpu_device, &pipeline_create_info);

  if (pipeline == NULL) {
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_PIPELINE_FAILED);
    return (SDL_GPPipeline){ .id = SDL_GP_INVALID_ID };
  }

  int pipeline_slot = SDL_GPAcquirePoolSlot(_pipeline_ctx.pool);
  if (pipeline_slot == SDL_GP_POOL_INVALID_SLOT) {
    SDL_ReleaseGPUGraphicsPipeline(_pipeline_ctx.gpu_device, pipeline);
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_PIPELINE_FAILED);
    return (SDL_GPPipeline){ .id = SDL_GP_INVALID_ID };
  }

  _pipeline_ctx.pipelines[pipeline_slot] = (_SDL_GPPipeline){
    .pipeline = pipeline,
  };

  return (SDL_GPPipeline){ .id = SDL_GPGeneratePoolID(_pipeline_ctx.pool,
                                                      pipeline_slot) };
}

void
SDL_GPDestroyPipeline(SDL_GPPipeline pipeline)
{
  SDL_assert(_pipeline_ctx.initialized == _SDL_GP_INIT_COOKIE);

  // Check if the pipeline is valid before destroying it (avoid double free)
  if (SDL_GPPoolIsValidID(_pipeline_ctx.pool, pipeline.id) == false) {
    return;
  }

  if (pipeline.id == SDL_GP_INVALID_ID) {
    return;
  }

  int slot = SDL_GPPoolIDToSlot(_pipeline_ctx.pool, pipeline.id);

  SDL_GPUGraphicsPipeline *inner_pipeline
      = _pipeline_ctx.pipelines[slot].pipeline;
  SDL_ReleaseGPUGraphicsPipeline(_pipeline_ctx.gpu_device, inner_pipeline);

  SDL_GPReleasePoolSlot(_pipeline_ctx.pool, slot);

  _pipeline_ctx.pipelines[slot] = (_SDL_GPPipeline){
    .pipeline = NULL,
  };
}

SDL_GPUGraphicsPipeline *
SDL_GPGetGPUPipeline(SDL_GPPipeline pipeline)
{
  SDL_assert(_pipeline_ctx.initialized == _SDL_GP_INIT_COOKIE);

  if (SDL_GPPoolIsValidID(_pipeline_ctx.pool, pipeline.id) == false) {
    return NULL;
  }

  if (pipeline.id == SDL_GP_INVALID_ID) {
    return NULL;
  }

  int slot = SDL_GPPoolIDToSlot(_pipeline_ctx.pool, pipeline.id);
  return _pipeline_ctx.pipelines[slot].pipeline;
};

// Painter (Private)
// ----------------------------------------------------------------------------

/*
#version 450 core

layout(location=0) in vec4 coord;
layout(location=1) in vec4 color;

layout(location=0) out vec2 tex_uv;
layout(location=1) out vec4 i_color;

void main() {
  gl_Position = vec4(coord.xy, 0.0, 1.0);
  gl_PointSize = 1.0;

  tex_uv = coord.zw;
  i_color = color;
}
*/

static const size_t _shader_vert_spv_len = 1168;
static const Uint8 _shader_vert_spv[]    = {
  0X03, 0X02, 0X23, 0X07, 0X00, 0X00, 0X01, 0X00, 0X0B, 0X00, 0X08, 0X00, 0X26,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X11, 0X00, 0X02, 0X00, 0X01, 0X00,
  0X00, 0X00, 0X0B, 0X00, 0X06, 0X00, 0X01, 0X00, 0X00, 0X00, 0X47, 0X4C, 0X53,
  0X4C, 0X2E, 0X73, 0X74, 0X64, 0X2E, 0X34, 0X35, 0X30, 0X00, 0X00, 0X00, 0X00,
  0X0E, 0X00, 0X03, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X0F,
  0X00, 0X0A, 0X00, 0X00, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00, 0X6D, 0X61,
  0X69, 0X6E, 0X00, 0X00, 0X00, 0X00, 0X0D, 0X00, 0X00, 0X00, 0X11, 0X00, 0X00,
  0X00, 0X20, 0X00, 0X00, 0X00, 0X23, 0X00, 0X00, 0X00, 0X24, 0X00, 0X00, 0X00,
  0X03, 0X00, 0X03, 0X00, 0X02, 0X00, 0X00, 0X00, 0XC2, 0X01, 0X00, 0X00, 0X05,
  0X00, 0X04, 0X00, 0X04, 0X00, 0X00, 0X00, 0X6D, 0X61, 0X69, 0X6E, 0X00, 0X00,
  0X00, 0X00, 0X05, 0X00, 0X06, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X67, 0X6C, 0X5F,
  0X50, 0X65, 0X72, 0X56, 0X65, 0X72, 0X74, 0X65, 0X78, 0X00, 0X00, 0X00, 0X00,
  0X06, 0X00, 0X06, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X67,
  0X6C, 0X5F, 0X50, 0X6F, 0X73, 0X69, 0X74, 0X69, 0X6F, 0X6E, 0X00, 0X06, 0X00,
  0X07, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X67, 0X6C, 0X5F,
  0X50, 0X6F, 0X69, 0X6E, 0X74, 0X53, 0X69, 0X7A, 0X65, 0X00, 0X00, 0X00, 0X00,
  0X06, 0X00, 0X07, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X67,
  0X6C, 0X5F, 0X43, 0X6C, 0X69, 0X70, 0X44, 0X69, 0X73, 0X74, 0X61, 0X6E, 0X63,
  0X65, 0X00, 0X06, 0X00, 0X07, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00,
  0X00, 0X67, 0X6C, 0X5F, 0X43, 0X75, 0X6C, 0X6C, 0X44, 0X69, 0X73, 0X74, 0X61,
  0X6E, 0X63, 0X65, 0X00, 0X05, 0X00, 0X03, 0X00, 0X0D, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X05, 0X00, 0X04, 0X00, 0X11, 0X00, 0X00, 0X00, 0X63, 0X6F,
  0X6F, 0X72, 0X64, 0X00, 0X00, 0X00, 0X05, 0X00, 0X04, 0X00, 0X20, 0X00, 0X00,
  0X00, 0X74, 0X65, 0X78, 0X5F, 0X75, 0X76, 0X00, 0X00, 0X05, 0X00, 0X04, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X69, 0X5F, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X00, 0X05,
  0X00, 0X04, 0X00, 0X24, 0X00, 0X00, 0X00, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X00,
  0X00, 0X00, 0X47, 0X00, 0X03, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00,
  0X00, 0X48, 0X00, 0X05, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X0B, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X48, 0X00, 0X05, 0X00, 0X0B,
  0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X01, 0X00,
  0X00, 0X00, 0X48, 0X00, 0X05, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00,
  0X00, 0X0B, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X48, 0X00, 0X05, 0X00,
  0X0B, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X04,
  0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00, 0X11, 0X00, 0X00, 0X00, 0X1E, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00, 0X20, 0X00, 0X00,
  0X00, 0X1E, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X1E, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X47,
  0X00, 0X04, 0X00, 0X24, 0X00, 0X00, 0X00, 0X1E, 0X00, 0X00, 0X00, 0X01, 0X00,
  0X00, 0X00, 0X13, 0X00, 0X02, 0X00, 0X02, 0X00, 0X00, 0X00, 0X21, 0X00, 0X03,
  0X00, 0X03, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X16, 0X00, 0X03, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X20, 0X00, 0X00, 0X00, 0X17, 0X00, 0X04, 0X00, 0X07,
  0X00, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00, 0X15, 0X00,
  0X04, 0X00, 0X08, 0X00, 0X00, 0X00, 0X20, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X2B, 0X00, 0X04, 0X00, 0X08, 0X00, 0X00, 0X00, 0X09, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X1C, 0X00, 0X04, 0X00, 0X0A, 0X00, 0X00, 0X00, 0X06,
  0X00, 0X00, 0X00, 0X09, 0X00, 0X00, 0X00, 0X1E, 0X00, 0X06, 0X00, 0X0B, 0X00,
  0X00, 0X00, 0X07, 0X00, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X0A, 0X00, 0X00,
  0X00, 0X0A, 0X00, 0X00, 0X00, 0X20, 0X00, 0X04, 0X00, 0X0C, 0X00, 0X00, 0X00,
  0X03, 0X00, 0X00, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X0C,
  0X00, 0X00, 0X00, 0X0D, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X15, 0X00,
  0X04, 0X00, 0X0E, 0X00, 0X00, 0X00, 0X20, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00,
  0X00, 0X2B, 0X00, 0X04, 0X00, 0X0E, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X20, 0X00, 0X04, 0X00, 0X10, 0X00, 0X00, 0X00, 0X01,
  0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X10, 0X00,
  0X00, 0X00, 0X11, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X17, 0X00, 0X04,
  0X00, 0X12, 0X00, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00,
  0X2B, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00, 0X15, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X2B, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00, 0X16, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X80, 0X3F, 0X20, 0X00, 0X04, 0X00, 0X1A, 0X00, 0X00,
  0X00, 0X03, 0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X04, 0X00,
  0X0E, 0X00, 0X00, 0X00, 0X1C, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X20,
  0X00, 0X04, 0X00, 0X1D, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X06, 0X00,
  0X00, 0X00, 0X20, 0X00, 0X04, 0X00, 0X1F, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00,
  0X00, 0X12, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X1F, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X1A,
  0X00, 0X00, 0X00, 0X23, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X3B, 0X00,
  0X04, 0X00, 0X10, 0X00, 0X00, 0X00, 0X24, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00,
  0X00, 0X36, 0X00, 0X05, 0X00, 0X02, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X05,
  0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00, 0X07, 0X00, 0X00, 0X00, 0X13, 0X00,
  0X00, 0X00, 0X11, 0X00, 0X00, 0X00, 0X4F, 0X00, 0X07, 0X00, 0X12, 0X00, 0X00,
  0X00, 0X14, 0X00, 0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X13, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X51, 0X00, 0X05, 0X00, 0X06,
  0X00, 0X00, 0X00, 0X17, 0X00, 0X00, 0X00, 0X14, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X51, 0X00, 0X05, 0X00, 0X06, 0X00, 0X00, 0X00, 0X18, 0X00, 0X00,
  0X00, 0X14, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X50, 0X00, 0X07, 0X00,
  0X07, 0X00, 0X00, 0X00, 0X19, 0X00, 0X00, 0X00, 0X17, 0X00, 0X00, 0X00, 0X18,
  0X00, 0X00, 0X00, 0X15, 0X00, 0X00, 0X00, 0X16, 0X00, 0X00, 0X00, 0X41, 0X00,
  0X05, 0X00, 0X1A, 0X00, 0X00, 0X00, 0X1B, 0X00, 0X00, 0X00, 0X0D, 0X00, 0X00,
  0X00, 0X0F, 0X00, 0X00, 0X00, 0X3E, 0X00, 0X03, 0X00, 0X1B, 0X00, 0X00, 0X00,
  0X19, 0X00, 0X00, 0X00, 0X41, 0X00, 0X05, 0X00, 0X1D, 0X00, 0X00, 0X00, 0X1E,
  0X00, 0X00, 0X00, 0X0D, 0X00, 0X00, 0X00, 0X1C, 0X00, 0X00, 0X00, 0X3E, 0X00,
  0X03, 0X00, 0X1E, 0X00, 0X00, 0X00, 0X16, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04,
  0X00, 0X07, 0X00, 0X00, 0X00, 0X21, 0X00, 0X00, 0X00, 0X11, 0X00, 0X00, 0X00,
  0X4F, 0X00, 0X07, 0X00, 0X12, 0X00, 0X00, 0X00, 0X22, 0X00, 0X00, 0X00, 0X21,
  0X00, 0X00, 0X00, 0X21, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X03, 0X00,
  0X00, 0X00, 0X3E, 0X00, 0X03, 0X00, 0X20, 0X00, 0X00, 0X00, 0X22, 0X00, 0X00,
  0X00, 0X3D, 0X00, 0X04, 0X00, 0X07, 0X00, 0X00, 0X00, 0X25, 0X00, 0X00, 0X00,
  0X24, 0X00, 0X00, 0X00, 0X3E, 0X00, 0X03, 0X00, 0X23, 0X00, 0X00, 0X00, 0X25,
  0X00, 0X00, 0X00, 0XFD, 0X00, 0X01, 0X00, 0X38, 0X00, 0X01, 0X00
};

static const size_t _shader_vert_msl_len = 567;
const Uint8 _shader_vert_msl[]           = {
  0X23, 0X69, 0X6E, 0X63, 0X6C, 0X75, 0X64, 0X65, 0X20, 0X3C, 0X6D, 0X65, 0X74,
  0X61, 0X6C, 0X5F, 0X73, 0X74, 0X64, 0X6C, 0X69, 0X62, 0X3E, 0X0A, 0X23, 0X69,
  0X6E, 0X63, 0X6C, 0X75, 0X64, 0X65, 0X20, 0X3C, 0X73, 0X69, 0X6D, 0X64, 0X2F,
  0X73, 0X69, 0X6D, 0X64, 0X2E, 0X68, 0X3E, 0X0A, 0X0A, 0X75, 0X73, 0X69, 0X6E,
  0X67, 0X20, 0X6E, 0X61, 0X6D, 0X65, 0X73, 0X70, 0X61, 0X63, 0X65, 0X20, 0X6D,
  0X65, 0X74, 0X61, 0X6C, 0X3B, 0X0A, 0X0A, 0X73, 0X74, 0X72, 0X75, 0X63, 0X74,
  0X20, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X6F, 0X75, 0X74, 0X0A, 0X7B, 0X0A,
  0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74, 0X32, 0X20, 0X74, 0X65,
  0X78, 0X5F, 0X75, 0X76, 0X20, 0X5B, 0X5B, 0X75, 0X73, 0X65, 0X72, 0X28, 0X6C,
  0X6F, 0X63, 0X6E, 0X30, 0X29, 0X5D, 0X5D, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20,
  0X66, 0X6C, 0X6F, 0X61, 0X74, 0X34, 0X20, 0X69, 0X5F, 0X63, 0X6F, 0X6C, 0X6F,
  0X72, 0X20, 0X5B, 0X5B, 0X75, 0X73, 0X65, 0X72, 0X28, 0X6C, 0X6F, 0X63, 0X6E,
  0X31, 0X29, 0X5D, 0X5D, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F,
  0X61, 0X74, 0X34, 0X20, 0X67, 0X6C, 0X5F, 0X50, 0X6F, 0X73, 0X69, 0X74, 0X69,
  0X6F, 0X6E, 0X20, 0X5B, 0X5B, 0X70, 0X6F, 0X73, 0X69, 0X74, 0X69, 0X6F, 0X6E,
  0X5D, 0X5D, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74,
  0X20, 0X67, 0X6C, 0X5F, 0X50, 0X6F, 0X69, 0X6E, 0X74, 0X53, 0X69, 0X7A, 0X65,
  0X20, 0X5B, 0X5B, 0X70, 0X6F, 0X69, 0X6E, 0X74, 0X5F, 0X73, 0X69, 0X7A, 0X65,
  0X5D, 0X5D, 0X3B, 0X0A, 0X7D, 0X3B, 0X0A, 0X0A, 0X73, 0X74, 0X72, 0X75, 0X63,
  0X74, 0X20, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X69, 0X6E, 0X0A, 0X7B, 0X0A,
  0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74, 0X34, 0X20, 0X63, 0X6F,
  0X6F, 0X72, 0X64, 0X20, 0X5B, 0X5B, 0X61, 0X74, 0X74, 0X72, 0X69, 0X62, 0X75,
  0X74, 0X65, 0X28, 0X30, 0X29, 0X5D, 0X5D, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20,
  0X66, 0X6C, 0X6F, 0X61, 0X74, 0X34, 0X20, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X20,
  0X5B, 0X5B, 0X61, 0X74, 0X74, 0X72, 0X69, 0X62, 0X75, 0X74, 0X65, 0X28, 0X31,
  0X29, 0X5D, 0X5D, 0X3B, 0X0A, 0X7D, 0X3B, 0X0A, 0X0A, 0X76, 0X65, 0X72, 0X74,
  0X65, 0X78, 0X20, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X6F, 0X75, 0X74, 0X20,
  0X6D, 0X61, 0X69, 0X6E, 0X30, 0X28, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X69,
  0X6E, 0X20, 0X69, 0X6E, 0X20, 0X5B, 0X5B, 0X73, 0X74, 0X61, 0X67, 0X65, 0X5F,
  0X69, 0X6E, 0X5D, 0X5D, 0X29, 0X0A, 0X7B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X6D,
  0X61, 0X69, 0X6E, 0X30, 0X5F, 0X6F, 0X75, 0X74, 0X20, 0X6F, 0X75, 0X74, 0X20,
  0X3D, 0X20, 0X7B, 0X7D, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X6F, 0X75, 0X74,
  0X2E, 0X67, 0X6C, 0X5F, 0X50, 0X6F, 0X73, 0X69, 0X74, 0X69, 0X6F, 0X6E, 0X20,
  0X3D, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74, 0X34, 0X28, 0X69, 0X6E, 0X2E, 0X63,
  0X6F, 0X6F, 0X72, 0X64, 0X2E, 0X78, 0X79, 0X2C, 0X20, 0X30, 0X2E, 0X30, 0X2C,
  0X20, 0X31, 0X2E, 0X30, 0X29, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X6F, 0X75,
  0X74, 0X2E, 0X67, 0X6C, 0X5F, 0X50, 0X6F, 0X69, 0X6E, 0X74, 0X53, 0X69, 0X7A,
  0X65, 0X20, 0X3D, 0X20, 0X31, 0X2E, 0X30, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20,
  0X6F, 0X75, 0X74, 0X2E, 0X74, 0X65, 0X78, 0X5F, 0X75, 0X76, 0X20, 0X3D, 0X20,
  0X69, 0X6E, 0X2E, 0X63, 0X6F, 0X6F, 0X72, 0X64, 0X2E, 0X7A, 0X77, 0X3B, 0X0A,
  0X20, 0X20, 0X20, 0X20, 0X6F, 0X75, 0X74, 0X2E, 0X69, 0X5F, 0X63, 0X6F, 0X6C,
  0X6F, 0X72, 0X20, 0X3D, 0X20, 0X69, 0X6E, 0X2E, 0X63, 0X6F, 0X6C, 0X6F, 0X72,
  0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X72, 0X65, 0X74, 0X75, 0X72, 0X6E, 0X20,
  0X6F, 0X75, 0X74, 0X3B, 0X0A, 0X7D, 0X0A, 0X0A
};

static const size_t _shader_vert_dxil_len = 3280;
static const Uint8 _shader_vert_dxil[]    = {
  0X44, 0X58, 0X42, 0X43, 0X24, 0X6B, 0X07, 0X1C, 0XEF, 0X19, 0X41, 0XFB, 0XF1,
  0X66, 0XD1, 0XEA, 0X57, 0XB4, 0X9E, 0XED, 0X01, 0X00, 0X00, 0X00, 0XD0, 0X0C,
  0X00, 0X00, 0X07, 0X00, 0X00, 0X00, 0X3C, 0X00, 0X00, 0X00, 0X4C, 0X00, 0X00,
  0X00, 0XA8, 0X00, 0X00, 0X00, 0X30, 0X01, 0X00, 0X00, 0X24, 0X02, 0X00, 0X00,
  0X1C, 0X07, 0X00, 0X00, 0X38, 0X07, 0X00, 0X00, 0X53, 0X46, 0X49, 0X30, 0X08,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X49, 0X53,
  0X47, 0X31, 0X54, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X08, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X48, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X0F,
  0X0F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X48, 0X00,
  0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00,
  0X00, 0X01, 0X00, 0X00, 0X00, 0X0F, 0X0F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X54, 0X45, 0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44, 0X00, 0X00, 0X00, 0X00, 0X4F,
  0X53, 0X47, 0X31, 0X80, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X08, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X68, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X03, 0X0C, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X68,
  0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X03, 0X00,
  0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X71, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X0F,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X54, 0X45, 0X58, 0X43, 0X4F, 0X4F,
  0X52, 0X44, 0X00, 0X53, 0X56, 0X5F, 0X50, 0X6F, 0X73, 0X69, 0X74, 0X69, 0X6F,
  0X6E, 0X00, 0X00, 0X00, 0X00, 0X50, 0X53, 0X56, 0X30, 0XEC, 0X00, 0X00, 0X00,
  0X34, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0XFF, 0XFF,
  0XFF, 0XFF, 0X01, 0X00, 0X00, 0X00, 0X02, 0X03, 0X00, 0X02, 0X03, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X25, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X00,
  0X54, 0X45, 0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44, 0X00, 0X54, 0X45, 0X58, 0X43,
  0X4F, 0X4F, 0X52, 0X44, 0X00, 0X54, 0X45, 0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44,
  0X00, 0X54, 0X45, 0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44, 0X00, 0X6D, 0X61, 0X69,
  0X6E, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01,
  0X00, 0X00, 0X00, 0X10, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X01, 0X00, 0X44, 0X00, 0X03, 0X00, 0X00, 0X00, 0X0A, 0X00, 0X00,
  0X00, 0X01, 0X00, 0X00, 0X00, 0X01, 0X01, 0X44, 0X00, 0X03, 0X00, 0X00, 0X00,
  0X13, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X42, 0X00, 0X03,
  0X02, 0X00, 0X00, 0X1C, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X01, 0X01,
  0X44, 0X00, 0X03, 0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X01, 0X02, 0X44, 0X03, 0X03, 0X04, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00,
  0X00, 0X02, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X10,
  0X00, 0X00, 0X00, 0X20, 0X00, 0X00, 0X00, 0X40, 0X00, 0X00, 0X00, 0X80, 0X00,
  0X00, 0X00, 0X53, 0X54, 0X41, 0X54, 0XF0, 0X04, 0X00, 0X00, 0X60, 0X00, 0X01,
  0X00, 0X3C, 0X01, 0X00, 0X00, 0X44, 0X58, 0X49, 0X4C, 0X00, 0X01, 0X00, 0X00,
  0X10, 0X00, 0X00, 0X00, 0XD8, 0X04, 0X00, 0X00, 0X42, 0X43, 0XC0, 0XDE, 0X21,
  0X0C, 0X00, 0X00, 0X33, 0X01, 0X00, 0X00, 0X0B, 0X82, 0X20, 0X00, 0X02, 0X00,
  0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X07, 0X81, 0X23, 0X91, 0X41, 0XC8, 0X04,
  0X49, 0X06, 0X10, 0X32, 0X39, 0X92, 0X01, 0X84, 0X0C, 0X25, 0X05, 0X08, 0X19,
  0X1E, 0X04, 0X8B, 0X62, 0X80, 0X10, 0X45, 0X02, 0X42, 0X92, 0X0B, 0X42, 0X84,
  0X10, 0X32, 0X14, 0X38, 0X08, 0X18, 0X4B, 0X0A, 0X32, 0X42, 0X88, 0X48, 0X90,
  0X14, 0X20, 0X43, 0X46, 0X88, 0XA5, 0X00, 0X19, 0X32, 0X42, 0XE4, 0X48, 0X0E,
  0X90, 0X11, 0X22, 0XC4, 0X50, 0X41, 0X51, 0X81, 0X8C, 0XE1, 0X83, 0XE5, 0X8A,
  0X04, 0X21, 0X46, 0X06, 0X51, 0X18, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X1B,
  0X8C, 0XE0, 0XFF, 0XFF, 0XFF, 0XFF, 0X07, 0X40, 0X02, 0XA8, 0X0D, 0X84, 0XF0,
  0XFF, 0XFF, 0XFF, 0XFF, 0X03, 0X20, 0X01, 0X00, 0X00, 0X00, 0X49, 0X18, 0X00,
  0X00, 0X02, 0X00, 0X00, 0X00, 0X13, 0X82, 0X60, 0X42, 0X20, 0X00, 0X00, 0X00,
  0X89, 0X20, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X32, 0X22, 0X08, 0X09, 0X20,
  0X64, 0X85, 0X04, 0X13, 0X22, 0XA4, 0X84, 0X04, 0X13, 0X22, 0XE3, 0X84, 0XA1,
  0X90, 0X14, 0X12, 0X4C, 0X88, 0X8C, 0X0B, 0X84, 0X84, 0X4C, 0X10, 0X30, 0X23,
  0X00, 0X25, 0X00, 0X8A, 0X19, 0X80, 0X39, 0X02, 0X30, 0X98, 0X23, 0X40, 0X8A,
  0X31, 0X44, 0X54, 0X44, 0X56, 0X0C, 0X20, 0XA2, 0X1A, 0XC2, 0X81, 0X80, 0X54,
  0X20, 0X00, 0X00, 0X13, 0X14, 0X72, 0XC0, 0X87, 0X74, 0X60, 0X87, 0X36, 0X68,
  0X87, 0X79, 0X68, 0X03, 0X72, 0XC0, 0X87, 0X0D, 0XAF, 0X50, 0X0E, 0X6D, 0XD0,
  0X0E, 0X7A, 0X50, 0X0E, 0X6D, 0X00, 0X0F, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07,
  0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D,
  0X90, 0X0E, 0X78, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71, 0X60,
  0X07, 0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE9, 0X30, 0X07, 0X72, 0XA0, 0X07,
  0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X76, 0X40, 0X07, 0X7A, 0X60, 0X07, 0X74,
  0XD0, 0X06, 0XE6, 0X10, 0X07, 0X76, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X60,
  0X0E, 0X73, 0X20, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE6, 0X60, 0X07,
  0X74, 0XA0, 0X07, 0X76, 0X40, 0X07, 0X6D, 0XE0, 0X0E, 0X78, 0XA0, 0X07, 0X71,
  0X60, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07, 0X76, 0X40, 0X07, 0X43, 0X9E,
  0X00, 0X08, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X86, 0X3C,
  0X06, 0X10, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X0C, 0X79,
  0X10, 0X20, 0X00, 0X04, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0XC8, 0X02,
  0X01, 0X0E, 0X00, 0X00, 0X00, 0X32, 0X1E, 0X98, 0X14, 0X19, 0X11, 0X4C, 0X90,
  0X8C, 0X09, 0X26, 0X47, 0XC6, 0X04, 0X43, 0XA2, 0X12, 0X18, 0X01, 0X28, 0X86,
  0X32, 0X28, 0X8F, 0X22, 0X28, 0X93, 0X82, 0X28, 0X0A, 0XAA, 0X92, 0X18, 0X01,
  0X28, 0X84, 0X22, 0X28, 0X03, 0XDA, 0XB1, 0X14, 0X84, 0X01, 0X11, 0X10, 0X0A,
  0X04, 0X08, 0X0C, 0X40, 0X01, 0X24, 0X00, 0X00, 0X00, 0X79, 0X18, 0X00, 0X00,
  0X66, 0X00, 0X00, 0X00, 0X1A, 0X03, 0X4C, 0X90, 0X46, 0X02, 0X13, 0XC4, 0X31,
  0X20, 0XC3, 0X1B, 0X43, 0X81, 0X93, 0X4B, 0XB3, 0X0B, 0XA3, 0X2B, 0X4B, 0X01,
  0X89, 0X71, 0XC9, 0X71, 0X81, 0X71, 0XA9, 0X89, 0XC1, 0XA1, 0X01, 0X41, 0X91,
  0X89, 0X21, 0X93, 0XC1, 0X31, 0XBB, 0X91, 0XB9, 0X49, 0XD9, 0X10, 0X04, 0X13,
  0X04, 0X62, 0X98, 0X20, 0X10, 0XC4, 0X06, 0X61, 0X20, 0X36, 0X08, 0X04, 0X41,
  0XC1, 0X6E, 0X6E, 0X82, 0X40, 0X14, 0X1B, 0X86, 0X03, 0X21, 0X26, 0X08, 0X02,
  0XB0, 0X01, 0XD8, 0X30, 0X10, 0XCB, 0XB2, 0X21, 0X60, 0X36, 0X0C, 0X83, 0XD2,
  0X4C, 0X10, 0X96, 0X68, 0X43, 0XF0, 0X90, 0X68, 0X0B, 0X4B, 0X73, 0X23, 0X42,
  0X55, 0X84, 0X35, 0XF4, 0XF4, 0X24, 0X45, 0X34, 0X41, 0X28, 0X98, 0X09, 0X42,
  0XD1, 0X6C, 0X08, 0X88, 0X09, 0X42, 0XE1, 0X4C, 0X10, 0X08, 0X63, 0X82, 0X40,
  0X1C, 0X1B, 0X84, 0X0B, 0XDB, 0XB0, 0X10, 0XD2, 0X44, 0X55, 0XD4, 0X60, 0X11,
  0X54, 0XB6, 0X21, 0X18, 0X36, 0X2C, 0X83, 0X34, 0X51, 0X1B, 0X35, 0X58, 0X03,
  0X95, 0X6D, 0X10, 0X34, 0X6E, 0X82, 0X50, 0X3C, 0X1B, 0X84, 0XEB, 0XDA, 0XB0,
  0X10, 0XD2, 0X44, 0X55, 0XDE, 0XE0, 0X11, 0XD4, 0XB7, 0X61, 0X19, 0XA4, 0X89,
  0XDA, 0XBC, 0XC1, 0X1A, 0XA8, 0X6C, 0X82, 0X40, 0X20, 0X5C, 0XA6, 0XAC, 0XBE,
  0XA0, 0XDE, 0XE6, 0XD2, 0XE8, 0XD2, 0XDE, 0XDC, 0X26, 0X08, 0X05, 0XB4, 0X61,
  0X11, 0X83, 0X31, 0X98, 0XC8, 0XA0, 0XB2, 0X06, 0X4B, 0X0C, 0XA8, 0X6C, 0XC3,
  0X00, 0X06, 0X61, 0X50, 0X06, 0X1B, 0X86, 0XCE, 0X0C, 0X80, 0X0D, 0X85, 0X12,
  0X9D, 0X01, 0X00, 0XB0, 0X48, 0X73, 0X9B, 0XA3, 0X9B, 0X9B, 0X20, 0X10, 0X09,
  0X8D, 0XB9, 0XB4, 0XB3, 0X2F, 0X36, 0XB2, 0X09, 0X02, 0XA1, 0XD0, 0X98, 0X4B,
  0X3B, 0XFB, 0X9A, 0XA3, 0X9B, 0X20, 0X10, 0XCB, 0X06, 0X23, 0X0D, 0XD4, 0X60,
  0X0D, 0XD8, 0XA0, 0X0D, 0XDC, 0XA0, 0X0A, 0X1B, 0X9B, 0X5D, 0X9B, 0X4B, 0X1A,
  0X59, 0X99, 0X1B, 0XDD, 0X94, 0X20, 0XA8, 0X42, 0X86, 0XE7, 0X62, 0X57, 0X26,
  0X37, 0X97, 0XF6, 0XE6, 0X36, 0X25, 0X20, 0X9A, 0X90, 0XE1, 0XB9, 0XD8, 0X85,
  0XB1, 0XD9, 0X95, 0XC9, 0X4D, 0X09, 0X8A, 0X3A, 0X64, 0X78, 0X2E, 0X73, 0X68,
  0X61, 0X64, 0X65, 0X72, 0X4D, 0X6F, 0X64, 0X65, 0X6C, 0X53, 0X02, 0XA4, 0X12,
  0X19, 0X9E, 0X0B, 0X5D, 0X1E, 0X5C, 0X59, 0X90, 0X9B, 0XDB, 0X1B, 0X5D, 0X18,
  0X5D, 0XDA, 0X9B, 0XDB, 0XDC, 0X94, 0XA0, 0XA9, 0X43, 0X86, 0XE7, 0X62, 0X97,
  0X56, 0X76, 0X97, 0X44, 0X36, 0X45, 0X17, 0X46, 0X57, 0X36, 0X25, 0X78, 0XEA,
  0X90, 0XE1, 0XB9, 0X94, 0XB9, 0XD1, 0XC9, 0XE5, 0X41, 0XBD, 0XA5, 0XB9, 0XD1,
  0XCD, 0X4D, 0X09, 0XCE, 0XA0, 0X0B, 0X19, 0X9E, 0XCB, 0XD8, 0X5B, 0X9D, 0X1B,
  0X5D, 0X99, 0XDC, 0XDC, 0X94, 0XC0, 0X0D, 0X00, 0X00, 0X79, 0X18, 0X00, 0X00,
  0X4C, 0X00, 0X00, 0X00, 0X33, 0X08, 0X80, 0X1C, 0XC4, 0XE1, 0X1C, 0X66, 0X14,
  0X01, 0X3D, 0X88, 0X43, 0X38, 0X84, 0XC3, 0X8C, 0X42, 0X80, 0X07, 0X79, 0X78,
  0X07, 0X73, 0X98, 0X71, 0X0C, 0XE6, 0X00, 0X0F, 0XED, 0X10, 0X0E, 0XF4, 0X80,
  0X0E, 0X33, 0X0C, 0X42, 0X1E, 0XC2, 0XC1, 0X1D, 0XCE, 0XA1, 0X1C, 0X66, 0X30,
  0X05, 0X3D, 0X88, 0X43, 0X38, 0X84, 0X83, 0X1B, 0XCC, 0X03, 0X3D, 0XC8, 0X43,
  0X3D, 0X8C, 0X03, 0X3D, 0XCC, 0X78, 0X8C, 0X74, 0X70, 0X07, 0X7B, 0X08, 0X07,
  0X79, 0X48, 0X87, 0X70, 0X70, 0X07, 0X7A, 0X70, 0X03, 0X76, 0X78, 0X87, 0X70,
  0X20, 0X87, 0X19, 0XCC, 0X11, 0X0E, 0XEC, 0X90, 0X0E, 0XE1, 0X30, 0X0F, 0X6E,
  0X30, 0X0F, 0XE3, 0XF0, 0X0E, 0XF0, 0X50, 0X0E, 0X33, 0X10, 0XC4, 0X1D, 0XDE,
  0X21, 0X1C, 0XD8, 0X21, 0X1D, 0XC2, 0X61, 0X1E, 0X66, 0X30, 0X89, 0X3B, 0XBC,
  0X83, 0X3B, 0XD0, 0X43, 0X39, 0XB4, 0X03, 0X3C, 0XBC, 0X83, 0X3C, 0X84, 0X03,
  0X3B, 0XCC, 0XF0, 0X14, 0X76, 0X60, 0X07, 0X7B, 0X68, 0X07, 0X37, 0X68, 0X87,
  0X72, 0X68, 0X07, 0X37, 0X80, 0X87, 0X70, 0X90, 0X87, 0X70, 0X60, 0X07, 0X76,
  0X28, 0X07, 0X76, 0XF8, 0X05, 0X76, 0X78, 0X87, 0X77, 0X80, 0X87, 0X5F, 0X08,
  0X87, 0X71, 0X18, 0X87, 0X72, 0X98, 0X87, 0X79, 0X98, 0X81, 0X2C, 0XEE, 0XF0,
  0X0E, 0XEE, 0XE0, 0X0E, 0XF5, 0XC0, 0X0E, 0XEC, 0X30, 0X03, 0X62, 0XC8, 0XA1,
  0X1C, 0XE4, 0XA1, 0X1C, 0XCC, 0XA1, 0X1C, 0XE4, 0XA1, 0X1C, 0XDC, 0X61, 0X1C,
  0XCA, 0X21, 0X1C, 0XC4, 0X81, 0X1D, 0XCA, 0X61, 0X06, 0XD6, 0X90, 0X43, 0X39,
  0XC8, 0X43, 0X39, 0X98, 0X43, 0X39, 0XC8, 0X43, 0X39, 0XB8, 0XC3, 0X38, 0X94,
  0X43, 0X38, 0X88, 0X03, 0X3B, 0X94, 0XC3, 0X2F, 0XBC, 0X83, 0X3C, 0XFC, 0X82,
  0X3B, 0XD4, 0X03, 0X3B, 0XB0, 0XC3, 0X8C, 0XC8, 0X21, 0X07, 0X7C, 0X70, 0X03,
  0X72, 0X10, 0X87, 0X73, 0X70, 0X03, 0X7B, 0X08, 0X07, 0X79, 0X60, 0X87, 0X70,
  0XC8, 0X87, 0X77, 0XA8, 0X07, 0X7A, 0X98, 0X81, 0X3C, 0XE4, 0X80, 0X0F, 0X6E,
  0X40, 0X0F, 0XE5, 0XD0, 0X0E, 0XF0, 0X00, 0X00, 0X00, 0X71, 0X20, 0X00, 0X00,
  0X0B, 0X00, 0X00, 0X00, 0X16, 0X30, 0X0D, 0X97, 0XEF, 0X3C, 0XFE, 0XE2, 0X00,
  0X83, 0XD8, 0X3C, 0XD4, 0XE4, 0X17, 0XB7, 0X6D, 0X02, 0XD5, 0X70, 0XF9, 0XCE,
  0XE3, 0X4B, 0X93, 0X13, 0X11, 0X28, 0X35, 0X3D, 0XD4, 0XE4, 0X17, 0XB7, 0X6D,
  0X00, 0X04, 0X03, 0X20, 0X0D, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X48, 0X41, 0X53, 0X48, 0X14, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X49,
  0X76, 0XB8, 0XA7, 0XCF, 0XA3, 0XA4, 0X03, 0XA2, 0XEC, 0X09, 0X1A, 0XCD, 0XE2,
  0XB4, 0XEA, 0X44, 0X58, 0X49, 0X4C, 0X90, 0X05, 0X00, 0X00, 0X60, 0X00, 0X01,
  0X00, 0X64, 0X01, 0X00, 0X00, 0X44, 0X58, 0X49, 0X4C, 0X00, 0X01, 0X00, 0X00,
  0X10, 0X00, 0X00, 0X00, 0X78, 0X05, 0X00, 0X00, 0X42, 0X43, 0XC0, 0XDE, 0X21,
  0X0C, 0X00, 0X00, 0X5B, 0X01, 0X00, 0X00, 0X0B, 0X82, 0X20, 0X00, 0X02, 0X00,
  0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X07, 0X81, 0X23, 0X91, 0X41, 0XC8, 0X04,
  0X49, 0X06, 0X10, 0X32, 0X39, 0X92, 0X01, 0X84, 0X0C, 0X25, 0X05, 0X08, 0X19,
  0X1E, 0X04, 0X8B, 0X62, 0X80, 0X10, 0X45, 0X02, 0X42, 0X92, 0X0B, 0X42, 0X84,
  0X10, 0X32, 0X14, 0X38, 0X08, 0X18, 0X4B, 0X0A, 0X32, 0X42, 0X88, 0X48, 0X90,
  0X14, 0X20, 0X43, 0X46, 0X88, 0XA5, 0X00, 0X19, 0X32, 0X42, 0XE4, 0X48, 0X0E,
  0X90, 0X11, 0X22, 0XC4, 0X50, 0X41, 0X51, 0X81, 0X8C, 0XE1, 0X83, 0XE5, 0X8A,
  0X04, 0X21, 0X46, 0X06, 0X51, 0X18, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X1B,
  0X8C, 0XE0, 0XFF, 0XFF, 0XFF, 0XFF, 0X07, 0X40, 0X02, 0XA8, 0X0D, 0X84, 0XF0,
  0XFF, 0XFF, 0XFF, 0XFF, 0X03, 0X20, 0X01, 0X00, 0X00, 0X00, 0X49, 0X18, 0X00,
  0X00, 0X02, 0X00, 0X00, 0X00, 0X13, 0X82, 0X60, 0X42, 0X20, 0X00, 0X00, 0X00,
  0X89, 0X20, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X32, 0X22, 0X08, 0X09, 0X20,
  0X64, 0X85, 0X04, 0X13, 0X22, 0XA4, 0X84, 0X04, 0X13, 0X22, 0XE3, 0X84, 0XA1,
  0X90, 0X14, 0X12, 0X4C, 0X88, 0X8C, 0X0B, 0X84, 0X84, 0X4C, 0X10, 0X30, 0X23,
  0X00, 0X25, 0X00, 0X8A, 0X19, 0X80, 0X39, 0X02, 0X30, 0X98, 0X23, 0X40, 0X8A,
  0X31, 0X44, 0X54, 0X44, 0X56, 0X0C, 0X20, 0XA2, 0X1A, 0XC2, 0X81, 0X80, 0X54,
  0X20, 0X00, 0X00, 0X13, 0X14, 0X72, 0XC0, 0X87, 0X74, 0X60, 0X87, 0X36, 0X68,
  0X87, 0X79, 0X68, 0X03, 0X72, 0XC0, 0X87, 0X0D, 0XAF, 0X50, 0X0E, 0X6D, 0XD0,
  0X0E, 0X7A, 0X50, 0X0E, 0X6D, 0X00, 0X0F, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07,
  0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D,
  0X90, 0X0E, 0X78, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71, 0X60,
  0X07, 0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE9, 0X30, 0X07, 0X72, 0XA0, 0X07,
  0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X76, 0X40, 0X07, 0X7A, 0X60, 0X07, 0X74,
  0XD0, 0X06, 0XE6, 0X10, 0X07, 0X76, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X60,
  0X0E, 0X73, 0X20, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE6, 0X60, 0X07,
  0X74, 0XA0, 0X07, 0X76, 0X40, 0X07, 0X6D, 0XE0, 0X0E, 0X78, 0XA0, 0X07, 0X71,
  0X60, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07, 0X76, 0X40, 0X07, 0X43, 0X9E,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X86, 0X3C,
  0X06, 0X10, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X0C, 0X79,
  0X10, 0X20, 0X00, 0X04, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0XC8, 0X02,
  0X01, 0X0D, 0X00, 0X00, 0X00, 0X32, 0X1E, 0X98, 0X14, 0X19, 0X11, 0X4C, 0X90,
  0X8C, 0X09, 0X26, 0X47, 0XC6, 0X04, 0X43, 0XA2, 0X12, 0X18, 0X01, 0X28, 0X89,
  0X62, 0X28, 0X83, 0XF2, 0X28, 0X02, 0XAA, 0X92, 0X18, 0X01, 0X28, 0X84, 0X22,
  0X28, 0X03, 0XDA, 0XB1, 0X14, 0X84, 0X01, 0X11, 0X10, 0X0A, 0X04, 0X08, 0X0C,
  0X40, 0X01, 0X24, 0X00, 0X00, 0X79, 0X18, 0X00, 0X00, 0X4F, 0X00, 0X00, 0X00,
  0X1A, 0X03, 0X4C, 0X90, 0X46, 0X02, 0X13, 0XC4, 0X31, 0X20, 0XC3, 0X1B, 0X43,
  0X81, 0X93, 0X4B, 0XB3, 0X0B, 0XA3, 0X2B, 0X4B, 0X01, 0X89, 0X71, 0XC9, 0X71,
  0X81, 0X71, 0XA9, 0X89, 0XC1, 0XA1, 0X01, 0X41, 0X91, 0X89, 0X21, 0X93, 0XC1,
  0X31, 0XBB, 0X91, 0XB9, 0X49, 0XD9, 0X10, 0X04, 0X13, 0X04, 0X62, 0X98, 0X20,
  0X10, 0XC4, 0X06, 0X61, 0X20, 0X26, 0X08, 0X44, 0XB1, 0X41, 0X18, 0X0C, 0X0A,
  0X76, 0X73, 0X13, 0X04, 0XC2, 0XD8, 0X30, 0X20, 0X09, 0X31, 0X41, 0X58, 0X9E,
  0X0D, 0XC1, 0X32, 0X41, 0X10, 0X00, 0X12, 0X6D, 0X61, 0X69, 0X6E, 0X44, 0XA8,
  0X8A, 0XB0, 0X86, 0X9E, 0X9E, 0XA4, 0X88, 0X26, 0X08, 0X85, 0X32, 0X41, 0X28,
  0X96, 0X0D, 0X01, 0X31, 0X41, 0X28, 0X98, 0X09, 0X02, 0X71, 0X4C, 0X10, 0X08,
  0X64, 0X83, 0X40, 0X55, 0X1B, 0X16, 0XE2, 0X81, 0X22, 0X29, 0X1A, 0X26, 0X22,
  0XB2, 0X36, 0X04, 0XC3, 0X86, 0X65, 0X78, 0XA0, 0X08, 0X8B, 0X86, 0X69, 0X88,
  0XAC, 0X0D, 0XC2, 0X95, 0X4D, 0X10, 0X8A, 0X66, 0X83, 0X40, 0X51, 0X1B, 0X16,
  0XE2, 0X81, 0X22, 0X69, 0X1B, 0X36, 0X22, 0XE2, 0X36, 0X2C, 0XC3, 0X03, 0X45,
  0XD8, 0X36, 0X4C, 0X43, 0X64, 0X4D, 0X10, 0X88, 0X84, 0XCB, 0X94, 0XD5, 0X17,
  0XD4, 0XDB, 0X5C, 0X1A, 0X5D, 0XDA, 0X9B, 0XDB, 0X04, 0XA1, 0X70, 0X36, 0X2C,
  0X1F, 0X18, 0X40, 0X61, 0X20, 0X4D, 0XC3, 0XF4, 0X45, 0XD6, 0X86, 0XA1, 0XF3,
  0XC4, 0X60, 0XC3, 0XA0, 0X8D, 0X01, 0XB0, 0XA1, 0X68, 0X1C, 0X32, 0X00, 0X80,
  0X2A, 0X6C, 0X6C, 0X76, 0X6D, 0X2E, 0X69, 0X64, 0X65, 0X6E, 0X74, 0X53, 0X82,
  0XA0, 0X0A, 0X19, 0X9E, 0X8B, 0X5D, 0X99, 0XDC, 0X5C, 0XDA, 0X9B, 0XDB, 0X94,
  0X80, 0X68, 0X42, 0X86, 0XE7, 0X62, 0X17, 0XC6, 0X66, 0X57, 0X26, 0X37, 0X25,
  0X30, 0XEA, 0X90, 0XE1, 0XB9, 0XCC, 0XA1, 0X85, 0X91, 0X95, 0XC9, 0X35, 0XBD,
  0X91, 0X95, 0XB1, 0X4D, 0X09, 0X92, 0X3A, 0X64, 0X78, 0X2E, 0X76, 0X69, 0X65,
  0X77, 0X49, 0X64, 0X53, 0X74, 0X61, 0X74, 0X65, 0X53, 0X82, 0XA5, 0X0E, 0X19,
  0X9E, 0X4B, 0X99, 0X1B, 0X9D, 0X5C, 0X1E, 0XD4, 0X5B, 0X9A, 0X1B, 0XDD, 0XDC,
  0X94, 0X80, 0X0C, 0X00, 0X79, 0X18, 0X00, 0X00, 0X4C, 0X00, 0X00, 0X00, 0X33,
  0X08, 0X80, 0X1C, 0XC4, 0XE1, 0X1C, 0X66, 0X14, 0X01, 0X3D, 0X88, 0X43, 0X38,
  0X84, 0XC3, 0X8C, 0X42, 0X80, 0X07, 0X79, 0X78, 0X07, 0X73, 0X98, 0X71, 0X0C,
  0XE6, 0X00, 0X0F, 0XED, 0X10, 0X0E, 0XF4, 0X80, 0X0E, 0X33, 0X0C, 0X42, 0X1E,
  0XC2, 0XC1, 0X1D, 0XCE, 0XA1, 0X1C, 0X66, 0X30, 0X05, 0X3D, 0X88, 0X43, 0X38,
  0X84, 0X83, 0X1B, 0XCC, 0X03, 0X3D, 0XC8, 0X43, 0X3D, 0X8C, 0X03, 0X3D, 0XCC,
  0X78, 0X8C, 0X74, 0X70, 0X07, 0X7B, 0X08, 0X07, 0X79, 0X48, 0X87, 0X70, 0X70,
  0X07, 0X7A, 0X70, 0X03, 0X76, 0X78, 0X87, 0X70, 0X20, 0X87, 0X19, 0XCC, 0X11,
  0X0E, 0XEC, 0X90, 0X0E, 0XE1, 0X30, 0X0F, 0X6E, 0X30, 0X0F, 0XE3, 0XF0, 0X0E,
  0XF0, 0X50, 0X0E, 0X33, 0X10, 0XC4, 0X1D, 0XDE, 0X21, 0X1C, 0XD8, 0X21, 0X1D,
  0XC2, 0X61, 0X1E, 0X66, 0X30, 0X89, 0X3B, 0XBC, 0X83, 0X3B, 0XD0, 0X43, 0X39,
  0XB4, 0X03, 0X3C, 0XBC, 0X83, 0X3C, 0X84, 0X03, 0X3B, 0XCC, 0XF0, 0X14, 0X76,
  0X60, 0X07, 0X7B, 0X68, 0X07, 0X37, 0X68, 0X87, 0X72, 0X68, 0X07, 0X37, 0X80,
  0X87, 0X70, 0X90, 0X87, 0X70, 0X60, 0X07, 0X76, 0X28, 0X07, 0X76, 0XF8, 0X05,
  0X76, 0X78, 0X87, 0X77, 0X80, 0X87, 0X5F, 0X08, 0X87, 0X71, 0X18, 0X87, 0X72,
  0X98, 0X87, 0X79, 0X98, 0X81, 0X2C, 0XEE, 0XF0, 0X0E, 0XEE, 0XE0, 0X0E, 0XF5,
  0XC0, 0X0E, 0XEC, 0X30, 0X03, 0X62, 0XC8, 0XA1, 0X1C, 0XE4, 0XA1, 0X1C, 0XCC,
  0XA1, 0X1C, 0XE4, 0XA1, 0X1C, 0XDC, 0X61, 0X1C, 0XCA, 0X21, 0X1C, 0XC4, 0X81,
  0X1D, 0XCA, 0X61, 0X06, 0XD6, 0X90, 0X43, 0X39, 0XC8, 0X43, 0X39, 0X98, 0X43,
  0X39, 0XC8, 0X43, 0X39, 0XB8, 0XC3, 0X38, 0X94, 0X43, 0X38, 0X88, 0X03, 0X3B,
  0X94, 0XC3, 0X2F, 0XBC, 0X83, 0X3C, 0XFC, 0X82, 0X3B, 0XD4, 0X03, 0X3B, 0XB0,
  0XC3, 0X8C, 0XC8, 0X21, 0X07, 0X7C, 0X70, 0X03, 0X72, 0X10, 0X87, 0X73, 0X70,
  0X03, 0X7B, 0X08, 0X07, 0X79, 0X60, 0X87, 0X70, 0XC8, 0X87, 0X77, 0XA8, 0X07,
  0X7A, 0X98, 0X81, 0X3C, 0XE4, 0X80, 0X0F, 0X6E, 0X40, 0X0F, 0XE5, 0XD0, 0X0E,
  0XF0, 0X00, 0X00, 0X00, 0X71, 0X20, 0X00, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X16,
  0X30, 0X0D, 0X97, 0XEF, 0X3C, 0XFE, 0XE2, 0X00, 0X83, 0XD8, 0X3C, 0XD4, 0XE4,
  0X17, 0XB7, 0X6D, 0X02, 0XD5, 0X70, 0XF9, 0XCE, 0XE3, 0X4B, 0X93, 0X13, 0X11,
  0X28, 0X35, 0X3D, 0XD4, 0XE4, 0X17, 0XB7, 0X6D, 0X00, 0X04, 0X03, 0X20, 0X0D,
  0X00, 0X00, 0X00, 0X00, 0X61, 0X20, 0X00, 0X00, 0X3E, 0X00, 0X00, 0X00, 0X13,
  0X04, 0X41, 0X2C, 0X10, 0X00, 0X00, 0X00, 0X05, 0X00, 0X00, 0X00, 0X54, 0X25,
  0X40, 0X34, 0X03, 0X50, 0X0A, 0X85, 0X40, 0X33, 0X46, 0X00, 0X82, 0X20, 0X88,
  0X7F, 0X23, 0X00, 0X00, 0X00, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X60, 0X54,
  0XC3, 0X24, 0X2D, 0XC5, 0X88, 0X41, 0X02, 0X80, 0X20, 0X18, 0X18, 0X16, 0X41,
  0X4D, 0X87, 0X31, 0X62, 0X90, 0X00, 0X20, 0X08, 0X06, 0XC6, 0X55, 0X54, 0XD4,
  0X72, 0X8C, 0X18, 0X24, 0X00, 0X08, 0X82, 0X81, 0X81, 0X19, 0X56, 0XB5, 0X20,
  0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X60, 0X64, 0X87, 0X65, 0X3D, 0XC9, 0X88,
  0X41, 0X02, 0X80, 0X20, 0X18, 0X18, 0X1A, 0X72, 0X5D, 0X8B, 0X32, 0X62, 0X90,
  0X00, 0X20, 0X08, 0X06, 0XC6, 0X96, 0X60, 0XD8, 0XB3, 0X8C, 0X18, 0X24, 0X00,
  0X08, 0X82, 0X81, 0XC1, 0X29, 0X59, 0XF6, 0X30, 0X23, 0X06, 0X09, 0X00, 0X82,
  0X60, 0X80, 0X70, 0X8C, 0XA6, 0X4D, 0XC2, 0X88, 0X41, 0X02, 0X80, 0X20, 0X18,
  0X20, 0X1C, 0XA3, 0X69, 0X4E, 0X30, 0X62, 0X90, 0X00, 0X20, 0X08, 0X06, 0X08,
  0XC7, 0X6C, 0XDA, 0X84, 0X8C, 0X18, 0X24, 0X00, 0X08, 0X82, 0X01, 0XC2, 0X31,
  0X9B, 0XE6, 0X1C, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X80, 0X70, 0XCC, 0XA6,
  0X45, 0XC6, 0X88, 0X41, 0X02, 0X80, 0X20, 0X18, 0X20, 0X1C, 0XB3, 0X69, 0X50,
  0X31, 0X62, 0X90, 0X00, 0X20, 0X08, 0X06, 0X08, 0XC7, 0X54, 0XDA, 0X44, 0X8C,
  0X18, 0X24, 0X00, 0X08, 0X82, 0X01, 0XC2, 0X31, 0X95, 0XE6, 0X0C, 0X23, 0X06,
  0X09, 0X00, 0X82, 0X60, 0X80, 0X70, 0X4C, 0XA5, 0X45, 0XC9, 0X88, 0X41, 0X02,
  0X80, 0X20, 0X18, 0X20, 0X1C, 0X53, 0X69, 0X90, 0X82, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00
};

/*
 * #version 450 core
 *
 * layout(location=0) in vec2 tex_uv;
 * layout(location=1) in vec4 i_color;
 *
 * layout(location=0) out vec4 frag_color;
 *
 * layout(set = 2, binding=0) uniform sampler2D uni_tex_sampler;
 *
 * void main() {
 *   frag_color = texture(uni_tex_sampler, tex_uv) * i_color;
 * }
 */

static const size_t _shader_frag_spv_len = 668;
static const Uint8 _shader_frag_spv[]    = {
  0X03, 0X02, 0X23, 0X07, 0X00, 0X00, 0X01, 0X00, 0X0B, 0X00, 0X08, 0X00, 0X18,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X11, 0X00, 0X02, 0X00, 0X01, 0X00,
  0X00, 0X00, 0X0B, 0X00, 0X06, 0X00, 0X01, 0X00, 0X00, 0X00, 0X47, 0X4C, 0X53,
  0X4C, 0X2E, 0X73, 0X74, 0X64, 0X2E, 0X34, 0X35, 0X30, 0X00, 0X00, 0X00, 0X00,
  0X0E, 0X00, 0X03, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X0F,
  0X00, 0X08, 0X00, 0X04, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00, 0X6D, 0X61,
  0X69, 0X6E, 0X00, 0X00, 0X00, 0X00, 0X09, 0X00, 0X00, 0X00, 0X11, 0X00, 0X00,
  0X00, 0X15, 0X00, 0X00, 0X00, 0X10, 0X00, 0X03, 0X00, 0X04, 0X00, 0X00, 0X00,
  0X07, 0X00, 0X00, 0X00, 0X03, 0X00, 0X03, 0X00, 0X02, 0X00, 0X00, 0X00, 0XC2,
  0X01, 0X00, 0X00, 0X05, 0X00, 0X04, 0X00, 0X04, 0X00, 0X00, 0X00, 0X6D, 0X61,
  0X69, 0X6E, 0X00, 0X00, 0X00, 0X00, 0X05, 0X00, 0X05, 0X00, 0X09, 0X00, 0X00,
  0X00, 0X66, 0X72, 0X61, 0X67, 0X5F, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X00, 0X00,
  0X05, 0X00, 0X06, 0X00, 0X0D, 0X00, 0X00, 0X00, 0X75, 0X6E, 0X69, 0X5F, 0X74,
  0X65, 0X78, 0X5F, 0X73, 0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X00, 0X05, 0X00,
  0X04, 0X00, 0X11, 0X00, 0X00, 0X00, 0X74, 0X65, 0X78, 0X5F, 0X75, 0X76, 0X00,
  0X00, 0X05, 0X00, 0X04, 0X00, 0X15, 0X00, 0X00, 0X00, 0X69, 0X5F, 0X63, 0X6F,
  0X6C, 0X6F, 0X72, 0X00, 0X47, 0X00, 0X04, 0X00, 0X09, 0X00, 0X00, 0X00, 0X1E,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00, 0X0D, 0X00,
  0X00, 0X00, 0X21, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X47, 0X00, 0X04,
  0X00, 0X0D, 0X00, 0X00, 0X00, 0X22, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00,
  0X47, 0X00, 0X04, 0X00, 0X11, 0X00, 0X00, 0X00, 0X1E, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00, 0X15, 0X00, 0X00, 0X00, 0X1E, 0X00,
  0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X13, 0X00, 0X02, 0X00, 0X02, 0X00, 0X00,
  0X00, 0X21, 0X00, 0X03, 0X00, 0X03, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00,
  0X16, 0X00, 0X03, 0X00, 0X06, 0X00, 0X00, 0X00, 0X20, 0X00, 0X00, 0X00, 0X17,
  0X00, 0X04, 0X00, 0X07, 0X00, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X04, 0X00,
  0X00, 0X00, 0X20, 0X00, 0X04, 0X00, 0X08, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00,
  0X00, 0X07, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X08, 0X00, 0X00, 0X00,
  0X09, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X19, 0X00, 0X09, 0X00, 0X0A,
  0X00, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X1B, 0X00, 0X03, 0X00, 0X0B, 0X00, 0X00, 0X00,
  0X0A, 0X00, 0X00, 0X00, 0X20, 0X00, 0X04, 0X00, 0X0C, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X0C, 0X00,
  0X00, 0X00, 0X0D, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X17, 0X00, 0X04,
  0X00, 0X0F, 0X00, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X04, 0X00, 0X10, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X0F,
  0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X10, 0X00, 0X00, 0X00, 0X11, 0X00,
  0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X20, 0X00, 0X04, 0X00, 0X14, 0X00, 0X00,
  0X00, 0X01, 0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00,
  0X14, 0X00, 0X00, 0X00, 0X15, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X36,
  0X00, 0X05, 0X00, 0X02, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X05, 0X00, 0X00,
  0X00, 0X3D, 0X00, 0X04, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X0E, 0X00, 0X00, 0X00,
  0X0D, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X12,
  0X00, 0X00, 0X00, 0X11, 0X00, 0X00, 0X00, 0X57, 0X00, 0X05, 0X00, 0X07, 0X00,
  0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X0E, 0X00, 0X00, 0X00, 0X12, 0X00, 0X00,
  0X00, 0X3D, 0X00, 0X04, 0X00, 0X07, 0X00, 0X00, 0X00, 0X16, 0X00, 0X00, 0X00,
  0X15, 0X00, 0X00, 0X00, 0X85, 0X00, 0X05, 0X00, 0X07, 0X00, 0X00, 0X00, 0X17,
  0X00, 0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X16, 0X00, 0X00, 0X00, 0X3E, 0X00,
  0X03, 0X00, 0X09, 0X00, 0X00, 0X00, 0X17, 0X00, 0X00, 0X00, 0XFD, 0X00, 0X01,
  0X00, 0X38, 0X00, 0X01, 0X00
};

static const size_t _shader_frag_msl_len = 505;
static const Uint8 _shader_frag_msl[]    = {
  0X23, 0X69, 0X6E, 0X63, 0X6C, 0X75, 0X64, 0X65, 0X20, 0X3C, 0X6D, 0X65, 0X74,
  0X61, 0X6C, 0X5F, 0X73, 0X74, 0X64, 0X6C, 0X69, 0X62, 0X3E, 0X0A, 0X23, 0X69,
  0X6E, 0X63, 0X6C, 0X75, 0X64, 0X65, 0X20, 0X3C, 0X73, 0X69, 0X6D, 0X64, 0X2F,
  0X73, 0X69, 0X6D, 0X64, 0X2E, 0X68, 0X3E, 0X0A, 0X0A, 0X75, 0X73, 0X69, 0X6E,
  0X67, 0X20, 0X6E, 0X61, 0X6D, 0X65, 0X73, 0X70, 0X61, 0X63, 0X65, 0X20, 0X6D,
  0X65, 0X74, 0X61, 0X6C, 0X3B, 0X0A, 0X0A, 0X73, 0X74, 0X72, 0X75, 0X63, 0X74,
  0X20, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X6F, 0X75, 0X74, 0X0A, 0X7B, 0X0A,
  0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74, 0X34, 0X20, 0X66, 0X72,
  0X61, 0X67, 0X5F, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X20, 0X5B, 0X5B, 0X63, 0X6F,
  0X6C, 0X6F, 0X72, 0X28, 0X30, 0X29, 0X5D, 0X5D, 0X3B, 0X0A, 0X7D, 0X3B, 0X0A,
  0X0A, 0X73, 0X74, 0X72, 0X75, 0X63, 0X74, 0X20, 0X6D, 0X61, 0X69, 0X6E, 0X30,
  0X5F, 0X69, 0X6E, 0X0A, 0X7B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F,
  0X61, 0X74, 0X32, 0X20, 0X74, 0X65, 0X78, 0X5F, 0X75, 0X76, 0X20, 0X5B, 0X5B,
  0X75, 0X73, 0X65, 0X72, 0X28, 0X6C, 0X6F, 0X63, 0X6E, 0X30, 0X29, 0X5D, 0X5D,
  0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74, 0X34, 0X20,
  0X69, 0X5F, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X20, 0X5B, 0X5B, 0X75, 0X73, 0X65,
  0X72, 0X28, 0X6C, 0X6F, 0X63, 0X6E, 0X31, 0X29, 0X5D, 0X5D, 0X3B, 0X0A, 0X7D,
  0X3B, 0X0A, 0X0A, 0X66, 0X72, 0X61, 0X67, 0X6D, 0X65, 0X6E, 0X74, 0X20, 0X6D,
  0X61, 0X69, 0X6E, 0X30, 0X5F, 0X6F, 0X75, 0X74, 0X20, 0X6D, 0X61, 0X69, 0X6E,
  0X30, 0X28, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X69, 0X6E, 0X20, 0X69, 0X6E,
  0X20, 0X5B, 0X5B, 0X73, 0X74, 0X61, 0X67, 0X65, 0X5F, 0X69, 0X6E, 0X5D, 0X5D,
  0X2C, 0X20, 0X74, 0X65, 0X78, 0X74, 0X75, 0X72, 0X65, 0X32, 0X64, 0X3C, 0X66,
  0X6C, 0X6F, 0X61, 0X74, 0X3E, 0X20, 0X75, 0X6E, 0X69, 0X5F, 0X74, 0X65, 0X78,
  0X5F, 0X73, 0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X20, 0X5B, 0X5B, 0X74, 0X65,
  0X78, 0X74, 0X75, 0X72, 0X65, 0X28, 0X30, 0X29, 0X5D, 0X5D, 0X2C, 0X20, 0X73,
  0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X20, 0X75, 0X6E, 0X69, 0X5F, 0X74, 0X65,
  0X78, 0X5F, 0X73, 0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X53, 0X6D, 0X70, 0X6C,
  0X72, 0X20, 0X5B, 0X5B, 0X73, 0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X28, 0X30,
  0X29, 0X5D, 0X5D, 0X29, 0X0A, 0X7B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X6D, 0X61,
  0X69, 0X6E, 0X30, 0X5F, 0X6F, 0X75, 0X74, 0X20, 0X6F, 0X75, 0X74, 0X20, 0X3D,
  0X20, 0X7B, 0X7D, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X6F, 0X75, 0X74, 0X2E,
  0X66, 0X72, 0X61, 0X67, 0X5F, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X20, 0X3D, 0X20,
  0X75, 0X6E, 0X69, 0X5F, 0X74, 0X65, 0X78, 0X5F, 0X73, 0X61, 0X6D, 0X70, 0X6C,
  0X65, 0X72, 0X2E, 0X73, 0X61, 0X6D, 0X70, 0X6C, 0X65, 0X28, 0X75, 0X6E, 0X69,
  0X5F, 0X74, 0X65, 0X78, 0X5F, 0X73, 0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X53,
  0X6D, 0X70, 0X6C, 0X72, 0X2C, 0X20, 0X69, 0X6E, 0X2E, 0X74, 0X65, 0X78, 0X5F,
  0X75, 0X76, 0X29, 0X20, 0X2A, 0X20, 0X69, 0X6E, 0X2E, 0X69, 0X5F, 0X63, 0X6F,
  0X6C, 0X6F, 0X72, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X72, 0X65, 0X74, 0X75,
  0X72, 0X6E, 0X20, 0X6F, 0X75, 0X74, 0X3B, 0X0A, 0X7D, 0X0A, 0X0A
};

static const size_t _shader_frag_dxil_len = 3896;
static const Uint8 _shader_frag_dxil[]    = {
  0X44, 0X58, 0X42, 0X43, 0X3D, 0XE0, 0X10, 0X51, 0XB5, 0XE1, 0X54, 0X94, 0XA7,
  0XBB, 0XA5, 0X02, 0X68, 0XFC, 0X36, 0X09, 0X01, 0X00, 0X00, 0X00, 0X38, 0X0F,
  0X00, 0X00, 0X07, 0X00, 0X00, 0X00, 0X3C, 0X00, 0X00, 0X00, 0X4C, 0X00, 0X00,
  0X00, 0XA8, 0X00, 0X00, 0X00, 0XE4, 0X00, 0X00, 0X00, 0XD8, 0X01, 0X00, 0X00,
  0X54, 0X08, 0X00, 0X00, 0X70, 0X08, 0X00, 0X00, 0X53, 0X46, 0X49, 0X30, 0X08,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X49, 0X53,
  0X47, 0X31, 0X54, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X08, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X48, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X03,
  0X03, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X48, 0X00,
  0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00,
  0X00, 0X01, 0X00, 0X00, 0X00, 0X0F, 0X0F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X54, 0X45, 0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44, 0X00, 0X00, 0X00, 0X00, 0X4F,
  0X53, 0X47, 0X31, 0X34, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X08, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X28, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X40, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X0F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X53, 0X56, 0X5F, 0X54, 0X61,
  0X72, 0X67, 0X65, 0X74, 0X00, 0X00, 0X00, 0X50, 0X53, 0X56, 0X30, 0XEC, 0X00,
  0X00, 0X00, 0X34, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0XFF, 0XFF, 0XFF, 0XFF, 0X00, 0X00, 0X00, 0X00, 0X02, 0X01, 0X00, 0X02, 0X01,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X18, 0X00, 0X00,
  0X00, 0X01, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X0E, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X03,
  0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X18, 0X00, 0X00,
  0X00, 0X00, 0X54, 0X45, 0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44, 0X00, 0X54, 0X45,
  0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44, 0X00, 0X6D, 0X61, 0X69, 0X6E, 0X00, 0X02,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X10, 0X00,
  0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X42,
  0X00, 0X03, 0X02, 0X00, 0X00, 0X0A, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X01, 0X01, 0X44, 0X00, 0X03, 0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X01, 0X00, 0X44, 0X10, 0X03, 0X00, 0X00, 0X00, 0X0F, 0X00,
  0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X01, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00,
  0X08, 0X00, 0X00, 0X00, 0X53, 0X54, 0X41, 0X54, 0X74, 0X06, 0X00, 0X00, 0X60,
  0X00, 0X00, 0X00, 0X9D, 0X01, 0X00, 0X00, 0X44, 0X58, 0X49, 0X4C, 0X00, 0X01,
  0X00, 0X00, 0X10, 0X00, 0X00, 0X00, 0X5C, 0X06, 0X00, 0X00, 0X42, 0X43, 0XC0,
  0XDE, 0X21, 0X0C, 0X00, 0X00, 0X94, 0X01, 0X00, 0X00, 0X0B, 0X82, 0X20, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X07, 0X81, 0X23, 0X91, 0X41,
  0XC8, 0X04, 0X49, 0X06, 0X10, 0X32, 0X39, 0X92, 0X01, 0X84, 0X0C, 0X25, 0X05,
  0X08, 0X19, 0X1E, 0X04, 0X8B, 0X62, 0X80, 0X14, 0X45, 0X02, 0X42, 0X92, 0X0B,
  0X42, 0XA4, 0X10, 0X32, 0X14, 0X38, 0X08, 0X18, 0X4B, 0X0A, 0X32, 0X52, 0X88,
  0X48, 0X90, 0X14, 0X20, 0X43, 0X46, 0X88, 0XA5, 0X00, 0X19, 0X32, 0X42, 0XE4,
  0X48, 0X0E, 0X90, 0X91, 0X22, 0XC4, 0X50, 0X41, 0X51, 0X81, 0X8C, 0XE1, 0X83,
  0XE5, 0X8A, 0X04, 0X29, 0X46, 0X06, 0X51, 0X18, 0X00, 0X00, 0X08, 0X00, 0X00,
  0X00, 0X1B, 0X8C, 0XE0, 0XFF, 0XFF, 0XFF, 0XFF, 0X07, 0X40, 0X02, 0XA8, 0X0D,
  0X84, 0XF0, 0XFF, 0XFF, 0XFF, 0XFF, 0X03, 0X20, 0X6D, 0X30, 0X86, 0XFF, 0XFF,
  0XFF, 0XFF, 0X1F, 0X00, 0X09, 0XA8, 0X00, 0X49, 0X18, 0X00, 0X00, 0X03, 0X00,
  0X00, 0X00, 0X13, 0X82, 0X60, 0X42, 0X20, 0X4C, 0X08, 0X06, 0X00, 0X00, 0X00,
  0X00, 0X89, 0X20, 0X00, 0X00, 0X43, 0X00, 0X00, 0X00, 0X32, 0X22, 0X48, 0X09,
  0X20, 0X64, 0X85, 0X04, 0X93, 0X22, 0XA4, 0X84, 0X04, 0X93, 0X22, 0XE3, 0X84,
  0XA1, 0X90, 0X14, 0X12, 0X4C, 0X8A, 0X8C, 0X0B, 0X84, 0XA4, 0X4C, 0X10, 0X68,
  0X23, 0X00, 0X25, 0X00, 0X14, 0X66, 0X00, 0XE6, 0X08, 0XC0, 0X60, 0X8E, 0X00,
  0X29, 0XC6, 0X20, 0X84, 0X14, 0X42, 0XA6, 0X18, 0X80, 0X10, 0X52, 0X06, 0XA1,
  0X9B, 0X86, 0XCB, 0X9F, 0XB0, 0X87, 0X90, 0XFC, 0X95, 0X90, 0X56, 0X62, 0XF2,
  0X8B, 0XDB, 0X46, 0XC5, 0X18, 0X63, 0X10, 0X2A, 0XF7, 0X0C, 0X97, 0X3F, 0X61,
  0X0F, 0X21, 0XF9, 0X21, 0XD0, 0X0C, 0X0B, 0X81, 0X82, 0X55, 0X18, 0X45, 0X18,
  0X1B, 0X63, 0X0C, 0X42, 0XC8, 0XA0, 0X36, 0X47, 0X10, 0X14, 0X83, 0X91, 0X42,
  0XC8, 0X23, 0X38, 0X10, 0X30, 0X8C, 0X40, 0X0C, 0X33, 0XB5, 0XC1, 0X38, 0XB0,
  0X43, 0X38, 0XCC, 0XC3, 0X3C, 0XB8, 0X01, 0X2D, 0X94, 0X03, 0X3E, 0XD0, 0X43,
  0X3D, 0XC8, 0X43, 0X39, 0XC8, 0X01, 0X29, 0XF0, 0X81, 0X3D, 0X94, 0XC3, 0X38,
  0XD0, 0XC3, 0X3B, 0XC8, 0X03, 0X1F, 0X98, 0X03, 0X3B, 0XBC, 0X43, 0X38, 0XD0,
  0X03, 0X1B, 0X80, 0X01, 0X1D, 0XF8, 0X01, 0X18, 0XF8, 0X81, 0X1E, 0XE8, 0X41,
  0X3B, 0XA4, 0X03, 0X3C, 0XCC, 0XC3, 0X2F, 0XD0, 0X43, 0X3E, 0XC0, 0X43, 0X39,
  0XA0, 0X80, 0XCC, 0X24, 0X06, 0XE3, 0XC0, 0X0E, 0XE1, 0X30, 0X0F, 0XF3, 0XE0,
  0X06, 0XB4, 0X50, 0X0E, 0XF8, 0X40, 0X0F, 0XF5, 0X20, 0X0F, 0XE5, 0X20, 0X07,
  0XA4, 0XC0, 0X07, 0XF6, 0X50, 0X0E, 0XE3, 0X40, 0X0F, 0XEF, 0X20, 0X0F, 0X7C,
  0X60, 0X0E, 0XEC, 0XF0, 0X0E, 0XE1, 0X40, 0X0F, 0X6C, 0X00, 0X06, 0X74, 0XE0,
  0X07, 0X60, 0XE0, 0X07, 0X48, 0X98, 0X94, 0XEA, 0X4D, 0XD2, 0X14, 0X51, 0XC2,
  0XE4, 0XB3, 0X00, 0XF3, 0X2C, 0X44, 0XC4, 0X4E, 0XC0, 0X44, 0XA0, 0X80, 0XD0,
  0X4D, 0X05, 0X02, 0X00, 0X13, 0X14, 0X72, 0XC0, 0X87, 0X74, 0X60, 0X87, 0X36,
  0X68, 0X87, 0X79, 0X68, 0X03, 0X72, 0XC0, 0X87, 0X0D, 0XAF, 0X50, 0X0E, 0X6D,
  0XD0, 0X0E, 0X7A, 0X50, 0X0E, 0X6D, 0X00, 0X0F, 0X7A, 0X30, 0X07, 0X72, 0XA0,
  0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71, 0XA0, 0X07, 0X73, 0X20, 0X07,
  0X6D, 0X90, 0X0E, 0X78, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71,
  0X60, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE9, 0X30, 0X07, 0X72, 0XA0,
  0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X76, 0X40, 0X07, 0X7A, 0X60, 0X07,
  0X74, 0XD0, 0X06, 0XE6, 0X10, 0X07, 0X76, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D,
  0X60, 0X0E, 0X73, 0X20, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE6, 0X60,
  0X07, 0X74, 0XA0, 0X07, 0X76, 0X40, 0X07, 0X6D, 0XE0, 0X0E, 0X78, 0XA0, 0X07,
  0X71, 0X60, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07, 0X76, 0X40, 0X07, 0X43,
  0X9E, 0X00, 0X08, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X86,
  0X3C, 0X06, 0X10, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X0C,
  0X79, 0X10, 0X20, 0X00, 0X04, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X18,
  0XF2, 0X34, 0X40, 0X00, 0X0C, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X30,
  0XE4, 0X81, 0X80, 0X00, 0X18, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X20,
  0X0B, 0X04, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X32, 0X1E, 0X98, 0X14, 0X19,
  0X11, 0X4C, 0X90, 0X8C, 0X09, 0X26, 0X47, 0XC6, 0X04, 0X43, 0X22, 0X25, 0X30,
  0X02, 0X50, 0X0C, 0X45, 0X50, 0X12, 0X65, 0X50, 0X1E, 0X85, 0X50, 0X2C, 0X54,
  0X4A, 0X62, 0X04, 0XA0, 0X08, 0X0A, 0XA1, 0X40, 0XC8, 0XCE, 0X00, 0X10, 0X9E,
  0X01, 0XA0, 0X3C, 0X96, 0X82, 0X10, 0XCF, 0X03, 0X00, 0X81, 0X40, 0X20, 0X00,
  0X00, 0X00, 0X00, 0X79, 0X18, 0X00, 0X00, 0X81, 0X00, 0X00, 0X00, 0X1A, 0X03,
  0X4C, 0X90, 0X46, 0X02, 0X13, 0XC4, 0X31, 0X20, 0XC3, 0X1B, 0X43, 0X81, 0X93,
  0X4B, 0XB3, 0X0B, 0XA3, 0X2B, 0X4B, 0X01, 0X89, 0X71, 0XC9, 0X71, 0X81, 0X71,
  0XA9, 0X89, 0XC1, 0XA1, 0X01, 0X41, 0X91, 0X89, 0X21, 0X93, 0XC1, 0X31, 0XBB,
  0X91, 0XB9, 0X49, 0XD9, 0X10, 0X04, 0X13, 0X04, 0XA2, 0X98, 0X20, 0X10, 0XC6,
  0X06, 0X61, 0X20, 0X36, 0X08, 0X04, 0X41, 0X01, 0X6E, 0X6E, 0X82, 0X40, 0X1C,
  0X1B, 0X86, 0X03, 0X21, 0X26, 0X08, 0XD6, 0XC4, 0XA7, 0XCE, 0X2D, 0XED, 0X8B,
  0XAE, 0X0C, 0XEF, 0X6B, 0X2E, 0XAC, 0X0D, 0X8E, 0XAD, 0X4C, 0X6E, 0X82, 0X40,
  0X20, 0X13, 0X04, 0X22, 0XD9, 0X20, 0X10, 0XCD, 0X86, 0X84, 0X50, 0X16, 0X86,
  0X18, 0X18, 0XC2, 0XD9, 0X10, 0X3C, 0X13, 0X04, 0X8C, 0X22, 0XF6, 0X55, 0XE7,
  0X96, 0XF6, 0X45, 0X57, 0X86, 0XF7, 0X35, 0X17, 0XD6, 0X06, 0XC7, 0X56, 0X26,
  0XF7, 0X35, 0X17, 0XD6, 0X06, 0XC7, 0X56, 0X26, 0XB7, 0X01, 0X21, 0X22, 0X89,
  0X21, 0X06, 0X02, 0XD8, 0X10, 0X4C, 0X1B, 0X08, 0X08, 0X00, 0XA8, 0X09, 0X82,
  0X00, 0X6C, 0X00, 0X36, 0X0C, 0XC4, 0X75, 0X6D, 0X08, 0XB0, 0X0D, 0XC3, 0X60,
  0X65, 0X13, 0X84, 0XAC, 0XDA, 0X10, 0X6C, 0X24, 0XDA, 0XC2, 0XD2, 0XDC, 0X88,
  0X50, 0X15, 0X61, 0X0D, 0X3D, 0X3D, 0X49, 0X11, 0X4D, 0X10, 0X0A, 0X67, 0X82,
  0X50, 0X3C, 0X1B, 0X02, 0X62, 0X82, 0X50, 0X40, 0X13, 0X04, 0X42, 0XD9, 0X20,
  0X8C, 0XC1, 0X18, 0X6C, 0X58, 0X08, 0XEF, 0X03, 0X83, 0X30, 0X10, 0X83, 0X41,
  0X0C, 0X08, 0X30, 0X20, 0X83, 0X0D, 0XC1, 0X30, 0X41, 0X28, 0XA2, 0X09, 0X02,
  0XB1, 0X6C, 0X10, 0XC6, 0X00, 0X0D, 0X36, 0X2C, 0X83, 0XF7, 0X81, 0X81, 0X19,
  0X88, 0XC1, 0X70, 0X06, 0X03, 0X18, 0XA4, 0XC1, 0X06, 0XA1, 0X0C, 0XD4, 0X80,
  0XC9, 0X94, 0XD5, 0X17, 0X55, 0X98, 0XDC, 0X59, 0X19, 0XDD, 0X04, 0XA1, 0X90,
  0X36, 0X2C, 0X04, 0X1B, 0X7C, 0X6D, 0X10, 0X06, 0X60, 0X30, 0X9C, 0X01, 0X01,
  0X06, 0X69, 0XB0, 0X21, 0X70, 0X83, 0X0D, 0XC3, 0X1A, 0XBC, 0X01, 0XB0, 0XA1,
  0XB0, 0X3A, 0X38, 0XA8, 0X00, 0X1A, 0X66, 0X6C, 0X6F, 0X61, 0X74, 0X73, 0X13,
  0X04, 0X82, 0X61, 0X91, 0XE6, 0X36, 0X47, 0X37, 0X37, 0X41, 0X20, 0X1A, 0X1A,
  0X73, 0X69, 0X67, 0X5F, 0X6C, 0X64, 0X34, 0XE6, 0XD2, 0XCE, 0XBE, 0XE6, 0XE8,
  0X88, 0XD0, 0X95, 0XE1, 0X7D, 0XB9, 0XBD, 0XC9, 0XB5, 0X6D, 0X50, 0XE4, 0X60,
  0X0E, 0XE8, 0XA0, 0X0E, 0XEC, 0X00, 0XB9, 0X83, 0X39, 0XC0, 0X83, 0XA1, 0X0A,
  0X1B, 0X9B, 0X5D, 0X9B, 0X4B, 0X1A, 0X59, 0X99, 0X1B, 0XDD, 0X94, 0X20, 0XA8,
  0X42, 0X86, 0XE7, 0X62, 0X57, 0X26, 0X37, 0X97, 0XF6, 0XE6, 0X36, 0X25, 0X20,
  0X9A, 0X90, 0XE1, 0XB9, 0XD8, 0X85, 0XB1, 0XD9, 0X95, 0XC9, 0X4D, 0X09, 0X8A,
  0X3A, 0X64, 0X78, 0X2E, 0X73, 0X68, 0X61, 0X64, 0X65, 0X72, 0X4D, 0X6F, 0X64,
  0X65, 0X6C, 0X53, 0X02, 0XA4, 0X0C, 0X19, 0X9E, 0X8B, 0X5C, 0XD9, 0XDC, 0X5B,
  0X9D, 0XDC, 0X58, 0XD9, 0XDC, 0X94, 0X80, 0XAA, 0X44, 0X86, 0XE7, 0X42, 0X97,
  0X07, 0X57, 0X16, 0XE4, 0XE6, 0XF6, 0X46, 0X17, 0X46, 0X97, 0XF6, 0XE6, 0X36,
  0X37, 0X25, 0XC8, 0XEA, 0X90, 0XE1, 0XB9, 0XD8, 0XA5, 0X95, 0XDD, 0X25, 0X91,
  0X4D, 0XD1, 0X85, 0XD1, 0X95, 0X4D, 0X09, 0XB6, 0X3A, 0X64, 0X78, 0X2E, 0X65,
  0X6E, 0X74, 0X72, 0X79, 0X50, 0X6F, 0X69, 0X6E, 0X74, 0X73, 0X53, 0X02, 0X38,
  0XE8, 0X42, 0X86, 0XE7, 0X32, 0XF6, 0X56, 0XE7, 0X46, 0X57, 0X26, 0X37, 0X37,
  0X25, 0XC0, 0X03, 0X00, 0X00, 0X00, 0X00, 0X79, 0X18, 0X00, 0X00, 0X4C, 0X00,
  0X00, 0X00, 0X33, 0X08, 0X80, 0X1C, 0XC4, 0XE1, 0X1C, 0X66, 0X14, 0X01, 0X3D,
  0X88, 0X43, 0X38, 0X84, 0XC3, 0X8C, 0X42, 0X80, 0X07, 0X79, 0X78, 0X07, 0X73,
  0X98, 0X71, 0X0C, 0XE6, 0X00, 0X0F, 0XED, 0X10, 0X0E, 0XF4, 0X80, 0X0E, 0X33,
  0X0C, 0X42, 0X1E, 0XC2, 0XC1, 0X1D, 0XCE, 0XA1, 0X1C, 0X66, 0X30, 0X05, 0X3D,
  0X88, 0X43, 0X38, 0X84, 0X83, 0X1B, 0XCC, 0X03, 0X3D, 0XC8, 0X43, 0X3D, 0X8C,
  0X03, 0X3D, 0XCC, 0X78, 0X8C, 0X74, 0X70, 0X07, 0X7B, 0X08, 0X07, 0X79, 0X48,
  0X87, 0X70, 0X70, 0X07, 0X7A, 0X70, 0X03, 0X76, 0X78, 0X87, 0X70, 0X20, 0X87,
  0X19, 0XCC, 0X11, 0X0E, 0XEC, 0X90, 0X0E, 0XE1, 0X30, 0X0F, 0X6E, 0X30, 0X0F,
  0XE3, 0XF0, 0X0E, 0XF0, 0X50, 0X0E, 0X33, 0X10, 0XC4, 0X1D, 0XDE, 0X21, 0X1C,
  0XD8, 0X21, 0X1D, 0XC2, 0X61, 0X1E, 0X66, 0X30, 0X89, 0X3B, 0XBC, 0X83, 0X3B,
  0XD0, 0X43, 0X39, 0XB4, 0X03, 0X3C, 0XBC, 0X83, 0X3C, 0X84, 0X03, 0X3B, 0XCC,
  0XF0, 0X14, 0X76, 0X60, 0X07, 0X7B, 0X68, 0X07, 0X37, 0X68, 0X87, 0X72, 0X68,
  0X07, 0X37, 0X80, 0X87, 0X70, 0X90, 0X87, 0X70, 0X60, 0X07, 0X76, 0X28, 0X07,
  0X76, 0XF8, 0X05, 0X76, 0X78, 0X87, 0X77, 0X80, 0X87, 0X5F, 0X08, 0X87, 0X71,
  0X18, 0X87, 0X72, 0X98, 0X87, 0X79, 0X98, 0X81, 0X2C, 0XEE, 0XF0, 0X0E, 0XEE,
  0XE0, 0X0E, 0XF5, 0XC0, 0X0E, 0XEC, 0X30, 0X03, 0X62, 0XC8, 0XA1, 0X1C, 0XE4,
  0XA1, 0X1C, 0XCC, 0XA1, 0X1C, 0XE4, 0XA1, 0X1C, 0XDC, 0X61, 0X1C, 0XCA, 0X21,
  0X1C, 0XC4, 0X81, 0X1D, 0XCA, 0X61, 0X06, 0XD6, 0X90, 0X43, 0X39, 0XC8, 0X43,
  0X39, 0X98, 0X43, 0X39, 0XC8, 0X43, 0X39, 0XB8, 0XC3, 0X38, 0X94, 0X43, 0X38,
  0X88, 0X03, 0X3B, 0X94, 0XC3, 0X2F, 0XBC, 0X83, 0X3C, 0XFC, 0X82, 0X3B, 0XD4,
  0X03, 0X3B, 0XB0, 0XC3, 0X8C, 0XC8, 0X21, 0X07, 0X7C, 0X70, 0X03, 0X72, 0X10,
  0X87, 0X73, 0X70, 0X03, 0X7B, 0X08, 0X07, 0X79, 0X60, 0X87, 0X70, 0XC8, 0X87,
  0X77, 0XA8, 0X07, 0X7A, 0X98, 0X81, 0X3C, 0XE4, 0X80, 0X0F, 0X6E, 0X40, 0X0F,
  0XE5, 0XD0, 0X0E, 0XF0, 0X00, 0X00, 0X00, 0X71, 0X20, 0X00, 0X00, 0X12, 0X00,
  0X00, 0X00, 0X46, 0X20, 0X0D, 0X97, 0XEF, 0X3C, 0XBE, 0X10, 0X11, 0XC0, 0X44,
  0X84, 0X40, 0X33, 0X2C, 0X84, 0X05, 0X4C, 0XC3, 0XE5, 0X3B, 0X8F, 0XBF, 0X38,
  0XC0, 0X20, 0X36, 0X0F, 0X35, 0XF9, 0XC5, 0X6D, 0XDB, 0X00, 0X34, 0X5C, 0XBE,
  0XF3, 0XF8, 0X12, 0XC0, 0X3C, 0X0B, 0XE1, 0X17, 0XB7, 0X6D, 0X02, 0XD5, 0X70,
  0XF9, 0XCE, 0XE3, 0X4B, 0X93, 0X13, 0X11, 0X28, 0X35, 0X3D, 0XD4, 0XE4, 0X17,
  0XB7, 0X6D, 0X00, 0X04, 0X03, 0X20, 0X0D, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X48, 0X41, 0X53, 0X48, 0X14, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0XDF,
  0XCB, 0XF8, 0X1F, 0XBB, 0X62, 0X8D, 0X9E, 0X24, 0XD2, 0X98, 0X2E, 0XB8, 0XB8,
  0X38, 0XF1, 0X44, 0X58, 0X49, 0X4C, 0XC0, 0X06, 0X00, 0X00, 0X60, 0X00, 0X00,
  0X00, 0XB0, 0X01, 0X00, 0X00, 0X44, 0X58, 0X49, 0X4C, 0X00, 0X01, 0X00, 0X00,
  0X10, 0X00, 0X00, 0X00, 0XA8, 0X06, 0X00, 0X00, 0X42, 0X43, 0XC0, 0XDE, 0X21,
  0X0C, 0X00, 0X00, 0XA7, 0X01, 0X00, 0X00, 0X0B, 0X82, 0X20, 0X00, 0X02, 0X00,
  0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X07, 0X81, 0X23, 0X91, 0X41, 0XC8, 0X04,
  0X49, 0X06, 0X10, 0X32, 0X39, 0X92, 0X01, 0X84, 0X0C, 0X25, 0X05, 0X08, 0X19,
  0X1E, 0X04, 0X8B, 0X62, 0X80, 0X14, 0X45, 0X02, 0X42, 0X92, 0X0B, 0X42, 0XA4,
  0X10, 0X32, 0X14, 0X38, 0X08, 0X18, 0X4B, 0X0A, 0X32, 0X52, 0X88, 0X48, 0X90,
  0X14, 0X20, 0X43, 0X46, 0X88, 0XA5, 0X00, 0X19, 0X32, 0X42, 0XE4, 0X48, 0X0E,
  0X90, 0X91, 0X22, 0XC4, 0X50, 0X41, 0X51, 0X81, 0X8C, 0XE1, 0X83, 0XE5, 0X8A,
  0X04, 0X29, 0X46, 0X06, 0X51, 0X18, 0X00, 0X00, 0X08, 0X00, 0X00, 0X00, 0X1B,
  0X8C, 0XE0, 0XFF, 0XFF, 0XFF, 0XFF, 0X07, 0X40, 0X02, 0XA8, 0X0D, 0X84, 0XF0,
  0XFF, 0XFF, 0XFF, 0XFF, 0X03, 0X20, 0X6D, 0X30, 0X86, 0XFF, 0XFF, 0XFF, 0XFF,
  0X1F, 0X00, 0X09, 0XA8, 0X00, 0X49, 0X18, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00,
  0X13, 0X82, 0X60, 0X42, 0X20, 0X4C, 0X08, 0X06, 0X00, 0X00, 0X00, 0X00, 0X89,
  0X20, 0X00, 0X00, 0X43, 0X00, 0X00, 0X00, 0X32, 0X22, 0X48, 0X09, 0X20, 0X64,
  0X85, 0X04, 0X93, 0X22, 0XA4, 0X84, 0X04, 0X93, 0X22, 0XE3, 0X84, 0XA1, 0X90,
  0X14, 0X12, 0X4C, 0X8A, 0X8C, 0X0B, 0X84, 0XA4, 0X4C, 0X10, 0X68, 0X23, 0X00,
  0X25, 0X00, 0X14, 0X66, 0X00, 0XE6, 0X08, 0XC0, 0X60, 0X8E, 0X00, 0X29, 0XC6,
  0X20, 0X84, 0X14, 0X42, 0XA6, 0X18, 0X80, 0X10, 0X52, 0X06, 0XA1, 0X9B, 0X86,
  0XCB, 0X9F, 0XB0, 0X87, 0X90, 0XFC, 0X95, 0X90, 0X56, 0X62, 0XF2, 0X8B, 0XDB,
  0X46, 0XC5, 0X18, 0X63, 0X10, 0X2A, 0XF7, 0X0C, 0X97, 0X3F, 0X61, 0X0F, 0X21,
  0XF9, 0X21, 0XD0, 0X0C, 0X0B, 0X81, 0X82, 0X55, 0X18, 0X45, 0X18, 0X1B, 0X63,
  0X0C, 0X42, 0XC8, 0XA0, 0X36, 0X47, 0X10, 0X14, 0X83, 0X91, 0X42, 0XC8, 0X23,
  0X38, 0X10, 0X30, 0X8C, 0X40, 0X0C, 0X33, 0XB5, 0XC1, 0X38, 0XB0, 0X43, 0X38,
  0XCC, 0XC3, 0X3C, 0XB8, 0X01, 0X2D, 0X94, 0X03, 0X3E, 0XD0, 0X43, 0X3D, 0XC8,
  0X43, 0X39, 0XC8, 0X01, 0X29, 0XF0, 0X81, 0X3D, 0X94, 0XC3, 0X38, 0XD0, 0XC3,
  0X3B, 0XC8, 0X03, 0X1F, 0X98, 0X03, 0X3B, 0XBC, 0X43, 0X38, 0XD0, 0X03, 0X1B,
  0X80, 0X01, 0X1D, 0XF8, 0X01, 0X18, 0XF8, 0X81, 0X1E, 0XE8, 0X41, 0X3B, 0XA4,
  0X03, 0X3C, 0XCC, 0XC3, 0X2F, 0XD0, 0X43, 0X3E, 0XC0, 0X43, 0X39, 0XA0, 0X80,
  0XCC, 0X24, 0X06, 0XE3, 0XC0, 0X0E, 0XE1, 0X30, 0X0F, 0XF3, 0XE0, 0X06, 0XB4,
  0X50, 0X0E, 0XF8, 0X40, 0X0F, 0XF5, 0X20, 0X0F, 0XE5, 0X20, 0X07, 0XA4, 0XC0,
  0X07, 0XF6, 0X50, 0X0E, 0XE3, 0X40, 0X0F, 0XEF, 0X20, 0X0F, 0X7C, 0X60, 0X0E,
  0XEC, 0XF0, 0X0E, 0XE1, 0X40, 0X0F, 0X6C, 0X00, 0X06, 0X74, 0XE0, 0X07, 0X60,
  0XE0, 0X07, 0X48, 0X98, 0X94, 0XEA, 0X4D, 0XD2, 0X14, 0X51, 0XC2, 0XE4, 0XB3,
  0X00, 0XF3, 0X2C, 0X44, 0XC4, 0X4E, 0XC0, 0X44, 0XA0, 0X80, 0XD0, 0X4D, 0X05,
  0X02, 0X00, 0X13, 0X14, 0X72, 0XC0, 0X87, 0X74, 0X60, 0X87, 0X36, 0X68, 0X87,
  0X79, 0X68, 0X03, 0X72, 0XC0, 0X87, 0X0D, 0XAF, 0X50, 0X0E, 0X6D, 0XD0, 0X0E,
  0X7A, 0X50, 0X0E, 0X6D, 0X00, 0X0F, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07, 0X73,
  0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X90,
  0X0E, 0X78, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71, 0X60, 0X07,
  0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE9, 0X30, 0X07, 0X72, 0XA0, 0X07, 0X73,
  0X20, 0X07, 0X6D, 0X90, 0X0E, 0X76, 0X40, 0X07, 0X7A, 0X60, 0X07, 0X74, 0XD0,
  0X06, 0XE6, 0X10, 0X07, 0X76, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X60, 0X0E,
  0X73, 0X20, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE6, 0X60, 0X07, 0X74,
  0XA0, 0X07, 0X76, 0X40, 0X07, 0X6D, 0XE0, 0X0E, 0X78, 0XA0, 0X07, 0X71, 0X60,
  0X07, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07, 0X76, 0X40, 0X07, 0X43, 0X9E, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X86, 0X3C, 0X06,
  0X10, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X0C, 0X79, 0X10,
  0X20, 0X00, 0X04, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X18, 0XF2, 0X34,
  0X40, 0X00, 0X0C, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X30, 0XE4, 0X81,
  0X80, 0X00, 0X18, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X20, 0X0B, 0X04,
  0X00, 0X00, 0X0E, 0X00, 0X00, 0X00, 0X32, 0X1E, 0X98, 0X14, 0X19, 0X11, 0X4C,
  0X90, 0X8C, 0X09, 0X26, 0X47, 0XC6, 0X04, 0X43, 0X22, 0X25, 0X30, 0X02, 0X50,
  0X12, 0XC5, 0X50, 0X04, 0X65, 0X50, 0X1E, 0X54, 0X4A, 0X62, 0X04, 0XA0, 0X08,
  0X0A, 0XA1, 0X40, 0XC8, 0XCE, 0X00, 0X10, 0X9E, 0X01, 0XA0, 0X3C, 0X96, 0X82,
  0X10, 0XCF, 0X03, 0X00, 0X81, 0X40, 0X20, 0X00, 0X00, 0X00, 0X79, 0X18, 0X00,
  0X00, 0X59, 0X00, 0X00, 0X00, 0X1A, 0X03, 0X4C, 0X90, 0X46, 0X02, 0X13, 0XC4,
  0X31, 0X20, 0XC3, 0X1B, 0X43, 0X81, 0X93, 0X4B, 0XB3, 0X0B, 0XA3, 0X2B, 0X4B,
  0X01, 0X89, 0X71, 0XC9, 0X71, 0X81, 0X71, 0XA9, 0X89, 0XC1, 0XA1, 0X01, 0X41,
  0X91, 0X89, 0X21, 0X93, 0XC1, 0X31, 0XBB, 0X91, 0XB9, 0X49, 0XD9, 0X10, 0X04,
  0X13, 0X04, 0XA2, 0X98, 0X20, 0X10, 0XC6, 0X06, 0X61, 0X20, 0X26, 0X08, 0XC4,
  0XB1, 0X41, 0X18, 0X0C, 0X0A, 0X70, 0X73, 0X13, 0X04, 0X02, 0XD9, 0X30, 0X20,
  0X09, 0X31, 0X41, 0XB0, 0X22, 0X02, 0X13, 0X04, 0X22, 0XD9, 0X20, 0X10, 0XC6,
  0X86, 0X84, 0X58, 0X98, 0X86, 0X18, 0X1A, 0XC2, 0XD9, 0X10, 0X3C, 0X13, 0X04,
  0X4C, 0XDA, 0X80, 0X10, 0X11, 0XD3, 0X10, 0X03, 0X01, 0X6C, 0X08, 0XA4, 0X0D,
  0X04, 0X04, 0X00, 0XD3, 0X04, 0X21, 0X9B, 0X36, 0X04, 0XD5, 0X04, 0X41, 0X00,
  0X48, 0XB4, 0X85, 0XA5, 0XB9, 0X11, 0XA1, 0X2A, 0XC2, 0X1A, 0X7A, 0X7A, 0X92,
  0X22, 0X9A, 0X20, 0X14, 0XCC, 0X04, 0XA1, 0X68, 0X36, 0X04, 0XC4, 0X04, 0XA1,
  0X70, 0X26, 0X08, 0X84, 0XB2, 0X41, 0XF0, 0XBC, 0X0D, 0X0B, 0X91, 0X69, 0X1B,
  0XD7, 0X0D, 0X1D, 0XB1, 0X7D, 0X1B, 0X82, 0X61, 0X82, 0X50, 0X3C, 0X13, 0X04,
  0X62, 0XD9, 0X20, 0X78, 0X63, 0XB0, 0X61, 0X19, 0X32, 0X6D, 0X0B, 0X83, 0X6E,
  0X10, 0X83, 0X61, 0X23, 0X83, 0X0D, 0X02, 0X18, 0X94, 0X01, 0X93, 0X29, 0XAB,
  0X2F, 0XAA, 0X30, 0XB9, 0XB3, 0X32, 0XBA, 0X09, 0X42, 0X01, 0X6D, 0X58, 0X88,
  0X33, 0XD0, 0XD0, 0X80, 0XDB, 0X06, 0X31, 0X20, 0X36, 0X32, 0XD8, 0X10, 0XA4,
  0XC1, 0X86, 0XC1, 0X0C, 0XD4, 0X00, 0XD8, 0X50, 0X5C, 0XD8, 0X1A, 0X50, 0X40,
  0X15, 0X36, 0X36, 0XBB, 0X36, 0X97, 0X34, 0XB2, 0X32, 0X37, 0XBA, 0X29, 0X41,
  0X50, 0X85, 0X0C, 0XCF, 0XC5, 0XAE, 0X4C, 0X6E, 0X2E, 0XED, 0XCD, 0X6D, 0X4A,
  0X40, 0X34, 0X21, 0XC3, 0X73, 0XB1, 0X0B, 0X63, 0XB3, 0X2B, 0X93, 0X9B, 0X12,
  0X18, 0X75, 0XC8, 0XF0, 0X5C, 0XE6, 0XD0, 0XC2, 0XC8, 0XCA, 0XE4, 0X9A, 0XDE,
  0XC8, 0XCA, 0XD8, 0XA6, 0X04, 0X49, 0X19, 0X32, 0X3C, 0X17, 0XB9, 0XB2, 0XB9,
  0XB7, 0X3A, 0XB9, 0XB1, 0XB2, 0XB9, 0X29, 0XC1, 0X54, 0X87, 0X0C, 0XCF, 0XC5,
  0X2E, 0XAD, 0XEC, 0X2E, 0X89, 0X6C, 0X8A, 0X2E, 0X8C, 0XAE, 0X6C, 0X4A, 0X50,
  0XD5, 0X21, 0XC3, 0X73, 0X29, 0X73, 0XA3, 0X93, 0XCB, 0X83, 0X7A, 0X4B, 0X73,
  0XA3, 0X9B, 0X9B, 0X12, 0XAC, 0X01, 0X00, 0X00, 0X00, 0X00, 0X79, 0X18, 0X00,
  0X00, 0X4C, 0X00, 0X00, 0X00, 0X33, 0X08, 0X80, 0X1C, 0XC4, 0XE1, 0X1C, 0X66,
  0X14, 0X01, 0X3D, 0X88, 0X43, 0X38, 0X84, 0XC3, 0X8C, 0X42, 0X80, 0X07, 0X79,
  0X78, 0X07, 0X73, 0X98, 0X71, 0X0C, 0XE6, 0X00, 0X0F, 0XED, 0X10, 0X0E, 0XF4,
  0X80, 0X0E, 0X33, 0X0C, 0X42, 0X1E, 0XC2, 0XC1, 0X1D, 0XCE, 0XA1, 0X1C, 0X66,
  0X30, 0X05, 0X3D, 0X88, 0X43, 0X38, 0X84, 0X83, 0X1B, 0XCC, 0X03, 0X3D, 0XC8,
  0X43, 0X3D, 0X8C, 0X03, 0X3D, 0XCC, 0X78, 0X8C, 0X74, 0X70, 0X07, 0X7B, 0X08,
  0X07, 0X79, 0X48, 0X87, 0X70, 0X70, 0X07, 0X7A, 0X70, 0X03, 0X76, 0X78, 0X87,
  0X70, 0X20, 0X87, 0X19, 0XCC, 0X11, 0X0E, 0XEC, 0X90, 0X0E, 0XE1, 0X30, 0X0F,
  0X6E, 0X30, 0X0F, 0XE3, 0XF0, 0X0E, 0XF0, 0X50, 0X0E, 0X33, 0X10, 0XC4, 0X1D,
  0XDE, 0X21, 0X1C, 0XD8, 0X21, 0X1D, 0XC2, 0X61, 0X1E, 0X66, 0X30, 0X89, 0X3B,
  0XBC, 0X83, 0X3B, 0XD0, 0X43, 0X39, 0XB4, 0X03, 0X3C, 0XBC, 0X83, 0X3C, 0X84,
  0X03, 0X3B, 0XCC, 0XF0, 0X14, 0X76, 0X60, 0X07, 0X7B, 0X68, 0X07, 0X37, 0X68,
  0X87, 0X72, 0X68, 0X07, 0X37, 0X80, 0X87, 0X70, 0X90, 0X87, 0X70, 0X60, 0X07,
  0X76, 0X28, 0X07, 0X76, 0XF8, 0X05, 0X76, 0X78, 0X87, 0X77, 0X80, 0X87, 0X5F,
  0X08, 0X87, 0X71, 0X18, 0X87, 0X72, 0X98, 0X87, 0X79, 0X98, 0X81, 0X2C, 0XEE,
  0XF0, 0X0E, 0XEE, 0XE0, 0X0E, 0XF5, 0XC0, 0X0E, 0XEC, 0X30, 0X03, 0X62, 0XC8,
  0XA1, 0X1C, 0XE4, 0XA1, 0X1C, 0XCC, 0XA1, 0X1C, 0XE4, 0XA1, 0X1C, 0XDC, 0X61,
  0X1C, 0XCA, 0X21, 0X1C, 0XC4, 0X81, 0X1D, 0XCA, 0X61, 0X06, 0XD6, 0X90, 0X43,
  0X39, 0XC8, 0X43, 0X39, 0X98, 0X43, 0X39, 0XC8, 0X43, 0X39, 0XB8, 0XC3, 0X38,
  0X94, 0X43, 0X38, 0X88, 0X03, 0X3B, 0X94, 0XC3, 0X2F, 0XBC, 0X83, 0X3C, 0XFC,
  0X82, 0X3B, 0XD4, 0X03, 0X3B, 0XB0, 0XC3, 0X8C, 0XC8, 0X21, 0X07, 0X7C, 0X70,
  0X03, 0X72, 0X10, 0X87, 0X73, 0X70, 0X03, 0X7B, 0X08, 0X07, 0X79, 0X60, 0X87,
  0X70, 0XC8, 0X87, 0X77, 0XA8, 0X07, 0X7A, 0X98, 0X81, 0X3C, 0XE4, 0X80, 0X0F,
  0X6E, 0X40, 0X0F, 0XE5, 0XD0, 0X0E, 0XF0, 0X00, 0X00, 0X00, 0X71, 0X20, 0X00,
  0X00, 0X12, 0X00, 0X00, 0X00, 0X46, 0X20, 0X0D, 0X97, 0XEF, 0X3C, 0XBE, 0X10,
  0X11, 0XC0, 0X44, 0X84, 0X40, 0X33, 0X2C, 0X84, 0X05, 0X4C, 0XC3, 0XE5, 0X3B,
  0X8F, 0XBF, 0X38, 0XC0, 0X20, 0X36, 0X0F, 0X35, 0XF9, 0XC5, 0X6D, 0XDB, 0X00,
  0X34, 0X5C, 0XBE, 0XF3, 0XF8, 0X12, 0XC0, 0X3C, 0X0B, 0XE1, 0X17, 0XB7, 0X6D,
  0X02, 0XD5, 0X70, 0XF9, 0XCE, 0XE3, 0X4B, 0X93, 0X13, 0X11, 0X28, 0X35, 0X3D,
  0XD4, 0XE4, 0X17, 0XB7, 0X6D, 0X00, 0X04, 0X03, 0X20, 0X0D, 0X00, 0X00, 0X61,
  0X20, 0X00, 0X00, 0X3A, 0X00, 0X00, 0X00, 0X13, 0X04, 0X41, 0X2C, 0X10, 0X00,
  0X00, 0X00, 0X05, 0X00, 0X00, 0X00, 0XF4, 0X46, 0X00, 0X88, 0XCC, 0X00, 0X14,
  0X42, 0X29, 0X94, 0X5C, 0XE1, 0X51, 0X29, 0X83, 0X12, 0XA0, 0X31, 0X03, 0X00,
  0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X00, 0X65, 0X05, 0X74, 0X5D, 0XC9, 0X88,
  0X41, 0X02, 0X80, 0X20, 0X18, 0X40, 0X9A, 0X41, 0X60, 0X98, 0X32, 0X62, 0X90,
  0X00, 0X20, 0X08, 0X06, 0X86, 0X97, 0X68, 0X99, 0XA4, 0X8C, 0X18, 0X24, 0X00,
  0X08, 0X82, 0X81, 0XF1, 0X29, 0X9B, 0X56, 0X2C, 0X23, 0X06, 0X09, 0X00, 0X82,
  0X60, 0X60, 0X80, 0XC1, 0XC2, 0X6D, 0X13, 0X33, 0X62, 0X90, 0X00, 0X20, 0X08,
  0X06, 0X46, 0X18, 0X30, 0X1D, 0X87, 0X34, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60,
  0X60, 0X88, 0X41, 0XD3, 0X75, 0X96, 0X33, 0X62, 0X90, 0X00, 0X20, 0X08, 0X06,
  0XC6, 0X18, 0X38, 0X9E, 0X97, 0X3C, 0X23, 0X06, 0X0F, 0X00, 0X82, 0X60, 0XD0,
  0X88, 0X01, 0X83, 0X1C, 0X42, 0X90, 0X24, 0XDF, 0X07, 0X25, 0XA3, 0X09, 0X01,
  0X30, 0X9A, 0X20, 0X04, 0XA3, 0X09, 0X83, 0X30, 0X9A, 0X40, 0X0C, 0X46, 0X2C,
  0XF2, 0X31, 0X62, 0X91, 0X8F, 0X11, 0X8B, 0X7C, 0X8C, 0X58, 0XE4, 0X33, 0X62,
  0X90, 0X00, 0X20, 0X08, 0X06, 0X08, 0X1B, 0X5C, 0X68, 0X80, 0X06, 0X61, 0X40,
  0X8C, 0X18, 0X24, 0X00, 0X08, 0X82, 0X01, 0XC2, 0X06, 0X17, 0X1A, 0XA0, 0XC1,
  0X34, 0X8C, 0X18, 0X24, 0X00, 0X08, 0X82, 0X01, 0XC2, 0X06, 0X17, 0X1A, 0XA0,
  0X01, 0X18, 0X08, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X80, 0XB0, 0XC1, 0X85,
  0X06, 0X68, 0X40, 0X05, 0X08, 0X00, 0X00, 0X00, 0X00
};

// SDL_GP_PATTERN_SHADERS_BEGIN
// Generated by shaders/embed_pattern.py.

// pattern.frag.spv: SHA-256 fbb2db802ad29fef88a82e361232c4917e2920ce63830fde323e2b22ace0b941
static const Uint8 _shader_pattern_frag_spv[] = {
  0X03, 0X02, 0X23, 0X07, 0X00, 0X00, 0X01, 0X00, 0X0A, 0X00, 0X0D, 0X00,
  0X87, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X11, 0X00, 0X02, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X0B, 0X00, 0X06, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X47, 0X4C, 0X53, 0X4C, 0X2E, 0X73, 0X74, 0X64, 0X2E, 0X34, 0X35, 0X30,
  0X00, 0X00, 0X00, 0X00, 0X0E, 0X00, 0X03, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X08, 0X00, 0X04, 0X00, 0X00, 0X00,
  0X04, 0X00, 0X00, 0X00, 0X6D, 0X61, 0X69, 0X6E, 0X00, 0X00, 0X00, 0X00,
  0X25, 0X00, 0X00, 0X00, 0X75, 0X00, 0X00, 0X00, 0X84, 0X00, 0X00, 0X00,
  0X10, 0X00, 0X03, 0X00, 0X04, 0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00,
  0X03, 0X00, 0X03, 0X00, 0X02, 0X00, 0X00, 0X00, 0XC2, 0X01, 0X00, 0X00,
  0X04, 0X00, 0X0A, 0X00, 0X47, 0X4C, 0X5F, 0X47, 0X4F, 0X4F, 0X47, 0X4C,
  0X45, 0X5F, 0X63, 0X70, 0X70, 0X5F, 0X73, 0X74, 0X79, 0X6C, 0X65, 0X5F,
  0X6C, 0X69, 0X6E, 0X65, 0X5F, 0X64, 0X69, 0X72, 0X65, 0X63, 0X74, 0X69,
  0X76, 0X65, 0X00, 0X00, 0X04, 0X00, 0X08, 0X00, 0X47, 0X4C, 0X5F, 0X47,
  0X4F, 0X4F, 0X47, 0X4C, 0X45, 0X5F, 0X69, 0X6E, 0X63, 0X6C, 0X75, 0X64,
  0X65, 0X5F, 0X64, 0X69, 0X72, 0X65, 0X63, 0X74, 0X69, 0X76, 0X65, 0X00,
  0X05, 0X00, 0X04, 0X00, 0X04, 0X00, 0X00, 0X00, 0X6D, 0X61, 0X69, 0X6E,
  0X00, 0X00, 0X00, 0X00, 0X05, 0X00, 0X04, 0X00, 0X09, 0X00, 0X00, 0X00,
  0X73, 0X69, 0X7A, 0X65, 0X00, 0X00, 0X00, 0X00, 0X05, 0X00, 0X06, 0X00,
  0X0B, 0X00, 0X00, 0X00, 0X50, 0X61, 0X74, 0X74, 0X65, 0X72, 0X6E, 0X55,
  0X6E, 0X69, 0X66, 0X6F, 0X72, 0X6D, 0X00, 0X00, 0X06, 0X00, 0X08, 0X00,
  0X0B, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X69, 0X6D, 0X61, 0X67,
  0X65, 0X5F, 0X61, 0X6E, 0X64, 0X5F, 0X72, 0X65, 0X70, 0X65, 0X61, 0X74,
  0X00, 0X00, 0X00, 0X00, 0X05, 0X00, 0X04, 0X00, 0X0D, 0X00, 0X00, 0X00,
  0X70, 0X61, 0X74, 0X74, 0X65, 0X72, 0X6E, 0X00, 0X05, 0X00, 0X05, 0X00,
  0X16, 0X00, 0X00, 0X00, 0X72, 0X65, 0X70, 0X65, 0X61, 0X74, 0X5F, 0X78,
  0X00, 0X00, 0X00, 0X00, 0X05, 0X00, 0X05, 0X00, 0X1E, 0X00, 0X00, 0X00,
  0X72, 0X65, 0X70, 0X65, 0X61, 0X74, 0X5F, 0X79, 0X00, 0X00, 0X00, 0X00,
  0X05, 0X00, 0X04, 0X00, 0X23, 0X00, 0X00, 0X00, 0X63, 0X6F, 0X6F, 0X72,
  0X64, 0X00, 0X00, 0X00, 0X05, 0X00, 0X06, 0X00, 0X25, 0X00, 0X00, 0X00,
  0X70, 0X61, 0X74, 0X74, 0X65, 0X72, 0X6E, 0X5F, 0X63, 0X6F, 0X6F, 0X72,
  0X64, 0X00, 0X00, 0X00, 0X05, 0X00, 0X05, 0X00, 0X75, 0X00, 0X00, 0X00,
  0X66, 0X72, 0X61, 0X67, 0X5F, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X00, 0X00,
  0X05, 0X00, 0X06, 0X00, 0X7B, 0X00, 0X00, 0X00, 0X75, 0X6E, 0X69, 0X5F,
  0X74, 0X65, 0X78, 0X5F, 0X73, 0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X00,
  0X05, 0X00, 0X06, 0X00, 0X84, 0X00, 0X00, 0X00, 0X76, 0X65, 0X72, 0X74,
  0X65, 0X78, 0X5F, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X00, 0X00, 0X00, 0X00,
  0X48, 0X00, 0X05, 0X00, 0X0B, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X47, 0X00, 0X03, 0X00,
  0X0B, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00,
  0X0D, 0X00, 0X00, 0X00, 0X22, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00,
  0X47, 0X00, 0X04, 0X00, 0X0D, 0X00, 0X00, 0X00, 0X21, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00, 0X25, 0X00, 0X00, 0X00,
  0X1E, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00,
  0X75, 0X00, 0X00, 0X00, 0X1E, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X47, 0X00, 0X04, 0X00, 0X7B, 0X00, 0X00, 0X00, 0X22, 0X00, 0X00, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00, 0X7B, 0X00, 0X00, 0X00,
  0X21, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X47, 0X00, 0X04, 0X00,
  0X84, 0X00, 0X00, 0X00, 0X1E, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X13, 0X00, 0X02, 0X00, 0X02, 0X00, 0X00, 0X00, 0X21, 0X00, 0X03, 0X00,
  0X03, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X16, 0X00, 0X03, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X20, 0X00, 0X00, 0X00, 0X17, 0X00, 0X04, 0X00,
  0X07, 0X00, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X04, 0X00, 0X08, 0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00,
  0X07, 0X00, 0X00, 0X00, 0X17, 0X00, 0X04, 0X00, 0X0A, 0X00, 0X00, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00, 0X1E, 0X00, 0X03, 0X00,
  0X0B, 0X00, 0X00, 0X00, 0X0A, 0X00, 0X00, 0X00, 0X20, 0X00, 0X04, 0X00,
  0X0C, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00, 0X0B, 0X00, 0X00, 0X00,
  0X3B, 0X00, 0X04, 0X00, 0X0C, 0X00, 0X00, 0X00, 0X0D, 0X00, 0X00, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X15, 0X00, 0X04, 0X00, 0X0E, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X04, 0X00,
  0X0E, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X04, 0X00, 0X10, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00,
  0X0A, 0X00, 0X00, 0X00, 0X14, 0X00, 0X02, 0X00, 0X14, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X04, 0X00, 0X15, 0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00,
  0X14, 0X00, 0X00, 0X00, 0X15, 0X00, 0X04, 0X00, 0X17, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X04, 0X00,
  0X17, 0X00, 0X00, 0X00, 0X18, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X04, 0X00, 0X19, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00,
  0X1C, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X3F, 0X2B, 0X00, 0X04, 0X00,
  0X17, 0X00, 0X00, 0X00, 0X1F, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X04, 0X00, 0X24, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X07, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X24, 0X00, 0X00, 0X00,
  0X25, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X04, 0X00,
  0X17, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X04, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00,
  0X2F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X04, 0X00,
  0X17, 0X00, 0X00, 0X00, 0X42, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X04, 0X00, 0X74, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00,
  0X0A, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X74, 0X00, 0X00, 0X00,
  0X75, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0X19, 0X00, 0X09, 0X00,
  0X76, 0X00, 0X00, 0X00, 0X06, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X1B, 0X00, 0X03, 0X00,
  0X77, 0X00, 0X00, 0X00, 0X76, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X04, 0X00,
  0X17, 0X00, 0X00, 0X00, 0X78, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00,
  0X1C, 0X00, 0X04, 0X00, 0X79, 0X00, 0X00, 0X00, 0X77, 0X00, 0X00, 0X00,
  0X78, 0X00, 0X00, 0X00, 0X20, 0X00, 0X04, 0X00, 0X7A, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X79, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00,
  0X7A, 0X00, 0X00, 0X00, 0X7B, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X04, 0X00, 0X7C, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X77, 0X00, 0X00, 0X00, 0X20, 0X00, 0X04, 0X00, 0X83, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X0A, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00,
  0X83, 0X00, 0X00, 0X00, 0X84, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X36, 0X00, 0X05, 0X00, 0X02, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00,
  0X05, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X08, 0X00, 0X00, 0X00,
  0X09, 0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00,
  0X15, 0X00, 0X00, 0X00, 0X16, 0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00,
  0X3B, 0X00, 0X04, 0X00, 0X15, 0X00, 0X00, 0X00, 0X1E, 0X00, 0X00, 0X00,
  0X07, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X04, 0X00, 0X08, 0X00, 0X00, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00, 0X41, 0X00, 0X05, 0X00,
  0X10, 0X00, 0X00, 0X00, 0X11, 0X00, 0X00, 0X00, 0X0D, 0X00, 0X00, 0X00,
  0X0F, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00, 0X0A, 0X00, 0X00, 0X00,
  0X12, 0X00, 0X00, 0X00, 0X11, 0X00, 0X00, 0X00, 0X4F, 0X00, 0X07, 0X00,
  0X07, 0X00, 0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X12, 0X00, 0X00, 0X00,
  0X12, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X3E, 0X00, 0X03, 0X00, 0X09, 0X00, 0X00, 0X00, 0X13, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X06, 0X00, 0X19, 0X00, 0X00, 0X00, 0X1A, 0X00, 0X00, 0X00,
  0X0D, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X18, 0X00, 0X00, 0X00,
  0X3D, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00, 0X1B, 0X00, 0X00, 0X00,
  0X1A, 0X00, 0X00, 0X00, 0XBA, 0X00, 0X05, 0X00, 0X14, 0X00, 0X00, 0X00,
  0X1D, 0X00, 0X00, 0X00, 0X1B, 0X00, 0X00, 0X00, 0X1C, 0X00, 0X00, 0X00,
  0X3E, 0X00, 0X03, 0X00, 0X16, 0X00, 0X00, 0X00, 0X1D, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X06, 0X00, 0X19, 0X00, 0X00, 0X00, 0X20, 0X00, 0X00, 0X00,
  0X0D, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X1F, 0X00, 0X00, 0X00,
  0X3D, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00, 0X21, 0X00, 0X00, 0X00,
  0X20, 0X00, 0X00, 0X00, 0XBA, 0X00, 0X05, 0X00, 0X14, 0X00, 0X00, 0X00,
  0X22, 0X00, 0X00, 0X00, 0X21, 0X00, 0X00, 0X00, 0X1C, 0X00, 0X00, 0X00,
  0X3E, 0X00, 0X03, 0X00, 0X1E, 0X00, 0X00, 0X00, 0X22, 0X00, 0X00, 0X00,
  0X3D, 0X00, 0X04, 0X00, 0X07, 0X00, 0X00, 0X00, 0X26, 0X00, 0X00, 0X00,
  0X25, 0X00, 0X00, 0X00, 0X3E, 0X00, 0X03, 0X00, 0X23, 0X00, 0X00, 0X00,
  0X26, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00, 0X14, 0X00, 0X00, 0X00,
  0X27, 0X00, 0X00, 0X00, 0X16, 0X00, 0X00, 0X00, 0XA8, 0X00, 0X04, 0X00,
  0X14, 0X00, 0X00, 0X00, 0X28, 0X00, 0X00, 0X00, 0X27, 0X00, 0X00, 0X00,
  0XF7, 0X00, 0X03, 0X00, 0X2A, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0XFA, 0X00, 0X04, 0X00, 0X28, 0X00, 0X00, 0X00, 0X29, 0X00, 0X00, 0X00,
  0X2A, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X29, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X2D, 0X00, 0X00, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X2E, 0X00, 0X00, 0X00, 0X2D, 0X00, 0X00, 0X00,
  0XB8, 0X00, 0X05, 0X00, 0X14, 0X00, 0X00, 0X00, 0X30, 0X00, 0X00, 0X00,
  0X2E, 0X00, 0X00, 0X00, 0X2F, 0X00, 0X00, 0X00, 0XA8, 0X00, 0X04, 0X00,
  0X14, 0X00, 0X00, 0X00, 0X31, 0X00, 0X00, 0X00, 0X30, 0X00, 0X00, 0X00,
  0XF7, 0X00, 0X03, 0X00, 0X33, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0XFA, 0X00, 0X04, 0X00, 0X31, 0X00, 0X00, 0X00, 0X32, 0X00, 0X00, 0X00,
  0X33, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X32, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X34, 0X00, 0X00, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X35, 0X00, 0X00, 0X00, 0X34, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X36, 0X00, 0X00, 0X00,
  0X09, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X37, 0X00, 0X00, 0X00, 0X36, 0X00, 0X00, 0X00,
  0XBE, 0X00, 0X05, 0X00, 0X14, 0X00, 0X00, 0X00, 0X38, 0X00, 0X00, 0X00,
  0X35, 0X00, 0X00, 0X00, 0X37, 0X00, 0X00, 0X00, 0XF9, 0X00, 0X02, 0X00,
  0X33, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X33, 0X00, 0X00, 0X00,
  0XF5, 0X00, 0X07, 0X00, 0X14, 0X00, 0X00, 0X00, 0X39, 0X00, 0X00, 0X00,
  0X30, 0X00, 0X00, 0X00, 0X29, 0X00, 0X00, 0X00, 0X38, 0X00, 0X00, 0X00,
  0X32, 0X00, 0X00, 0X00, 0XF9, 0X00, 0X02, 0X00, 0X2A, 0X00, 0X00, 0X00,
  0XF8, 0X00, 0X02, 0X00, 0X2A, 0X00, 0X00, 0X00, 0XF5, 0X00, 0X07, 0X00,
  0X14, 0X00, 0X00, 0X00, 0X3A, 0X00, 0X00, 0X00, 0X28, 0X00, 0X00, 0X00,
  0X05, 0X00, 0X00, 0X00, 0X39, 0X00, 0X00, 0X00, 0X33, 0X00, 0X00, 0X00,
  0XA8, 0X00, 0X04, 0X00, 0X14, 0X00, 0X00, 0X00, 0X3B, 0X00, 0X00, 0X00,
  0X3A, 0X00, 0X00, 0X00, 0XF7, 0X00, 0X03, 0X00, 0X3D, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0XFA, 0X00, 0X04, 0X00, 0X3B, 0X00, 0X00, 0X00,
  0X3C, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00,
  0X3C, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00, 0X14, 0X00, 0X00, 0X00,
  0X3E, 0X00, 0X00, 0X00, 0X1E, 0X00, 0X00, 0X00, 0XA8, 0X00, 0X04, 0X00,
  0X14, 0X00, 0X00, 0X00, 0X3F, 0X00, 0X00, 0X00, 0X3E, 0X00, 0X00, 0X00,
  0XF7, 0X00, 0X03, 0X00, 0X41, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0XFA, 0X00, 0X04, 0X00, 0X3F, 0X00, 0X00, 0X00, 0X40, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X40, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X43, 0X00, 0X00, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X42, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X44, 0X00, 0X00, 0X00, 0X43, 0X00, 0X00, 0X00,
  0XB8, 0X00, 0X05, 0X00, 0X14, 0X00, 0X00, 0X00, 0X45, 0X00, 0X00, 0X00,
  0X44, 0X00, 0X00, 0X00, 0X2F, 0X00, 0X00, 0X00, 0XA8, 0X00, 0X04, 0X00,
  0X14, 0X00, 0X00, 0X00, 0X46, 0X00, 0X00, 0X00, 0X45, 0X00, 0X00, 0X00,
  0XF7, 0X00, 0X03, 0X00, 0X48, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0XFA, 0X00, 0X04, 0X00, 0X46, 0X00, 0X00, 0X00, 0X47, 0X00, 0X00, 0X00,
  0X48, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X47, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X49, 0X00, 0X00, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X42, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X4A, 0X00, 0X00, 0X00, 0X49, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X4B, 0X00, 0X00, 0X00,
  0X09, 0X00, 0X00, 0X00, 0X42, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X4C, 0X00, 0X00, 0X00, 0X4B, 0X00, 0X00, 0X00,
  0XBE, 0X00, 0X05, 0X00, 0X14, 0X00, 0X00, 0X00, 0X4D, 0X00, 0X00, 0X00,
  0X4A, 0X00, 0X00, 0X00, 0X4C, 0X00, 0X00, 0X00, 0XF9, 0X00, 0X02, 0X00,
  0X48, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X48, 0X00, 0X00, 0X00,
  0XF5, 0X00, 0X07, 0X00, 0X14, 0X00, 0X00, 0X00, 0X4E, 0X00, 0X00, 0X00,
  0X45, 0X00, 0X00, 0X00, 0X40, 0X00, 0X00, 0X00, 0X4D, 0X00, 0X00, 0X00,
  0X47, 0X00, 0X00, 0X00, 0XF9, 0X00, 0X02, 0X00, 0X41, 0X00, 0X00, 0X00,
  0XF8, 0X00, 0X02, 0X00, 0X41, 0X00, 0X00, 0X00, 0XF5, 0X00, 0X07, 0X00,
  0X14, 0X00, 0X00, 0X00, 0X4F, 0X00, 0X00, 0X00, 0X3F, 0X00, 0X00, 0X00,
  0X3C, 0X00, 0X00, 0X00, 0X4E, 0X00, 0X00, 0X00, 0X48, 0X00, 0X00, 0X00,
  0XF9, 0X00, 0X02, 0X00, 0X3D, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00,
  0X3D, 0X00, 0X00, 0X00, 0XF5, 0X00, 0X07, 0X00, 0X14, 0X00, 0X00, 0X00,
  0X50, 0X00, 0X00, 0X00, 0X3A, 0X00, 0X00, 0X00, 0X2A, 0X00, 0X00, 0X00,
  0X4F, 0X00, 0X00, 0X00, 0X41, 0X00, 0X00, 0X00, 0XF7, 0X00, 0X03, 0X00,
  0X52, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0XFA, 0X00, 0X04, 0X00,
  0X50, 0X00, 0X00, 0X00, 0X51, 0X00, 0X00, 0X00, 0X52, 0X00, 0X00, 0X00,
  0XF8, 0X00, 0X02, 0X00, 0X51, 0X00, 0X00, 0X00, 0XFC, 0X00, 0X01, 0X00,
  0XF8, 0X00, 0X02, 0X00, 0X52, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X14, 0X00, 0X00, 0X00, 0X54, 0X00, 0X00, 0X00, 0X16, 0X00, 0X00, 0X00,
  0XF7, 0X00, 0X03, 0X00, 0X56, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0XFA, 0X00, 0X04, 0X00, 0X54, 0X00, 0X00, 0X00, 0X55, 0X00, 0X00, 0X00,
  0X56, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X55, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X57, 0X00, 0X00, 0X00,
  0X09, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X58, 0X00, 0X00, 0X00, 0X57, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X59, 0X00, 0X00, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X5A, 0X00, 0X00, 0X00, 0X59, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X5B, 0X00, 0X00, 0X00,
  0X09, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X5C, 0X00, 0X00, 0X00, 0X5B, 0X00, 0X00, 0X00,
  0X88, 0X00, 0X05, 0X00, 0X06, 0X00, 0X00, 0X00, 0X5D, 0X00, 0X00, 0X00,
  0X5A, 0X00, 0X00, 0X00, 0X5C, 0X00, 0X00, 0X00, 0X0C, 0X00, 0X06, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X5E, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X08, 0X00, 0X00, 0X00, 0X5D, 0X00, 0X00, 0X00, 0X85, 0X00, 0X05, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X5F, 0X00, 0X00, 0X00, 0X58, 0X00, 0X00, 0X00,
  0X5E, 0X00, 0X00, 0X00, 0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00,
  0X60, 0X00, 0X00, 0X00, 0X23, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X00, 0X00,
  0X3D, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00, 0X61, 0X00, 0X00, 0X00,
  0X60, 0X00, 0X00, 0X00, 0X83, 0X00, 0X05, 0X00, 0X06, 0X00, 0X00, 0X00,
  0X62, 0X00, 0X00, 0X00, 0X61, 0X00, 0X00, 0X00, 0X5F, 0X00, 0X00, 0X00,
  0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00, 0X63, 0X00, 0X00, 0X00,
  0X23, 0X00, 0X00, 0X00, 0X2B, 0X00, 0X00, 0X00, 0X3E, 0X00, 0X03, 0X00,
  0X63, 0X00, 0X00, 0X00, 0X62, 0X00, 0X00, 0X00, 0XF9, 0X00, 0X02, 0X00,
  0X56, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00, 0X56, 0X00, 0X00, 0X00,
  0X3D, 0X00, 0X04, 0X00, 0X14, 0X00, 0X00, 0X00, 0X64, 0X00, 0X00, 0X00,
  0X1E, 0X00, 0X00, 0X00, 0XF7, 0X00, 0X03, 0X00, 0X66, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0XFA, 0X00, 0X04, 0X00, 0X64, 0X00, 0X00, 0X00,
  0X65, 0X00, 0X00, 0X00, 0X66, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00,
  0X65, 0X00, 0X00, 0X00, 0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00,
  0X67, 0X00, 0X00, 0X00, 0X09, 0X00, 0X00, 0X00, 0X42, 0X00, 0X00, 0X00,
  0X3D, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00, 0X68, 0X00, 0X00, 0X00,
  0X67, 0X00, 0X00, 0X00, 0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00,
  0X69, 0X00, 0X00, 0X00, 0X23, 0X00, 0X00, 0X00, 0X42, 0X00, 0X00, 0X00,
  0X3D, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00, 0X6A, 0X00, 0X00, 0X00,
  0X69, 0X00, 0X00, 0X00, 0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00,
  0X6B, 0X00, 0X00, 0X00, 0X09, 0X00, 0X00, 0X00, 0X42, 0X00, 0X00, 0X00,
  0X3D, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00, 0X6C, 0X00, 0X00, 0X00,
  0X6B, 0X00, 0X00, 0X00, 0X88, 0X00, 0X05, 0X00, 0X06, 0X00, 0X00, 0X00,
  0X6D, 0X00, 0X00, 0X00, 0X6A, 0X00, 0X00, 0X00, 0X6C, 0X00, 0X00, 0X00,
  0X0C, 0X00, 0X06, 0X00, 0X06, 0X00, 0X00, 0X00, 0X6E, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X08, 0X00, 0X00, 0X00, 0X6D, 0X00, 0X00, 0X00,
  0X85, 0X00, 0X05, 0X00, 0X06, 0X00, 0X00, 0X00, 0X6F, 0X00, 0X00, 0X00,
  0X68, 0X00, 0X00, 0X00, 0X6E, 0X00, 0X00, 0X00, 0X41, 0X00, 0X05, 0X00,
  0X2C, 0X00, 0X00, 0X00, 0X70, 0X00, 0X00, 0X00, 0X23, 0X00, 0X00, 0X00,
  0X42, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00, 0X06, 0X00, 0X00, 0X00,
  0X71, 0X00, 0X00, 0X00, 0X70, 0X00, 0X00, 0X00, 0X83, 0X00, 0X05, 0X00,
  0X06, 0X00, 0X00, 0X00, 0X72, 0X00, 0X00, 0X00, 0X71, 0X00, 0X00, 0X00,
  0X6F, 0X00, 0X00, 0X00, 0X41, 0X00, 0X05, 0X00, 0X2C, 0X00, 0X00, 0X00,
  0X73, 0X00, 0X00, 0X00, 0X23, 0X00, 0X00, 0X00, 0X42, 0X00, 0X00, 0X00,
  0X3E, 0X00, 0X03, 0X00, 0X73, 0X00, 0X00, 0X00, 0X72, 0X00, 0X00, 0X00,
  0XF9, 0X00, 0X02, 0X00, 0X66, 0X00, 0X00, 0X00, 0XF8, 0X00, 0X02, 0X00,
  0X66, 0X00, 0X00, 0X00, 0X41, 0X00, 0X05, 0X00, 0X7C, 0X00, 0X00, 0X00,
  0X7D, 0X00, 0X00, 0X00, 0X7B, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00,
  0X3D, 0X00, 0X04, 0X00, 0X77, 0X00, 0X00, 0X00, 0X7E, 0X00, 0X00, 0X00,
  0X7D, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00, 0X07, 0X00, 0X00, 0X00,
  0X7F, 0X00, 0X00, 0X00, 0X23, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00,
  0X07, 0X00, 0X00, 0X00, 0X80, 0X00, 0X00, 0X00, 0X09, 0X00, 0X00, 0X00,
  0X88, 0X00, 0X05, 0X00, 0X07, 0X00, 0X00, 0X00, 0X81, 0X00, 0X00, 0X00,
  0X7F, 0X00, 0X00, 0X00, 0X80, 0X00, 0X00, 0X00, 0X57, 0X00, 0X05, 0X00,
  0X0A, 0X00, 0X00, 0X00, 0X82, 0X00, 0X00, 0X00, 0X7E, 0X00, 0X00, 0X00,
  0X81, 0X00, 0X00, 0X00, 0X3D, 0X00, 0X04, 0X00, 0X0A, 0X00, 0X00, 0X00,
  0X85, 0X00, 0X00, 0X00, 0X84, 0X00, 0X00, 0X00, 0X85, 0X00, 0X05, 0X00,
  0X0A, 0X00, 0X00, 0X00, 0X86, 0X00, 0X00, 0X00, 0X82, 0X00, 0X00, 0X00,
  0X85, 0X00, 0X00, 0X00, 0X3E, 0X00, 0X03, 0X00, 0X75, 0X00, 0X00, 0X00,
  0X86, 0X00, 0X00, 0X00, 0XFD, 0X00, 0X01, 0X00, 0X38, 0X00, 0X01, 0X00,
};
static const size_t _shader_pattern_frag_spv_len = sizeof(_shader_pattern_frag_spv);

// pattern.frag.dxil: SHA-256 c9a5b49f1289bda127fc44609ce906204d740475cf5885b3956ac24c7078d747
static const Uint8 _shader_pattern_frag_dxil[] = {
  0X44, 0X58, 0X42, 0X43, 0X1D, 0XDD, 0X05, 0X71, 0XBC, 0X84, 0XA6, 0X36,
  0XF7, 0X92, 0XAB, 0XC6, 0XC9, 0X70, 0X92, 0X72, 0X01, 0X00, 0X00, 0X00,
  0X38, 0X12, 0X00, 0X00, 0X07, 0X00, 0X00, 0X00, 0X3C, 0X00, 0X00, 0X00,
  0X4C, 0X00, 0X00, 0X00, 0XA8, 0X00, 0X00, 0X00, 0XE4, 0X00, 0X00, 0X00,
  0XF8, 0X01, 0X00, 0X00, 0X90, 0X09, 0X00, 0X00, 0XAC, 0X09, 0X00, 0X00,
  0X53, 0X46, 0X49, 0X30, 0X08, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X49, 0X53, 0X47, 0X31, 0X54, 0X00, 0X00, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X08, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X48, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X03, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X03, 0X03, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X48, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X0F, 0X0F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X54, 0X45, 0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44, 0X00, 0X00, 0X00, 0X00,
  0X4F, 0X53, 0X47, 0X31, 0X34, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X08, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X28, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X40, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X53, 0X56, 0X5F, 0X54, 0X61, 0X72, 0X67, 0X65, 0X74, 0X00, 0X00, 0X00,
  0X50, 0X53, 0X56, 0X30, 0X0C, 0X01, 0X00, 0X00, 0X3C, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0XFF, 0XFF, 0XFF, 0XFF,
  0X00, 0X00, 0X00, 0X00, 0X02, 0X01, 0X00, 0X02, 0X01, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X13, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X03, 0X00, 0X00, 0X00, 0X18, 0X00, 0X00, 0X00, 0X02, 0X00, 0X00, 0X00,
  0X03, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X0D, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X0E, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X18, 0X00, 0X00, 0X00,
  0X00, 0X54, 0X45, 0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44, 0X00, 0X54, 0X45,
  0X58, 0X43, 0X4F, 0X4F, 0X52, 0X44, 0X00, 0X6D, 0X61, 0X69, 0X6E, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X10, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X42, 0X00, 0X03, 0X02, 0X00, 0X00, 0X0A, 0X00, 0X00, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X01, 0X01, 0X44, 0X00, 0X03, 0X02, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X44, 0X10,
  0X03, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00, 0X0F, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X04, 0X00, 0X00, 0X00, 0X08, 0X00, 0X00, 0X00,
  0X53, 0X54, 0X41, 0X54, 0X90, 0X07, 0X00, 0X00, 0X60, 0X00, 0X00, 0X00,
  0XE4, 0X01, 0X00, 0X00, 0X44, 0X58, 0X49, 0X4C, 0X00, 0X01, 0X00, 0X00,
  0X10, 0X00, 0X00, 0X00, 0X78, 0X07, 0X00, 0X00, 0X42, 0X43, 0XC0, 0XDE,
  0X21, 0X0C, 0X00, 0X00, 0XDB, 0X01, 0X00, 0X00, 0X0B, 0X82, 0X20, 0X00,
  0X02, 0X00, 0X00, 0X00, 0X13, 0X00, 0X00, 0X00, 0X07, 0X81, 0X23, 0X91,
  0X41, 0XC8, 0X04, 0X49, 0X06, 0X10, 0X32, 0X39, 0X92, 0X01, 0X84, 0X0C,
  0X25, 0X05, 0X08, 0X19, 0X1E, 0X04, 0X8B, 0X62, 0X80, 0X18, 0X45, 0X02,
  0X42, 0X92, 0X0B, 0X42, 0XC4, 0X10, 0X32, 0X14, 0X38, 0X08, 0X18, 0X4B,
  0X0A, 0X32, 0X62, 0X88, 0X48, 0X90, 0X14, 0X20, 0X43, 0X46, 0X88, 0XA5,
  0X00, 0X19, 0X32, 0X42, 0XE4, 0X48, 0X0E, 0X90, 0X11, 0X23, 0XC4, 0X50,
  0X41, 0X51, 0X81, 0X8C, 0XE1, 0X83, 0XE5, 0X8A, 0X04, 0X31, 0X46, 0X06,
  0X51, 0X18, 0X00, 0X00, 0X08, 0X00, 0X00, 0X00, 0X1B, 0X8C, 0XE0, 0XFF,
  0XFF, 0XFF, 0XFF, 0X07, 0X40, 0X02, 0XA8, 0X0D, 0X84, 0XF0, 0XFF, 0XFF,
  0XFF, 0XFF, 0X03, 0X20, 0X6D, 0X30, 0X86, 0XFF, 0XFF, 0XFF, 0XFF, 0X1F,
  0X00, 0X09, 0XA8, 0X00, 0X49, 0X18, 0X00, 0X00, 0X03, 0X00, 0X00, 0X00,
  0X13, 0X82, 0X60, 0X42, 0X20, 0X4C, 0X08, 0X06, 0X00, 0X00, 0X00, 0X00,
  0X89, 0X20, 0X00, 0X00, 0X55, 0X00, 0X00, 0X00, 0X32, 0X22, 0X88, 0X09,
  0X20, 0X64, 0X85, 0X04, 0X13, 0X23, 0XA4, 0X84, 0X04, 0X13, 0X23, 0XE3,
  0X84, 0XA1, 0X90, 0X14, 0X12, 0X4C, 0X8C, 0X8C, 0X0B, 0X84, 0XC4, 0X4C,
  0X10, 0X90, 0XC1, 0X08, 0X40, 0X09, 0X00, 0X0A, 0X66, 0X00, 0XE6, 0X08,
  0XC0, 0X60, 0X8E, 0X00, 0X29, 0XC6, 0X40, 0X10, 0X44, 0X41, 0X90, 0X51,
  0X0C, 0X80, 0X20, 0X88, 0X62, 0X20, 0X64, 0X8E, 0X20, 0X28, 0X03, 0X40,
  0X28, 0XB4, 0X94, 0X61, 0X20, 0X06, 0X6A, 0X6E, 0X1A, 0X2E, 0X7F, 0XC2,
  0X1E, 0X42, 0XF2, 0X57, 0X42, 0X5A, 0X89, 0XC9, 0X2F, 0X6E, 0X1B, 0X15,
  0XC3, 0X30, 0X0C, 0X04, 0X15, 0XF7, 0X0C, 0X97, 0X3F, 0X61, 0X0F, 0X21,
  0XF9, 0X21, 0XD0, 0X0C, 0X0B, 0X81, 0X02, 0XA8, 0X30, 0X0F, 0X11, 0X45,
  0XC3, 0X30, 0X0C, 0X04, 0X41, 0X0C, 0X24, 0X1D, 0X35, 0X5C, 0XFE, 0X84,
  0X3D, 0X84, 0XE4, 0X73, 0X1B, 0X55, 0XAC, 0XC4, 0XE4, 0X17, 0XB7, 0X8D,
  0X88, 0X61, 0X18, 0X86, 0X42, 0X50, 0X44, 0X44, 0X50, 0X55, 0X8C, 0X88,
  0X28, 0X08, 0X42, 0XA1, 0X6B, 0X20, 0X60, 0X18, 0X81, 0X18, 0X66, 0X6A,
  0X83, 0X71, 0X60, 0X87, 0X70, 0X98, 0X87, 0X79, 0X70, 0X03, 0X5A, 0X28,
  0X07, 0X7C, 0XA0, 0X87, 0X7A, 0X90, 0X87, 0X72, 0X90, 0X03, 0X52, 0XE0,
  0X03, 0X7B, 0X28, 0X87, 0X71, 0XA0, 0X87, 0X77, 0X90, 0X07, 0X3E, 0X30,
  0X07, 0X76, 0X78, 0X87, 0X70, 0XA0, 0X07, 0X36, 0X00, 0X03, 0X3A, 0XF0,
  0X03, 0X30, 0XF0, 0X03, 0X3D, 0XD0, 0X83, 0X76, 0X48, 0X07, 0X78, 0X98,
  0X87, 0X5F, 0XA0, 0X87, 0X7C, 0X80, 0X87, 0X72, 0X40, 0X01, 0X31, 0X93,
  0X18, 0X8C, 0X03, 0X3B, 0X84, 0XC3, 0X3C, 0XCC, 0X83, 0X1B, 0XD0, 0X42,
  0X39, 0XE0, 0X03, 0X3D, 0XD4, 0X83, 0X3C, 0X94, 0X83, 0X1C, 0X90, 0X02,
  0X1F, 0XD8, 0X43, 0X39, 0X8C, 0X03, 0X3D, 0XBC, 0X83, 0X3C, 0XF0, 0X81,
  0X39, 0XB0, 0XC3, 0X3B, 0X84, 0X03, 0X3D, 0XB0, 0X01, 0X18, 0XD0, 0X81,
  0X1F, 0X80, 0X81, 0X1F, 0X20, 0X41, 0XDB, 0X88, 0XBB, 0X4A, 0X9A, 0X22,
  0X4A, 0X98, 0XFC, 0X14, 0X98, 0X26, 0X22, 0X6A, 0XDC, 0X06, 0X29, 0X9C,
  0X88, 0X41, 0X81, 0X76, 0XC7, 0X03, 0X4C, 0X13, 0X11, 0X35, 0X28, 0XF0,
  0XE8, 0XBB, 0X49, 0X9A, 0X22, 0X4A, 0X98, 0X7C, 0X16, 0X60, 0X9E, 0X85,
  0X88, 0XD8, 0X09, 0X98, 0X08, 0X14, 0X10, 0X14, 0XA6, 0X02, 0X01, 0X00,
  0X13, 0X14, 0X72, 0XC0, 0X87, 0X74, 0X60, 0X87, 0X36, 0X68, 0X87, 0X79,
  0X68, 0X03, 0X72, 0XC0, 0X87, 0X0D, 0XAF, 0X50, 0X0E, 0X6D, 0XD0, 0X0E,
  0X7A, 0X50, 0X0E, 0X6D, 0X00, 0X0F, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07,
  0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71, 0XA0, 0X07, 0X73, 0X20, 0X07,
  0X6D, 0X90, 0X0E, 0X78, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E,
  0X71, 0X60, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE9, 0X30, 0X07,
  0X72, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X76, 0X40, 0X07,
  0X7A, 0X60, 0X07, 0X74, 0XD0, 0X06, 0XE6, 0X10, 0X07, 0X76, 0XA0, 0X07,
  0X73, 0X20, 0X07, 0X6D, 0X60, 0X0E, 0X73, 0X20, 0X07, 0X7A, 0X30, 0X07,
  0X72, 0XD0, 0X06, 0XE6, 0X60, 0X07, 0X74, 0XA0, 0X07, 0X76, 0X40, 0X07,
  0X6D, 0XE0, 0X0E, 0X78, 0XA0, 0X07, 0X71, 0X60, 0X07, 0X7A, 0X30, 0X07,
  0X72, 0XA0, 0X07, 0X76, 0X40, 0X07, 0X43, 0X9E, 0X00, 0X08, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X86, 0X3C, 0X06, 0X10, 0X00,
  0X01, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X0C, 0X79, 0X10, 0X20,
  0X00, 0X04, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X18, 0XF2, 0X2C,
  0X40, 0X00, 0X08, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X30, 0XE4,
  0X69, 0X80, 0X00, 0X08, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X60,
  0XC8, 0X23, 0X01, 0X01, 0X30, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0XC0, 0X90, 0XA7, 0X02, 0X02, 0X60, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X80, 0X21, 0XCF, 0X05, 0X04, 0XC0, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X59, 0X20, 0X00, 0X00, 0X00, 0X13, 0X00, 0X00, 0X00,
  0X32, 0X1E, 0X98, 0X18, 0X19, 0X11, 0X4C, 0X90, 0X8C, 0X09, 0X26, 0X47,
  0XC6, 0X04, 0X43, 0X22, 0X4A, 0X60, 0X04, 0XA0, 0X18, 0X8A, 0XA0, 0X24,
  0XCA, 0XA0, 0X40, 0XCA, 0XA1, 0X34, 0X0A, 0XA1, 0X3C, 0X0A, 0XA5, 0XE8,
  0XA8, 0X28, 0X89, 0X11, 0X80, 0X22, 0X28, 0X84, 0X02, 0XA1, 0X6E, 0X06,
  0X80, 0XBC, 0X19, 0X00, 0XFA, 0X66, 0X00, 0X08, 0X9C, 0X01, 0X20, 0X71,
  0X06, 0X80, 0XC6, 0XB1, 0X14, 0X84, 0X78, 0X1E, 0X00, 0X08, 0X04, 0X02,
  0X01, 0X00, 0X00, 0X00, 0X79, 0X18, 0X00, 0X00, 0X97, 0X00, 0X00, 0X00,
  0X1A, 0X03, 0X4C, 0X90, 0X46, 0X02, 0X13, 0XC4, 0X8F, 0X0C, 0X6F, 0XEC,
  0XED, 0X4D, 0X0C, 0X24, 0XC6, 0X25, 0X06, 0XC6, 0X45, 0XC6, 0X26, 0X26,
  0XC6, 0X25, 0X26, 0X07, 0X04, 0X45, 0XCC, 0X26, 0X8C, 0X46, 0X46, 0X06,
  0XC7, 0X2C, 0X27, 0X65, 0X43, 0X10, 0X4C, 0X10, 0X08, 0X64, 0X82, 0X40,
  0X24, 0X1B, 0X84, 0X81, 0XD8, 0X20, 0X10, 0X04, 0X05, 0XB8, 0XB9, 0X09,
  0X02, 0XA1, 0X6C, 0X18, 0X0E, 0X84, 0X98, 0X20, 0X74, 0X1A, 0X09, 0XBA,
  0X32, 0X3C, 0X98, 0X09, 0X02, 0XB1, 0X4C, 0X10, 0X08, 0X66, 0X83, 0X40,
  0X34, 0X1B, 0X12, 0X42, 0X59, 0X18, 0X62, 0X60, 0X08, 0X67, 0X43, 0XF0,
  0X4C, 0X10, 0XC0, 0XA0, 0XE3, 0X01, 0X17, 0X46, 0X47, 0X57, 0X26, 0XE7,
  0X36, 0X41, 0X20, 0X9A, 0X09, 0X02, 0XE1, 0X6C, 0X40, 0X88, 0X48, 0X9A,
  0X88, 0X81, 0X02, 0X36, 0X04, 0XD5, 0X04, 0X41, 0X0C, 0X3C, 0X22, 0X73,
  0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X30, 0X1B, 0X10, 0XE2, 0XC2, 0X18,
  0X62, 0X20, 0X80, 0X0D, 0X41, 0XB6, 0X81, 0X80, 0X00, 0X4B, 0X9B, 0X20,
  0X78, 0X1B, 0XA1, 0XB4, 0XB6, 0XB0, 0XB3, 0XB2, 0XAF, 0X30, 0X37, 0XB2,
  0X2F, 0XB9, 0X32, 0XB8, 0XB2, 0X30, 0XBA, 0X09, 0X02, 0XF1, 0X4C, 0X10,
  0X08, 0X68, 0X82, 0X40, 0X44, 0X1B, 0X10, 0XA4, 0X9B, 0X08, 0XAF, 0XF9,
  0XC0, 0X60, 0X83, 0X40, 0X85, 0XC1, 0X04, 0XE1, 0XE3, 0X36, 0X10, 0X88,
  0X34, 0X11, 0X1B, 0X04, 0X8A, 0X0C, 0X36, 0X14, 0X04, 0X27, 0X06, 0X63,
  0X50, 0X06, 0X13, 0X04, 0X01, 0XD8, 0X00, 0X6C, 0X18, 0X08, 0X34, 0X40,
  0X83, 0X0D, 0X41, 0X1A, 0X6C, 0X18, 0X86, 0X33, 0X50, 0X83, 0X09, 0XC2,
  0X18, 0X7C, 0X1B, 0X02, 0X36, 0X20, 0XD1, 0X16, 0X96, 0XE6, 0X46, 0X84,
  0XAA, 0X08, 0X6B, 0XE8, 0XE9, 0X49, 0X8A, 0X68, 0X82, 0X50, 0X54, 0X13,
  0X84, 0XC2, 0XDA, 0X10, 0X10, 0X13, 0X84, 0XE2, 0XDA, 0X20, 0X4C, 0XD3,
  0X86, 0X85, 0X78, 0X03, 0X38, 0X88, 0X03, 0X39, 0X98, 0X83, 0X61, 0X0E,
  0X88, 0X38, 0XA0, 0X83, 0X0D, 0XC1, 0X30, 0X41, 0X28, 0XB0, 0X09, 0X02,
  0X21, 0X6D, 0X10, 0X26, 0X3C, 0XD8, 0XB0, 0X0C, 0X6F, 0X00, 0X07, 0X71,
  0X60, 0X07, 0X73, 0X30, 0XDC, 0XC1, 0X10, 0X07, 0X79, 0XB0, 0X41, 0XA8,
  0X03, 0X3D, 0X60, 0X32, 0X65, 0XF5, 0X45, 0X15, 0X26, 0X77, 0X56, 0X46,
  0X37, 0X41, 0X28, 0XB2, 0X0D, 0X0B, 0XC1, 0X07, 0X70, 0XD0, 0X07, 0X72,
  0X10, 0X07, 0XC3, 0X1D, 0X10, 0X71, 0X90, 0X07, 0X1B, 0X02, 0X3F, 0XD8,
  0X30, 0XEC, 0XC1, 0X1F, 0X00, 0X1B, 0X8A, 0X33, 0X70, 0X03, 0X50, 0XD8,
  0X00, 0X22, 0X62, 0X72, 0X61, 0X6E, 0X63, 0X68, 0X65, 0X73, 0X34, 0XCC,
  0XD8, 0XDE, 0XC2, 0XE8, 0XE6, 0X26, 0X08, 0XC4, 0XC4, 0X22, 0XCD, 0X6D,
  0X8E, 0X6E, 0X6E, 0X82, 0X40, 0X50, 0X34, 0XE6, 0XD2, 0XCE, 0XBE, 0XD8,
  0XC8, 0X68, 0XCC, 0XA5, 0X9D, 0X7D, 0XCD, 0XD1, 0X11, 0XA1, 0X2B, 0XC3,
  0XFB, 0X72, 0X7B, 0X93, 0X6B, 0X63, 0X51, 0X97, 0XE6, 0X46, 0X37, 0XB7,
  0XC1, 0X11, 0X05, 0X64, 0X14, 0X48, 0XA1, 0X14, 0X4C, 0XE1, 0X14, 0X10,
  0X54, 0X00, 0X83, 0X54, 0X18, 0X54, 0X81, 0XA9, 0XC2, 0XC6, 0X66, 0XD7,
  0XE6, 0X92, 0X46, 0X56, 0XE6, 0X46, 0X37, 0X25, 0X08, 0XAA, 0X90, 0XE1,
  0XB9, 0XD8, 0X95, 0XC9, 0XCD, 0XA5, 0XBD, 0XB9, 0X4D, 0X09, 0X88, 0X26,
  0X64, 0X78, 0X2E, 0X76, 0X61, 0X6C, 0X76, 0X65, 0X72, 0X53, 0X82, 0XA2,
  0X0E, 0X19, 0X9E, 0XCB, 0X1C, 0X5A, 0X18, 0X59, 0X99, 0X5C, 0XD3, 0X1B,
  0X59, 0X19, 0XDB, 0X94, 0X00, 0X29, 0X43, 0X86, 0XE7, 0X22, 0X57, 0X36,
  0XF7, 0X56, 0X27, 0X37, 0X56, 0X36, 0X37, 0X25, 0XD0, 0X2A, 0X91, 0XE1,
  0XB9, 0XD0, 0XE5, 0XC1, 0X95, 0X05, 0XB9, 0XB9, 0XBD, 0XD1, 0X85, 0XD1,
  0XA5, 0XBD, 0XB9, 0XCD, 0X4D, 0X11, 0XCA, 0X40, 0X0D, 0XEA, 0X90, 0XE1,
  0XB9, 0XD8, 0XA5, 0X95, 0XDD, 0X25, 0X91, 0X4D, 0XD1, 0X85, 0XD1, 0X95,
  0X4D, 0X09, 0XD8, 0XA0, 0X0E, 0X19, 0X9E, 0X4B, 0X99, 0X1B, 0X9D, 0X5C,
  0X1E, 0XD4, 0X5B, 0X9A, 0X1B, 0XDD, 0XDC, 0X94, 0X00, 0X14, 0XBA, 0X90,
  0XE1, 0XB9, 0X8C, 0XBD, 0XD5, 0XB9, 0XD1, 0X95, 0XC9, 0XCD, 0X4D, 0X09,
  0X54, 0X01, 0X00, 0X00, 0X79, 0X18, 0X00, 0X00, 0X51, 0X00, 0X00, 0X00,
  0X33, 0X08, 0X80, 0X1C, 0XC4, 0XE1, 0X1C, 0X66, 0X14, 0X01, 0X3D, 0X88,
  0X43, 0X38, 0X84, 0XC3, 0X8C, 0X42, 0X80, 0X07, 0X79, 0X78, 0X07, 0X73,
  0X98, 0X71, 0X0C, 0XE6, 0X00, 0X0F, 0XED, 0X10, 0X0E, 0XF4, 0X80, 0X0E,
  0X33, 0X0C, 0X42, 0X1E, 0XC2, 0XC1, 0X1D, 0XCE, 0XA1, 0X1C, 0X66, 0X30,
  0X05, 0X3D, 0X88, 0X43, 0X38, 0X84, 0X83, 0X1B, 0XCC, 0X03, 0X3D, 0XC8,
  0X43, 0X3D, 0X8C, 0X03, 0X3D, 0XCC, 0X78, 0X8C, 0X74, 0X70, 0X07, 0X7B,
  0X08, 0X07, 0X79, 0X48, 0X87, 0X70, 0X70, 0X07, 0X7A, 0X70, 0X03, 0X76,
  0X78, 0X87, 0X70, 0X20, 0X87, 0X19, 0XCC, 0X11, 0X0E, 0XEC, 0X90, 0X0E,
  0XE1, 0X30, 0X0F, 0X6E, 0X30, 0X0F, 0XE3, 0XF0, 0X0E, 0XF0, 0X50, 0X0E,
  0X33, 0X10, 0XC4, 0X1D, 0XDE, 0X21, 0X1C, 0XD8, 0X21, 0X1D, 0XC2, 0X61,
  0X1E, 0X66, 0X30, 0X89, 0X3B, 0XBC, 0X83, 0X3B, 0XD0, 0X43, 0X39, 0XB4,
  0X03, 0X3C, 0XBC, 0X83, 0X3C, 0X84, 0X03, 0X3B, 0XCC, 0XF0, 0X14, 0X76,
  0X60, 0X07, 0X7B, 0X68, 0X07, 0X37, 0X68, 0X87, 0X72, 0X68, 0X07, 0X37,
  0X80, 0X87, 0X70, 0X90, 0X87, 0X70, 0X60, 0X07, 0X76, 0X28, 0X07, 0X76,
  0XF8, 0X05, 0X76, 0X78, 0X87, 0X77, 0X80, 0X87, 0X5F, 0X08, 0X87, 0X71,
  0X18, 0X87, 0X72, 0X98, 0X87, 0X79, 0X98, 0X81, 0X2C, 0XEE, 0XF0, 0X0E,
  0XEE, 0XE0, 0X0E, 0XF5, 0XC0, 0X0E, 0XEC, 0X30, 0X03, 0X62, 0XC8, 0XA1,
  0X1C, 0XE4, 0XA1, 0X1C, 0XCC, 0XA1, 0X1C, 0XE4, 0XA1, 0X1C, 0XDC, 0X61,
  0X1C, 0XCA, 0X21, 0X1C, 0XC4, 0X81, 0X1D, 0XCA, 0X61, 0X06, 0XD6, 0X90,
  0X43, 0X39, 0XC8, 0X43, 0X39, 0X98, 0X43, 0X39, 0XC8, 0X43, 0X39, 0XB8,
  0XC3, 0X38, 0X94, 0X43, 0X38, 0X88, 0X03, 0X3B, 0X94, 0XC3, 0X2F, 0XBC,
  0X83, 0X3C, 0XFC, 0X82, 0X3B, 0XD4, 0X03, 0X3B, 0XB0, 0XC3, 0X0C, 0XC4,
  0X21, 0X07, 0X7C, 0X70, 0X03, 0X7A, 0X28, 0X87, 0X76, 0X80, 0X87, 0X19,
  0XD1, 0X43, 0X0E, 0XF8, 0XE0, 0X06, 0XE4, 0X20, 0X0E, 0XE7, 0XE0, 0X06,
  0XF6, 0X10, 0X0E, 0XF2, 0XC0, 0X0E, 0XE1, 0X90, 0X0F, 0XEF, 0X50, 0X0F,
  0XF4, 0X30, 0X83, 0X81, 0XC8, 0X01, 0X1F, 0XDC, 0X40, 0X1C, 0XE4, 0XA1,
  0X1C, 0XC2, 0X61, 0X1D, 0XDC, 0X40, 0X1C, 0XE4, 0X01, 0X00, 0X00, 0X00,
  0X71, 0X20, 0X00, 0X00, 0X1E, 0X00, 0X00, 0X00, 0X66, 0XB0, 0X0D, 0X97,
  0XEF, 0X3C, 0XBE, 0X10, 0X50, 0X45, 0X41, 0X44, 0XA5, 0X03, 0X0C, 0X25,
  0X61, 0X00, 0X02, 0XE6, 0X17, 0XB7, 0X6D, 0X07, 0XD2, 0X70, 0XF9, 0XCE,
  0XE3, 0X0B, 0X11, 0X01, 0X4C, 0X44, 0X08, 0X34, 0XC3, 0X42, 0XD8, 0X40,
  0X33, 0X5C, 0XBE, 0XF3, 0XF8, 0X03, 0X22, 0X09, 0X40, 0X34, 0X58, 0XC0,
  0X34, 0X5C, 0XBE, 0XF3, 0XF8, 0X8B, 0X03, 0X0C, 0X62, 0XF3, 0X50, 0X93,
  0X5F, 0XDC, 0XB6, 0X15, 0X40, 0XC3, 0XE5, 0X3B, 0X8F, 0X2F, 0X01, 0XCC,
  0XB3, 0X10, 0X7E, 0X71, 0XDB, 0X26, 0X50, 0X0D, 0X97, 0XEF, 0X3C, 0XBE,
  0X34, 0X39, 0X11, 0X81, 0X52, 0XD3, 0X43, 0X4D, 0X7E, 0X71, 0XDB, 0X46,
  0XF0, 0X0C, 0X97, 0XEF, 0X3C, 0X3E, 0XD5, 0X00, 0X11, 0XE6, 0X17, 0XB7,
  0X6D, 0X00, 0X04, 0X03, 0X20, 0X0D, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X48, 0X41, 0X53, 0X48, 0X14, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0XA1, 0X18, 0X1E, 0X97, 0X73, 0XAD, 0X1F, 0X66, 0X67, 0X82, 0X6A, 0X5A,
  0X4A, 0X54, 0XE9, 0X61, 0X44, 0X58, 0X49, 0X4C, 0X84, 0X08, 0X00, 0X00,
  0X60, 0X00, 0X00, 0X00, 0X21, 0X02, 0X00, 0X00, 0X44, 0X58, 0X49, 0X4C,
  0X00, 0X01, 0X00, 0X00, 0X10, 0X00, 0X00, 0X00, 0X6C, 0X08, 0X00, 0X00,
  0X42, 0X43, 0XC0, 0XDE, 0X21, 0X0C, 0X00, 0X00, 0X18, 0X02, 0X00, 0X00,
  0X0B, 0X82, 0X20, 0X00, 0X02, 0X00, 0X00, 0X00, 0X13, 0X00, 0X00, 0X00,
  0X07, 0X81, 0X23, 0X91, 0X41, 0XC8, 0X04, 0X49, 0X06, 0X10, 0X32, 0X39,
  0X92, 0X01, 0X84, 0X0C, 0X25, 0X05, 0X08, 0X19, 0X1E, 0X04, 0X8B, 0X62,
  0X80, 0X18, 0X45, 0X02, 0X42, 0X92, 0X0B, 0X42, 0XC4, 0X10, 0X32, 0X14,
  0X38, 0X08, 0X18, 0X4B, 0X0A, 0X32, 0X62, 0X88, 0X48, 0X90, 0X14, 0X20,
  0X43, 0X46, 0X88, 0XA5, 0X00, 0X19, 0X32, 0X42, 0XE4, 0X48, 0X0E, 0X90,
  0X11, 0X23, 0XC4, 0X50, 0X41, 0X51, 0X81, 0X8C, 0XE1, 0X83, 0XE5, 0X8A,
  0X04, 0X31, 0X46, 0X06, 0X51, 0X18, 0X00, 0X00, 0X08, 0X00, 0X00, 0X00,
  0X1B, 0X8C, 0XE0, 0XFF, 0XFF, 0XFF, 0XFF, 0X07, 0X40, 0X02, 0XA8, 0X0D,
  0X84, 0XF0, 0XFF, 0XFF, 0XFF, 0XFF, 0X03, 0X20, 0X6D, 0X30, 0X86, 0XFF,
  0XFF, 0XFF, 0XFF, 0X1F, 0X00, 0X09, 0XA8, 0X00, 0X49, 0X18, 0X00, 0X00,
  0X03, 0X00, 0X00, 0X00, 0X13, 0X82, 0X60, 0X42, 0X20, 0X4C, 0X08, 0X06,
  0X00, 0X00, 0X00, 0X00, 0X89, 0X20, 0X00, 0X00, 0X56, 0X00, 0X00, 0X00,
  0X32, 0X22, 0X88, 0X09, 0X20, 0X64, 0X85, 0X04, 0X13, 0X23, 0XA4, 0X84,
  0X04, 0X13, 0X23, 0XE3, 0X84, 0XA1, 0X90, 0X14, 0X12, 0X4C, 0X8C, 0X8C,
  0X0B, 0X84, 0XC4, 0X4C, 0X10, 0X94, 0XC1, 0X08, 0X40, 0X09, 0X00, 0X0A,
  0X66, 0X00, 0XE6, 0X08, 0XC0, 0X60, 0X8E, 0X00, 0X29, 0XC6, 0X40, 0X10,
  0X44, 0X41, 0X90, 0X51, 0X0C, 0X80, 0X20, 0X88, 0X62, 0X20, 0X64, 0X8E,
  0X20, 0X28, 0X03, 0X40, 0X28, 0XB4, 0X94, 0X61, 0X20, 0X06, 0X6A, 0X6E,
  0X1A, 0X2E, 0X7F, 0XC2, 0X1E, 0X42, 0XF2, 0X57, 0X42, 0X5A, 0X89, 0XC9,
  0X2F, 0X6E, 0X1B, 0X15, 0XC3, 0X30, 0X0C, 0X04, 0X15, 0XF7, 0X0C, 0X97,
  0X3F, 0X61, 0X0F, 0X21, 0XF9, 0X21, 0XD0, 0X0C, 0X0B, 0X81, 0X02, 0XA8,
  0X30, 0X0F, 0X11, 0X45, 0XC3, 0X30, 0X0C, 0X04, 0X41, 0X0C, 0X24, 0X1D,
  0X35, 0X5C, 0XFE, 0X84, 0X3D, 0X84, 0XE4, 0X73, 0X1B, 0X55, 0XAC, 0XC4,
  0XE4, 0X17, 0XB7, 0X8D, 0X88, 0X61, 0X18, 0X86, 0X42, 0X50, 0X44, 0X44,
  0X50, 0X55, 0X8C, 0X88, 0X28, 0X08, 0X42, 0XA1, 0X6B, 0X20, 0X60, 0X18,
  0X81, 0X18, 0X66, 0X6A, 0X83, 0X71, 0X60, 0X87, 0X70, 0X98, 0X87, 0X79,
  0X70, 0X03, 0X5A, 0X28, 0X07, 0X7C, 0XA0, 0X87, 0X7A, 0X90, 0X87, 0X72,
  0X90, 0X03, 0X52, 0XE0, 0X03, 0X7B, 0X28, 0X87, 0X71, 0XA0, 0X87, 0X77,
  0X90, 0X07, 0X3E, 0X30, 0X07, 0X76, 0X78, 0X87, 0X70, 0XA0, 0X07, 0X36,
  0X00, 0X03, 0X3A, 0XF0, 0X03, 0X30, 0XF0, 0X03, 0X3D, 0XD0, 0X83, 0X76,
  0X48, 0X07, 0X78, 0X98, 0X87, 0X5F, 0XA0, 0X87, 0X7C, 0X80, 0X87, 0X72,
  0X40, 0X01, 0X31, 0X93, 0X18, 0X8C, 0X03, 0X3B, 0X84, 0XC3, 0X3C, 0XCC,
  0X83, 0X1B, 0XD0, 0X42, 0X39, 0XE0, 0X03, 0X3D, 0XD4, 0X83, 0X3C, 0X94,
  0X83, 0X1C, 0X90, 0X02, 0X1F, 0XD8, 0X43, 0X39, 0X8C, 0X03, 0X3D, 0XBC,
  0X83, 0X3C, 0XF0, 0X81, 0X39, 0XB0, 0XC3, 0X3B, 0X84, 0X03, 0X3D, 0XB0,
  0X01, 0X18, 0XD0, 0X81, 0X1F, 0X80, 0X81, 0X1F, 0X20, 0X41, 0XDB, 0X88,
  0XBB, 0X4A, 0X9A, 0X22, 0X4A, 0X98, 0XFC, 0X14, 0X98, 0X26, 0X22, 0X6A,
  0XDC, 0X06, 0X29, 0X9C, 0X88, 0X41, 0X81, 0X76, 0XC7, 0X03, 0X4C, 0X13,
  0X11, 0X35, 0X28, 0XF0, 0XE8, 0XBB, 0X49, 0X9A, 0X22, 0X4A, 0X98, 0X7C,
  0X16, 0X60, 0X9E, 0X85, 0X88, 0XD8, 0X09, 0X98, 0X08, 0X14, 0X10, 0X14,
  0XA6, 0X02, 0X31, 0X05, 0X00, 0X00, 0X00, 0X00, 0X13, 0X14, 0X72, 0XC0,
  0X87, 0X74, 0X60, 0X87, 0X36, 0X68, 0X87, 0X79, 0X68, 0X03, 0X72, 0XC0,
  0X87, 0X0D, 0XAF, 0X50, 0X0E, 0X6D, 0XD0, 0X0E, 0X7A, 0X50, 0X0E, 0X6D,
  0X00, 0X0F, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D,
  0X90, 0X0E, 0X71, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X78,
  0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D, 0X90, 0X0E, 0X71, 0X60, 0X07, 0X7A,
  0X30, 0X07, 0X72, 0XD0, 0X06, 0XE9, 0X30, 0X07, 0X72, 0XA0, 0X07, 0X73,
  0X20, 0X07, 0X6D, 0X90, 0X0E, 0X76, 0X40, 0X07, 0X7A, 0X60, 0X07, 0X74,
  0XD0, 0X06, 0XE6, 0X10, 0X07, 0X76, 0XA0, 0X07, 0X73, 0X20, 0X07, 0X6D,
  0X60, 0X0E, 0X73, 0X20, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XD0, 0X06, 0XE6,
  0X60, 0X07, 0X74, 0XA0, 0X07, 0X76, 0X40, 0X07, 0X6D, 0XE0, 0X0E, 0X78,
  0XA0, 0X07, 0X71, 0X60, 0X07, 0X7A, 0X30, 0X07, 0X72, 0XA0, 0X07, 0X76,
  0X40, 0X07, 0X43, 0X9E, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X86, 0X3C, 0X06, 0X10, 0X00, 0X01, 0X00, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X0C, 0X79, 0X10, 0X20, 0X00, 0X04, 0X00, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X18, 0XF2, 0X2C, 0X40, 0X00, 0X08, 0X00,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X30, 0XE4, 0X69, 0X80, 0X00, 0X08,
  0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X60, 0XC8, 0X23, 0X01, 0X01,
  0X30, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0XC0, 0X90, 0XA7, 0X02,
  0X02, 0X60, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X80, 0X21, 0XCF,
  0X05, 0X04, 0XC0, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00, 0X59,
  0X20, 0X00, 0X00, 0X00, 0X10, 0X00, 0X00, 0X00, 0X32, 0X1E, 0X98, 0X14,
  0X19, 0X11, 0X4C, 0X90, 0X8C, 0X09, 0X26, 0X47, 0XC6, 0X04, 0X43, 0X22,
  0X4A, 0X60, 0X04, 0XA0, 0X28, 0X8A, 0XA1, 0X08, 0X4A, 0XA2, 0X0C, 0X0A,
  0XA4, 0X3C, 0XA8, 0X28, 0X89, 0X11, 0X80, 0X22, 0X28, 0X84, 0X02, 0XA1,
  0X6E, 0X06, 0X80, 0XC0, 0X19, 0X00, 0X12, 0X67, 0X00, 0X68, 0X1C, 0X4B,
  0X41, 0X88, 0XE7, 0X01, 0X80, 0X40, 0X20, 0X10, 0X00, 0X00, 0X00, 0X00,
  0X79, 0X18, 0X00, 0X00, 0X60, 0X00, 0X00, 0X00, 0X1A, 0X03, 0X4C, 0X90,
  0X46, 0X02, 0X13, 0XC4, 0X8F, 0X0C, 0X6F, 0XEC, 0XED, 0X4D, 0X0C, 0X24,
  0XC6, 0X25, 0X06, 0XC6, 0X45, 0XC6, 0X26, 0X26, 0XC6, 0X25, 0X26, 0X07,
  0X04, 0X45, 0XCC, 0X26, 0X8C, 0X46, 0X46, 0X06, 0XC7, 0X2C, 0X27, 0X65,
  0X43, 0X10, 0X4C, 0X10, 0X08, 0X64, 0X82, 0X40, 0X24, 0X1B, 0X84, 0X81,
  0X98, 0X20, 0X10, 0XCA, 0X06, 0X61, 0X30, 0X28, 0XC0, 0XCD, 0X4D, 0X10,
  0X88, 0X65, 0XC3, 0X80, 0X24, 0XC4, 0X04, 0XA1, 0XB3, 0X08, 0X4C, 0X10,
  0X08, 0X66, 0X82, 0X40, 0X34, 0X1B, 0X04, 0XC2, 0XD9, 0X90, 0X10, 0X0B,
  0XD3, 0X10, 0X43, 0X43, 0X3C, 0X1B, 0X02, 0X68, 0X82, 0X00, 0X06, 0XD7,
  0X04, 0X81, 0X70, 0X26, 0X08, 0XC4, 0XB3, 0X01, 0X21, 0X24, 0X66, 0X22,
  0X06, 0X0A, 0XD8, 0X10, 0X54, 0X13, 0X04, 0X31, 0XC0, 0X36, 0X20, 0XC4,
  0XC5, 0X34, 0XC4, 0X40, 0X00, 0X1B, 0X02, 0X6C, 0X03, 0X11, 0X01, 0X56,
  0X36, 0X41, 0X18, 0X83, 0X6C, 0X43, 0XB0, 0X4D, 0X10, 0X04, 0X80, 0X44,
  0X5B, 0X58, 0X9A, 0X1B, 0X11, 0XAA, 0X22, 0XAC, 0XA1, 0XA7, 0X27, 0X29,
  0XA2, 0X09, 0X42, 0X11, 0X4D, 0X10, 0X0A, 0X69, 0X43, 0X40, 0X4C, 0X10,
  0X8A, 0X69, 0X83, 0X30, 0X4D, 0X1B, 0X16, 0XE2, 0X03, 0X83, 0X30, 0X10,
  0X83, 0X31, 0X18, 0XC6, 0X80, 0X08, 0X03, 0X32, 0XD8, 0X10, 0X0C, 0X13,
  0X84, 0X82, 0X9A, 0X20, 0X10, 0XD0, 0X06, 0X61, 0X42, 0X83, 0X0D, 0XCB,
  0XF0, 0X81, 0X41, 0X18, 0X98, 0XC1, 0X18, 0X0C, 0X67, 0X30, 0X84, 0X41,
  0X1A, 0X6C, 0X10, 0XCA, 0X40, 0X0D, 0X98, 0X4C, 0X59, 0X7D, 0X51, 0X85,
  0XC9, 0X9D, 0X95, 0XD1, 0X4D, 0X10, 0X8A, 0X6A, 0XC3, 0X42, 0XB0, 0X01,
  0X18, 0XB4, 0X81, 0X18, 0X84, 0XC1, 0X70, 0X06, 0X44, 0X18, 0XA4, 0XC1,
  0X86, 0XC0, 0X0D, 0X36, 0X0C, 0X6B, 0XF0, 0X06, 0XC0, 0X86, 0XA2, 0XF3,
  0XE0, 0X40, 0X03, 0XAA, 0XB0, 0XB1, 0XD9, 0XB5, 0XB9, 0XA4, 0X91, 0X95,
  0XB9, 0XD1, 0X4D, 0X09, 0X82, 0X2A, 0X64, 0X78, 0X2E, 0X76, 0X65, 0X72,
  0X73, 0X69, 0X6F, 0X6E, 0X53, 0X02, 0XA2, 0X09, 0X19, 0X9E, 0X8B, 0X5D,
  0X18, 0X9B, 0X5D, 0X99, 0XDC, 0X94, 0XC0, 0XA8, 0X43, 0X86, 0XE7, 0X32,
  0X87, 0X16, 0X46, 0X56, 0X26, 0XD7, 0XF4, 0X46, 0X56, 0XC6, 0X36, 0X25,
  0X48, 0XCA, 0X90, 0XE1, 0XB9, 0XC8, 0X95, 0XCD, 0XBD, 0XD5, 0XC9, 0X8D,
  0X95, 0XCD, 0X4D, 0X09, 0XB2, 0X3A, 0X64, 0X78, 0X2E, 0X76, 0X69, 0X65,
  0X77, 0X49, 0X64, 0X53, 0X74, 0X61, 0X74, 0X65, 0X53, 0X82, 0XAD, 0X0E,
  0X19, 0X9E, 0X4B, 0X99, 0X1B, 0X9D, 0X5C, 0X1E, 0XD4, 0X5B, 0X9A, 0X1B,
  0XDD, 0XDC, 0X94, 0X00, 0X0E, 0X00, 0X00, 0X00, 0X79, 0X18, 0X00, 0X00,
  0X51, 0X00, 0X00, 0X00, 0X33, 0X08, 0X80, 0X1C, 0XC4, 0XE1, 0X1C, 0X66,
  0X14, 0X01, 0X3D, 0X88, 0X43, 0X38, 0X84, 0XC3, 0X8C, 0X42, 0X80, 0X07,
  0X79, 0X78, 0X07, 0X73, 0X98, 0X71, 0X0C, 0XE6, 0X00, 0X0F, 0XED, 0X10,
  0X0E, 0XF4, 0X80, 0X0E, 0X33, 0X0C, 0X42, 0X1E, 0XC2, 0XC1, 0X1D, 0XCE,
  0XA1, 0X1C, 0X66, 0X30, 0X05, 0X3D, 0X88, 0X43, 0X38, 0X84, 0X83, 0X1B,
  0XCC, 0X03, 0X3D, 0XC8, 0X43, 0X3D, 0X8C, 0X03, 0X3D, 0XCC, 0X78, 0X8C,
  0X74, 0X70, 0X07, 0X7B, 0X08, 0X07, 0X79, 0X48, 0X87, 0X70, 0X70, 0X07,
  0X7A, 0X70, 0X03, 0X76, 0X78, 0X87, 0X70, 0X20, 0X87, 0X19, 0XCC, 0X11,
  0X0E, 0XEC, 0X90, 0X0E, 0XE1, 0X30, 0X0F, 0X6E, 0X30, 0X0F, 0XE3, 0XF0,
  0X0E, 0XF0, 0X50, 0X0E, 0X33, 0X10, 0XC4, 0X1D, 0XDE, 0X21, 0X1C, 0XD8,
  0X21, 0X1D, 0XC2, 0X61, 0X1E, 0X66, 0X30, 0X89, 0X3B, 0XBC, 0X83, 0X3B,
  0XD0, 0X43, 0X39, 0XB4, 0X03, 0X3C, 0XBC, 0X83, 0X3C, 0X84, 0X03, 0X3B,
  0XCC, 0XF0, 0X14, 0X76, 0X60, 0X07, 0X7B, 0X68, 0X07, 0X37, 0X68, 0X87,
  0X72, 0X68, 0X07, 0X37, 0X80, 0X87, 0X70, 0X90, 0X87, 0X70, 0X60, 0X07,
  0X76, 0X28, 0X07, 0X76, 0XF8, 0X05, 0X76, 0X78, 0X87, 0X77, 0X80, 0X87,
  0X5F, 0X08, 0X87, 0X71, 0X18, 0X87, 0X72, 0X98, 0X87, 0X79, 0X98, 0X81,
  0X2C, 0XEE, 0XF0, 0X0E, 0XEE, 0XE0, 0X0E, 0XF5, 0XC0, 0X0E, 0XEC, 0X30,
  0X03, 0X62, 0XC8, 0XA1, 0X1C, 0XE4, 0XA1, 0X1C, 0XCC, 0XA1, 0X1C, 0XE4,
  0XA1, 0X1C, 0XDC, 0X61, 0X1C, 0XCA, 0X21, 0X1C, 0XC4, 0X81, 0X1D, 0XCA,
  0X61, 0X06, 0XD6, 0X90, 0X43, 0X39, 0XC8, 0X43, 0X39, 0X98, 0X43, 0X39,
  0XC8, 0X43, 0X39, 0XB8, 0XC3, 0X38, 0X94, 0X43, 0X38, 0X88, 0X03, 0X3B,
  0X94, 0XC3, 0X2F, 0XBC, 0X83, 0X3C, 0XFC, 0X82, 0X3B, 0XD4, 0X03, 0X3B,
  0XB0, 0XC3, 0X0C, 0XC4, 0X21, 0X07, 0X7C, 0X70, 0X03, 0X7A, 0X28, 0X87,
  0X76, 0X80, 0X87, 0X19, 0XD1, 0X43, 0X0E, 0XF8, 0XE0, 0X06, 0XE4, 0X20,
  0X0E, 0XE7, 0XE0, 0X06, 0XF6, 0X10, 0X0E, 0XF2, 0XC0, 0X0E, 0XE1, 0X90,
  0X0F, 0XEF, 0X50, 0X0F, 0XF4, 0X30, 0X83, 0X81, 0XC8, 0X01, 0X1F, 0XDC,
  0X40, 0X1C, 0XE4, 0XA1, 0X1C, 0XC2, 0X61, 0X1D, 0XDC, 0X40, 0X1C, 0XE4,
  0X01, 0X00, 0X00, 0X00, 0X71, 0X20, 0X00, 0X00, 0X1E, 0X00, 0X00, 0X00,
  0X66, 0XB0, 0X0D, 0X97, 0XEF, 0X3C, 0XBE, 0X10, 0X50, 0X45, 0X41, 0X44,
  0XA5, 0X03, 0X0C, 0X25, 0X61, 0X00, 0X02, 0XE6, 0X17, 0XB7, 0X6D, 0X07,
  0XD2, 0X70, 0XF9, 0XCE, 0XE3, 0X0B, 0X11, 0X01, 0X4C, 0X44, 0X08, 0X34,
  0XC3, 0X42, 0XD8, 0X40, 0X33, 0X5C, 0XBE, 0XF3, 0XF8, 0X03, 0X22, 0X09,
  0X40, 0X34, 0X58, 0XC0, 0X34, 0X5C, 0XBE, 0XF3, 0XF8, 0X8B, 0X03, 0X0C,
  0X62, 0XF3, 0X50, 0X93, 0X5F, 0XDC, 0XB6, 0X15, 0X40, 0XC3, 0XE5, 0X3B,
  0X8F, 0X2F, 0X01, 0XCC, 0XB3, 0X10, 0X7E, 0X71, 0XDB, 0X26, 0X50, 0X0D,
  0X97, 0XEF, 0X3C, 0XBE, 0X34, 0X39, 0X11, 0X81, 0X52, 0XD3, 0X43, 0X4D,
  0X7E, 0X71, 0XDB, 0X46, 0XF0, 0X0C, 0X97, 0XEF, 0X3C, 0X3E, 0XD5, 0X00,
  0X11, 0XE6, 0X17, 0XB7, 0X6D, 0X00, 0X04, 0X03, 0X20, 0X0D, 0X00, 0X00,
  0X61, 0X20, 0X00, 0X00, 0X74, 0X00, 0X00, 0X00, 0X13, 0X04, 0X4A, 0X2C,
  0X10, 0X00, 0X00, 0X00, 0X0A, 0X00, 0X00, 0X00, 0XA4, 0XD4, 0XC0, 0X08,
  0X00, 0X15, 0X25, 0X40, 0XC4, 0X0C, 0X40, 0X21, 0X94, 0X42, 0XC9, 0X95,
  0X4D, 0XD9, 0X15, 0X69, 0X40, 0XE1, 0X51, 0X51, 0X06, 0X34, 0X8C, 0X00,
  0X8C, 0X11, 0X80, 0X20, 0X08, 0XC2, 0XDF, 0X0C, 0X00, 0X00, 0X00, 0X00,
  0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X70, 0X89, 0X41, 0X72, 0X81, 0X01,
  0X18, 0X38, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X70, 0X8D, 0X81, 0X52,
  0X84, 0X41, 0X18, 0X3C, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X70, 0X91,
  0XC1, 0X82, 0X89, 0X81, 0X18, 0X40, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60,
  0X60, 0XAC, 0X81, 0X43, 0X06, 0X63, 0XA0, 0X3D, 0X23, 0X06, 0X09, 0X00,
  0X82, 0X60, 0X60, 0XB0, 0XC1, 0X53, 0X06, 0X64, 0X10, 0X41, 0X23, 0X06,
  0X09, 0X00, 0X82, 0X60, 0X60, 0XB4, 0X01, 0X64, 0X06, 0X65, 0XB0, 0X45,
  0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X60, 0XB8, 0X41, 0X74, 0X06, 0X66,
  0XA0, 0X48, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X60, 0XBC, 0X81, 0X74,
  0X06, 0X67, 0XE0, 0X4D, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60, 0X60, 0XC0,
  0XC1, 0X84, 0X06, 0X68, 0X50, 0X51, 0X23, 0X06, 0X07, 0X00, 0X82, 0X60,
  0X50, 0XB1, 0X01, 0X74, 0XA4, 0XC1, 0X68, 0X42, 0X00, 0X8C, 0X26, 0X08,
  0XC1, 0X68, 0XC2, 0X20, 0X0C, 0X47, 0X04, 0X8F, 0XF0, 0X8D, 0X26, 0X14,
  0XC3, 0X70, 0X44, 0X10, 0X09, 0XDF, 0X2C, 0X83, 0X10, 0X0C, 0XC3, 0X11,
  0XC9, 0X44, 0X7C, 0XC3, 0X11, 0XCA, 0X31, 0X7C, 0X25, 0X04, 0X3B, 0XCB,
  0X40, 0X08, 0XC1, 0X2C, 0X43, 0X31, 0X10, 0XC3, 0X11, 0X8B, 0X45, 0X7C,
  0XC3, 0X11, 0X4C, 0X32, 0X7C, 0X25, 0X04, 0X3B, 0XCB, 0X40, 0X14, 0XC1,
  0X88, 0X81, 0X01, 0X80, 0X20, 0X18, 0X2C, 0X7C, 0XC0, 0X95, 0XC1, 0X2C,
  0X41, 0X31, 0XCB, 0X60, 0X1C, 0X89, 0X3D, 0X0C, 0X7D, 0X46, 0X0C, 0X0C,
  0X00, 0X04, 0XC1, 0XA0, 0XE1, 0X83, 0X2F, 0XB0, 0XC0, 0X91, 0X8F, 0X49,
  0X41, 0X7C, 0X66, 0X09, 0X8E, 0X81, 0X8A, 0X41, 0X30, 0XCC, 0XA0, 0X98,
  0X65, 0X40, 0X12, 0XC6, 0X26, 0X88, 0X3E, 0X23, 0X06, 0X06, 0X00, 0X82,
  0X60, 0XD0, 0X84, 0X02, 0X19, 0X04, 0X16, 0X48, 0XF2, 0X31, 0X2B, 0X88,
  0XCF, 0X2C, 0X41, 0X32, 0X50, 0X31, 0X08, 0X88, 0X1B, 0X1C, 0X66, 0X58,
  0XF4, 0X31, 0XC1, 0XA2, 0XCF, 0X88, 0XC1, 0X03, 0X80, 0X20, 0X18, 0X48,
  0XA6, 0X70, 0X06, 0X62, 0X10, 0X06, 0X42, 0X30, 0X06, 0X63, 0X20, 0X0A,
  0XA2, 0XE0, 0X06, 0X63, 0X30, 0X9A, 0X10, 0X00, 0XA3, 0X09, 0X42, 0X30,
  0X9A, 0X30, 0X08, 0XA3, 0X09, 0XC4, 0X60, 0X04, 0X19, 0XC8, 0XC7, 0X08,
  0X32, 0X90, 0X8F, 0X11, 0X64, 0X20, 0X1F, 0X23, 0XC8, 0X40, 0X3E, 0X23,
  0X06, 0X09, 0X00, 0X82, 0X60, 0X80, 0XC8, 0X42, 0X1D, 0XAC, 0XC2, 0X2A,
  0X88, 0X02, 0X31, 0X62, 0X90, 0X00, 0X20, 0X08, 0X06, 0X88, 0X2C, 0XD4,
  0XC1, 0X2A, 0XAC, 0X02, 0X1E, 0X0C, 0X23, 0X06, 0X09, 0X00, 0X82, 0X60,
  0X80, 0XC8, 0X42, 0X1D, 0XAC, 0XC2, 0X2A, 0X84, 0X82, 0X30, 0X62, 0X90,
  0X00, 0X20, 0X08, 0X06, 0X88, 0X2C, 0XD4, 0XC1, 0X2A, 0XAC, 0XC2, 0X1B,
  0X04, 0X08, 0X00, 0X00, 0X00, 0X00, 0X00, 0X00,
};
static const size_t _shader_pattern_frag_dxil_len = sizeof(_shader_pattern_frag_dxil);

// pattern.frag.msl: SHA-256 1f6dfe47c2d725da098835f91459d9644c9ea5a9f1ab5f2e9564bdd6ce6015d7
static const Uint8 _shader_pattern_frag_msl[] = {
  0X23, 0X69, 0X6E, 0X63, 0X6C, 0X75, 0X64, 0X65, 0X20, 0X3C, 0X6D, 0X65,
  0X74, 0X61, 0X6C, 0X5F, 0X73, 0X74, 0X64, 0X6C, 0X69, 0X62, 0X3E, 0X0A,
  0X23, 0X69, 0X6E, 0X63, 0X6C, 0X75, 0X64, 0X65, 0X20, 0X3C, 0X73, 0X69,
  0X6D, 0X64, 0X2F, 0X73, 0X69, 0X6D, 0X64, 0X2E, 0X68, 0X3E, 0X0A, 0X0A,
  0X75, 0X73, 0X69, 0X6E, 0X67, 0X20, 0X6E, 0X61, 0X6D, 0X65, 0X73, 0X70,
  0X61, 0X63, 0X65, 0X20, 0X6D, 0X65, 0X74, 0X61, 0X6C, 0X3B, 0X0A, 0X0A,
  0X73, 0X74, 0X72, 0X75, 0X63, 0X74, 0X20, 0X50, 0X61, 0X74, 0X74, 0X65,
  0X72, 0X6E, 0X55, 0X6E, 0X69, 0X66, 0X6F, 0X72, 0X6D, 0X0A, 0X7B, 0X0A,
  0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74, 0X34, 0X20, 0X69,
  0X6D, 0X61, 0X67, 0X65, 0X5F, 0X61, 0X6E, 0X64, 0X5F, 0X72, 0X65, 0X70,
  0X65, 0X61, 0X74, 0X3B, 0X0A, 0X7D, 0X3B, 0X0A, 0X0A, 0X73, 0X74, 0X72,
  0X75, 0X63, 0X74, 0X20, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X69, 0X6E,
  0X0A, 0X7B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74,
  0X32, 0X20, 0X70, 0X61, 0X74, 0X74, 0X65, 0X72, 0X6E, 0X5F, 0X63, 0X6F,
  0X6F, 0X72, 0X64, 0X20, 0X5B, 0X5B, 0X75, 0X73, 0X65, 0X72, 0X28, 0X6C,
  0X6F, 0X63, 0X6E, 0X30, 0X29, 0X5D, 0X5D, 0X3B, 0X0A, 0X20, 0X20, 0X20,
  0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74, 0X34, 0X20, 0X76, 0X65, 0X72, 0X74,
  0X65, 0X78, 0X5F, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X20, 0X5B, 0X5B, 0X75,
  0X73, 0X65, 0X72, 0X28, 0X6C, 0X6F, 0X63, 0X6E, 0X31, 0X29, 0X5D, 0X5D,
  0X3B, 0X0A, 0X7D, 0X3B, 0X0A, 0X0A, 0X73, 0X74, 0X72, 0X75, 0X63, 0X74,
  0X20, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X6F, 0X75, 0X74, 0X0A, 0X7B,
  0X0A, 0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74, 0X34, 0X20,
  0X66, 0X72, 0X61, 0X67, 0X5F, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X20, 0X5B,
  0X5B, 0X63, 0X6F, 0X6C, 0X6F, 0X72, 0X28, 0X30, 0X29, 0X5D, 0X5D, 0X3B,
  0X0A, 0X7D, 0X3B, 0X0A, 0X0A, 0X66, 0X72, 0X61, 0X67, 0X6D, 0X65, 0X6E,
  0X74, 0X20, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X6F, 0X75, 0X74, 0X20,
  0X6D, 0X61, 0X69, 0X6E, 0X30, 0X28, 0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F,
  0X69, 0X6E, 0X20, 0X69, 0X6E, 0X70, 0X75, 0X74, 0X20, 0X5B, 0X5B, 0X73,
  0X74, 0X61, 0X67, 0X65, 0X5F, 0X69, 0X6E, 0X5D, 0X5D, 0X2C, 0X0A, 0X20,
  0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20,
  0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20,
  0X74, 0X65, 0X78, 0X74, 0X75, 0X72, 0X65, 0X32, 0X64, 0X3C, 0X66, 0X6C,
  0X6F, 0X61, 0X74, 0X3E, 0X20, 0X74, 0X65, 0X78, 0X30, 0X20, 0X5B, 0X5B,
  0X74, 0X65, 0X78, 0X74, 0X75, 0X72, 0X65, 0X28, 0X30, 0X29, 0X5D, 0X5D,
  0X2C, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20,
  0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20,
  0X20, 0X20, 0X20, 0X73, 0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X20, 0X73,
  0X61, 0X6D, 0X70, 0X6C, 0X65, 0X72, 0X30, 0X20, 0X5B, 0X5B, 0X73, 0X61,
  0X6D, 0X70, 0X6C, 0X65, 0X72, 0X28, 0X30, 0X29, 0X5D, 0X5D, 0X2C, 0X0A,
  0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20,
  0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20,
  0X20, 0X63, 0X6F, 0X6E, 0X73, 0X74, 0X61, 0X6E, 0X74, 0X20, 0X50, 0X61,
  0X74, 0X74, 0X65, 0X72, 0X6E, 0X55, 0X6E, 0X69, 0X66, 0X6F, 0X72, 0X6D,
  0X20, 0X26, 0X70, 0X61, 0X74, 0X74, 0X65, 0X72, 0X6E, 0X20, 0X5B, 0X5B,
  0X62, 0X75, 0X66, 0X66, 0X65, 0X72, 0X28, 0X30, 0X29, 0X5D, 0X5D, 0X29,
  0X0A, 0X7B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61, 0X74,
  0X32, 0X20, 0X73, 0X69, 0X7A, 0X65, 0X20, 0X3D, 0X20, 0X70, 0X61, 0X74,
  0X74, 0X65, 0X72, 0X6E, 0X2E, 0X69, 0X6D, 0X61, 0X67, 0X65, 0X5F, 0X61,
  0X6E, 0X64, 0X5F, 0X72, 0X65, 0X70, 0X65, 0X61, 0X74, 0X2E, 0X78, 0X79,
  0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X62, 0X6F, 0X6F, 0X6C, 0X20, 0X72,
  0X65, 0X70, 0X65, 0X61, 0X74, 0X5F, 0X78, 0X20, 0X3D, 0X20, 0X70, 0X61,
  0X74, 0X74, 0X65, 0X72, 0X6E, 0X2E, 0X69, 0X6D, 0X61, 0X67, 0X65, 0X5F,
  0X61, 0X6E, 0X64, 0X5F, 0X72, 0X65, 0X70, 0X65, 0X61, 0X74, 0X2E, 0X7A,
  0X20, 0X3E, 0X20, 0X30, 0X2E, 0X35, 0X66, 0X3B, 0X0A, 0X20, 0X20, 0X20,
  0X20, 0X62, 0X6F, 0X6F, 0X6C, 0X20, 0X72, 0X65, 0X70, 0X65, 0X61, 0X74,
  0X5F, 0X79, 0X20, 0X3D, 0X20, 0X70, 0X61, 0X74, 0X74, 0X65, 0X72, 0X6E,
  0X2E, 0X69, 0X6D, 0X61, 0X67, 0X65, 0X5F, 0X61, 0X6E, 0X64, 0X5F, 0X72,
  0X65, 0X70, 0X65, 0X61, 0X74, 0X2E, 0X77, 0X20, 0X3E, 0X20, 0X30, 0X2E,
  0X35, 0X66, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X66, 0X6C, 0X6F, 0X61,
  0X74, 0X32, 0X20, 0X63, 0X6F, 0X6F, 0X72, 0X64, 0X20, 0X3D, 0X20, 0X69,
  0X6E, 0X70, 0X75, 0X74, 0X2E, 0X70, 0X61, 0X74, 0X74, 0X65, 0X72, 0X6E,
  0X5F, 0X63, 0X6F, 0X6F, 0X72, 0X64, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20,
  0X69, 0X66, 0X20, 0X28, 0X28, 0X21, 0X72, 0X65, 0X70, 0X65, 0X61, 0X74,
  0X5F, 0X78, 0X20, 0X26, 0X26, 0X20, 0X28, 0X63, 0X6F, 0X6F, 0X72, 0X64,
  0X2E, 0X78, 0X20, 0X3C, 0X20, 0X30, 0X2E, 0X30, 0X66, 0X20, 0X7C, 0X7C,
  0X20, 0X63, 0X6F, 0X6F, 0X72, 0X64, 0X2E, 0X78, 0X20, 0X3E, 0X3D, 0X20,
  0X73, 0X69, 0X7A, 0X65, 0X2E, 0X78, 0X29, 0X29, 0X20, 0X7C, 0X7C, 0X0A,
  0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X28, 0X21, 0X72, 0X65,
  0X70, 0X65, 0X61, 0X74, 0X5F, 0X79, 0X20, 0X26, 0X26, 0X20, 0X28, 0X63,
  0X6F, 0X6F, 0X72, 0X64, 0X2E, 0X79, 0X20, 0X3C, 0X20, 0X30, 0X2E, 0X30,
  0X66, 0X20, 0X7C, 0X7C, 0X20, 0X63, 0X6F, 0X6F, 0X72, 0X64, 0X2E, 0X79,
  0X20, 0X3E, 0X3D, 0X20, 0X73, 0X69, 0X7A, 0X65, 0X2E, 0X79, 0X29, 0X29,
  0X29, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X64, 0X69,
  0X73, 0X63, 0X61, 0X72, 0X64, 0X5F, 0X66, 0X72, 0X61, 0X67, 0X6D, 0X65,
  0X6E, 0X74, 0X28, 0X29, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X69, 0X66,
  0X20, 0X28, 0X72, 0X65, 0X70, 0X65, 0X61, 0X74, 0X5F, 0X78, 0X29, 0X20,
  0X7B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X20, 0X63, 0X6F,
  0X6F, 0X72, 0X64, 0X2E, 0X78, 0X20, 0X2D, 0X3D, 0X20, 0X73, 0X69, 0X7A,
  0X65, 0X2E, 0X78, 0X20, 0X2A, 0X20, 0X66, 0X6C, 0X6F, 0X6F, 0X72, 0X28,
  0X63, 0X6F, 0X6F, 0X72, 0X64, 0X2E, 0X78, 0X20, 0X2F, 0X20, 0X73, 0X69,
  0X7A, 0X65, 0X2E, 0X78, 0X29, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X7D,
  0X0A, 0X20, 0X20, 0X20, 0X20, 0X69, 0X66, 0X20, 0X28, 0X72, 0X65, 0X70,
  0X65, 0X61, 0X74, 0X5F, 0X79, 0X29, 0X20, 0X7B, 0X0A, 0X20, 0X20, 0X20,
  0X20, 0X20, 0X20, 0X20, 0X20, 0X63, 0X6F, 0X6F, 0X72, 0X64, 0X2E, 0X79,
  0X20, 0X2D, 0X3D, 0X20, 0X73, 0X69, 0X7A, 0X65, 0X2E, 0X79, 0X20, 0X2A,
  0X20, 0X66, 0X6C, 0X6F, 0X6F, 0X72, 0X28, 0X63, 0X6F, 0X6F, 0X72, 0X64,
  0X2E, 0X79, 0X20, 0X2F, 0X20, 0X73, 0X69, 0X7A, 0X65, 0X2E, 0X79, 0X29,
  0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X7D, 0X0A, 0X20, 0X20, 0X20, 0X20,
  0X6D, 0X61, 0X69, 0X6E, 0X30, 0X5F, 0X6F, 0X75, 0X74, 0X20, 0X6F, 0X75,
  0X74, 0X70, 0X75, 0X74, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X6F, 0X75,
  0X74, 0X70, 0X75, 0X74, 0X2E, 0X66, 0X72, 0X61, 0X67, 0X5F, 0X63, 0X6F,
  0X6C, 0X6F, 0X72, 0X20, 0X3D, 0X20, 0X74, 0X65, 0X78, 0X30, 0X2E, 0X73,
  0X61, 0X6D, 0X70, 0X6C, 0X65, 0X28, 0X73, 0X61, 0X6D, 0X70, 0X6C, 0X65,
  0X72, 0X30, 0X2C, 0X20, 0X63, 0X6F, 0X6F, 0X72, 0X64, 0X20, 0X2F, 0X20,
  0X73, 0X69, 0X7A, 0X65, 0X29, 0X20, 0X2A, 0X20, 0X69, 0X6E, 0X70, 0X75,
  0X74, 0X2E, 0X76, 0X65, 0X72, 0X74, 0X65, 0X78, 0X5F, 0X63, 0X6F, 0X6C,
  0X6F, 0X72, 0X3B, 0X0A, 0X20, 0X20, 0X20, 0X20, 0X72, 0X65, 0X74, 0X75,
  0X72, 0X6E, 0X20, 0X6F, 0X75, 0X74, 0X70, 0X75, 0X74, 0X3B, 0X0A, 0X7D,
  0X0A,
};
static const size_t _shader_pattern_frag_msl_len = sizeof(_shader_pattern_frag_msl);
// SDL_GP_PATTERN_SHADERS_END

#define _SDL_GP_VERTICES_MAX 65536
#define _SDL_GP_COMMANDS_MAX 16384
#define _SDL_GP_MOVE_VERTICES_MAX 96

typedef struct _SDL_GPRegion
{
  float x1, y1, x2, y2;
} _SDL_GPRegion;

typedef enum
{
  _SDL_GP_COMMAND_NONE = 0,
  _SDL_GP_COMMAND_DRAW,
  _SDL_GP_COMMAND_VIEWPORT,
  _SDL_GP_COMMAND_SCISSOR
} _SDL_GPCommandType;

typedef struct _SDL_GPDrawArgs
{
  _SDL_GPRegion region;
  SDL_GPPipeline pipeline;
  SDL_GPTextureUniform texture;
  Uint32 uniform_index;
  Uint32 vertex_index;
  Uint32 vertices_count;
} _SDL_GPDrawArgs;

typedef union _SDL_GPCommandArgs
{
  _SDL_GPDrawArgs draw;
  SDL_GPIRect viewport;
  SDL_GPIRect scissor;
} _SDL_GPCommandArgs;

typedef struct _SDL_GPCommand
{
  _SDL_GPCommandType cmd;
  _SDL_GPCommandArgs args;
} _SDL_GPCommand;

typedef struct _SDL_GP
{
  Uint32 initialized;

  SDL_GPDesc desc;
  SDL_GPUTransferBuffer *vertex_transfer_buffer;
  SDL_GPUBuffer *vertex_data_buffer;
  Uint32 gpu_vertex_capacity;
  SDL_GPShader shader_vert;
  SDL_GPShader shader_frag;
  SDL_GPShader gradient_shader_frag;
  SDL_GPShader pattern_shader_frag;
  SDL_GPPipeline pipelines[SDL_GP_PRIMITIVE_SIZE * SDL_GP_BLENDMODE_SIZE];
  SDL_GPPipeline gradient_pipelines[SDL_GP_BLENDMODE_SIZE];
  SDL_GPPipeline pattern_pipelines[SDL_GP_BLENDMODE_SIZE];
  SDL_GPUSampler *nearest_samplers;
  SDL_GPImage white_image;

  // States stack
  Uint32 current_state;
  SDL_GPState states[SDL_GP_STATE_MAX];
  SDL_GPState state;

  // Transforms stack
  Uint32 current_transform;
  SDL_GPMat2x3 transforms[SDL_GP_TRANSFORMS_MAX];

  // configurable in SDL_GPDesc
  Uint32 current_vertex;
  SDL_GPVertex *vertices;
  Uint32 vertices_size;
  Uint32 vertices_capacity;

  // configurable in SDL_GPDesc
  Uint32 current_command;
  _SDL_GPCommand *commands;
  Uint32 commands_size;
  Uint32 commands_capacity;

  // SDL_GPDesc Uniforms stack
  Uint32 current_uniform;
  SDL_GPUniform *uniforms;
  Uint32 uniforms_size;
  Uint32 uniforms_capacity;
} _SDL_GP;

static SDL_GP_THREAD_LOCAL _SDL_GP _gp = { 0 };

static SDL_GPPipeline
_SDL_GP_FindOrCreatePipeline(SDL_GPPrimitiveType primitive_type,
                             SDL_GPBlendMode blend_mode)
{
  SDL_GPPipeline pipeline
      = _gp.pipelines[primitive_type * SDL_GP_BLENDMODE_SIZE + blend_mode];

  if (pipeline.id == SDL_GP_INVALID_ID) {
    pipeline = SDL_GPCreatePipeline(
        _gp.shader_vert, _gp.shader_frag, primitive_type, blend_mode);
    _gp.pipelines[primitive_type * SDL_GP_BLENDMODE_SIZE + blend_mode]
        = pipeline;
  }

  return pipeline;
}

static Uint32
_SDL_GPGrowCapacity(Uint32 capacity, Uint32 needed, Uint32 limit)
{
  if (!capacity) {
    return needed;
  }
  while (capacity < needed) {
    capacity = capacity > limit / 2 ? limit : capacity * 2;
  }
  return capacity;
}

static void *
_SDL_GPGrowArray(void *data, size_t stride, Uint32 *capacity,
                 Uint32 needed, Uint32 limit)
{
  limit = (Uint32)SDL_min(limit, SDL_SIZE_MAX / stride);
  if (needed > limit) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    return NULL;
  }
  Uint32 next = _SDL_GPGrowCapacity(*capacity, needed, limit);
  void *grown = SDL_realloc(data, next * stride);
  if (!grown) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    return NULL;
  }
  *capacity = next;
  return grown;
}

static bool
_SDL_GPReserveDraw(Uint64 vertices, Uint32 commands, Uint32 uniforms)
{
  if (_gp.current_vertex > _gp.vertices_capacity ||
      vertices > _gp.vertices_size - _gp.current_vertex) {
    _SDL_GPSetError(SDL_GP_ERROR_VERTICES_FULL);
    return false;
  }
  if (_gp.current_command > _gp.commands_capacity ||
      commands > _gp.commands_size - _gp.current_command) {
    _SDL_GPSetError(SDL_GP_ERROR_COMMANDS_FULL);
    return false;
  }
  if (_gp.current_uniform > _gp.uniforms_capacity ||
      uniforms > _gp.uniforms_size - _gp.current_uniform) {
    _SDL_GPSetError(SDL_GP_ERROR_UNIFORMS_FULL);
    return false;
  }
  Uint32 end_vertex = _gp.current_vertex + (Uint32)vertices;
  Uint32 end_command = _gp.current_command + commands;
  Uint32 end_uniform = _gp.current_uniform + uniforms;
  if (end_vertex > _gp.vertices_capacity) {
    void *grown = _SDL_GPGrowArray(_gp.vertices, sizeof(*_gp.vertices),
                                   &_gp.vertices_capacity, end_vertex,
                                   _gp.vertices_size);
    if (!grown) return false;
    _gp.vertices = (SDL_GPVertex *)grown;
  }
  if (end_command > _gp.commands_capacity) {
    void *grown = _SDL_GPGrowArray(_gp.commands, sizeof(*_gp.commands),
                                   &_gp.commands_capacity, end_command,
                                   _gp.commands_size);
    if (!grown) return false;
    _gp.commands = (_SDL_GPCommand *)grown;
  }
  if (end_uniform > _gp.uniforms_capacity) {
    void *grown = _SDL_GPGrowArray(_gp.uniforms, sizeof(*_gp.uniforms),
                                   &_gp.uniforms_capacity, end_uniform,
                                   _gp.uniforms_size);
    if (!grown) return false;
    _gp.uniforms = (SDL_GPUniform *)grown;
  }
  return true;
}

SDL_GP_INLINE SDL_GPUniform *
_SDL_GPNextUniform()
{
  if (_gp.current_uniform >= _gp.uniforms_capacity &&
      !_SDL_GPReserveDraw(0, 0, 1)) {
    return NULL;
  }
  return &_gp.uniforms[_gp.current_uniform++];
}

SDL_GP_INLINE SDL_GPUniform *
_SDL_GPPrevUniform()
{
  if (_gp.current_uniform > 0) {
    return &_gp.uniforms[_gp.current_uniform - 1];
  } else {
    return NULL;
  }
}

SDL_GP_INLINE SDL_GPVertex *
_SDL_GPNextVertices(Uint32 count)
{
  if ((Uint64)_gp.current_vertex + count > _gp.vertices_capacity &&
      !_SDL_GPReserveDraw(count, 0, 0)) {
    return NULL;
  }
  SDL_GPVertex *vertices = &_gp.vertices[_gp.current_vertex];
  _gp.current_vertex += count;
  return vertices;
}

SDL_GP_INLINE _SDL_GPCommand *
_SDL_GPNextCommand()
{
  if (_gp.current_command >= _gp.commands_capacity &&
      !_SDL_GPReserveDraw(0, 1, 0)) {
    return NULL;
  }
  return &_gp.commands[_gp.current_command++];
}

SDL_GP_INLINE _SDL_GPCommand *
_SDL_GPPrevCommand(Uint32 count)
{
  if (_gp.current_command - _gp.state.base_command >= count) {
    return &_gp.commands[_gp.current_command - count];
  } else {
    return NULL;
  }
}

SDL_GP_INLINE SDL_GPMat2x3
_SDL_GPDefaultProjection(int width, int height)
{
  float w = (float)width;
  float h = (float)height;

  return SDL_GPCreateMat2x3(2.0f / w, 0.0f, -1.0f, 0.0f, -2.0f / h, 1.0f);
}

SDL_GP_INLINE SDL_GPMat2x3
_SDL_GPMulProjectionTransform(SDL_GPMat2x3 *projection, SDL_GPMat2x3 *transform)
{
  float x = projection->m00;
  float y = projection->m11;

  SDL_GPMat2x3 out = { 0 };

  out.m00 = x * transform->m00;
  out.m01 = x * transform->m01;
  out.m02 = x * transform->m02 + projection->m02;

  out.m10 = y * transform->m10;
  out.m11 = y * transform->m11;
  out.m12 = y * transform->m12 + projection->m12;

  return out;
}

SDL_GP_INLINE SDL_GPVec2
_SDL_GPMat3MulVec2(SDL_GPMat2x3 *m, const SDL_GPVec2 *v)
{
  return (SDL_GPVec2){ m->m00 * v->x + m->m01 * v->y + m->m02,
                       m->m10 * v->x + m->m11 * v->y + m->m12 };
}

SDL_GP_INLINE void
_SDL_GPTransform(SDL_GPMat2x3 *matrix,
                 SDL_GPVec2 *dst,
                 const SDL_GPVec2 *src,
                 Uint32 count)
{
  for (Uint32 i = 0; i < count; ++i) {
    dst[i] = _SDL_GPMat3MulVec2(matrix, &src[i]);
  }
}

static bool
_SDL_GPReserveVertexBuffers(Uint32 needed)
{
  if (needed <= _gp.gpu_vertex_capacity) {
    return true;
  }
  Uint32 limit = (Uint32)SDL_min(_gp.vertices_size,
                                 SDL_MAX_UINT32 / sizeof(SDL_GPVertex));
  if (needed > limit) {
    _SDL_GPSetError(SDL_GP_ERROR_ALLOC_FAILED);
    return false;
  }
  Uint32 next = _SDL_GPGrowCapacity(_gp.gpu_vertex_capacity, needed, limit);
  Uint32 bytes = (Uint32)(next * sizeof(SDL_GPVertex));
  SDL_GPUTransferBufferCreateInfo transfer_info = {
    .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
    .size  = bytes,
  };
  SDL_GPUDevice *device = _gp.desc.gpu_device;
  SDL_GPUTransferBuffer *transfer
      = SDL_CreateGPUTransferBuffer(device, &transfer_info);
  if (!transfer) {
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_TRANSFER_BUFFER_FAILED);
    return false;
  }
  SDL_GPUBufferCreateInfo buffer_info = {
    .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
    .size  = bytes,
  };
  SDL_GPUBuffer *buffer = SDL_CreateGPUBuffer(device, &buffer_info);
  if (!buffer) {
    SDL_ReleaseGPUTransferBuffer(device, transfer);
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_VERTEX_BUFFER_FAILED);
    return false;
  }

  SDL_GPUTransferBuffer *old_transfer = _gp.vertex_transfer_buffer;
  SDL_GPUBuffer *old_buffer = _gp.vertex_data_buffer;
  _gp.vertex_transfer_buffer = transfer;
  _gp.vertex_data_buffer = buffer;
  _gp.gpu_vertex_capacity = next;
  if (old_transfer) SDL_ReleaseGPUTransferBuffer(device, old_transfer);
  if (old_buffer) SDL_ReleaseGPUBuffer(device, old_buffer);
  return true;
}

bool
SDL_GPSetup(const SDL_GPDesc *desc)
{
  _last_error = SDL_GP_ERROR_NONE;

  if (_gp.initialized == _SDL_GP_INIT_COOKIE) {
    _SDL_GPSetError(SDL_GP_ERROR_ALREADY_INITIALIZED);
    return false;
  }
  if (!desc || !desc->gpu_device) {
    _SDL_GPSetError(SDL_GP_ERROR_INVALID_ARGUMENT);
    return false;
  }

  SDL_GPUTextureFormat color_target_format = desc->color_target_format;
  if (color_target_format == SDL_GPU_TEXTUREFORMAT_INVALID) {
    color_target_format = desc->window
                            ? SDL_GetGPUSwapchainTextureFormat(desc->gpu_device,
                                                               desc->window)
                            : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
  }

  if (color_target_format == SDL_GPU_TEXTUREFORMAT_INVALID) {
    _SDL_GPSetError(SDL_GP_ERROR_UNSUPPORTED_TARGET_FORMAT);
    return false;
  }

  switch (color_target_format) {
  case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:
  case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB:
  case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:
  case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:
    break;
  default:
    _SDL_GPSetError(SDL_GP_ERROR_UNSUPPORTED_TARGET_FORMAT);
    return false;
  }

  if (!SDL_GPUTextureSupportsFormat(
          desc->gpu_device,
          color_target_format,
          SDL_GPU_TEXTURETYPE_2D,
          SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET)) {
    _SDL_GPSetError(SDL_GP_ERROR_UNSUPPORTED_TARGET_FORMAT);
    return false;
  }

  _gp.initialized = _SDL_GP_INIT_COOKIE;

  _gp.desc.max_vertices
      = SDL_GP_DEFAULT(desc->max_vertices, _SDL_GP_VERTICES_MAX);
  _gp.desc.max_commands
      = SDL_GP_DEFAULT(desc->max_commands, _SDL_GP_COMMANDS_MAX);
  _gp.desc.window            = desc->window;
  _gp.desc.gpu_device        = desc->gpu_device;
  _gp.desc.color_target_format = color_target_format;

  _gp.vertices_size = _gp.desc.max_vertices;
  _gp.commands_size = _gp.desc.max_commands;
  _gp.uniforms_size = _gp.desc.max_commands;
  if (!_SDL_GPReserveDraw(SDL_min(_gp.vertices_size, 1024u),
                          SDL_min(_gp.commands_size, 64u),
                          SDL_min(_gp.uniforms_size, 64u))) {
    SDL_GPShutdown();
    return false;
  }
  // Setup resources management for shaders, pipelines and images

  if (!_SDL_GPShaderSetup(_gp.desc.gpu_device)
      || !_SDL_GPPipelineSetup(_gp.desc.gpu_device, color_target_format)
      || !_SDL_GPImageSetup(_gp.desc.gpu_device, color_target_format)) {
    SDL_GPShutdown();
    return false;
  }

  // Create a white texture

  SDL_Surface *white_surface = SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_RGBA32);
  if (white_surface == NULL) {
    SDL_GPShutdown();
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_WHITE_TEXTURE_FAILED);
    return false;
  }
  SDL_FillSurfaceRect(white_surface,
                      NULL,
                      SDL_MapSurfaceRGBA(white_surface, 255, 255, 255, 255));

  _gp.white_image = SDL_GPCreateImage(white_surface);
  if (_gp.white_image.id == SDL_GP_INVALID_ID) {
    SDL_DestroySurface(white_surface);
    SDL_GPShutdown();
    return false;
  }

  SDL_DestroySurface(white_surface);

  if (!_SDL_GPReserveVertexBuffers(_gp.vertices_capacity)) {
    SDL_GPShutdown();
    return false;
  }

  // Create nearest sampler

  SDL_GPUSamplerCreateInfo nearest_sampler_info = {
    .min_filter     = SDL_GPU_FILTER_NEAREST,
    .mag_filter     = SDL_GPU_FILTER_NEAREST,
    .mipmap_mode    = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
    .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
    .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
    .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
  };

  _gp.nearest_samplers
      = SDL_CreateGPUSampler(desc->gpu_device, &nearest_sampler_info);
  if (_gp.nearest_samplers == NULL) {
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_COMMON_SHADER_FAILED);
    SDL_GPShutdown();
    return false;
  }

  // Create common shader

  SDL_GPUShaderFormat supported_formats
      = SDL_GetGPUShaderFormats(desc->gpu_device);
  SDL_GPUShaderFormat format;

  const Uint8 *bytecode_vert = NULL;
  size_t bytecode_vert_size  = 0;

  const Uint8 *bytecode_frag = NULL;
  size_t bytecode_frag_size  = 0;

  const char *entrypoint = "main";

  if (supported_formats & SDL_GPU_SHADERFORMAT_SPIRV) {
    format = SDL_GPU_SHADERFORMAT_SPIRV;

    bytecode_vert      = _shader_vert_spv;
    bytecode_vert_size = _shader_vert_spv_len;

    bytecode_frag      = _shader_frag_spv;
    bytecode_frag_size = _shader_frag_spv_len;
  } else if (supported_formats & SDL_GPU_SHADERFORMAT_MSL) {
    format = SDL_GPU_SHADERFORMAT_MSL;

    // Follow SDL_shadercross convention for MSL entrypoint names
    entrypoint = "main0";

    bytecode_vert      = _shader_vert_msl;
    bytecode_vert_size = _shader_vert_msl_len;

    bytecode_frag      = _shader_frag_msl;
    bytecode_frag_size = _shader_frag_msl_len;

  } else if (supported_formats & SDL_GPU_SHADERFORMAT_DXIL) {
    format = SDL_GPU_SHADERFORMAT_DXIL;

    bytecode_vert      = _shader_vert_dxil;
    bytecode_vert_size = _shader_vert_dxil_len;

    bytecode_frag      = _shader_frag_dxil;
    bytecode_frag_size = _shader_frag_dxil_len;
  } else {
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_COMMON_SHADER_FAILED);
    SDL_GPShutdown();
    return false;
  }

  SDL_GPShaderDesc shader_vert_desc = {
    .code_size            = bytecode_vert_size,
    .code                 = bytecode_vert,
    .entrypoint           = entrypoint,
    .stage                = SDL_GPU_SHADERSTAGE_VERTEX,
    .format               = format,
    .num_samplers         = 0,
    .num_storage_textures = 0,
    .num_storage_buffers  = 0,
    .num_uniform_buffers  = 0,
  };

  _gp.shader_vert = SDL_GPCreateShader(&shader_vert_desc);

  if (_gp.shader_vert.id == SDL_GP_INVALID_ID) {
    SDL_GPShutdown();
    return false;
  }

  SDL_GPShaderDesc shader_frag_desc = {
    .code_size            = bytecode_frag_size,
    .code                 = bytecode_frag,
    .entrypoint           = entrypoint,
    .stage                = SDL_GPU_SHADERSTAGE_FRAGMENT,
    .format               = format,
    .num_samplers         = SDL_GP_TEXTURE_SLOTS_MAX,
    .num_storage_textures = 0,
    .num_storage_buffers  = 0,
    .num_uniform_buffers  = 0,
  };

  _gp.shader_frag = SDL_GPCreateShader(&shader_frag_desc);

  if (_gp.shader_frag.id == SDL_GP_INVALID_ID) {
    SDL_GPShutdown();
    return false;
  }

  // Create common pipelines

  bool is_ok = true;
  is_ok &= _SDL_GP_FindOrCreatePipeline(SDL_GP_PRIMITIVE_POINTS,
                                        SDL_GP_BLENDMODE_NONE)
               .id
           != SDL_GP_INVALID_ID;
  is_ok &= _SDL_GP_FindOrCreatePipeline(SDL_GP_PRIMITIVE_POINTS,
                                        SDL_GP_BLENDMODE_BLEND)
               .id
           != SDL_GP_INVALID_ID;
  is_ok &= _SDL_GP_FindOrCreatePipeline(SDL_GP_PRIMITIVE_LINES,
                                        SDL_GP_BLENDMODE_NONE)
               .id
           != SDL_GP_INVALID_ID;
  is_ok &= _SDL_GP_FindOrCreatePipeline(SDL_GP_PRIMITIVE_LINES,
                                        SDL_GP_BLENDMODE_BLEND)
               .id
           != SDL_GP_INVALID_ID;
  is_ok &= _SDL_GP_FindOrCreatePipeline(SDL_GP_PRIMITIVE_LINE_STRIP,
                                        SDL_GP_BLENDMODE_NONE)
               .id
           != SDL_GP_INVALID_ID;
  is_ok &= _SDL_GP_FindOrCreatePipeline(SDL_GP_PRIMITIVE_LINE_STRIP,
                                        SDL_GP_BLENDMODE_BLEND)
               .id
           != SDL_GP_INVALID_ID;
  is_ok &= _SDL_GP_FindOrCreatePipeline(SDL_GP_PRIMITIVE_TRIANGLES,
                                        SDL_GP_BLENDMODE_NONE)
               .id
           != SDL_GP_INVALID_ID;
  is_ok &= _SDL_GP_FindOrCreatePipeline(SDL_GP_PRIMITIVE_TRIANGLES,
                                        SDL_GP_BLENDMODE_BLEND)
               .id
           != SDL_GP_INVALID_ID;

  if (!is_ok) {
    _SDL_GPSetError(SDL_GP_ERROR_CREATE_COMMON_PIPELINE_FAILED);
    SDL_GPShutdown();
    return false;
  }

  return true;
}

void
SDL_GPShutdown()
{
  if (_gp.initialized != _SDL_GP_INIT_COOKIE) {
    return;
  }

  // Destroy common pipelines

  for (int i = 0; i < SDL_GP_PRIMITIVE_SIZE * SDL_GP_BLENDMODE_SIZE; ++i) {
    if (_gp.pipelines[i].id != SDL_GP_INVALID_ID) {
      SDL_GPDestroyPipeline(_gp.pipelines[i]);
      _gp.pipelines[i] = (SDL_GPPipeline){ .id = SDL_GP_INVALID_ID };
    }
  }

  for (int i = 0; i < SDL_GP_BLENDMODE_SIZE; ++i) {
    if (_gp.gradient_pipelines[i].id != SDL_GP_INVALID_ID) {
      SDL_GPDestroyPipeline(_gp.gradient_pipelines[i]);
      _gp.gradient_pipelines[i] = (SDL_GPPipeline){ .id = SDL_GP_INVALID_ID };
    }
  }

  for (int i = 0; i < SDL_GP_BLENDMODE_SIZE; ++i) {
    if (_gp.pattern_pipelines[i].id != SDL_GP_INVALID_ID) {
      SDL_GPDestroyPipeline(_gp.pattern_pipelines[i]);
      _gp.pattern_pipelines[i] = (SDL_GPPipeline){ .id = SDL_GP_INVALID_ID };
    }
  }

  // Destroy common shader

  if (_gp.shader_vert.id != SDL_GP_INVALID_ID) {
    SDL_GPDestroyShader(_gp.shader_vert);
    _gp.shader_vert = (SDL_GPShader){ .id = SDL_GP_INVALID_ID };
  }

  if (_gp.shader_frag.id != SDL_GP_INVALID_ID) {
    SDL_GPDestroyShader(_gp.shader_frag);
    _gp.shader_frag = (SDL_GPShader){ .id = SDL_GP_INVALID_ID };
  }

  if (_gp.gradient_shader_frag.id != SDL_GP_INVALID_ID) {
    SDL_GPDestroyShader(_gp.gradient_shader_frag);
    _gp.gradient_shader_frag = (SDL_GPShader){ .id = SDL_GP_INVALID_ID };
  }

  if (_gp.pattern_shader_frag.id != SDL_GP_INVALID_ID) {
    SDL_GPDestroyShader(_gp.pattern_shader_frag);
    _gp.pattern_shader_frag = (SDL_GPShader){ .id = SDL_GP_INVALID_ID };
  }

  // Destroy nearest sampler

  if (_gp.nearest_samplers) {
    SDL_ReleaseGPUSampler(_gp.desc.gpu_device, _gp.nearest_samplers);
    _gp.nearest_samplers = NULL;
  }

  // Destroy vertex data buffer

  if (_gp.vertex_data_buffer) {
    SDL_ReleaseGPUBuffer(_gp.desc.gpu_device, _gp.vertex_data_buffer);
    _gp.vertex_data_buffer = NULL;
  }

  // Destroy vertex transfer buffer

  if (_gp.vertex_transfer_buffer) {
    SDL_ReleaseGPUTransferBuffer(_gp.desc.gpu_device,
                                 _gp.vertex_transfer_buffer);
    _gp.vertex_transfer_buffer = NULL;
  }

  // Destroy white texture

  if (_gp.white_image.id != SDL_GP_INVALID_ID) {
    SDL_GPDestroyImage(_gp.white_image);
    _gp.white_image = (SDL_GPImage){ .id = SDL_GP_INVALID_ID };
  }

  // Shutdown resources management for shaders, pipelines and images
  _SDL_GPImageShutdown();
  _SDL_GPPipelineShutdown();
  _SDL_GPShaderShutdown();

  SDL_free(_gp.uniforms);
  SDL_free(_gp.commands);
  SDL_free(_gp.vertices);

  SDL_memset(&_gp, 0, sizeof(_SDL_GP));
}

bool
SDL_GPBegin(int width, int height)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(_gp.current_state < SDL_GP_STATE_MAX);

  _gp.states[_gp.current_state++] = _gp.state;

  _gp.state.projection = _SDL_GPDefaultProjection(width, height);
  _gp.state.transform  = SDL_GPCreateMat2x3Identity();
  _gp.state.mvp        = _gp.state.projection;

  _gp.state.texture.count       = 1;
  _gp.state.texture.images[0]   = _gp.white_image;
  _gp.state.texture.samplers[0] = _gp.nearest_samplers;

  SDL_GPImage image = { .id = SDL_GP_INVALID_ID };
  for (int i = 1; i < SDL_GP_TEXTURE_SLOTS_MAX; ++i) {
    _gp.state.texture.images[i]   = image;
    _gp.state.texture.samplers[i] = _gp.nearest_samplers;
  }

  SDL_memset(&_gp.state.uniform, 0, sizeof(SDL_GPUniform));
  _gp.state.uniform = (SDL_GPUniform){ .vs_size = 0, .fs_size = 0 };

  _gp.state.blend_mode = SDL_GP_BLENDMODE_NONE;

  _gp.state.frame_size.w = width;
  _gp.state.frame_size.h = height;
  _gp.state.viewport = (SDL_GPIRect){ .x = 0, .y = 0, .w = width, .h = height };
  _gp.state.scissor  = (SDL_GPIRect){ .x = 0, .y = 0, .w = -1, .h = -1 };
  _gp.state.color    = (SDL_Color){ .r = 255, .g = 255, .b = 255, .a = 255 };

  _gp.state.thickness    = SDL_max(1.0f / width, 1.0f / height);
  _gp.state.base_vertex  = _gp.current_vertex;
  _gp.state.base_uniform = _gp.current_uniform;
  _gp.state.base_command = _gp.current_command;

  return true;
}

bool
SDL_GPFlushTarget(SDL_GPUCommandBuffer *cmd_buffer,
                  SDL_GPUTexture *texture,
                  int target_width,
                  int target_height)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();
  SDL_assert(cmd_buffer);
  SDL_assert(texture);

  if (target_width <= 0 || target_height <= 0) {
    _SDL_GPSetError(SDL_GP_ERROR_FLUSH_FAILED);
    return false;
  }

  _SDL_GPImageFlush(cmd_buffer);

  Uint32 end_command = _gp.current_command;
  Uint32 end_vertex  = _gp.current_vertex;

  Uint32 vertices_count
      = end_vertex - _gp.state.base_vertex; // Number of vertices to draw

  // Rewind Index
  _gp.current_command = _gp.state.base_command;
  _gp.current_uniform = _gp.state.base_uniform;
  _gp.current_vertex  = _gp.state.base_vertex;

  // Error, Nothing to draw
  if (_last_error != SDL_GP_ERROR_NONE) {
    return false;
  }

  // Nothing to draw
  if (end_command <= _gp.state.base_command) {
    return true;
  }

  if (!_SDL_GPReserveVertexBuffers(end_vertex)) {
    return false;
  }
  SDL_GPVertex *vertex_data = (SDL_GPVertex *)SDL_MapGPUTransferBuffer(
      _gp.desc.gpu_device, _gp.vertex_transfer_buffer, true);

  if (vertex_data == NULL) {
    _SDL_GPSetError(SDL_GP_ERROR_FLUSH_FAILED);
    return false;
  }

  SDL_memcpy(vertex_data,
             &_gp.vertices[_gp.state.base_vertex],
             vertices_count * sizeof(SDL_GPVertex));

  SDL_UnmapGPUTransferBuffer(_gp.desc.gpu_device, _gp.vertex_transfer_buffer);

  // Copy pass
  // ------------------------------

  SDL_GPUCopyPass *copy_pass = SDL_BeginGPUCopyPass(cmd_buffer);

  SDL_GPUTransferBufferLocation vertex_transfer_location
      = { .transfer_buffer = _gp.vertex_transfer_buffer, .offset = 0 };

  SDL_GPUBufferRegion vertex_buffer_region
      = { .buffer = _gp.vertex_data_buffer,
          .offset = (Uint32)(_gp.state.base_vertex * sizeof(SDL_GPVertex)),
          .size   = (Uint32)((vertices_count) * sizeof(SDL_GPVertex)) };

  SDL_UploadToGPUBuffer(
      copy_pass, &vertex_transfer_location, &vertex_buffer_region, true);

  SDL_EndGPUCopyPass(copy_pass);

  // Render pass
  // ------------------------------

  SDL_GPUColorTargetInfo color_target_info = {
    .texture     = texture,
    .clear_color = { 0, 0, 0, 1 },
    .load_op     = SDL_GPU_LOADOP_LOAD,
    .store_op    = SDL_GPU_STOREOP_STORE,
    .cycle       = false,
  };

  SDL_GPURenderPass *render_pass
      = SDL_BeginGPURenderPass(cmd_buffer, &color_target_info, 1, NULL);

  // Viewport/scissor are expressed in frame coordinates (the size given to
  // SDL_GPBegin), but SDL_SetGPUViewport/SDL_SetGPUScissor expect render
  // target pixels. On high pixel density displays (e.g. macOS Retina) the
  // swapchain is larger than the window size, so scale accordingly.
  float scale_x = (float)target_width / (float)_gp.state.frame_size.w;
  float scale_y = (float)target_height / (float)_gp.state.frame_size.h;

  Uint32 cur_pipeline_id   = SDL_GP_IMPOSSIBLE_ID;
  Uint32 cur_uniform_index = SDL_GP_IMPOSSIBLE_ID;
  Uint32 cur_image_ids[SDL_GP_TEXTURE_SLOTS_MAX];
  for (int i = 0; i < SDL_GP_TEXTURE_SLOTS_MAX; ++i) {
    cur_image_ids[i] = SDL_GP_IMPOSSIBLE_ID;
  }

  // Flush commands
  for (Uint32 i = _gp.state.base_command; i < end_command; ++i) {
    _SDL_GPCommand *cmd = &_gp.commands[i];

    SDL_Rect scissor         = { 0 };
    SDL_GPUViewport viewport = { 0 };

    switch (cmd->cmd) {
    case _SDL_GP_COMMAND_DRAW: {
      if (vertices_count == 0) {
        break;
      }

      bool rebind_uniforms = false;
      bool rebind_texture  = false;

      // Check if pipeline needs to be changed
      if (cmd->args.draw.pipeline.id != cur_pipeline_id) {
        cur_pipeline_id = cmd->args.draw.pipeline.id;

        // Bind pipeline
        SDL_BindGPUGraphicsPipeline(
            render_pass, SDL_GPGetGPUPipeline(cmd->args.draw.pipeline));

        // When pipeline changes we need to rebind uniforms and textures
        rebind_uniforms = true;
        rebind_texture  = true;
      }

      // Check if uniform needs to be changed
      if (cmd->args.draw.uniform_index != cur_uniform_index) {
        cur_uniform_index = cmd->args.draw.uniform_index;
        rebind_uniforms   = true;
      }

      // Check if texture needs to be changed
      SDL_GPUTextureSamplerBinding image_bindings[SDL_GP_TEXTURE_SLOTS_MAX]
          = { 0 };

      for (int j = 0; j < SDL_GP_TEXTURE_SLOTS_MAX; ++j) {
        Uint32 image_id = SDL_GP_INVALID_ID;

        if (j < cmd->args.draw.texture.count) {
          image_id = cmd->args.draw.texture.images[j].id;
        }

        if (image_id != cur_image_ids[j]) {
          cur_image_ids[j] = image_id;
          rebind_texture   = true;
        }

        if (image_id != SDL_GP_INVALID_ID) {
          image_bindings[j] = (SDL_GPUTextureSamplerBinding){
            .texture
            = SDL_GPGetImageGPUTexture(cmd->args.draw.texture.images[j]),
            .sampler = cmd->args.draw.texture.samplers[j]
          };
        } else {
          image_bindings[j] = (SDL_GPUTextureSamplerBinding){
            .texture = SDL_GPGetImageGPUTexture(_gp.white_image),
            .sampler = _gp.nearest_samplers,
          };
        }
      }

      // Rebind textures if needed
      if (rebind_texture) {
        SDL_BindGPUFragmentSamplers(
            render_pass, 0, image_bindings, SDL_GP_TEXTURE_SLOTS_MAX);
      }

      // Rebind uniforms if needed
      if (rebind_uniforms && cur_uniform_index != SDL_GP_IMPOSSIBLE_ID) {
        SDL_GPUniform *uniform = &_gp.uniforms[cmd->args.draw.uniform_index];

        if (uniform->vs_size > 0) {
          SDL_PushGPUVertexUniformData(cmd_buffer,
                                       SDL_GP_UNIFORM_SLOT_VS,
                                       &uniform->data.bytes[0],
                                       uniform->vs_size);
        }
        if (uniform->fs_size > 0) {
          SDL_PushGPUFragmentUniformData(cmd_buffer,
                                         SDL_GP_UNIFORM_SLOT_FS,
                                         &uniform->data.bytes[uniform->vs_size],
                                         uniform->fs_size);
        }
      }

      SDL_GPUBufferBinding vertex_buffer_binding = {
        .buffer = _gp.vertex_data_buffer,
        .offset = (Uint32)(cmd->args.draw.vertex_index * sizeof(SDL_GPVertex)),
      };

      // In every case we need to bind vertex buffers
      SDL_BindGPUVertexBuffers(render_pass, 0, &vertex_buffer_binding, 1);

      SDL_DrawGPUPrimitives(
          render_pass, cmd->args.draw.vertices_count, 1, 0, 0);
      break;
    }
    case _SDL_GP_COMMAND_VIEWPORT:
      viewport = (SDL_GPUViewport){
        .x         = (float)cmd->args.viewport.x * scale_x,
        .y         = (float)cmd->args.viewport.y * scale_y,
        .w         = (float)cmd->args.viewport.w * scale_x,
        .h         = (float)cmd->args.viewport.h * scale_y,
        .min_depth = 0.0f,
        .max_depth = 1.0f,
      };
      SDL_SetGPUViewport(render_pass, &viewport);
      break;
    case _SDL_GP_COMMAND_SCISSOR:
      scissor = (SDL_Rect){
        .x = (int)SDL_floorf((float)cmd->args.scissor.x * scale_x),
        .y = (int)SDL_floorf((float)cmd->args.scissor.y * scale_y),
        .w = (int)SDL_ceilf((float)cmd->args.scissor.w * scale_x),
        .h = (int)SDL_ceilf((float)cmd->args.scissor.h * scale_y),
      };
      SDL_SetGPUScissor(render_pass, &scissor);
      break;
    default:
      break;
    }
  }

  SDL_EndGPURenderPass(render_pass);

  return true;
}

bool
SDL_GPFlush(SDL_GPUCommandBuffer *cmd_buffer, SDL_GPUTexture *texture)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(_gp.current_state > 0);
  SDL_assert(cmd_buffer);
  SDL_assert(texture);

  int target_width = _gp.state.frame_size.w;
  int target_height = _gp.state.frame_size.h;
  if (_gp.desc.window) {
    int pixel_w = 0, pixel_h = 0;
    if (SDL_GetWindowSizeInPixels(_gp.desc.window, &pixel_w, &pixel_h)
        && pixel_w > 0 && pixel_h > 0) {
      target_width = pixel_w;
      target_height = pixel_h;
    }
  }
  return SDL_GPFlushTarget(cmd_buffer, texture, target_width, target_height);
}

void
SDL_GPEnd()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(_gp.current_state > 0 && "SDL_GPEnd() called without SDL_GPBegin()");

  _gp.state = _gp.states[--_gp.current_state];

  if (_gp.current_state == 0) {
    _SDL_GPImageFlushPendingDestroys();
  }
}

void
SDL_GPSetProjection(float left, float right, float bottom, float top)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  float width  = right - left;
  float height = top - bottom;

  _gp.state.projection = SDL_GPCreateMat2x3(2.0f / width,
                                            0.0f,
                                            -(right + left) / width,
                                            0.0f,
                                            2.0f / height,
                                            -(top + bottom) / height);

  _gp.state.mvp = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                &_gp.state.transform);
}

void
SDL_GPResetProjection()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  _gp.state.projection = _SDL_GPDefaultProjection((int)_gp.state.viewport.w,
                                                  (int)_gp.state.viewport.h);

  _gp.state.mvp = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                &_gp.state.transform);
}

void
SDL_GPPushTransform()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();
  SDL_assert(_gp.current_transform < SDL_GP_TRANSFORMS_MAX);

  _gp.transforms[_gp.current_transform++] = _gp.state.transform;
}

void
SDL_GPPopTransform()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();
  SDL_assert(_gp.current_transform > 0);

  _gp.state.transform = _gp.transforms[--_gp.current_transform];
  _gp.state.mvp       = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                      &_gp.state.transform);
}

void
SDL_GPResetTransform()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  _gp.state.transform = SDL_GPCreateMat2x3Identity();
  _gp.state.mvp       = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                      &_gp.state.transform);
}

void
SDL_GPSetTransform(float a, float b, float c, float d, float e, float f)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(_gp.current_state > 0);

  _gp.state.transform = SDL_GPCreateMat2x3(a, c, e, b, d, f);
  _gp.state.mvp       = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                      &_gp.state.transform);
}

void
SDL_GPTransform(float a, float b, float c, float d, float e, float f)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(_gp.current_state > 0);

  const SDL_GPMat2x3 previous = _gp.state.transform;
  _gp.state.transform = SDL_GPCreateMat2x3(
      previous.m00 * a + previous.m01 * b,
      previous.m00 * c + previous.m01 * d,
      previous.m00 * e + previous.m01 * f + previous.m02,
      previous.m10 * a + previous.m11 * b,
      previous.m10 * c + previous.m11 * d,
      previous.m10 * e + previous.m11 * f + previous.m12);
  _gp.state.mvp = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                &_gp.state.transform);
}

void
SDL_GPTranslate(float x, float y)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  // multiply by translate matrix:
  // 1.0f, 0.0f, tx,
  // 0.0f, 1.0f, ty,

  _gp.state.transform.m02
      += x * _gp.state.transform.m00 + y * _gp.state.transform.m01;
  _gp.state.transform.m12
      += x * _gp.state.transform.m10 + y * _gp.state.transform.m11;

  _gp.state.mvp = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                &_gp.state.transform);
}

void
SDL_GPRotate(float angle)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  float c = SDL_cosf(angle);
  float s = SDL_sinf(angle);

  // Multiply by rotation matrix:
  //   c,   -s, 0.0f,
  //   s,    c, 0.0f,

  SDL_GPMat2x3 rotation = SDL_GPCreateMat2x3(
      c * _gp.state.transform.m00 + s * _gp.state.transform.m01,
      -s * _gp.state.transform.m00 + c * _gp.state.transform.m01,
      _gp.state.transform.m02,
      c * _gp.state.transform.m10 + s * _gp.state.transform.m11,
      -s * _gp.state.transform.m10 + c * _gp.state.transform.m11,
      _gp.state.transform.m12);

  _gp.state.transform = rotation;
  _gp.state.mvp       = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                      &_gp.state.transform);
}

void
SDL_GPRotateAt(float angle, float ax, float ay)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  SDL_GPTranslate(ax, ay);
  SDL_GPRotate(angle);
  SDL_GPTranslate(-ax, -ay);
}

void
SDL_GPScale(float sx, float sy)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  // Multiply by scale matrix:
  //   sx, 0.0f, 0.0f,
  // 0.0f,   sy, 0.0f,

  _gp.state.transform.m00 *= sx;
  _gp.state.transform.m01 *= sy;
  _gp.state.transform.m10 *= sx;
  _gp.state.transform.m11 *= sy;

  _gp.state.mvp = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                &_gp.state.transform);
}

void
SDL_GPScaleAt(float sx, float sy, float ax, float ay)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  SDL_GPTranslate(ax, ay);
  SDL_GPScale(sx, sy);
  SDL_GPTranslate(-ax, -ay);
}

void
SDL_GPSetPipeline(SDL_GPPipeline pipeline)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);

  _gp.state.pipeline = pipeline;

  // Reset uniforms when pipeline changes
  SDL_memset(&_gp.state.uniform, 0, sizeof(SDL_GPUniform));
}

void
SDL_GPResetPipeline()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);

  SDL_GPPipeline pipeline = { .id = SDL_GP_INVALID_ID };

  SDL_GPSetPipeline(pipeline);
}

void
SDL_GPSetUniform(const void *vs_data,
                 size_t vs_size,
                 const void *fs_data,
                 size_t fs_size)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);

  size_t size = vs_size + fs_size;

  SDL_assert(size <= SDL_GP_UNIFORM_FLOATS_MAX * sizeof(float));

  if (vs_size > 0) {
    SDL_assert(vs_data != NULL);
    SDL_memcpy(&_gp.state.uniform.data.bytes[0], vs_data, vs_size);
  }
  if (fs_size > 0) {
    SDL_assert(fs_data != NULL);
    SDL_memcpy(&_gp.state.uniform.data.bytes[vs_size], fs_data, fs_size);
  }

  size_t old_size = _gp.state.uniform.vs_size + _gp.state.uniform.fs_size;

  // If the new uniform size is smaller than the old size, zero out the rest of
  // the uniform data to avoid using stale data.
  if (size < old_size) {
    SDL_memset((Uint8 *)(&_gp.state.uniform) + size, 0, old_size - size);
  }

  _gp.state.uniform.vs_size = (Uint16)vs_size;
  _gp.state.uniform.fs_size = (Uint16)fs_size;
}

void
SDL_GPResetUniform()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);

  SDL_GPSetUniform(NULL, 0, NULL, 0);
}

void
SDL_GPSetBlendMode(SDL_GPBlendMode blend_mode)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  _gp.state.blend_mode = blend_mode;
}

void
SDL_GPResetBlendMode()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  _gp.state.blend_mode = SDL_GP_BLENDMODE_NONE;
}

void
SDL_GPSetColor(SDL_Color color)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  _gp.state.color = color;
}

SDL_Color
SDL_GPGetColor()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  return _gp.state.color;
}

void
SDL_GPResetColor()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  _gp.state.color = (SDL_Color){ 255, 255, 255, 255 };
}

void
SDL_GPSetImage(int channel, SDL_GPImage image)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();
  SDL_assert(channel >= 0 && channel < SDL_GP_TEXTURE_SLOTS_MAX);

  if (_gp.state.texture.images[channel].id == image.id) {
    return;
  }

  _gp.state.texture.images[channel] = image;

  // Recalculate texture count
  int texture_count = _gp.state.texture.count;
  for (int i = SDL_max(channel, texture_count - 1); i >= 0; --i) {
    if (_gp.state.texture.images[i].id != SDL_GP_INVALID_ID) {
      texture_count = i + 1;
      break;
    }
  }

  _gp.state.texture.count = texture_count;
}

void
SDL_GPResetImage(int channel)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();
  SDL_assert(channel >= 0 && channel < SDL_GP_TEXTURE_SLOTS_MAX);

  SDL_GPSetImage(channel, _gp.white_image);
}

void
SDL_GPUnsetImage(int channel)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();
  SDL_assert(channel >= 0 && channel < SDL_GP_TEXTURE_SLOTS_MAX);

  SDL_GPSetImage(channel, (SDL_GPImage){ .id = SDL_GP_INVALID_ID });
}

void
SDL_GPSetSampler(int channel, SDL_GPUSampler *sampler)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();
  SDL_assert(channel >= 0 && channel < SDL_GP_TEXTURE_SLOTS_MAX);

  _gp.state.texture.samplers[channel] = sampler;
}

void
SDL_GPUnsetSampler(int channel)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();
  SDL_assert(channel >= 0 && channel < SDL_GP_TEXTURE_SLOTS_MAX);

  _gp.state.texture.samplers[channel] = NULL;
}

void
SDL_GPResetSampler(int channel)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();
  SDL_assert(channel >= 0 && channel < SDL_GP_TEXTURE_SLOTS_MAX);

  _gp.state.texture.samplers[channel] = _gp.nearest_samplers;
}

// Set the viewport for subsequent draw calls.
void
SDL_GPViewport(int x, int y, int w, int h)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  // If no change in viewport, skip
  if (_gp.state.viewport.x == x && _gp.state.viewport.y == y
      && _gp.state.viewport.w == w && _gp.state.viewport.h == h) {
    return;
  }

  // Try to reuse previous command
  _SDL_GPCommand *cmd = _SDL_GPPrevCommand(1);
  if (!cmd) {
    cmd = _SDL_GPNextCommand();
  } else if (cmd->cmd != _SDL_GP_COMMAND_VIEWPORT) {
    cmd = _SDL_GPNextCommand();
  }

  if (!cmd) {
    return;
  }

  SDL_memset(&cmd->args.viewport, 0, sizeof(SDL_GPIRect));

  SDL_GPIRect viewport = {
    .x = x,
    .y = y,
    .w = w,
    .h = h,
  };

  cmd->cmd           = _SDL_GP_COMMAND_VIEWPORT;
  cmd->args.viewport = viewport;

  // When viewport changes, scissor needs to be updated to keep the same region
  if (!(_gp.state.scissor.w < 0 && _gp.state.scissor.h < 0)) {
    _gp.state.scissor.x += x - _gp.state.viewport.x;
    _gp.state.scissor.y += y - _gp.state.viewport.y;
  }

  _gp.state.viewport   = viewport;
  _gp.state.thickness  = SDL_max(1.0f / w, 1.0f / h);
  _gp.state.projection = _SDL_GPDefaultProjection(w, h);
  _gp.state.mvp        = _SDL_GPMulProjectionTransform(&_gp.state.projection,
                                                       &_gp.state.transform);
}

void
SDL_GPResetViewport()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  SDL_GPViewport(0, 0, _gp.state.frame_size.w, _gp.state.frame_size.h);
}

// Set the scissor for subsequent draw calls.
void
SDL_GPScissor(int x, int y, int w, int h)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  // Skip if scissor is the same
  if (_gp.state.scissor.x == x && _gp.state.scissor.y == y
      && _gp.state.scissor.w == w && _gp.state.scissor.h == h) {
    return;
  }

  // Try to reuse previous command
  _SDL_GPCommand *cmd = _SDL_GPPrevCommand(1);
  if (!cmd || cmd->cmd != _SDL_GP_COMMAND_SCISSOR) {
    cmd = _SDL_GPNextCommand();
  }
  if (!cmd) {
    return;
  }

  // Coordinates scissor relative to viewport
  SDL_GPIRect viewport_scissor = (SDL_GPIRect){
    _gp.state.viewport.x + x, _gp.state.viewport.y + y, w, h
  };

  // Reset scissor
  if (w < 0 && h < 0) {
    viewport_scissor.x = 0;
    viewport_scissor.y = 0;
    viewport_scissor.w = _gp.state.frame_size.w;
    viewport_scissor.h = _gp.state.frame_size.h;
  }

  SDL_memset(&cmd->args.scissor, 0, sizeof(SDL_GPIRect));

  cmd->cmd          = _SDL_GP_COMMAND_SCISSOR;
  cmd->args.scissor = viewport_scissor;

  _gp.state.scissor = (SDL_GPIRect){ .x = x, .y = y, .w = w, .h = h };
}

void
SDL_GPResetScissor()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  SDL_GPScissor(0, 0, -1, -1);
}

void
SDL_GPResetState()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  SDL_GPResetViewport();
  SDL_GPResetScissor();
  SDL_GPResetProjection();
  SDL_GPResetTransform();
  SDL_GPResetBlendMode();
  SDL_GPResetColor();
  SDL_GPResetUniform();
  SDL_GPResetPipeline();
}

static inline bool
_SDL_GPRegionOverlaps(_SDL_GPRegion a, _SDL_GPRegion b)
{
  return !(a.x2 <= b.x1 || b.x2 <= a.x1 || a.y2 <= b.y1 || b.y2 <= a.y1);
}

static bool
_SDL_GPTextureUniformEqual(const SDL_GPTextureUniform *first,
                           const SDL_GPTextureUniform *second)
{
  if (first->count != second->count) {
    return false;
  }
  for (Uint32 channel = 0; channel < SDL_GP_TEXTURE_SLOTS_MAX; ++channel) {
    if (first->images[channel].id != second->images[channel].id ||
        first->samplers[channel] != second->samplers[channel]) {
      return false;
    }
  }
  return true;
}

static bool
_SDL_GPUniformEqual(const SDL_GPUniform *first, const SDL_GPUniform *second)
{
  return first->vs_size == second->vs_size &&
         first->fs_size == second->fs_size &&
         SDL_memcmp(first->data.bytes, second->data.bytes,
                    sizeof(first->data.bytes)) == 0;
}

typedef enum
{
  _SDL_GP_MERGE_SKIPPED,
  _SDL_GP_MERGE_DONE,
  _SDL_GP_MERGE_FAILED
} _SDL_GPMergeResult;

static _SDL_GPMergeResult
_SDL_GPMergeDrawCommands(SDL_GPPipeline pipeline,
                         SDL_GPTextureUniform texture,
                         SDL_GPUniform *uniform,
                         _SDL_GPRegion region,
                         Uint32 vertex_index,
                         Uint32 vertices_count,
                         Uint32 batch_end)
{
#if SDL_GP_OPTIMIZER_DEPTH > 0
  _SDL_GPCommand *prev_cmd = NULL;
  _SDL_GPCommand *inter_cmds[SDL_GP_OPTIMIZER_DEPTH];
  Uint32 inter_cmd_count = 0;

  // Find commands that are mergable
  Uint32 lookup_depht = SDL_GP_OPTIMIZER_DEPTH;
  for (Uint32 depth = 0; depth < lookup_depht; ++depth) {
    _SDL_GPCommand *cmd = _SDL_GPPrevCommand(depth + 1);

    if (!cmd) {
      break; // Stop on nonexistent command
    }

    if (cmd->cmd == _SDL_GP_COMMAND_NONE) {
      lookup_depht++;
      continue; // Command was optimized, continue looking
    }

    if (cmd->cmd != _SDL_GP_COMMAND_DRAW) {
      break; // Stop on scissor or viewport
    }

    // Only command with the same pipeline, texture and uniform can be merged
    if (cmd->args.draw.pipeline.id == pipeline.id
        && _SDL_GPTextureUniformEqual(&texture, &cmd->args.draw.texture)
        && (!uniform || (cmd->args.draw.uniform_index != SDL_GP_IMPOSSIBLE_ID
                         && _SDL_GPUniformEqual(
                            uniform,
                            &_gp.uniforms[cmd->args.draw.uniform_index])))) {
      prev_cmd = cmd; // Found a command to merge with, stop looking
      break;
    } else {
      inter_cmds[inter_cmd_count] = cmd;
      inter_cmd_count++;
    }
  }

  // Can't merge if there is no previous command to merge with
  if (!prev_cmd) {
    return _SDL_GP_MERGE_SKIPPED;
  }

  // Allow merging only if there are no overlapping regions in between
  bool overlaps_next        = false;
  bool overlaps_prev        = false;
  _SDL_GPRegion prev_region = prev_cmd->args.draw.region;
  for (Uint32 i = 0; i < inter_cmd_count; ++i) {
    _SDL_GPRegion inter_region = inter_cmds[i]->args.draw.region;

    if (_SDL_GPRegionOverlaps(region, inter_region)) {
      overlaps_next = true;
      if (overlaps_prev) {
        return _SDL_GP_MERGE_SKIPPED;
      }
    }

    if (_SDL_GPRegionOverlaps(prev_region, inter_region)) {
      overlaps_prev = true;
      if (overlaps_next) {
        return _SDL_GP_MERGE_SKIPPED;
      }
    }
  }

  if (!overlaps_next) { // Merge with the previous draw command
    if (inter_cmd_count > 0) {
      // Can't merge if we don't have enough space for vertices
      Uint32 limit = batch_end ? _gp.vertices_capacity : _gp.vertices_size;
      if ((Uint64)_gp.current_vertex + vertices_count > limit) {
        return _SDL_GP_MERGE_SKIPPED;
      }

      Uint32 prev_end_vertex     = prev_cmd->args.draw.vertex_index
                                   + prev_cmd->args.draw.vertices_count;
      Uint32 prev_vertices_count = _gp.current_vertex - prev_end_vertex;

      // Avoid moving too meny vertices, otherwise it can cause performance
      // regression
      if (prev_vertices_count > _SDL_GP_MOVE_VERTICES_MAX) {
        return _SDL_GP_MERGE_SKIPPED;
      }
      if (!_SDL_GPReserveDraw(vertices_count, 0, 0)) {
        return _SDL_GP_MERGE_FAILED;
      }

      // Re-organized vertices
      SDL_memmove(&_gp.vertices[prev_end_vertex + vertices_count],
                  &_gp.vertices[prev_end_vertex],
                  prev_vertices_count * sizeof(SDL_GPVertex));
      SDL_memcpy(&_gp.vertices[prev_end_vertex],
                 &_gp.vertices[vertex_index + vertices_count],
                 vertices_count * sizeof(SDL_GPVertex));

      // Offset vertices of inter_cmds
      for (Uint32 i = 0; i < inter_cmd_count; ++i) {
        inter_cmds[i]->args.draw.vertex_index += vertices_count;
      }
    }

    // Update draw region and vertices
    prev_region.x1 = SDL_min(prev_region.x1, region.x1);
    prev_region.y1 = SDL_min(prev_region.y1, region.y1);
    prev_region.x2 = SDL_max(prev_region.x2, region.x2);
    prev_region.y2 = SDL_max(prev_region.y2, region.y2);
    prev_cmd->args.draw.vertices_count += vertices_count;
    prev_cmd->args.draw.region = prev_region;
  } else { // Merge with the next draw command
    SDL_assert(inter_cmd_count > 0);

    Uint32 prev_vertices_count = prev_cmd->args.draw.vertices_count;

    // Can't merge if we don't have enough space for vertices
    Uint32 limit = batch_end ? _gp.vertices_capacity : _gp.vertices_size;
    Uint32 end_vertex = batch_end ? batch_end : _gp.current_vertex;
    if ((Uint64)end_vertex + prev_vertices_count > limit ||
        _gp.current_command == _gp.commands_size) {
      return _SDL_GP_MERGE_SKIPPED;
    }

    // Avoid moving too meny vertices, otherwise it can cause performance
    // regression
    if (prev_vertices_count > _SDL_GP_MOVE_VERTICES_MAX) {
      return _SDL_GP_MERGE_SKIPPED;
    }

    Uint32 prev_index = (Uint32)(prev_cmd - _gp.commands);
    if (!_SDL_GPReserveDraw(prev_vertices_count, 1, 0)) {
      return _SDL_GP_MERGE_FAILED;
    }
    _SDL_GPCommand *cmd = _SDL_GPNextCommand();
    if (!cmd) {
      return _SDL_GP_MERGE_FAILED;
    }
    prev_cmd = &_gp.commands[prev_index];

    // Re-organized vertices

    SDL_memmove(&_gp.vertices[vertex_index + prev_vertices_count],
                &_gp.vertices[vertex_index],
                vertices_count * sizeof(SDL_GPVertex));
    SDL_memcpy(&_gp.vertices[vertex_index],
               &_gp.vertices[prev_cmd->args.draw.vertex_index],
               prev_vertices_count * sizeof(SDL_GPVertex));

    // Update draw region and vertices
    prev_region.x1 = SDL_min(prev_region.x1, region.x1);
    prev_region.y1 = SDL_min(prev_region.y1, region.y1);
    prev_region.x2 = SDL_max(prev_region.x2, region.x2);
    prev_region.y2 = SDL_max(prev_region.y2, region.y2);
    _gp.current_vertex += prev_vertices_count;
    vertices_count += prev_vertices_count;

    // Configure the new draw command
    cmd->cmd                      = _SDL_GP_COMMAND_DRAW;
    cmd->args.draw.pipeline       = pipeline;
    cmd->args.draw.texture        = texture;
    cmd->args.draw.region         = prev_region;
    cmd->args.draw.uniform_index  = prev_cmd->args.draw.uniform_index;
    cmd->args.draw.vertex_index   = vertex_index;
    cmd->args.draw.vertices_count = vertices_count;

    // Force skipping the previous draw command
    prev_cmd->cmd = _SDL_GP_COMMAND_NONE;
  }
  return _SDL_GP_MERGE_DONE;
#else
  SDL_GP_UNUSED(pipeline);
  SDL_GP_UNUSED(texture);
  SDL_GP_UNUSED(uniform);
  SDL_GP_UNUSED(region);
  SDL_GP_UNUSED(vertex_index);
  SDL_GP_UNUSED(vertices_count);
  SDL_GP_UNUSED(batch_end);
  return _SDL_GP_MERGE_SKIPPED;
#endif // SDL_GP_OPTIMIZER_DEPTH > 0
}

static void
_SDL_GPQueueDraw(SDL_GPPipeline pipeline,
                 _SDL_GPRegion region,
                 Uint32 vertex_index,
                 Uint32 vertices_count,
                 SDL_GPPrimitiveType primitive_type,
                 Uint32 batch_end)
{
  SDL_GPUniform *uniform = NULL;
  if (_gp.state.pipeline.id != SDL_GP_INVALID_ID) {
    pipeline = _gp.state.pipeline;
    uniform  = &_gp.state.uniform;
  }

  // If the region is completely outside of the viewport, skip the draw call
  if (region.x1 > 1.0f || region.y1 > 1.0f || region.x2 < -1.0f
      || region.y2 < -1.0f) {
    _gp.current_vertex -= vertices_count; // rollback allocated vertices
    return;
  }

  // Try to merge with previous draw command
  if (primitive_type != SDL_GP_PRIMITIVE_TRIANGLE_STRIP
      && primitive_type != SDL_GP_PRIMITIVE_LINE_STRIP) {
    _SDL_GPMergeResult result = _SDL_GPMergeDrawCommands(
        pipeline, _gp.state.texture, uniform, region, vertex_index,
        vertices_count, batch_end);
    if (result == _SDL_GP_MERGE_FAILED) {
      _gp.current_vertex -= vertices_count;
      return;
    }
    if (result == _SDL_GP_MERGE_DONE) return;
  }

  // Try to reuse previous uniform if possible
  Uint32 base_uniform = _gp.current_uniform;
  Uint32 uniform_index = SDL_GP_IMPOSSIBLE_ID;
  if (uniform) {
    SDL_GPUniform *prev_uniform = _SDL_GPPrevUniform();

    bool reuse_uniform
        = prev_uniform
          && _SDL_GPUniformEqual(prev_uniform, uniform);

    if (!reuse_uniform) {
      SDL_GPUniform *next_uniform = _SDL_GPNextUniform();
      if (!next_uniform) {
        _gp.current_vertex -= vertices_count; // rollback allocated vertices
        return;
      }
      *next_uniform = _gp.state.uniform;
    }

    uniform_index
        = _gp.current_uniform - 1; // - 1 since _bxr_painter_next_uniform
                                   // already incremented the index
  }

  // New draw command
  _SDL_GPCommand *cmd = _SDL_GPNextCommand();

  if (!cmd) {
    _gp.current_uniform = base_uniform;
    _gp.current_vertex -= vertices_count; // rollback allocated vertices
    return;
  }

  cmd->cmd                      = _SDL_GP_COMMAND_DRAW;
  cmd->args.draw.pipeline       = pipeline;
  cmd->args.draw.texture        = _gp.state.texture;
  cmd->args.draw.region         = region;
  cmd->args.draw.uniform_index  = uniform_index;
  cmd->args.draw.vertex_index   = vertex_index;
  cmd->args.draw.vertices_count = vertices_count;
}

static void
_SDL_GPDrawSolid(SDL_GPPrimitiveType primitive_type,
                 const SDL_GPVec2 *vertices,
                 Uint32 vertices_count)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  if (vertices_count == 0) {
    return;
  }

  // Setup vertices
  Uint32 vertex_index = _gp.current_vertex;
  SDL_GPVertex *v     = _SDL_GPNextVertices(vertices_count);
  if (!v) {
    return;
  }

  float thickness      = (primitive_type == SDL_GP_PRIMITIVE_POINTS
                          || primitive_type == SDL_GP_PRIMITIVE_LINES
                          || primitive_type == SDL_GP_PRIMITIVE_LINE_STRIP)
                             ? _gp.state.thickness
                             : 1.0f;
  SDL_Color color      = _gp.state.color;
  SDL_GPMat2x3 mvp     = _gp.state.mvp;
  _SDL_GPRegion region = { FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX };

  for (Uint32 i = 0; i < vertices_count; ++i) {
    SDL_GPVec2 p = _SDL_GPMat3MulVec2(&mvp, &vertices[i]);

    region.x1 = SDL_min(region.x1, p.x - thickness);
    region.y1 = SDL_min(region.y1, p.y - thickness);
    region.x2 = SDL_max(region.x2, p.x + thickness);
    region.y2 = SDL_max(region.y2, p.y + thickness);

    v[i].position = p;
    v[i].texcoord = (SDL_GPVec2){ 0.0f, 0.0f };
    v[i].color    = color;
  }

  SDL_GPPipeline pipeline
      = _SDL_GP_FindOrCreatePipeline(primitive_type, _gp.state.blend_mode);

  // Queue draw
  _SDL_GPQueueDraw(
      pipeline, region, vertex_index, vertices_count, primitive_type, 0);
}

void
SDL_GPClear()
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  // Setup vertices
  Uint32 vertices_count = 6;
  Uint32 vertex_index   = _gp.current_vertex;

  SDL_GPVertex *v = _SDL_GPNextVertices(vertices_count);
  if (!v) {
    return;
  }

  // Compute vertices
  const SDL_GPVec2 quad[4] = {
    { -1.0f, -1.0f }, // bottom-left
    { 1.0f, -1.0f },  // bottom-right
    { 1.0f, 1.0f },   // top-right
    { -1.0f, 1.0f }   // top-left
  };

  const SDL_GPVec2 texcoord = { 0.0f, 0.0f };
  SDL_Color color           = _gp.state.color;

  v[0] = (SDL_GPVertex){ .position = quad[0],
                         .texcoord = texcoord,
                         .color    = color };
  v[1] = (SDL_GPVertex){ .position = quad[1],
                         .texcoord = texcoord,
                         .color    = color };
  v[2] = (SDL_GPVertex){ .position = quad[2],
                         .texcoord = texcoord,
                         .color    = color };
  v[3] = (SDL_GPVertex){ .position = quad[2],
                         .texcoord = texcoord,
                         .color    = color };
  v[4] = (SDL_GPVertex){ .position = quad[3],
                         .texcoord = texcoord,
                         .color    = color };
  v[5] = (SDL_GPVertex){ .position = quad[0],
                         .texcoord = texcoord,
                         .color    = color };

  _SDL_GPRegion region = { -1.0f, -1.0f, 1.0f, 1.0f };

  SDL_GPPipeline pipeline = _SDL_GP_FindOrCreatePipeline(
      SDL_GP_PRIMITIVE_TRIANGLES, _gp.state.blend_mode);

  _SDL_GPQueueDraw(pipeline,
                   region,
                   vertex_index,
                   vertices_count,
                   SDL_GP_PRIMITIVE_TRIANGLES, 0);
}

void
SDL_GPDraw(SDL_GPPrimitiveType primitive_type,
           const SDL_GPVertex *vertices,
           Uint32 vertices_count)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  if (vertices_count == 0) {
    return;
  }

  // Setup vertices
  Uint32 vertex_index = _gp.current_vertex;
  SDL_GPVertex *v     = _SDL_GPNextVertices(vertices_count);
  if (!v) {
    return;
  }

  float thickness      = (primitive_type == SDL_GP_PRIMITIVE_POINTS
                          || primitive_type == SDL_GP_PRIMITIVE_LINES
                          || primitive_type == SDL_GP_PRIMITIVE_LINE_STRIP)
                             ? _gp.state.thickness
                             : 1.0f;
  SDL_GPMat2x3 mvp     = _gp.state.mvp;
  _SDL_GPRegion region = { FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX };

  for (Uint32 i = 0; i < vertices_count; ++i) {
    SDL_GPVec2 p = _SDL_GPMat3MulVec2(&mvp, &vertices[i].position);

    region.x1 = SDL_min(region.x1, p.x - thickness);
    region.y1 = SDL_min(region.y1, p.y - thickness);
    region.x2 = SDL_max(region.x2, p.x + thickness);
    region.y2 = SDL_max(region.y2, p.y + thickness);

    v[i].position = p;
    v[i].texcoord = vertices[i].texcoord;
    v[i].color    = vertices[i].color;
  }

  SDL_GPPipeline pipeline
      = _SDL_GP_FindOrCreatePipeline(primitive_type, _gp.state.blend_mode);

  // Queue draw
  _SDL_GPQueueDraw(
      pipeline, region, vertex_index, vertices_count, primitive_type, 0);
}

typedef struct _SDL_GPGradientUniform
{
  float geometry0[4];
  float geometry1[4];
  float clip[4];
  float stop_colors[SDL_GP_GRADIENT_STOPS_MAX][4];
  float stop_offsets[SDL_GP_GRADIENT_STOPS_MAX];
} _SDL_GPGradientUniform;

#ifndef SDL_GP_GRADIENT_SPV_PATH
#define SDL_GP_GRADIENT_SPV_PATH "deps/sdl_gp/shaders/gradient.frag.spv"
#endif

static void *_SDL_GPLoadGradientShaderCode(size_t *code_size)
{
  const char *configured = SDL_GP_GRADIENT_SPV_PATH;
  if (configured != NULL && configured[0] != '\0') {
    void *code = SDL_LoadFile(configured, code_size);
    if (code != NULL) {
      return code;
    }
  }

  // Installed binaries live in lib/eview while generated assets are installed
  // under share/SDL_gp. Keep the build-tree path above as the fast path, then
  // resolve the installed asset relative to the executable.
  const char *base = SDL_GetBasePath();
  if (base != NULL && base[0] != '\0') {
    static const char *const suffixes[] = {
      "deps/sdl_gp/shaders/gradient.frag.spv",
      "../../share/SDL_gp/shaders/gradient.frag.spv",
      "../share/SDL_gp/shaders/gradient.frag.spv",
      "share/SDL_gp/shaders/gradient.frag.spv",
      "shaders/gradient.frag.spv",
    };
    for (size_t i = 0; i < sizeof(suffixes) / sizeof(suffixes[0]); ++i) {
      char *candidate = NULL;
      if (SDL_asprintf(&candidate, "%s%s", base, suffixes[i]) < 0 ||
          candidate == NULL) {
        continue;
      }
      void *code = SDL_LoadFile(candidate, code_size);
      SDL_free(candidate);
      if (code != NULL) {
        return code;
      }
    }
  }

  return SDL_LoadFile("deps/sdl_gp/shaders/gradient.frag.spv", code_size);
}

static bool
_SDL_GPGradientSetupShader(void)
{
  if (_gp.gradient_shader_frag.id != SDL_GP_INVALID_ID) {
    return true;
  }

  if (!(SDL_GetGPUShaderFormats(_gp.desc.gpu_device)
        & SDL_GPU_SHADERFORMAT_SPIRV)) {
    _SDL_GPSetError(SDL_GP_ERROR_GRADIENT_UNAVAILABLE);
    return false;
  }

  size_t code_size = 0;
  void *code = _SDL_GPLoadGradientShaderCode(&code_size);
  if (!code) {
    _SDL_GPSetError(SDL_GP_ERROR_GRADIENT_UNAVAILABLE);
    return false;
  }

  SDL_GPShaderDesc shader_desc = {
    .code_size = code_size,
    .code = (const Uint8 *)code,
    .entrypoint = "main",
    .stage = SDL_GPU_SHADERSTAGE_FRAGMENT,
    .format = SDL_GPU_SHADERFORMAT_SPIRV,
    .num_samplers = SDL_GP_TEXTURE_SLOTS_MAX,
    .num_storage_textures = 0,
    .num_storage_buffers = 0,
    .num_uniform_buffers = 1,
  };
  _gp.gradient_shader_frag = SDL_GPCreateShader(&shader_desc);
  SDL_free(code);
  return _gp.gradient_shader_frag.id != SDL_GP_INVALID_ID;
}

static SDL_GPPipeline
_SDL_GPGradientFindOrCreatePipeline(SDL_GPBlendMode blend_mode)
{
  if (blend_mode >= SDL_GP_BLENDMODE_SIZE) {
    return (SDL_GPPipeline){ .id = SDL_GP_INVALID_ID };
  }
  SDL_GPPipeline pipeline = _gp.gradient_pipelines[blend_mode];
  if (pipeline.id == SDL_GP_INVALID_ID) {
    pipeline = SDL_GPCreatePipeline(_gp.shader_vert,
                                    _gp.gradient_shader_frag,
                                    SDL_GP_PRIMITIVE_TRIANGLES,
                                    blend_mode);
    _gp.gradient_pipelines[blend_mode] = pipeline;
  }
  return pipeline;
}

bool
SDL_GPDrawGradientTriangles(const SDL_GPGradient *gradient,
                            const SDL_GPVertex *vertices,
                            Uint32 vertices_count)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(_gp.current_state > 0);

  if (!gradient || !vertices || vertices_count == 0 || vertices_count % 3 != 0
      || !gradient->stops || gradient->stop_count == 0
      || (gradient->type != SDL_GP_GRADIENT_LINEAR
          && gradient->type != SDL_GP_GRADIENT_RADIAL)) {
    _SDL_GPSetError(SDL_GP_ERROR_PATTERN_UNAVAILABLE);
    return false;
  }
  if (!isfinite(gradient->x0) || !isfinite(gradient->y0)
      || !isfinite(gradient->r0) || !isfinite(gradient->x1)
      || !isfinite(gradient->y1) || !isfinite(gradient->r1)
      || gradient->r0 < 0.0f || gradient->r1 < 0.0f) {
    _SDL_GPSetError(SDL_GP_ERROR_GRADIENT_UNAVAILABLE);
    return false;
  }
  for (Uint32 i = 0; i < gradient->stop_count; ++i) {
    const SDL_GPGradientStop *stop = &gradient->stops[i];
    if (!isfinite(stop->offset) || stop->offset < 0.0f
        || stop->offset > 1.0f || !isfinite(stop->r)
        || !isfinite(stop->g) || !isfinite(stop->b)
        || !isfinite(stop->a)
        || (i > 0 && stop->offset < gradient->stops[i - 1].offset)) {
      _SDL_GPSetError(SDL_GP_ERROR_PATTERN_UNAVAILABLE);
      return false;
    }
  }
  if (!_SDL_GPGradientSetupShader()) {
    return false;
  }

  Uint32 batches = gradient->stop_count <= SDL_GP_GRADIENT_STOPS_MAX
                     ? 1
                     : 1 + (gradient->stop_count - SDL_GP_GRADIENT_STOPS_MAX
                            + SDL_GP_GRADIENT_STOPS_MAX - 2)
                               / (SDL_GP_GRADIENT_STOPS_MAX - 1);
  Uint64 needed_vertices = (Uint64)vertices_count * batches;
  if (!_SDL_GPReserveDraw(needed_vertices, batches, batches)) {
    return false;
  }

  SDL_GPPipeline pipeline
      = _SDL_GPGradientFindOrCreatePipeline(_gp.state.blend_mode);
  if (pipeline.id == SDL_GP_INVALID_ID) {
    return false;
  }

  SDL_GPPipeline saved_pipeline = _gp.state.pipeline;
  SDL_GPUniform saved_uniform = _gp.state.uniform;
  SDL_GPMat2x3 mvp = _gp.state.mvp;
  Uint32 start = 0;
  while (start < gradient->stop_count) {
    Uint32 count = SDL_min(SDL_GP_GRADIENT_STOPS_MAX,
                           gradient->stop_count - start);
    if (start + count < gradient->stop_count) {
      ++count;
    }
    if (count > SDL_GP_GRADIENT_STOPS_MAX) {
      count = SDL_GP_GRADIENT_STOPS_MAX;
    }

    _SDL_GPGradientUniform uniform = { 0 };
    uniform.geometry0[0] = gradient->x0;
    uniform.geometry0[1] = gradient->y0;
    uniform.geometry0[2] = gradient->r0;
    uniform.geometry0[3] = (float)count;
    uniform.geometry1[0] = gradient->x1;
    uniform.geometry1[1] = gradient->y1;
    uniform.geometry1[2] = gradient->r1;
    uniform.geometry1[3] = gradient->type == SDL_GP_GRADIENT_RADIAL ? 1.0f : 0.0f;
    uniform.clip[0] = start == 0 ? -FLT_MAX : gradient->stops[start].offset;
    Uint32 end = start + count - 1;
    uniform.clip[1] = end + 1 == gradient->stop_count
                         ? FLT_MAX
                         : gradient->stops[end].offset;
    uniform.clip[2] = end + 1 == gradient->stop_count ? 1.0f : 0.0f;
    for (Uint32 i = 0; i < count; ++i) {
      const SDL_GPGradientStop *stop = &gradient->stops[start + i];
      uniform.stop_offsets[i] = stop->offset;
      uniform.stop_colors[i][0] = stop->r;
      uniform.stop_colors[i][1] = stop->g;
      uniform.stop_colors[i][2] = stop->b;
      uniform.stop_colors[i][3] = stop->a;
    }

    Uint32 vertex_index = _gp.current_vertex;
    SDL_GPVertex *dst = _SDL_GPNextVertices(vertices_count);
    if (!dst) {
      _gp.state.pipeline = saved_pipeline;
      _gp.state.uniform = saved_uniform;
      return false;
    }
    _SDL_GPRegion region = { FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX };
    for (Uint32 i = 0; i < vertices_count; ++i) {
      SDL_GPVec2 p = _SDL_GPMat3MulVec2(&mvp, &vertices[i].position);
      region.x1 = SDL_min(region.x1, p.x);
      region.y1 = SDL_min(region.y1, p.y);
      region.x2 = SDL_max(region.x2, p.x);
      region.y2 = SDL_max(region.y2, p.y);
      dst[i] = vertices[i];
      dst[i].position = p;
    }

    _gp.state.pipeline = pipeline;
    SDL_GPSetUniform(NULL, 0, &uniform, sizeof(uniform));
    needed_vertices -= vertices_count;
    _SDL_GPQueueDraw(pipeline,
                     region,
                     vertex_index,
                     vertices_count,
                     SDL_GP_PRIMITIVE_TRIANGLES,
                     _gp.current_vertex + (Uint32)needed_vertices);
    if (start + count == gradient->stop_count) {
      break;
    }
    start += count - 1;
  }
  _gp.state.pipeline = saved_pipeline;
  _gp.state.uniform = saved_uniform;
  return true;
}

static bool
_SDL_GPPatternSetupShader(void)
{
  if (_gp.pattern_shader_frag.id != SDL_GP_INVALID_ID) {
    return true;
  }
  const SDL_GPUShaderFormat formats =
      SDL_GetGPUShaderFormats(_gp.desc.gpu_device);
  SDL_GPUShaderFormat format;
  const Uint8 *code;
  size_t code_size;
  const char *entrypoint = "main";
  if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
    format = SDL_GPU_SHADERFORMAT_SPIRV;
    code = _shader_pattern_frag_spv;
    code_size = _shader_pattern_frag_spv_len;
  } else if (formats & SDL_GPU_SHADERFORMAT_MSL) {
    format = SDL_GPU_SHADERFORMAT_MSL;
    code = _shader_pattern_frag_msl;
    code_size = _shader_pattern_frag_msl_len;
    entrypoint = "main0";
  } else if (formats & SDL_GPU_SHADERFORMAT_DXIL) {
    format = SDL_GPU_SHADERFORMAT_DXIL;
    code = _shader_pattern_frag_dxil;
    code_size = _shader_pattern_frag_dxil_len;
  } else {
    _SDL_GPSetError(SDL_GP_ERROR_PATTERN_UNAVAILABLE);
    return false;
  }
  SDL_GPShaderDesc shader_desc = {
    .code_size = code_size,
    .code = code,
    .entrypoint = entrypoint,
    .stage = SDL_GPU_SHADERSTAGE_FRAGMENT,
    .format = format,
    .num_samplers = SDL_GP_TEXTURE_SLOTS_MAX,
    .num_storage_textures = 0,
    .num_storage_buffers = 0,
    .num_uniform_buffers = 1,
  };
  _gp.pattern_shader_frag = SDL_GPCreateShader(&shader_desc);
  return _gp.pattern_shader_frag.id != SDL_GP_INVALID_ID;
}

static SDL_GPPipeline
_SDL_GPPatternFindOrCreatePipeline(SDL_GPBlendMode blend_mode)
{
  if (blend_mode >= SDL_GP_BLENDMODE_SIZE) {
    return (SDL_GPPipeline){ .id = SDL_GP_INVALID_ID };
  }
  SDL_GPPipeline pipeline = _gp.pattern_pipelines[blend_mode];
  if (pipeline.id == SDL_GP_INVALID_ID) {
    pipeline = SDL_GPCreatePipeline(_gp.shader_vert, _gp.pattern_shader_frag,
                                    SDL_GP_PRIMITIVE_TRIANGLES, blend_mode);
    _gp.pattern_pipelines[blend_mode] = pipeline;
  }
  return pipeline;
}

bool
SDL_GPDrawPatternTriangles(const SDL_GPPattern *pattern, int channel,
                           const SDL_GPVertex *vertices, Uint32 vertices_count)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  SDL_assert(_gp.current_state > 0);
  if (!pattern || !vertices || vertices_count == 0 || vertices_count % 3 != 0 ||
      channel < 0 || channel >= SDL_GP_TEXTURE_SLOTS_MAX ||
      !isfinite(pattern->width) || !isfinite(pattern->height) ||
      pattern->width <= 0.0f || pattern->height <= 0.0f ||
      _gp.state.texture.count <= (Uint32)channel ||
      _gp.state.texture.images[channel].id == SDL_GP_INVALID_ID) {
    _SDL_GPSetError(SDL_GP_ERROR_PATTERN_UNAVAILABLE);
    return false;
  }
  if (!_SDL_GPPatternSetupShader()) return false;
  if (!_SDL_GPReserveDraw(vertices_count, 1, 1)) {
    return false;
  }
  SDL_GPPipeline pipeline = _SDL_GPPatternFindOrCreatePipeline(
      _gp.state.blend_mode);
  if (pipeline.id == SDL_GP_INVALID_ID) return false;

  SDL_GPPipeline saved_pipeline = _gp.state.pipeline;
  SDL_GPUniform saved_uniform = _gp.state.uniform;
  SDL_GPMat2x3 mvp = _gp.state.mvp;
  const Uint32 vertex_index = _gp.current_vertex;
  SDL_GPVertex *dst = _SDL_GPNextVertices(vertices_count);
  if (!dst) return false;
  _SDL_GPRegion region = { FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX };
  for (Uint32 i = 0; i < vertices_count; ++i) {
    SDL_GPVec2 position = _SDL_GPMat3MulVec2(&mvp, &vertices[i].position);
    if (!isfinite(position.x) || !isfinite(position.y) ||
        !isfinite(vertices[i].texcoord.x) || !isfinite(vertices[i].texcoord.y)) {
      _gp.current_vertex = vertex_index;
      _gp.state.pipeline = saved_pipeline;
      _gp.state.uniform = saved_uniform;
      _SDL_GPSetError(SDL_GP_ERROR_PATTERN_UNAVAILABLE);
      return false;
    }
    region.x1 = SDL_min(region.x1, position.x);
    region.y1 = SDL_min(region.y1, position.y);
    region.x2 = SDL_max(region.x2, position.x);
    region.y2 = SDL_max(region.y2, position.y);
    dst[i] = vertices[i];
    dst[i].position = position;
  }
  struct { float width, height, repeat_x, repeat_y; } uniform = {
    pattern->width, pattern->height,
    pattern->repeat_x ? 1.0f : 0.0f,
    pattern->repeat_y ? 1.0f : 0.0f,
  };
  _gp.state.pipeline = pipeline;
  SDL_GPSetUniform(NULL, 0, &uniform, sizeof(uniform));
  _SDL_GPQueueDraw(pipeline, region, vertex_index, vertices_count,
                   SDL_GP_PRIMITIVE_TRIANGLES, _gp.current_vertex);
  _gp.state.pipeline = saved_pipeline;
  _gp.state.uniform = saved_uniform;
  return true;
}

void
SDL_GPDrawPoints(const SDL_GPPoint *points, Uint32 count)
{
  _SDL_GPDrawSolid(SDL_GP_PRIMITIVE_POINTS, points, count);
}

void
SDL_GPDrawPoint(SDL_GPPoint point)
{
  SDL_GPDrawPoints(&point, 1);
}

void
SDL_GPDrawLines(const SDL_GPLine *lines, Uint32 count)
{
  if (count > SDL_MAX_UINT32 / 2) {
    _SDL_GPSetError(SDL_GP_ERROR_VERTICES_FULL);
    return;
  }
  _SDL_GPDrawSolid(
      SDL_GP_PRIMITIVE_LINES, (const SDL_GPVec2 *)lines, count * 2);
}

void
SDL_GPDrawLine(SDL_GPLine line)
{
  SDL_GPDrawLines(&line, 1);
}

void
SDL_GPDrawLinesStrip(const SDL_GPVec2 *points, Uint32 count)
{
  _SDL_GPDrawSolid(SDL_GP_PRIMITIVE_LINE_STRIP, points, count);
}

void
SDL_GPDrawFilledTriangles(const SDL_GPTriangle *triangles, Uint32 count)
{
  if (count > SDL_MAX_UINT32 / 3) {
    _SDL_GPSetError(SDL_GP_ERROR_VERTICES_FULL);
    return;
  }
  _SDL_GPDrawSolid(
      SDL_GP_PRIMITIVE_TRIANGLES, (const SDL_GPVec2 *)triangles, count * 3);
}

void
SDL_GPDrawFilledTriangle(SDL_GPTriangle triangle)
{
  SDL_GPDrawFilledTriangles(&triangle, 1);
}

void
SDL_GPDrawFilledTrianglesStrip(const SDL_GPVec2 *points, Uint32 count)
{
  _SDL_GPDrawSolid(SDL_GP_PRIMITIVE_TRIANGLE_STRIP, points, count);
}

void
SDL_GPDrawFilledRects(const SDL_GPRect *rects, Uint32 count)
{
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  if (count == 0) {
    return;
  }

  // Setup vertices
  if (count > SDL_MAX_UINT32 / 6) {
    _SDL_GPSetError(SDL_GP_ERROR_VERTICES_FULL);
    return;
  }
  Uint32 total_vertices = count * 6; // 2 triangles per rect, 3 vertices each
  Uint32 vertex_index   = _gp.current_vertex;
  SDL_GPVertex *v       = _SDL_GPNextVertices(total_vertices);
  if (!v) {
    return;
  }

  // Compute vertices
  const SDL_GPRect *rect = rects;
  SDL_Color color        = _gp.state.color;
  SDL_GPMat2x3 mvp       = _gp.state.mvp;
  _SDL_GPRegion region   = { FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX };

  for (Uint32 i = 0; i < count; ++i, ++rect) {
    SDL_GPVec2 quad[4] = {
      { rect->x, rect->y + rect->h },           // bottom-left
      { rect->x + rect->w, rect->y + rect->h }, // bottom-right
      { rect->x + rect->w, rect->y },           // top-right
      { rect->x, rect->y },                     // top-left
    };

    _SDL_GPTransform(&mvp, quad, quad, 4);

    for (Uint32 j = 0; j < 4; ++j) {
      region.x1 = SDL_min(region.x1, quad[j].x);
      region.y1 = SDL_min(region.y1, quad[j].y);
      region.x2 = SDL_max(region.x2, quad[j].x);
      region.y2 = SDL_max(region.y2, quad[j].y);
    }

    const SDL_GPVec2 texcoords[4] = {
      { 0.0f, 1.0f }, // bottom-left
      { 1.0f, 1.0f }, // bottom-right
      { 1.0f, 0.0f }, // top-right
      { 0.0f, 0.0f }  // top-left
    };

    // Make two triangles to form the quad
    v[0] = (SDL_GPVertex){ .position = quad[0],
                           .texcoord = texcoords[0],
                           .color    = color };
    v[1] = (SDL_GPVertex){ .position = quad[1],
                           .texcoord = texcoords[1],
                           .color    = color };
    v[2] = (SDL_GPVertex){ .position = quad[2],
                           .texcoord = texcoords[2],
                           .color    = color };
    v[3] = (SDL_GPVertex){ .position = quad[3],
                           .texcoord = texcoords[3],
                           .color    = color };
    v[4] = (SDL_GPVertex){ .position = quad[0],
                           .texcoord = texcoords[0],
                           .color    = color };
    v[5] = (SDL_GPVertex){ .position = quad[2],
                           .texcoord = texcoords[2],
                           .color    = color };
    v += 6;
  }

  // Queue draw
  SDL_GPPipeline pipeline = _SDL_GP_FindOrCreatePipeline(
      SDL_GP_PRIMITIVE_TRIANGLES, _gp.state.blend_mode);

  _SDL_GPQueueDraw(pipeline,
                   region,
                   vertex_index,
                   total_vertices,
                   SDL_GP_PRIMITIVE_TRIANGLES, 0);
}

void
SDL_GPDrawFilledRect(SDL_GPRect rect)
{
  SDL_GPDrawFilledRects(&rect, 1);
}

void
SDL_GPDrawTexturedRects(int channel,
                        const SDL_GPTexturedRect *rects,
                        Uint32 count)
{
  SDL_assert(channel >= 0 && channel < SDL_GP_TEXTURE_SLOTS_MAX);
  SDL_assert(_gp.initialized == _SDL_GP_INIT_COOKIE);
  _SDL_GP_ASSERT_BEGIN();

  // Get image info
  SDL_GPImage image = _gp.state.texture.images[channel];

  int width  = SDL_GPGetImageWidth(image);
  int height = SDL_GPGetImageHeight(image);
  if (width <= 0 || height <= 0) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "Invalid image dimensions for channel %d",
                channel);
    return;
  }

  if (count == 0) {
    return;
  }

  // Setup vertices
  if (count > SDL_MAX_UINT32 / 6) {
    _SDL_GPSetError(SDL_GP_ERROR_VERTICES_FULL);
    return;
  }
  Uint32 total_vertices  = count * 6; // 2 triangles per rect, 3 vertices each
  Uint32 vertex_index    = _gp.current_vertex;
  SDL_GPVertex *vertices = _SDL_GPNextVertices(total_vertices);
  if (!vertices) {
    return;
  }

  float iw = 1.0f / (float)width;
  float ih = 1.0f / (float)height;

  // Compute vertices
  SDL_GPMat2x3 mvp     = _gp.state.mvp;
  SDL_Color color      = _gp.state.color;
  _SDL_GPRegion region = { FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX };

  for (Uint32 i = 0; i < count; ++i) {
    SDL_GPVec2 quad[4] = {
      { rects[i].dst.x, rects[i].dst.y + rects[i].dst.h }, // bottom left
      { rects[i].dst.x + rects[i].dst.w,
        rects[i].dst.y + rects[i].dst.h },                 // bottom right
      { rects[i].dst.x + rects[i].dst.w, rects[i].dst.y }, // top right
      { rects[i].dst.x, rects[i].dst.y },                  // top left
    };

    _SDL_GPTransform(&mvp, quad, quad, 4);

    for (Uint32 j = 0; j < 4; ++j) {
      region.x1 = SDL_min(region.x1, quad[j].x);
      region.y1 = SDL_min(region.y1, quad[j].y);
      region.x2 = SDL_max(region.x2, quad[j].x);
      region.y2 = SDL_max(region.y2, quad[j].y);
    }

    float tl = rects[i].src.x * iw;
    float tt = rects[i].src.y * ih;
    float tr = (rects[i].src.x + rects[i].src.w) * iw;
    float tb = (rects[i].src.y + rects[i].src.h) * ih;

    SDL_GPVec2 vtexquad[4] = {
      { tl, tb }, // bottom-left
      { tr, tb }, // bottom-right
      { tr, tt }, // top-right
      { tl, tt }  // top-left
    };

    SDL_GPVertex *v = &vertices[i * 6];

    v[0] = (SDL_GPVertex){ .position = quad[0],
                           .texcoord = vtexquad[0],
                           .color    = color };
    v[1] = (SDL_GPVertex){ .position = quad[1],
                           .texcoord = vtexquad[1],
                           .color    = color };
    v[2] = (SDL_GPVertex){ .position = quad[2],
                           .texcoord = vtexquad[2],
                           .color    = color };
    v[3] = (SDL_GPVertex){ .position = quad[3],
                           .texcoord = vtexquad[3],
                           .color    = color };
    v[4] = (SDL_GPVertex){ .position = quad[0],
                           .texcoord = vtexquad[0],
                           .color    = color };
    v[5] = (SDL_GPVertex){ .position = quad[2],
                           .texcoord = vtexquad[2],
                           .color    = color };
  }

  // Queue draw
  SDL_GPPipeline pipeline = _SDL_GP_FindOrCreatePipeline(
      SDL_GP_PRIMITIVE_TRIANGLES, _gp.state.blend_mode);

  _SDL_GPQueueDraw(pipeline,
                   region,
                   vertex_index,
                   total_vertices,
                   SDL_GP_PRIMITIVE_TRIANGLES, 0);
}

void
SDL_GPDrawTexturedRect(int channel, SDL_GPTexturedRect rect)
{
  SDL_GPDrawTexturedRects(channel, &rect, 1);
}

#undef SDL_GP_THREAD_LOCAL
#endif // SDL_GP_IMPLEMENTATION
