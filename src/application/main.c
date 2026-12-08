#include <SDL2/SDL.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

#include <engine/engine.h>
#include <renderer/render.h>
#include <renderer/colors.h>
#include <math/fmath.h>
#include <obj/obj.h>
#include <utils/pbm_reader.h>
#include <utils/array.h>

#define EPSILON 1e-9f

// SDL state
SDL_Window   *win;
SDL_Renderer *ren;
SDL_Texture  *scrtex;
// framebuffer
uint32_t     *fb;
// Depth buffer
float		 *db;
// Shadow map
float 		 *sb;
SDL_AudioDeviceID dev;
bool running = true;

static const char* meshPaths[] = {
    "res/cow.obj",
    "res/monkey.obj",
    "res/teapot.obj",
    "res/horse.obj",
    "res/floor.obj"
};

static const char* texPaths[] = {
    "res/monkey.ppm",
    "res/wall-diffuse.ppm",
    "res/wall-normal.ppm",
    "res/wall-specular.ppm",
    "res/wall-displacement.ppm",
    "res/brickwall-diffuse.ppm",
    "res/brickwall-normal.ppm",
    "res/brickwall-displacement.ppm",
};

#define N_MATERIALS 3
static const BlinnPhongMaterial materials[N_MATERIALS] = {
	{
    	.albedo = { 0.38, 0.57, 0.92 },
    	.specular = { 0.9, 0.9, 0.9 },
    	.shininess = 8.5,
    	.ambient = 0.15
    	
	},
	{
    	.albedo_tex_index = 6,
    	.normal_tex_index = 7,
    	.displacement_tex_index = 8,
    	.albedo = { 0.86, 0.32, 0.22 },
    	.specular = { 0.1, 0.1, 0.1 },
    	.shininess = 32.0,
    	.ambient = 0.10
    	
	},
	{
    	.albedo_tex_index = 2,
    	.normal_tex_index = 3,
    	.specular_tex_index = 4,
    	.displacement_tex_index = 5,
    	.albedo = { 0.82, 0.19, 0.22 },
    	.specular = { 0.1, 0.1, 0.1 },
    	.shininess = 16.0,
    	.ambient = 0.15
	}
};

#define N_MESHES 5
Mesh meshes[N_MESHES];

#define N_TEXTURES 8
Texture textures[N_TEXTURES];

#define N_MESH_INSTANCES 2
// Number of floats per vertex
#define NVERTEXDATA 11

size_t meshInstances[N_MESH_INSTANCES] = {
    0,
    N_MESHES - 1,
};

size_t meshMaterials[N_MESH_INSTANCES] = {
    0, 2
};

mat4 meshTransforms[N_MESH_INSTANCES] = {
    // thing
    {
		1, 0, 0, 0,
		0, 1, 0, 0,
		0, 0, 1, 0,
		0, 0, 0, 1
    },
    // floor
    {
		1.0, 0, 0,  0.0,
		0, 1.0, 0, -3.5,
		0, 0, 1.0,  0.0,
		0, 0, 0,    1.0
    }
};

// For rotating objects periodically
float theta;

// ---- Camera
// Perspective vs. ortohgraphic
bool perspective = true;
bool drawWireframe = false;
bool drawNormals = false;
bool drawShadows = true;
// Cull front faces for shadow mapping?
bool cullFront = true;
// Cull back faces
bool cullBack = true;

float lightRadius;

// Where the camera is looking at
vec3 target = { 0 };
// Distance from target
float distance = 12.0f;
// Rotation
float pitch = 0.0f;
float yaw = 0.0f;

float mouseXPrev = -1.0f;
float mouseYPrev = -1.0f;

const float MOUSE_SENSITIVITY = 3.5;
const float MAX_PITCH = 1.2;
const float NORMAL_LENGTH = 0.5;

const uint32_t clearColor = 0xFF1C1C1C;

// Orthographic view volume
// Assuming the view volume looks at the negative z-axis, with the up-direction being the positive y-axis
float left = -0.8f;
float right =  0.8f;
float bottom = -0.8f;
float top =  0.8f;
float near =  -1.0f;
float far = -30.0f;

