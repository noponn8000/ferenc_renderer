#include <math.h>

#include <math/fmath.h>
#include <renderer/render.h>
#include <time.h>
#include <utils/pbm_reader.h>

#define WIDTH 600
#define HEIGHT 450

#define EPSILON 1e-6

#define N_SHADOW_RAYS 4
#define N_REFLECTIONS 2
#define N_RAYS_PER_PIXEL 4

vec3 eyePosition = { 0, 0, -5 };
vec3 gazeDirection = {0, 0, 1};
vec3 upDirection = {0, -1, 0};
float focalLength = 1.0;

typedef struct {
    vec3 albedo;
    vec3 specular;
    float reflectivity;
    float shininess;
} Material;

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
    Material material;
    union {
        Sphere sphere;
        Plane plane;
    };
} Primitive;

typedef struct {
  vec3 o;
  vec3 d;
} Ray;

typedef struct {
  float t;
  // Normal at point of incidence
  vec3 n;
  const Primitive* primitive;
} Incidence;

const Sphere light = {
	.c = {0.0, 7.0, -1.0},
	.R = 0.05f
};

const Material matRed = {
	{ 0.9, 0.15, 0.12 },
	{ 0.9, 0.7, 0.7 },
	0.35f,
	32.0f
};
const Material matBlue = {
	{ 0.12, 0.35, 0.92 },
	{ 0.9, 0.9, 0.9 },
	0.15f,
	16.0f
};
const Material matGreen = {
	{ 0.22, 0.95, 0.12 },
	{ 0.9, 0.9, 0.9 },
	0.25f,
	32.0f
};
const Material matCyan = {
    { 0.0, 0.5, 0.5 },
    { 0.9, 0.9, 0.9},
	0.4f,
	64.0f
};

const Primitive objects[] = {
    (Primitive) { .type = SPHERE, .sphere = (Sphere){ .c = {0.5, 0.35, -0.7}, .R = 0.25, }, .material = matRed },
    (Primitive) { .type = SPHERE, .sphere = (Sphere){ .c = {-0.5, 0.35, -0.7}, .R = 0.25, }, .material = matGreen},
    (Primitive) { .type = SPHERE, .sphere = (Sphere){ .c = {0, 0, -2.0}, .R = 0.5, }, .material = matCyan },
    (Primitive) { .type = PLANE, .plane = (Plane){ .n = { 0.0, 1.0, 0.0 }, .D = 0.8f, }, .material = matBlue},
};

static float frand() {
    return (float) rand() / (float) RAND_MAX;
}

vec3 rand_sphere(Sphere sphere) {
    float z = 2.0f * frand() - 1.0f;
    float r = sqrtf(1.0f - z*z);
    float a = 2.0f * (float)M_PI * frand();
    vec3 d = { r*cosf(a), r*sinf(a), z };

    return vec3add(sphere.c, vec3scale(d, sphere.R));
}

bool ray_sphere(Ray ray, const Primitive* primitive, Incidence* incidence) {
  Sphere sphere = primitive->sphere;
  incidence->primitive = primitive;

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
    incidence->t = t1;
    vec3 p = vec3add(ray.o, vec3scale(ray.d, t1));
    incidence->n = vec3dir(vec3sub(p, sphere.c));
    return true;
  }

  float t2 = (-B + sqrt_disc) / (2.0f * A);
  if (t2 > EPSILON) {
    incidence->t = t2;
    vec3 p = vec3add(ray.o, vec3scale(ray.d, t2));
    incidence->n = vec3dir(vec3sub(p, sphere.c));
    return true;
  }

  return false;
}

bool ray_plane(Ray ray, const Primitive* primitive, Incidence* incidence) {
    Plane plane = primitive->plane;
    float d_dot_n = vec3dot(ray.d, plane.n);
    if (fabsf(d_dot_n) < EPSILON) {
    	return false;
    }
    	incidence->primitive = primitive;
	incidence->t = (-plane.D - vec3dot(ray.o, plane.n))/d_dot_n;
	incidence->n = plane.n;

	return incidence->t > 0.0f;
}

uint32_t color_vec3toagbr(vec3 color) {
    color.x = clampf(color.x, 0.0f, 1.0f);
    color.y = clampf(color.y, 0.0f, 1.0f);
    color.z = clampf(color.z, 0.0f, 1.0f);
  return FR_RGBAToAGBR8888(color.x * 255, color.y * 255, color.z * 255, 255);
}

vec3 color_linear_to_srgb(vec3 color) {
    return (vec3) {
		powf(color.x, 0.496),
		powf(color.y, 0.496),
		powf(color.z, 0.496),
    };
}

