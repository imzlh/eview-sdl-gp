# Pattern shader assets

`SDL_gp.h` embeds the pattern fragment shaders for SPIR-V, DXIL, and Metal.
Drawing a pattern needs no shader files, source checkout, or shader compiler at
runtime. The regular build uses these frozen assets even when optional gradient
shader generation is disabled. Metal uses MSL source with entry point `main0`;
the binary `.metallib` format is not used for patterns.

The three sources use `coord - size * floor(coord / size)` on repeating axes so
negative coordinates wrap consistently. A non-repeating axis discards fragments
outside `[0, size)` before sampling. All variants use a 16-byte
`image_and_repeat` uniform and the common painter's two varyings.

To update the assets from the SDL_gp directory, run:

```sh
glslc --target-env=vulkan1.0 -fshader-stage=frag shaders/pattern.frag.glsl -o shaders/pattern.frag.spv
dxc -T ps_6_0 -E main shaders/pattern.frag.hlsl -Fo shaders/pattern.frag.dxil
python3 shaders/embed_pattern.py
python3 shaders/embed_pattern.py --check
```

The script only embeds bytes; it does not compile shaders or download tools.
`--check` reports any difference between the three asset files and the embedded
arrays without modifying `SDL_gp.h`. After recompilation, update
`pattern-assets.json` with the source hashes, compiler details, exact command
arguments, asset hashes, and sizes. A different compiler version may produce
different bytes and requires an explicit provenance update.

The checked DXIL was produced by Microsoft's official prebuilt Linux DXC
release, whose release URL and archive digest are recorded in
`pattern-assets.json`. The SPIR-V was produced by the installed Android NDK r30
`glslc`; its version and executable digest are also recorded. MSL remains source
text and is compiled by SDL's Metal backend on the GPU owner thread. The asset
metadata does not establish D3D12 or Metal runtime validation on this Linux host.
