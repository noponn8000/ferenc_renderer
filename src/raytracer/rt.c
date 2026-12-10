#include <math.h>

#include <math/fmath.h>
#include <renderer/render.h>
#include <utils/pbm_reader.h>

#define WIDTH 600
#define HEIGHT 450

#define EPSILON 1e-3

#define N_SHADOW_RAYS 3
#define N_REFLECTIONS 3
#define N_RAYS_PER_PIXEL 8

#define BG_COLOR 0xFFFBFBFB

vec3 e = {0};
vec3 g = {0, 0, -1};
vec3 t = {0, -1, 0};
float f = 1.0;

typedef struct {
  vec3 o;
  vec3 d;
} Ray;

typedef struct {
  vec3 c;
  float R;
} Sphere;

typedef struct {
    vec3 n;
    float D;
} Plane;

typedef enum {
    SPHERE,
    PLANE,
} PrimitiveType;

typedef struct { 
    PrimitiveType type;
    vec3 albedo;
    union {
        Sphere sphere;
        Plane plane;
    };
} Primitive;

typedef struct {
	vec3 center;
	float radius;
} SphereLight;

const SphereLight light = {
	.center = {0.0, 3.0, -1.0},
	.radius = 0.05f
};

const Primitive objects[] = {
    (Primitive) { .type = SPHERE, .sphere = (Sphere){ .c = {0.5, 0.35, -0.7}, .R = 0.25, }, .albedo = (vec3) { 1.0, 0.0, 0.0 } },
    (Primitive) { .type = SPHERE, .sphere = (Sphere){ .c = {-0.5, 0.35, -0.7}, .R = 0.25, }, .albedo = (vec3) { 0.0, 0.0, 1.0 } },
    (Primitive) { .type = SPHERE, .sphere = (Sphere){ .c = {0, 0, -2.0}, .R = 0.5, }, .albedo = (vec3) { 0.0, 0.5, 0.5 } },
    (Primitive) { .type = PLANE, .plane = (Plane){ .n = { 0.0, 1.0, 0.0 }, .D = 0.8f, }, .albedo = (vec3) { 0.2, 0.8, 0.2 } },
};

vec3 rand_sphere(vec3 center, float radius) {
    float angle = (float) rand()/RAND_MAX * 2.0f * 3.141592;

    vec3 d = {
        cosf(angle),
        -sinf(angle),
        2.0f * (float)rand()/RAND_MAX - 1.0f,
    };

	return vec3add(center, vec3scale(d, radius));
}

bool ray_sphere(Ray ray, Sphere sphere, float *t) {
  vec3 oc = vec3sub(ray.o, sphere.c);
  float A = vec3dot(ray.d, ray.d);
  float B = 2 * vec3dot(ray.d, oc);
  float C = vec3dot(oc, oc) - sphere.R * sphere.R;

  float disc = B * B - 4 * A * C;
  if (disc < 0) {
    return false;
  }

  float sqrt_disc = sqrtf(disc);
  float t1 = (-B - sqrt_disc) / (2.0f * A);

  if (t1 > EPSILON) {
    *t = t1;
    return true;
  }

  float t2 = (-B + sqrt_disc) / (2.0f * A);
  if (t2 > EPSILON) {
    *t = t2;
    return true;
  }

  return false;
}

bool ray_plane(Ray ray, Plane plane, float *t) {
    float d_dot_n = vec3dot(ray.d, plane.n);
    if (fabsf(d_dot_n) < EPSILON) {
    	return false;
    }
	*t = (-plane.D - vec3dot(ray.o, plane.n))/d_dot_n;

	return *t > 0.0f;
}

uint32_t color_vec3toagbr(vec3 color) {
    color.x = clampf(color.x, 0.0f, 1.0f);
    color.y = clampf(color.y, 0.0f, 1.0f);
    color.z = clampf(color.z, 0.0f, 1.0f);
  return FR_RGBAToAGBR8888(color.x * 255, color.y * 255, color.z * 255, 255);
}

void vec3_print(vec3 v) { printf("{%f, %f, %f}\n", v.x, v.y, v.z); }