void vec3_print(vec3 v) { printf("{%f, %f, %f}\n", v.x, v.y, v.z); }

bool intersectScene(Ray ray, Incidence* incidence) {
  bool intersected = false;
  Incidence closestIncidence = {
      .t = INFINITY
  };

  for (size_t i = 0; i < sizeof(objects) / sizeof(Primitive); i++) {
    const Primitive* obj = &objects[i];
    Incidence currentIncidence = {0};
    bool result;
    switch (obj->type) {
        case SPHERE:
            result = ray_sphere(ray, obj, &currentIncidence);
            break;
       	case PLANE:
            result = ray_plane(ray, obj, &currentIncidence); 
       	    break;
    }
    intersected = intersected || result;
    closestIncidence = (result && currentIncidence.t < closestIncidence.t) ? currentIncidence : closestIncidence;
  }

  if (intersected && incidence != NULL) {
      *incidence = closestIncidence;
  } 

  return intersected;
}

vec3 trace(Ray ray, int depth) {
  Incidence closestIncidence;
  if (intersectScene(ray, &closestIncidence) ) {
    vec3 p = vec3add(ray.o, vec3scale(ray.d, closestIncidence.t));

	float lit = 0.0f;
	for (int i = 0; i < N_SHADOW_RAYS; i++) {
    	vec3 light_pos = rand_sphere(light);
        vec3 light_dir = vec3dir(vec3sub(light_pos, p));

    	Ray shadowRay = { .o = vec3add(p, vec3scale(light_dir, EPSILON)), .d = light_dir };
    	if (!intersectScene(shadowRay, NULL)) {
        	lit += 1.0f;
    	}
    }
	lit = clampf(lit / N_SHADOW_RAYS, 0.15f, 1.0f);

	vec3 light_center_dir = vec3dir(vec3sub(light.c, p));
    vec3 color = blinn_phong(p, light_center_dir, ray.o, closestIncidence.n, closestIncidence.primitive->material.shininess, 0.1,
                             closestIncidence.primitive->material.albedo, closestIncidence.primitive->material.specular);

    if (depth >= 1) {
      vec3 reflected_dir =
          vec3sub(ray.d, vec3scale(closestIncidence.n, 2.0f * vec3dot(ray.d, closestIncidence.n)));
      Ray reflectedRay = {.d = reflected_dir, .o = p};
      reflectedRay.o =
          vec3add(reflectedRay.o, vec3scale(reflectedRay.d, EPSILON));

      vec3 reflectedColor = trace(reflectedRay, depth - 1);
      color = vec3scale(color, lit);
      float k = closestIncidence.primitive->material.reflectivity;
      return vec3add(vec3scale(reflectedColor, k), vec3scale(color, 1-k));
    } else {
	return vec3scale(color, lit);
    }
  }
  return  (vec3) { 0.21, 0.21, 0.71 } ;
}


int main(void) {
  uint32_t *image = calloc(WIDTH * HEIGHT, sizeof(uint32_t));

  vec3 w = vec3scale(gazeDirection, 1.0);
  vec3 u = vec3cross(upDirection, w);
  vec3 v = vec3cross(w, u);

  clock_t clocks = clock();
  for (int j = 0; j < HEIGHT; j++) {
    for (int i = 0; i < WIDTH; i++) {
      vec3 finalColor = {0};
      for (int k = 0; k < N_RAYS_PER_PIXEL; k++) {
          float x = 2.0f * (i + frand()) / HEIGHT - (float)WIDTH / HEIGHT;
          float y = 2.0f * (j + frand()) / HEIGHT - 1.0f;

          vec3 p = vec3add(eyePosition, vec3scale(w, focalLength));
          p = vec3add(p, vec3scale(u, x));
          p = vec3add(p, vec3scale(v, y));

          vec3 d = vec3dir(vec3sub(p, eyePosition));

          Ray ray = {eyePosition, d};
          vec3 color = trace(ray, N_REFLECTIONS);
          finalColor = vec3add(finalColor, color);
      }

      finalColor = color_linear_to_srgb(vec3scale(finalColor, 1.0f/N_RAYS_PER_PIXEL));
      FR_DrawPoint(image, WIDTH, HEIGHT, i, j, color_vec3toagbr(finalColor));
    }
  }
  clocks = clock() - clocks;
  float cpu_millis = 1000.0f * ((float) clocks / CLOCKS_PER_SEC);
  printf("Render at %dx%d resolution took %f ms to generate\n", WIDTH, HEIGHT, cpu_millis);

  FILE *file = fopen("output/img.ppm", "w");
  writePPM(file, image, WIDTH, HEIGHT);
  fclose(file);
}