// Scale factor canvas size -> window size
#define WINDOW_SCALE_FACTOR 2
#define CANVAS_HEIGHT 512
#define CANVAS_WIDTH 512

#define SHADOW_WIDTH 512
#define SHADOW_HEIGHT 512

// 1/(2.2)
#define INV_GAMMA 0.456

typedef struct {
    mat4 lightProjection;
    const float* shadowMap;
    Texture albedoTexture;
    Texture normalTexture;
    Texture specularTexture;
    Texture displacementTexture;
    float shadowBias;
    float heightScale;
    vec3 albedo;
    vec3 specular;
    vec3 lightDirection;
    vec3 eyePosition;
    float shininess;
    float ambient;
} BlinnPhongUniforms;

uint32_t blinnPhongShader(const void* uniforms, const float* in) {
    const BlinnPhongUniforms* u = (const BlinnPhongUniforms*) uniforms;

    vec3 worldPos = { in[0], in[1], in[2] };
    vec3 normal   = vec3dir((vec3){ in[3], in[4], in[5] });
    vec2 uv = { in[6], in[7] };

	vec3 T = { 0 };
	vec3 B = { 0 };

	if (u->normalTexture.pixels || u->displacementTexture.pixels) {
        // Apply Gram-Schmidt to make orthonormal basis
        T = vec3dir((vec3){ in[8], in[9], in[10] });
        T = vec3dir(vec3sub(T, vec3scale(normal, vec3dot(normal, T))));
        B = vec3cross(normal, T);
	}

	if (u->displacementTexture.pixels && u->heightScale > 0.0f) {
        vec3 vw = vec3dir(vec3sub(u->eyePosition, worldPos));
        vec3 viewTS = { vec3dot(vw, T), vec3dot(vw, B), vec3dot(vw, normal) };
    	uint32_t color = FR_SampleNearest(u->displacementTexture.pixels, u->displacementTexture.w, u->displacementTexture.h, vec2dc(uv));

        float height = (color & 0xFF) / 255.0f;
        vec2 p = vec2scale((vec2) { vec2dc(viewTS) }, (height * u->heightScale));
        uv = vec2sub(uv, p);
	}

    if (u->normalTexture.pixels) {
        uint32_t c = FR_SampleNearest(u->normalTexture.pixels, u->normalTexture.w, u->normalTexture.h, vec2dc(uv));
        float tx, ty, tz, a;
        FR_AGBR888ToFloatRGBA(c, &tx, &ty, &tz, &a);
        tx = tx * 2.0f - 1.0f;
        ty = ty * 2.0f - 1.0f;
        tz = tz * 2.0f - 1.0f;

        normal = vec3dir(vec3add(vec3add(vec3scale(T, tx), vec3scale(B, ty)), vec3scale(normal, tz)));
    }

    float ndotl = vec3dot(normal, u->lightDirection);

    float lit = drawShadows ? 0.0f : 1.0f;

    if (drawShadows && ndotl > 0.0f) {
        vec4 lp = mat4vec4mul(u->lightProjection, (vec4){ worldPos.x, worldPos.y, worldPos.z, 1.0f });

        float bias = fmaxf(u->shadowBias * (1.0f - ndotl), u->shadowBias * 0.1f);
        float fragDepth = lp.z + bias;

		// Apply percentage-closer filtering
        for (int y = -1; y <= 1; y++) {
            for (int x = -1; x <= 1; x++) {
                float occlusionDepth = FR_SampleDepth(u->shadowMap, SHADOW_WIDTH, SHADOW_HEIGHT, floorf(lp.x) + x, floorf(lp.y) + y);
                lit += (fragDepth < occlusionDepth) ? 0.0f : 1.0f;
            }
        }

        lit /= 9.0;
    }

	vec3 albedo = u->albedo; 
	vec3 specular = u->specular;
	// If we have an albedo texture, then sample it for the albedo
	if (u->albedoTexture.pixels) {
    	uint32_t color = FR_SampleNearest(u->albedoTexture.pixels, u->albedoTexture.w, u->albedoTexture.h, vec2dc(uv));
    	// Useless...
    	float alpha;
    	FR_AGBR888ToFloatRGBA(color, &albedo.x, &albedo.y, &albedo.z, &alpha);
	}

	// Same for a specular texture
	if (u->specularTexture.pixels) {
    	uint32_t color = FR_SampleNearest(u->specularTexture.pixels, u->specularTexture.w, u->specularTexture.h, vec2dc(uv));
    	float alpha;
    	FR_AGBR888ToFloatRGBA(color, &specular.x, &specular.y, &specular.z, &alpha);
	}

    vec3 full = blinn_phong(worldPos, u->lightDirection, u->eyePosition,
                               normal, u->shininess, u->ambient, albedo, specular);
    vec3 ambient = vec3scale(albedo, u->ambient);
    vec3 rgb = vec3add(ambient, vec3scale(vec3sub(full, ambient), lit));

    return FR_RGBAToAGBR8888(
        powf(rgb.x, INV_GAMMA) * 255, 
        powf(rgb.y, INV_GAMMA) * 255,
        powf(rgb.z, INV_GAMMA) * 255,
        255
    );
}