bool trace(Ray ray, int depth, vec3* result) {
  float minT = INFINITY;
  Primitive closestObject;
  bool intersected = false;

  for (size_t i = 0; i < sizeof(objects) / sizeof(Primitive); i++) {
    Primitive obj = objects[i];
    float t;
    switch (obj.type) {
        case SPHERE:
            if (ray_sphere(ray, obj.sphere, &t) && t < minT) {
                intersected = true;
                minT = t;
                closestObject = obj;
            }
            break;
       	case PLANE:
            if (ray_plane(ray, obj.plane, &t) && t < minT) {
                intersected = true;
                minT = t;
                closestObject = obj;
            }
           	break;
    }
  }

  if (intersected) {
    vec3 p = vec3add(ray.o, vec3scale(ray.d, minT));
    vec3 normal;

    switch (closestObject.type) {
        case SPHERE:
            normal =
                vec3scale(vec3sub(p, closestObject.sphere.c), 1.0f / closestObject.sphere.R);
            break;
        case PLANE:
            normal = closestObject.plane.n;
            break;
    }

	float lit = 0.0f;
	for (int i = 0; i < N_SHADOW_RAYS; i++) {
    	vec3 light_pos = rand_sphere(light.center, light.radius);
        vec3 light_dir = vec3dir(vec3sub(light_pos, p));

    	Ray shadowRay = { .o = vec3add(p, vec3scale(light_dir, EPSILON)), .d = light_dir };
    	vec3 _color;
    	if (!trace(shadowRay, 0, &_color)) {
        	lit += 1.0f;
    	}
	}
	lit = clampf(lit / N_SHADOW_RAYS, 0.15f, 1.0f);

	vec3 light_center_dir = vec3dir(vec3sub(light.center, p));
    vec3 color = blinn_phong(p, light_center_dir, e, normal, 16, 0.1,
                             closestObject.albedo, (vec3){0.9, 0.9, 0.9});

    if (depth >= 1) {
      vec3 reflected_dir =
          vec3sub(ray.d, vec3scale(normal, 2.0f * vec3dot(ray.d, normal)));
      Ray reflectedRay = {.d = reflected_dir, .o = p};
      reflectedRay.o =
          vec3add(reflectedRay.o, vec3scale(reflectedRay.d, EPSILON));

      vec3 reflectedColor;
      if (trace(reflectedRay, depth - 1, &reflectedColor)) {
          float k = 0.35f;
          *result = vec3add(vec3scale(reflectedColor, 1.0f - k), vec3scale(color, k));
      } else {
          *result = color;
      }

      *result = vec3scale(*result, lit);
      return true;
    } else {
		*result = color;
      *result = vec3scale(*result, lit);
		return true;
    }
  }
  *result = (vec3) { 0.91, 0.91, 0.91 };
  return false;
}

int main(void) {
  uint32_t *image = calloc(WIDTH * HEIGHT, sizeof(uint32_t));

  vec3 w = vec3scale(g, 1.0);
  vec3 u = vec3cross(t, w);
  vec3 v = vec3cross(w, u);

  for (int j = 0; j < HEIGHT; j++) {
    for (int i = 0; i < WIDTH; i++) {
      float x = ((float)(2 * i) / HEIGHT) - (float) WIDTH/HEIGHT;
      float y = ((float)(2 * j) / HEIGHT) - 1.0f;

      vec3 color; 
      vec3 finalColor;
      for (int k = 0; k < N_RAYS_PER_PIXEL; k++) {
          float offset = (float) rand() / RAND_MAX - 0.5f;
          x += offset * EPSILON;
          y += offset * EPSILON;

          vec3 p = vec3add(e, vec3scale(w, f));
          p = vec3add(p, vec3scale(u, x));
          p = vec3add(p, vec3scale(v, y));

          vec3 d = vec3dir(vec3sub(p, e));

          Ray ray = {e, d};
          trace(ray, N_REFLECTIONS, &color);
          finalColor = vec3add(finalColor, color);
      }

      finalColor = vec3scale(finalColor, 1.0f/N_RAYS_PER_PIXEL);
      FR_DrawPoint(image, WIDTH, HEIGHT, i, j, color_vec3toagbr(finalColor));
    }
  }

  FILE *file = fopen("output/img.ppm", "w");
  writePPM(file, image, WIDTH, HEIGHT);
  fclose(file);
}

