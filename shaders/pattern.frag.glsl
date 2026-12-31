#version 450 core

layout(location=0) in vec2 pattern_coord;
layout(location=1) in vec4 vertex_color;
layout(location=0) out vec4 frag_color;

layout(set=2, binding=0) uniform sampler2D uni_tex_sampler[4];
layout(set=3, binding=0) uniform PatternUniform {
  vec4 image_and_repeat;
} pattern;

void main() {
  vec2 size = pattern.image_and_repeat.xy;
  bool repeat_x = pattern.image_and_repeat.z > 0.5;
  bool repeat_y = pattern.image_and_repeat.w > 0.5;
  vec2 coord = pattern_coord;
  if ((!repeat_x && (coord.x < 0.0 || coord.x >= size.x)) ||
      (!repeat_y && (coord.y < 0.0 || coord.y >= size.y))) {
    discard;
  }
  if (repeat_x) {
    coord.x -= size.x * floor(coord.x / size.x);
  }
  if (repeat_y) {
    coord.y -= size.y * floor(coord.y / size.y);
  }
  frag_color = texture(uni_tex_sampler[0], coord / size) * vertex_color;
}