float MyPreFrame(void* self) {
    for (int i = 0; i < CANVAS_WIDTH * CANVAS_HEIGHT; i++) fb[i] = clearColor;

	const float cospitch = cosf(pitch);
	const float sinpitch = sinf(pitch);
	const float cosyaw = cosf(yaw);
	const float sinyaw = sinf(yaw);
	// Eye position
	const vec3 e = {
    	target.x + distance * cospitch * sinyaw,
    	target.y + distance * sinpitch,
    	target.z + distance * cospitch * cosyaw
	};

	// Gaze direction
	const vec3 g = vec3dir(vec3sub(target, e));

	// View-up vector
	const vec3 up = {
    	0, 1, 0
	};

	// Camera matrix
	const mat4 m_cam = mat4camera(e, g, up);
	// Viewport matrix
	const mat4 m_vp = mat4viewport(CANVAS_WIDTH, CANVAS_HEIGHT);
	// Orthographic projection matrix
	const mat4 m_orth = mat4orthographic(left, right, bottom, top, near, far);
	// Perspective matrix
	const mat4 m_perspective = mat4perspective(near, far);

	mat4 m;
	if (perspective) {
    	// If perspective is enabled, add that to the matrix pipeline before the orthographic matrix
    	m = mat4mat4mul(m_perspective, m_cam);
	} else {
		m = m_cam;
	}
	m = mat4mat4mul(m_orth, m);
	m = mat4mat4mul(m_vp, m);

	const vec3 lightDirection = vec3dir((vec3) { 0.0f, 1.0f, 0.0f });
	const vec3 lightPosition = vec3scale(lightDirection, lightRadius);
	// Find a point on the near plane by going -n units away from the camera position in the direction of gaze
	const vec3 nearPlanePoint = vec3add(e, vec3scale(g, -near));

	// Clear depth buffer
	for (int i = 0; i < CANVAS_WIDTH * CANVAS_HEIGHT; i++) {
    	db[i] = far;
    	sb[i] = far;
	}

	// Construct the projection matrix that renders depth from the light's POV
	mat4 lightProjection = mat4camera(lightPosition, vec3scale(lightDirection, -1.0f), (vec3) {0, 0, 1});
	lightProjection = mat4mat4mul(
    	mat4orthographic(-lightRadius, lightRadius, -lightRadius, lightRadius, 2.0f * lightRadius, 0.0f),
    	lightProjection);
	lightProjection = mat4mat4mul(mat4viewport(SHADOW_WIDTH, SHADOW_HEIGHT), lightProjection);

	// Struct that holds uniforms to pass into fragment shader
	BlinnPhongUniforms uniforms = {
		.lightProjection = lightProjection,
		.shadowBias = cullFront ? 0.005 : 0.02,
		.shadowMap = sb,
		.lightDirection = lightDirection,
		.eyePosition = e,
        .heightScale = 0.05f
	};

	// Shadow map loop
	if (drawShadows) {
    	for (int mi = 0; mi < N_MESH_INSTANCES; mi++) {
        	Mesh mesh = meshes[meshInstances[mi]];
        	mat4 m_model = meshTransforms[mi];
            for (size_t i = 0; i + 2 < arr_len(mesh.tris); i += 3) {
                uint32_t i0 = mesh.tris[i], i1 = mesh.tris[i + 1], i2 = mesh.tris[i + 2];

                vec4 p = (vec4){ vec3dc(mesh.vertices[i0]), 1.0f };
                vec4 q = (vec4){ vec3dc(mesh.vertices[i1]), 1.0f };
                vec4 r = (vec4){ vec3dc(mesh.vertices[i2]), 1.0f };

                // To world space
                p = mat4vec4mul(m_model, p);
                q = mat4vec4mul(m_model, q);
                r = mat4vec4mul(m_model, r);

				if (cullFront) {
                    vec3 faceNormal = vec3cross(
                        vec3sub((vec3) { vec3dc(q) }, (vec3) { vec3dc(p) }), vec3sub((vec3) { vec3dc(r) }, (vec3) { vec3dc(p) })
                    );
                    // Cull front - skip this triangle if it faces towards the light
                    if (vec3dot(faceNormal, lightDirection) >= 0.0f) {
        				continue;
                    }
				}

                // To light space
                p = mat4vec4mul(lightProjection, p);
                q = mat4vec4mul(lightProjection, q);
                r = mat4vec4mul(lightProjection, r);

				// Draw the triangle's depth in the depth buffer
                FR_DrawTriangleDepth(sb, SHADOW_WIDTH, SHADOW_HEIGHT, vec3dc(p), vec3dc(q), vec3dc(r));
            }
    	}
	}

	for (int mi = 0; mi < N_MESH_INSTANCES; mi++) {
    	Mesh mesh = meshes[meshInstances[mi]];
    	mat4 m_model = meshTransforms[mi];

		// Construct a normal basis from the model matrix
    	basis3 normalBasis = basis3norm(m_model);

		BlinnPhongMaterial material = materials[meshMaterials[mi]];

		uniforms.albedoTexture = material.albedo_tex_index != 0 ? textures[material.albedo_tex_index - 1] : (Texture) { 0 };
		uniforms.normalTexture = material.normal_tex_index != 0 ? textures[material.normal_tex_index - 1] : (Texture) { 0 };
		uniforms.specularTexture = material.specular_tex_index != 0 ? textures[material.specular_tex_index - 1] : (Texture) { 0 };
		uniforms.displacementTexture = material.displacement_tex_index != 0 ? textures[material.displacement_tex_index - 1] : (Texture) { 0 };
		uniforms.albedo = material.albedo;
		uniforms.specular = material.specular;
		uniforms.shininess = material.shininess;
		uniforms.ambient = material.ambient;

        for (size_t i = 0; i + 2 < arr_len(mesh.tris); i += 3) {
            uint32_t i0 = mesh.tris[i], i1 = mesh.tris[i + 1], i2 = mesh.tris[i + 2];

            vec4 p = (vec4){ vec3dc(mesh.vertices[i0]), 1.0f };
            vec4 q = (vec4){ vec3dc(mesh.vertices[i1]), 1.0f };
            vec4 r = (vec4){ vec3dc(mesh.vertices[i2]), 1.0f };

            // To world space
            p = mat4vec4mul(m_model, p);
            q = mat4vec4mul(m_model, q);
            r = mat4vec4mul(m_model, r);

			if (cullBack) {
                vec3 faceNormal = vec3cross(
                    vec3sub((vec3) { vec3dc(q) }, (vec3) { vec3dc(p) }), vec3sub((vec3) { vec3dc(r) }, (vec3) { vec3dc(p) })
                );
                vec3 toCamera = vec3sub(e, (vec3) { vec3dc(p) });
                // Cull back - skip this triangle if it faces away from the camera
                if (vec3dot(faceNormal, toCamera) <= 0.0f) {
    				continue;
                }
			}

			// Get the normals and normalize them
            vec3 n0 = vec3normaltobasis(normalBasis, mesh.normals[mesh.tri_normals[i]]);
            vec3 n1 = vec3normaltobasis(normalBasis, mesh.normals[mesh.tri_normals[i + 1]]);
            vec3 n2 = vec3normaltobasis(normalBasis, mesh.normals[mesh.tri_normals[i + 2]]);

			size_t n_uvs = arr_len(mesh.uvs);
            vec2 uv0 = mesh.tri_uvs[i] < n_uvs ? mesh.uvs[mesh.tri_uvs[i]] : (vec2) {0};
            vec2 uv1 = mesh.tri_uvs[i + 1] < n_uvs ? mesh.uvs[mesh.tri_uvs[i + 1]] : (vec2) {0};
            vec2 uv2 = mesh.tri_uvs[i + 2] < n_uvs ? mesh.uvs[mesh.tri_uvs[i + 2]] : (vec2) {0};

            vec3 tangent = { 1, 0, 0 };
            // If normal texture is defined
            if (uniforms.normalTexture.pixels) {
                vec3 e1 = { q.x - p.x, q.y - p.y, q.z - p.z };
                vec3 e2 = { r.x - p.x, r.y - p.y, r.z - p.z };

				// How much does u and v change along each edge?
                float du1 = uv1.x - uv0.x;
                float dv1 = uv1.y - uv0.y;
                float du2 = uv2.x - uv0.x;
                float dv2 = uv2.y - uv0.y;

				// if the two texture-space vectors are linearly independent,
				// they can be used to find a tangent vector
                float det = du1 * dv2 - du2 * dv1;
                if (fabsf(det) > EPSILON) {
                    tangent = vec3dir(
                        vec3scale(
                            vec3sub(vec3scale(e1, dv2), vec3scale(e2, dv1)), 1.0f / det
                        )
                    );
                }
            }

            // Vertex data for the triangle
            float tri[3 * NVERTEXDATA] = {
				vec3dc(p), vec3dc(n0), vec2dc(uv0), vec3dc(tangent),
				vec3dc(q), vec3dc(n1), vec2dc(uv1), vec3dc(tangent),
				vec3dc(r), vec3dc(n2), vec2dc(uv2), vec3dc(tangent)
            };

            float clipped[8 * NVERTEXDATA];
            int count = FR_ClipPolygon(tri, 3, clipped, NVERTEXDATA, vec3dc(g), vec3dc(nearPlanePoint));
            // Less than 3 vertices produced by clipping means that there is nothing to render
            if (count < 3) continue;

            // Project the clipped vertices
            vec4 s[8];
            for (int k = 0; k < count; k++) {
                const float *v = clipped + k * NVERTEXDATA;
                s[k] = mat4vec4mul(m, (vec4) { v[0], v[1], v[2], 1.0f });
				if (perspective) {
    				s[k].x /= s[k].w; s[k].y /= s[k].w; s[k].z /= s[k].w;
				}
            }

            // Fan-triangulate the clipped vertices and draw
            // Filled triangles (fan)
            for (int k = 1; k + 1 < count; k++) {
                FR_DrawTriangle3DFS(fb, db, CANVAS_WIDTH, CANVAS_HEIGHT,
                                    // Projected position
                                    vec4dc(s[0]), vec4dc(s[k]), vec4dc(s[k + 1]),
                                    // (packed) vertex data
                                    clipped, clipped + k * NVERTEXDATA, clipped + (k + 1) * NVERTEXDATA, NVERTEXDATA,
                                    &uniforms, blinnPhongShader);
            }

                             
            if (drawNormals) {
                for (int k = 0; k < count; k++) {
                    const float *v = clipped + k * NVERTEXDATA;
                    vec3 worldPos = { v[0], v[1], v[2] };
                    vec3 normal = vec3dir((vec3) { v[3], v[4], v[5] });
                    vec3 endpoint = vec3add(worldPos, vec3scale(normal, NORMAL_LENGTH));

                    // Omit normal endpoints that are beyond the near plane
                    if (vec3dot(g, vec3sub(endpoint, nearPlanePoint)) < 0.0f) continue;

					vec4 endpointHomo = { vec3dc(endpoint), 1.0f };
					endpointHomo = mat4vec4mul(m, endpointHomo);
					if (perspective) {
    					endpointHomo.x /= endpointHomo.w;
    					endpointHomo.y /= endpointHomo.w;
    					endpointHomo.z /= endpointHomo.w;
					}
					FR_DrawLine(fb, CANVAS_WIDTH, CANVAS_HEIGHT, vec2dc(s[k]), vec2dc(endpointHomo), RED);
                }
            }

            if (drawWireframe) {
                for (int k = 0; k < count; k++) {
                    int j = (k + 1) % count;
                    FR_DrawLine(fb, CANVAS_WIDTH, CANVAS_HEIGHT, vec2dc(s[k]), vec2dc(s[j]), GREEN);
                }
            }
    	}
    }
    
    SDL_Event event;
    Engine* eng = (Engine*) self;
    // Clear input buffer
    eng->input.event_counter = 0;

    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT:
                running = false;
                break;
            case SDL_MOUSEMOTION:
                eng->input.mouseX = (int) event.motion.x / WINDOW_SCALE_FACTOR;
                eng->input.mouseY = (int) event.motion.y / WINDOW_SCALE_FACTOR;
                break;
            case SDL_MOUSEBUTTONDOWN:
                eng->input.mouseButton[event.button.button - 1] = true;
                break;
            case SDL_MOUSEBUTTONUP:
                eng->input.mouseButton[event.button.button - 1] = false;
                break;
            case SDL_KEYDOWN:
                if (eng->input.event_counter < INPUT_BUFFER_SIZE) {
                    InputEvent ev = { event.key.keysym.sym, true };
                    eng->input.events[eng->input.event_counter++] = ev;
                }
                break;
            case SDL_KEYUP:
                if (eng->input.event_counter < INPUT_BUFFER_SIZE) {
                    InputEvent ev = { event.key.keysym.sym, false };
                    eng->input.events[eng->input.event_counter++] = ev;
                }
                break;
        }
    }

    static struct timespec t_i;
	struct timespec t_f;
	clock_gettime(CLOCK_MONOTONIC_RAW, &t_f);

	double start = (double)t_i.tv_sec + (double)t_i.tv_nsec / 1e9;
	double end = (double)t_f.tv_sec + (double)t_f.tv_nsec / 1e9;
	float dt = (float)(end - start);

	{
    	theta += dt;
	};

	if (t_i.tv_sec == 0 || dt > 0.1f) dt = 0.016f;
	t_i = t_f;
    
    return dt;
}

