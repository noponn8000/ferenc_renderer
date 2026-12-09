#include <math.h>

#include <math/fmath.h>
#include <utils/pbm_reader.h>
#include <renderer/render.h>

#define WIDTH 512
#define HEIGHT 512

#define EPSILON 1e-6

#define BG_COLOR 0xFFFBFBFB

vec3 e = { 0 };
vec3 g = { 0, 0, -1 };
vec3 t = { 0, -1, 0 };
float f = 1.5;

typedef struct {
  vec3 o;
  vec3 d;
} Ray;

typedef struct {
  vec3 c;
  float R;
  vec3 color;
} Sphere;

vec3 light_position = { 1.0, 1.0, 0.0 };

const Sphere spheres[] = {
  (Sphere) {
      .c = { 0, -0.5, -2 },
      .R = 0.5,
      .color = { 1.0, 0.0, 0.0 }
  },
  (Sphere) {
      .c = { 0.4, 0.3, -1 },
      .R = 0.25,
      .color = { 0.0, 0.0, 1.0 }
  },
  (Sphere) {
      .c = { -0.4, 0.3, -1 },
      .R = 0.25,
      .color = { 0.0, 1.0, 0.0 }
  }
};

bool ray_sphere(Ray ray, Sphere sphere, float* t) {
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

uint32_t color_vec3toagbr(vec3 color) {
  return FR_RGBAToAGBR8888(color.x * 255, color.y * 255, color.z * 255, 255);
}

void vec3_print(vec3 v) {
  printf("{%f, %f, %f}\n", v.x, v.y, v.z);
}

vec3 trace(Ray ray, int depth) {
  for (size_t i = 0; i < sizeof(spheres)/sizeof(Sphere); i++) {
      Sphere sphere = spheres[i];
      float t;
      if (ray_sphere(ray, sphere, &t)) {
      		vec3 p = vec3add(ray.o, vec3scale(ray.d, t));
                    vec3 light_dir = vec3dir(vec3sub(light_position, p));
                    vec3 normal = vec3scale(vec3sub(p, sphere.c), 1.0f/sphere.R);
      	vec3 color = blinn_phong(p, light_dir, e, normal, 32.0, 0.1, sphere.color, (vec3){ 0.9, 0.9, 0.9 });

	if (depth >= 1) {
  	vec3 reflected_dir = vec3sub(
            ray.d,
            vec3scale(normal, 2.0f * vec3dot(ray.d, normal))
        );
      	Ray reflectedRay = {
        	.d = reflected_dir,
        	.o = p
      	};
      	reflectedRay.o = vec3add(reflectedRay.o, vec3scale(reflectedRay.d, EPSILON));

        	vec3 reflectedColor = trace(reflectedRay, depth - 1);
        	return vec3add(
          		vec3scale(reflectedColor, 0.95),
          		vec3scale(color, 0.1)
          	);
	} else {
  		return color;
	}
      }
  }

return (vec3) { 1, 1, 1 };
}

int main(void) {
    uint32_t* image = calloc(WIDTH * HEIGHT, sizeof(uint32_t));

    vec3 w = vec3scale(g, 1.0); 
    vec3 u = vec3cross(t, w);
    vec3 v = vec3cross(w, u);


    for (int i = 0; i < WIDTH * HEIGHT; i++) {
        image[i] = BG_COLOR;
    }

    for (int j  = 0; j < HEIGHT; j++) {
      for (int i = 0; i < WIDTH; i++) {
        float x = ((float) (2 * i) / WIDTH) - 1.0f;
        float y = ((float) (2 * j) / HEIGHT) - 1.0f;

        vec3 o = vec3add(e, vec3scale(w, f));
        o = vec3add(o, vec3scale(u, x));
        o = vec3add(o, vec3scale(v, y));

        vec3 d = vec3dir(vec3sub(o, e));

	Ray ray = { o, d }; 
	vec3 color = trace(ray, 1);
	FR_DrawPoint(image, WIDTH, HEIGHT, i, j, color_vec3toagbr(color));
      }
    }

    FILE* file = fopen("output/img.ppm", "w");
    writePPM(file, image, WIDTH, HEIGHT);
    fclose(file);
}

