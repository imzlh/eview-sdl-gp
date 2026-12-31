# SDL_gp 🏁🏎️

> An immediate-mode 2D (g)raphic (p)ainter for `SDL3`.

This is a port of [sokol_gp](https://github.com/edubart/sokol_gp) to SDL3, with one main difference:

`sokol_gp` relies on sokol, which manages resources internally. SDL_gpu is lower-level and does not; So `SDL_gp` provides a simple resource management system very similar to sokol's.

# Samples

Primitive:

![Screenshot of primite](images/sample-primitive.png)

Rectangle:

![Screenshot of rectangles](images/sample-rect.png)

Sprite:

![Screenshot of sprite](images/sample-sprite.png)

Blendmode:

![Screenshot of blendmode](images/sample-blend.png)

# Getting Started

If you want to jump in the right way, check out the [samples](./samples) folder.

here is a simple example to draw a red rectangle:

```c
// Acquire a command buffer for the current frame
SDL_GPUCommandBuffer *cmd_buffer = SDL_AcquireGPUCommandBuffer(device);

// Begin a new frame
SDL_GPBegin(WINDOW_WIDTH, WINDOW_HEIGHT);
{
    // Clear the screen to black.
    SDL_GPSetColor((SDL_Color){ 0, 0, 0, 255 });
    SDL_GPClear();

    // Draw a red filled rectangle.
    SDL_GPSetColor((SDL_Color){ 255, 0, 0, 255 });
    {
        SDL_GPDrawRectFilled((SDL_GPRect){ 10, 10, 100, 100 });
    }

    // The caller can render to a swapchain or to a texture. Here we render to
    // the swapchain.
    SDL_GPUTexture *swapchain_texture = NULL;

    SDL_WaitAndAcquireGPUSwapchainTexture(
        cmd_buffer, window, &swapchain_texture, NULL, NULL);

    SDL_GPFlush(cmd_buffer, swapchain_texture);
}
SDL_GPEnd();
SDL_SubmitGPUCommandBuffer(cmd_buffer);

SDL_Delay(DELTA_TIME_MS);
```

# Quick Reference

Error API:

```c
// Get the last error that occurred in SDL_gp. Returns SDL_GP_ERROR_NONE if no
// error has occurred.
SDL_GP_Error SDL_GPGetLastError(void);

// Get a human-readable string describing an SDL_GP_Error value. Returns
// "Unknown error" if the error value is not recognized.
const char *SDL_GPGetErrorMessage(SDL_GP_Error error);
```

Image API:

```c
  // Create an image from an SDL_Surface. Returns an invalid image if creation
  // failed, use SDL_GPGetLastError() to get more information about the error.
  SDL_GPImage SDL_GPCreateImage(SDL_Surface *surface);

  // Create an empty sampler/color-target image using the swapchain format.
  // Its contents are undefined until written or cleared by a render pass.
  SDL_GPImage SDL_GPCreateRenderImage(int width, int height);

  // Destroy an image and free its resources.
  void SDL_GPDestroyImage(SDL_GPImage image);

  // Get the GPU texture associated with an image. Returns NULL if the image is
  // invalid.
  SDL_GPUTexture *SDL_GPGetImageGPUTexture(SDL_GPImage image);

  // Get the width of an image in pixels. Returns 0 if the image is invalid.
  int SDL_GPGetImageWidth(SDL_GPImage image);

  // Get the height of an image in pixels. Returns 0 if the image is invalid.
  int SDL_GPGetImageHeight(SDL_GPImage image);
```

`SDL_GPCreateRenderImage` creates a GPU texture suitable for both sampling and
rendering. Use `SDL_GPFlushTarget` when flushing into it so viewport and scissor
coordinates are scaled to the target's actual pixel dimensions.

Shader API:

```c
  // Create a shader from vertex and fragment shader descriptions. Returns an
  // invalid shader if creation failed, Use SDL_GPGetLastError() to get more
  // information about the error.
  SDL_GPShader SDL_GPCreateShader(SDL_GPShaderDesc *desc);

  // Get the SDL shader associated with a SDL_gp shader. Returns NULL if the
  // shader is invalid.
  SDL_GPUShader *SDL_GPGetGPUShader(SDL_GPShader shader);

  // Destroy a shader and free its resources.
  void SDL_GPDestroyShader(SDL_GPShader shader);
```

Gradient draws use a separate fragment shader and a shared pipeline per blend
mode. `SDL_GPDrawGradientTriangles` accepts any finite, ordered stop list; the
shader batch holds at most `SDL_GP_GRADIENT_STOPS_MAX` stops, and SDL_gp splits
larger lists into adjacent non-overlapping parameter intervals. Vertex
`texcoord` values are gradient-local coordinates. The current runtime backend
loads `shaders/gradient.frag.spv` when the first gradient is drawn and requires
a GPU driver that accepts SPIR-V. Set `SDL_GP_GRADIENT_SPV_PATH` at compile time
to use a different asset location. Other painter operations continue to use
the regular SDL_gp shaders on backends without this gradient asset.

Build optional gradient assets with the `SDL_gp_gradient_shader` CMake target.
CMake uses `glslc` or `glslangValidator` for SPIR-V, `dxc` and
`shaders/gradient.frag.hlsl` for DXIL, and Apple's `xcrun metal`/`metallib`
tools with `shaders/gradient.frag.msl` for a Metal library. Each toolchain is
detected independently; configure reports enabled and unavailable formats,
and missing tools do not fail configure or the ordinary build. Generated files
live in the build tree and install under `share/SDL_gp/shaders`. When CMake can
build SPIR-V, it defines `SDL_GP_GRADIENT_SPV_PATH` to a relative build asset
path for linked SDL_gp consumers. The runtime resolves that path from the
executable directory and then checks the installed `share/SDL_gp/shaders`
location, so an installed binary does not depend on the build tree. With no
SPIR-V compiler, CMake defines an empty path and gradient calls report
unavailable instead of probing a source-tree-relative default path. Standalone
consumers may set the macro themselves to a staged asset path.

The current runtime loader consumes only SPIR-V. DXIL and Metal assets are
packaged for backend integration but do not enable gradient rendering on those
backends until the runtime selects and loads those formats.

Pattern draws use fragment shaders embedded in `SDL_gp.h` for SPIR-V, DXIL, and
MSL, like the common painter. They do not depend on runtime shader paths or
optional gradient generation. Metal receives MSL source with entry point
`main0`. Asset provenance and regeneration commands are in
[`shaders/README.md`](shaders/README.md).

Pipeline API:

```c
  // Create a graphics pipeline, Returns an invalid pipeline if creation failed,
  // Use SDL_GPGetLastError() to get more information about the error.
  SDL_GPPipeline
  SDL_GPCreatePipeline(SDL_GPShader shader_vert,
                       SDL_GPShader shader_frag,
                       SDL_GPPrimitiveType primitive_type,
                       SDL_GPBlendMode blend_mode);

  // Destroy a graphics pipeline and free its resources.
  void SDL_GPDestroyPipeline(SDL_GPPipeline pipeline);

  // Get the GPU graphics pipeline associated with a SDL_gp pipeline. Returns
  // NULL if the pipeline is invalid.
  SDL_GPUGraphicsPipeline *SDL_GPGetGPUPipeline(SDL_GPPipeline pipeline);
```

Painter API:

```c

  // Setup SDL_GP context. Returns false if setup failed, use
  // SDL_GPGetLastError() to get more information about the error.
  bool SDL_GPSetup(SDL_GPDesc *desc);

  // Shutdown SDL_GP context.
  void SDL_GPShutdown(void);

  // Begin recording draw calls after SDL_GPSetup. This establishes painter
  // state only; a command buffer and swapchain texture are not required until
  // flushing. An offscreen pass may precede swapchain acquisition. Record
  // sequential targets as Begin -> draw -> FlushTarget -> End, then start the
  // next pass; each pass may flush into the same command buffer. Balance every
  // successful Begin with End before submitting the command buffer.
  // If return false then an error occurred and the frame should be skipped,
  // use SDL_GPGetLastError() to get more information about the error.
  bool SDL_GPBegin(int width, int height);

  // Flush the recorded draw calls to the GPU. Returns false if an error
  // occurred, use SDL_GPGetLastError() to get more information about the error.
  bool SDL_GPFlush(SDL_GPUCommandBuffer *cmd_buffer, SDL_GPUTexture *texture);

  // Flush to a target with explicit actual pixel dimensions. The dimensions
  // must be positive and match the target texture.
  bool SDL_GPFlushTarget(SDL_GPUCommandBuffer *cmd_buffer,
                         SDL_GPUTexture *texture,
                         int target_width,
                         int target_height);

  // End recording draw calls for the current frame.
  void SDL_GPEnd(void);

  // Set the coordinate space boundaries in the current viewport.
  void SDL_GPSetProjection(float left, float right, float bottom, float top);

  // Reset the projection to the default coordinate space, which is the
  // coordinate of the current viewport.
  void SDL_GPResetProjection(void);

  // Save the current transform matrix on the transform stack. To be pop later
  // with SDL_GPPopTransform.
  void SDL_GPPushTransform(void);

  // Restore the transform matrix from the top of the transform stack.
  void SDL_GPPopTransform(void);

  // Set the current transform matrix to identity (no transformation).
  void SDL_GPResetTransform(void);

  // Translates the 2D coordinates space.
  void SDL_GPTranslate(float x, float y);

  // Rotates the 2D coordinate space around the origin.
  void SDL_GPRotate(float angle);

  // Rotates the 2D coordinate space around a point.
  void SDL_GPRotateAt(float angle, float ax, float ay);

  // Scales the 2D coordinate space around the origin.
  void SDL_GPScale(float sx, float sy);

  // Scales the 2D coordinate space around a point.
  void SDL_GPScaleAt(float sx, float sy, float ax, float ay);

  // Set the current graphics pipeline.
  void SDL_GPSetPipeline(SDL_GPPipeline pipeline);

  // Reset the graphics pipeline to the default pipeline builtin pipeline.
  void SDL_GPResetPipeline(void);

  // Set uniform data for the current pipeline.
  void SDL_GPSetUniform(const void *vs_data, size_t vs_size, const void *fs_data, size_t fs_size);

  // Reset uniform data to the default state (current state color).
  void SDL_GPResetUniform(void);

  // Set the current blend mode.
  void SDL_GPSetBlendMode(SDL_GPBlendMode blend_mode);

  // Reset the current blend mode to the default blend mode (no blending).
  void SDL_GPResetBlendMode(void);

  // Sets current color.
  void SDL_GPSetColor(SDL_Color color);

  // Gets current color.
  SDL_Color SDL_GPGetColor(void);

  // Reset current color to the default color (white).
  void SDL_GPResetColor(void);

  // Sets current bound image in a texture channel.
  void SDL_GPSetImage(int channel, SDL_GPImage image);

  // Remove current bound image from a texture channel (no texture).
  void SDL_GPUnsetImage(int channel);

  // Reset current bound image in a texture channel to the default (white
  // texture).
  void SDL_GPResetImage(int channel);

  // Set current bound sampler in a texture channel.
  void SDL_GPSetSampler(int channel, SDL_GPUSampler *sampler);

  // Remove current bound sampler from a texture channel (no sampler).
  void SDL_GPUnsetSampler(int channel);

  // Reset current bound sampler in a texture channel to default (nearest
  // sampler).
  void SDL_GPResetSampler(int channel);

  // Set the screen are to draw to.
  void SDL_GPViewport(int x, int y, int w, int h);

  // Reset the viewport to default (0, 0, width, height).
  void SDL_GPResetViewport(void);

  // Set the clipping rectangle in the viewport.
  void SDL_GPScissor(int x, int y, int w, int h);

  // Reset the clipping rectangle to default (viewport bounds).
  void SDL_GPResetScissor(void);

  // Reset all state to default.
  void SDL_GPResetState(void);

  // Clear the current viewport with the current color.
  void SDL_GPClear(void);

  // Draw any primitive.
  void SDL_GPDraw(SDL_GPPrimitiveType primitive_type, const SDL_GPVertex *vertices, Uint32 vertices_count);

  // Draw points in batch.
  void SDL_GPDrawPoints(const SDL_GPPoint *points, Uint32 count);

  // Draw a single point.
  void SDL_GPDrawPoint(SDL_GPPoint point);

  // Draw lines in batch.
  void SDL_GPDrawLines(const SDL_GPLine *lines, Uint32 count);

  // Draw a single line.
  void SDL_GPDrawLine(SDL_GPLine line);

  // Draw a stip of lines.
  void SDL_GPDrawLinesStrip(const SDL_GPVec2 *points, Uint32 count);

  // Draw triangles in batch.
  void
  SDL_GPDrawFilledTriangles(const SDL_GPTriangle *triangles, Uint32 count);

  // Draw a single triangle.
  void SDL_GPDrawFilledTriangle(SDL_GPTriangle triangle);

  // Draw a strip of triangles.
  void SDL_GPDrawFilledTrianglesStrip(const SDL_GPVec2 *points, Uint32 count);

  // Draw rectangles in batch.
  void SDL_GPDrawFilledRects(const SDL_GPRect *rects, Uint32 count);

  // Draw a single rectangle.
  void SDL_GPDrawFilledRect(SDL_GPRect rect);

  // Draw textured rectangles in batch.
  void SDL_GPDrawTexturedRects(int channel, const SDL_GPTexturedRect *rects, Uint32 count);

  // Draw a single textured rectangle.
  void SDL_GPDrawTexturedRect(int channel, SDL_GPTexturedRect rect);
```

# How does this differ from SDL_Renderer?

Unlike **SDL_Renderer**, which is a general-purpose rendering API with limited shader support, SDL_gp is built exclusively on [SDL_gpu.h](https://github.com/libsdl-org/SDL/blob/main/include/SDL3/SDL_gpu.h) (a graphics API wrapper supporting Vulkan, Metal and DirectX), making it a lower-level, more efficient solution for high-performance sprite batching, while natively supporting custom shaders and rendering pipelines.

# Sponsors

Hi everyone, I'm nsix, an indie game developer and open source contributor trying to make a living from my work.

If you enjoy what I create and want to support me, consider becoming a sponsor on [GitHub Sponsors](https://github.com/sponsors/n67094). Every bit of support means a lot and is greatly appreciated!

You can also check out my blog at [www.nsix.blog](https://www.nsix.blog) for more updates and insights into my work.

# Acknowledgements

- [Edubart](https://github.com/edubart) - Creator of the original `sokol_gp` that encouraged me to create `SDL_gp`.
- [The SDL team](https://github.com/libsdl-org) - For developing and maintaining `SDL3`.

# License

This project is licensed under the MIT License - see the [LICENSE](./LICENSE) file for details.