void MyPostFrame(void* self, RenderContext rctx, AudioContext actx) {
    Engine* engine = (Engine*) self;

    for (int i = 0; i < engine->input.event_counter; i++) {
        if (engine->input.events[i].down) {
            if (engine->input.events[i].key == '+') {
                distance -= 0.5;
            } else if (engine->input.events[i].key == '-') {
                distance += 0.5;
            } else if (engine->input.events[i].key == 'p') {
                perspective = !perspective;
            } else if (engine->input.events[i].key == 'w') {
                drawWireframe = !drawWireframe;
            } else if (engine->input.events[i].key == 'n') {
                drawNormals = !drawNormals;
            } else if (engine->input.events[i].key == 's') {
                drawShadows = !drawShadows;
            } else if (engine->input.events[i].key == 'f') {
                cullFront = !cullFront;
            } else if (engine->input.events[i].key == 'b') {
                cullBack = !cullBack;
            } else if (engine->input.events[i].key == 'a') {
                meshInstances[0] = (meshInstances[0] - 1) % (N_MESHES - 1);
            } else if (engine->input.events[i].key == 'e') {
                meshInstances[0] = (meshInstances[0] + 1) % (N_MESHES - 1);
            }
        }
    }

	if (engine->input.mouseButton[0]) {
		float dx = ((float) engine->input.mouseX - mouseXPrev) / (CANVAS_WIDTH * WINDOW_SCALE_FACTOR);
		float dy = ((float) engine->input.mouseY - mouseYPrev) / (CANVAS_HEIGHT * WINDOW_SCALE_FACTOR);

		yaw -= dx * MOUSE_SENSITIVITY;
		pitch += dy * MOUSE_SENSITIVITY;

		if (pitch > MAX_PITCH) {
    		pitch = MAX_PITCH; 
		} else if (pitch < -MAX_PITCH) {
    		pitch = -MAX_PITCH;
		}
    }
	mouseXPrev = engine->input.mouseX;
	mouseYPrev = engine->input.mouseY;

    // Upload framebuffer to SDL Texture
    void *tex_pixels;
    int pitch;
    SDL_LockTexture(scrtex, NULL, &tex_pixels, &pitch);
    
    uint8_t *dst = (uint8_t *)tex_pixels;
    uint8_t *src = (uint8_t *)fb;
    for (int y = 0; y < CANVAS_HEIGHT; y++) {
        memcpy(dst, src, CANVAS_WIDTH * sizeof(uint32_t));
        dst += pitch;
        src += CANVAS_WIDTH * sizeof(uint32_t);
    }
    SDL_UnlockTexture(scrtex);

    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, scrtex, NULL, NULL);
    SDL_RenderPresent(ren);

    SDL_QueueAudio(
        dev,
        actx.output,
        actx.streams[0].n_samples * sizeof(float)
    );
}

