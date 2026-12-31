#version 450 core

layout(location=0) in vec2 gradient_coord;
layout(location=1) in vec4 vertex_color;
layout(location=0) out vec4 frag_color;

layout(set=2, binding=0) uniform sampler2D uni_tex_sampler[4];

layout(set=3, binding=0) uniform GradientUniform {
  vec4 geometry0;
  vec4 geometry1;
  vec4 clip;
  vec4 stop_colors[8];
  vec4 stop_offsets[2];
} gradient;

float stop_offset(int index) {
  return gradient.stop_offsets[index / 4][index % 4];
}

vec4 color_at(float t, int count) {
  vec4 first = gradient.stop_colors[0];
  if (count <= 1 || t <= stop_offset(0)) {
    return first;
  }

  for (int i = 0; i < count - 1; ++i) {
    float left = stop_offset(i);
    float right = stop_offset(i + 1);
    if (right > left && t <= right) {
      float amount = clamp((t - left) / (right - left), 0.0, 1.0);
      return mix(gradient.stop_colors[i], gradient.stop_colors[i + 1], amount);
    }
  }

  return gradient.stop_colors[count - 1];
}

bool radial_parameter(vec2 p, out float t) {
  vec2 center_delta = gradient.geometry1.xy - gradient.geometry0.xy;
  vec2 point_delta = p - gradient.geometry0.xy;
  float radius_delta = gradient.geometry1.z - gradient.geometry0.z;
  float a = dot(center_delta, center_delta) - radius_delta * radius_delta;
  float b = -2.0 * (dot(point_delta, center_delta)
                    + gradient.geometry0.z * radius_delta);
  float c = dot(point_delta, point_delta)
            - gradient.geometry0.z * gradient.geometry0.z;

  if (abs(a) < 1.0e-7) {
    if (abs(b) < 1.0e-7) {
      return false;
    }
    t = -c / b;
    return gradient.geometry0.z + t * radius_delta >= 0.0;
  }

  float discriminant = b * b - 4.0 * a * c;
  if (discriminant < 0.0) {
    return false;
  }

  float root = sqrt(discriminant);
  float t0 = (-b - root) / (2.0 * a);
  float t1 = (-b + root) / (2.0 * a);
  bool valid0 = gradient.geometry0.z + t0 * radius_delta >= 0.0;
  bool valid1 = gradient.geometry0.z + t1 * radius_delta >= 0.0;
  if (!valid0 && !valid1) {
    return false;
  }
  t = valid0 && valid1 ? max(t0, t1) : (valid0 ? t0 : t1);
  return true;
}

void main() {
  float t;
  if (gradient.geometry1.w < 0.5) {
    vec2 axis = gradient.geometry1.xy - gradient.geometry0.xy;
    float axis_length = dot(axis, axis);
    t = axis_length > 0.0
          ? dot(gradient_coord - gradient.geometry0.xy, axis) / axis_length
          : 0.0;
  } else if (!radial_parameter(gradient_coord, t)) {
    discard;
  }

  bool last_segment = gradient.clip.z > 0.5;
  if (t < gradient.clip.x
      || (last_segment ? t > gradient.clip.y : t >= gradient.clip.y)) {
    discard;
  }

  int count = int(gradient.geometry0.w + 0.5);
  frag_color = color_at(t, count) * vertex_color;
}
