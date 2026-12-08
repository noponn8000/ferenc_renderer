#pragma once

#include <stdint.h>
#include <math/fmath.h>

typedef struct {
	vec3* vertices;

	vec3* normals;

	vec2* uvs;

	uint32_t* tris;

	uint32_t* tri_normals;

	uint32_t* tri_uvs;
} Mesh;

typedef struct {
    uint32_t* pixels;
    uint16_t w; uint16_t h;
} Texture;

typedef struct {
    uint16_t albedo_tex_index;
    uint16_t normal_tex_index;
    uint16_t specular_tex_index;
    uint16_t displacement_tex_index;
    // Default albedo
    vec3 albedo;
    vec3 specular;
    float shininess;
    float ambient;
} BlinnPhongMaterial;

static void FM_FreeMesh(Mesh mesh);