int main(void) {
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    win = SDL_CreateWindow("Engine Driver", SDL_WINDOWPOS_CENTERED,
                           SDL_WINDOWPOS_CENTERED, CANVAS_WIDTH * WINDOW_SCALE_FACTOR, CANVAS_HEIGHT * WINDOW_SCALE_FACTOR,
                           SDL_WINDOW_BORDERLESS);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);
    scrtex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, CANVAS_WIDTH, CANVAS_HEIGHT);
    fb = calloc(CANVAS_WIDTH * CANVAS_HEIGHT, sizeof(uint32_t));
    db = calloc(CANVAS_WIDTH * CANVAS_HEIGHT, sizeof(float));
    sb = calloc(SHADOW_WIDTH * SHADOW_HEIGHT, sizeof(float));

    Engine engine = FE_InitEngine(MyPreFrame, MyPostFrame);
    RenderContext rctx = { fb, CANVAS_WIDTH, CANVAS_HEIGHT };

	for (size_t i = 0; i < N_MESHES; i++) {
    	meshes[i] = FO_LoadMesh(meshPaths[i]);
	}

	for (size_t i = 0; i < N_TEXTURES; i++) {
    	textures[i] = FO_LoadTexture(texPaths[i]);
	}

    vec3 v_min = { -far, -far, -far };
    vec3 v_max = { far, far, far };
    for (size_t i = 0; i < N_MESH_INSTANCES; i++) {
        Mesh mesh = meshes[meshInstances[i]];
        for (size_t j = 0; j < arr_len(mesh.vertices); j++) {
			vec4 v = mat4vec4mul(meshTransforms[i], (vec4) { vec3dc(mesh.vertices[j]), 1.0f });
			v_min.x = fminf(v_min.x, v.x);
			v_min.y = fminf(v_min.y, v.y);
			v_min.z = fminf(v_min.z, v.z);
			v_max.x = fmaxf(v_max.x, v.x);
			v_max.y = fmaxf(v_max.y, v.y);
			v_max.z = fmaxf(v_max.z, v.z);
        }
    }
    lightRadius = vec3norm(vec3sub(v_max, v_min)) / 2.0f;

    while (running) {
        FE_Loop(&engine, rctx, (AudioContext) {0});
    }

    // Cleanup
    FE_DestroyEngine(&engine);

    free(fb);
    free(db);
    free(sb);
    return 0;
}
