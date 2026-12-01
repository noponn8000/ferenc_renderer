#include "render.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>

#include <math/fmath.h>
#include <string.h>

#define PI 3.14159265

const int BAYER_4X4[16] = {
    0,  8,  2, 10,
    12, 4, 14, 6,
    3, 11, 1,  9,
    15, 7, 13, 5
};

uint32_t FR_RGBAToAGBR8888(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return ((uint32_t)a << 24) |
           ((uint32_t)b << 16) |
           ((uint32_t)g << 8)  |
           (uint32_t)r;
}

void FR_AGBR8888ToRGBA(uint32_t agbr, uint8_t *r, uint8_t *g, uint8_t *b, uint8_t *a)
{
    *r =  agbr        & 0xFF;
    *g = (agbr >> 8)  & 0xFF;
    *b = (agbr >> 16) & 0xFF;
    *a = (agbr >> 24) & 0xFF;
}

float FR_RGBAToLuminance(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        float rf = (float) r / 255.0;
        float gf = (float) g / 255.0;
        float bf = (float) b / 255.0;
        return 0.299 * rf + 0.587 * gf + 0.114 * bf;
}

void FR_DrawPoint(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x, int y, uint32_t color) {
    if (x >= canvas_w || x < 0 || y >= canvas_h || y < 0) {
        // fprintf(stderr, "Wrong coordinate: (%u, %u)\n", x, y);
        return;
    }

	// Alpha == 255 means we can skip alpha blend
    if ((color & 0xFF000000) == 0xFF000000) {
        pixels[y * canvas_w + x] = color;
    }

    // Alpha blend
    uint8_t ra, ga, ba, aa;
    uint8_t rb, gb, bb, ab;
    FR_AGBR8888ToRGBA(color, &ra, &ga, &ba, &aa);
    FR_AGBR8888ToRGBA(pixels[y * canvas_w + x], &rb, &gb, &bb, &ab);

    float af = (float) aa / 255;
    uint8_t r = ra * af + rb * (1.0 - af);
    uint8_t g = ga * af + gb * (1.0 - af);
    uint8_t b = ba * af + bb * (1.0 - af);
    pixels[y * canvas_w + x] = FR_RGBAToAGBR8888(r, g, b, 255);
}

void FR_SetPoint(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x, int y, uint32_t color) {
    if (x >= canvas_w || x < 0 || y >= canvas_h || y < 0) {
        // fprintf(stderr, "Wrong coordinate: (%u, %u)\n", x, y);
        return;
    }

    pixels[y * canvas_w + x] = color;
}

uint32_t FR_LookPoint(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x, int y) {
    if (x >= canvas_w || x < 0 || y >= canvas_h || y < 0) {
        return 0;
    }

    return pixels[y * canvas_w + x];
}

float FR_SampleDepth(const float* depth_buffer, uint16_t canvas_w, uint16_t canvas_h, int x, int y) {
    if (x >= canvas_w || x < 0 || y >= canvas_h || y < 0) {
        return 0.0;
    }

    return depth_buffer[y * canvas_w + x];
}

void FR_SetDepth(float* depth_buffer, uint16_t canvas_w, uint16_t canvas_h, int x, int y, float depth) {
    if (x >= canvas_w || x < 0 || y >= canvas_h || y < 0) {
        return;
    }

    depth_buffer[y * canvas_w + x] = depth;
}

void FR_DrawCircleFill(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x, int y, uint16_t radius, uint32_t color) {
    int h;
    for (int xi = -radius; xi <= radius; xi++) {
        h = sqrt(radius * radius - xi * xi);

        for (int yi = -h; yi <= h; yi++) {
            FR_DrawPoint(pixels, canvas_w, canvas_h, x + xi, y + yi, color);
        }
    }
}

void FR_DrawCircle(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x, int y, uint16_t radius, uint32_t color) {
    int yi;
    for (int xi = 0; xi <= radius; xi++) {
        yi = sqrt(radius * radius - xi * xi);

        // Quadrant 1
        FR_DrawPoint(pixels, canvas_w, canvas_h, x + xi, y + yi, color);
        // Quadrant 2
        FR_DrawPoint(pixels, canvas_w, canvas_h, x - xi, y + yi, color);
        // Quadrant 3
        FR_DrawPoint(pixels, canvas_w, canvas_h, x - xi, y - yi, color);
        // Quadrant 4
        FR_DrawPoint(pixels, canvas_w, canvas_h, x + xi, y - yi, color);
    }
}

void FR_DrawRect(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x_tl, int y_tl, int width, int height, uint32_t color) {
    // Horizontal edges
    for (int xi = 0; xi <= width; xi++) {
        FR_DrawPoint(pixels, canvas_w, canvas_h, x_tl + xi, y_tl, color);
        FR_DrawPoint(pixels, canvas_w, canvas_h, x_tl + xi, y_tl + height, color);
    }

    for (int yi = 0; yi <= height; yi++) {
        FR_DrawPoint(pixels, canvas_w, canvas_h, x_tl, y_tl + yi, color);
        FR_DrawPoint(pixels, canvas_w, canvas_h, x_tl + width, y_tl + yi, color);
    }
}

void FR_DrawRectFill(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x_tl, int y_tl, int width, int height, uint32_t color)
{
	for (int j = y_tl; j <= y_tl + height; j++) {
		for (int i = x_tl; i <= x_tl + width; i++) {
			FR_DrawPoint(pixels, canvas_w, canvas_h, i, j, color);
		}
	}	
}

void DrawLineHigh(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x0, int y0, int x1, int y1, uint32_t color) {
    int dx = x1 - x0;
    int dy = y1 - y0;
    int xi = 1;
    if (dx < 0) {
        xi = -1;
        dx = -dx;
    }
    int D = 2 * dx - dy;

    int x = x0;
    for (int y = y0; y <= y1; y++) {
        FR_DrawPoint(pixels, canvas_w, canvas_h, x, y, color);
        if (D > 0) {
            x += xi;
            D += 2 * (dx - dy);
        } else {
            D += 2 * dx;
        }
    }
}

void DrawLineLow(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x0, int y0, int x1, int y1, uint32_t color) {
    int dx = x1 - x0;
    int dy = y1 - y0;
    int yi = 1;
    if (dy < 0) {
        yi = -1;
        dy = -dy;
    }
    int D = 2 * dy - dx;

    int y = y0;
    for (int x = x0; x <= x1; x++) {
        FR_DrawPoint(pixels, canvas_w, canvas_h, x, y, color);
        if (D > 0) {
            y += yi;
            D += 2 * (dy - dx);
        } else {
            D += 2 * dy;
        }
    }
}

void FR_DrawLine(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int x0, int y0, int x1, int y1, uint32_t color) {
    if (abs(y1 - y0) < abs(x1 - x0)) {
        if (x0 > x1) {
            DrawLineLow(pixels, canvas_w, canvas_h, x1, y1, x0, y0, color);
        } else {
            DrawLineLow(pixels, canvas_w, canvas_h, x0, y0, x1, y1, color);
        }
    } else {
        if (y0 > y1) {
            DrawLineHigh(pixels, canvas_w, canvas_h, x1, y1, x0, y0, color);
        } else {
            DrawLineHigh(pixels, canvas_w, canvas_h, x0, y0, x1, y1, color);
        }
    }
}

void FR_DrawCenteredRect(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int xc, int yc, int width, int height, uint32_t color) {
    // Horizontal edges
    for (int xi = -width/2; xi <= width/2; xi++) {
        FR_DrawPoint(pixels, canvas_w, canvas_h, xc + xi, yc - height/2, color);
        FR_DrawPoint(pixels, canvas_w, canvas_h, xc + xi, yc + height/2, color);
    }

    for (int yi = -height/2; yi <= height/2; yi++) {
        FR_DrawPoint(pixels, canvas_w, canvas_h, xc - width/2, yc + yi, color);
        FR_DrawPoint(pixels, canvas_w, canvas_h, xc + width/2, yc + yi, color);
    }
}

void FR_DrawRegularPolyRotated(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, int xc, int yc, int radius, uint8_t segments, float angle, uint32_t color) {
    float dtheta = 2 * PI / segments;
    for (int i = 0; i < segments; i++) {
        int xa = xc + radius * cos(dtheta * i + angle);
        int xb = xc + radius * cos(dtheta * (i + 1) + angle);
        int ya = yc + radius * sin(dtheta * i + angle);
        int yb = yc + radius * sin(dtheta * (i + 1) + angle);

        FR_DrawLine(pixels, canvas_w, canvas_h, xa, ya, xb, yb, color);
    }
}

void FR_PostprocessDither(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, float dither_strength, int n_levels, bool jitter) {
    int x_offset = 0; int y_offset = 0;

    for (int x = 0; x < canvas_w; x++) {
        for (int y = 0; y < canvas_h; y++) {
            if (jitter) { 
                x_offset = rand() & 3;
                x_offset = rand() & 3;
            }
            // Calculate Bayer matrix threshold
            float threshold = (BAYER_4X4[4 * ((y + y_offset) % 4) + ((x + x_offset) % 4)] + 0.5) / 16.0;

            // Convert AGBR8888 format to RGBA
            uint8_t r, g, b, a;
            FR_AGBR8888ToRGBA(FR_LookPoint(pixels, canvas_w, canvas_h, x, y), &r, &g, &b, &a);

            // Calculate luminance
            float luminance = FR_RGBAToLuminance(r, g, b, a);
            // Dither, clamp and quantise
            float luminance_dithered = luminance + (threshold - 0.5) * dither_strength;
            if (luminance_dithered < 0.0) luminance_dithered = 0.0; if (luminance_dithered > 1.0) luminance_dithered = 1.0;
            luminance_dithered = floor(luminance_dithered * n_levels) / n_levels;

            // Apply to original colors
            float scale = (luminance > 0.0001f) ? (luminance_dithered / luminance) : 0.0f;
            float rf = r / 255.0f;
            float gf = g / 255.0f;
            float bf = b / 255.0f;

            rf *= scale; gf *= scale; bf *= scale;
            r = (rf < 0) ? 0 : ((rf > 1.0) ? 255 : rf * 255);
            g = (gf < 0) ? 0 : ((gf > 1.0) ? 255 : gf * 255);
            b = (bf < 0) ? 0 : ((bf > 1.0) ? 255 : bf * 255);

            uint32_t agbr = FR_RGBAToAGBR8888(r, g, b, a);
            FR_SetPoint(pixels, canvas_w, canvas_h, x, y, agbr);
        }
    }
}

void FR_DrawLetter(uint32_t *pixels, uint16_t canvas_w, uint16_t canvas_h, int x, int y, char glyph, uint32_t color, Font font) {
    unsigned char g = (unsigned char)glyph;
    if (g >= 128) return;
    int glyph_index = font.lookup[g];
    if (glyph_index == -1) return;

    int glyphs_x = font.tex_width / font.glyph_width;
    int glyphs_y = font.tex_height / font.glyph_height;
    FR_DrawBinarySpritesheet(pixels, canvas_w, canvas_h, x, y, font.fonttex, font.tex_width, font.tex_height, glyphs_x, glyphs_y, glyph_index, color);
}

void FR_DrawText(uint32_t *pixels, uint16_t canvas_w, uint16_t canvas_h, int x_tl, int y_tl, int width, int height, int margin, int glyph_spacing, int line_spacing, uint32_t fg_color, char* text, Font font) {
	// Draw text
	int x = x_tl + margin; int y = y_tl + margin;	
	int i = 0;
	char current = text[0];
	while (current != '\0') {
		if (current == '\n') {
			y += line_spacing + font.glyph_height;
			x = x_tl + margin;
			current = text[++i]; 
			continue;
		}

		FR_DrawLetter(pixels, canvas_w, canvas_h, x, y, current, fg_color, font);
		x += font.glyph_width + glyph_spacing;
		current = text[++i];
	}
}

void FR_DrawBinaryTexture(uint32_t *pixels, uint16_t canvas_w, uint16_t canvas_h, int x_tl, int y_tl, bool* tex, int width, int height, uint32_t fg_color) {
    for (int i = 0; i < height; i++) {
        for (int j = 0; j < width; j++) {
            if (tex[i * width + j])
                FR_DrawPoint(pixels, canvas_w, canvas_h, x_tl + j, y_tl + i, fg_color);
        }
    }
}

void FR_DrawBinarySpritesheet(uint32_t *pixels, uint16_t canvas_w, uint16_t canvas_h, int x_tl, int y_tl, bool* tex, int width, int height, int frames_x, int frames_y, int frame, uint32_t fg_color) {
    int frame_width = width / frames_x;
    int frame_height = height / frames_y;
    int x_0 = frame % frames_x * frame_width;
    int y_0 = frame / frames_x * frame_height;

    //printf("width, height, fwidth, fheight, x0, y0: %d, %d, %d, %d, %d, %d\n", width, height, frame_width, frame_height, x_0, y_0);
    
    for (int j = 0; j < frame_height; j++) {
        for (int i = 0; i < frame_width; i++) {
            if (tex[(y_0 + j) * width + (x_0 + i)])
                FR_DrawPoint(pixels, canvas_w, canvas_h, x_tl + i, y_tl + j, fg_color);
        }
    }
}

void FR_DrawAGBR8888Texture(uint32_t *pixels, uint16_t canvas_w, uint16_t canvas_h, int x_tl, int y_tl, uint32_t* tex, int width, int height) {
    for (int i = 0; i < height; i++) {
        for (int j = 0; j < width; j++) {
            FR_DrawPoint(pixels, canvas_w, canvas_h, x_tl + j, y_tl + i, tex[i * width + j]);
        }
    }
}

uint32_t FR_BlendColor(uint32_t c0, uint32_t c1, uint32_t c2, float alpha, float beta, float gamma) {
	uint8_t r0 = 0, r1 = 0, r2 = 0;
	uint8_t g0 = 0, g1 = 0, g2 = 0;
	uint8_t b0 = 0, b1 = 0, b2 = 0;
	uint8_t a0 = 0, a1 = 0, a2 = 0;

	FR_AGBR8888ToRGBA(c0, &r0, &g0, &b0, &a0);
	FR_AGBR8888ToRGBA(c1, &r1, &g1, &b1, &a1);
	FR_AGBR8888ToRGBA(c2, &r2, &g2, &b2, &a2);

	uint8_t r = alpha * r0 + beta * r1 + gamma * r2;
	uint8_t g = alpha * g0 + beta * g1 + gamma * g2;
	uint8_t b = alpha * b0 + beta * b1 + gamma * b2;
	uint8_t a = alpha * a0 + beta * a1 + gamma * a2;

	return FR_RGBAToAGBR8888(r, g, b, a);
}

void FR_DrawTriangle2DVC(uint32_t* pixels, uint16_t canvas_w, uint16_t canvas_h, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c0, uint32_t c1, uint32_t c2) {
    int xmin = floor(fmin(fmin(x0, x1), x2));
    int ymin = floor(fmin(fmin(y0, y1), y2));
    int xmax = ceil(fmax(fmax(x0, x1), x2));
    int ymax = ceil(fmax(fmax(y0, y1), y2));

	vec2 m01 = {
    	y0 - y1,
    	x1 - x0
	};
	vec2 m12 = {
    	y1 - y2,
    	x2 - x1
	};
	vec2 m20 = {
    	y2 - y0,
    	x0 - x2
	};

   	float alphaden = (m12.x * x0 + m12.y * y0 + x1 * y2 - x2 * y1);
   	float betaden = (m20.x * x1 + m20.y * y1 + x2 * y0 - x0 * y2);
   	float gammaden = (m01.x * x2 + m01.y * y2 + x0 * y1 - x1 * y0);

   	if (alphaden == 0.0f) return;

   	float alpha = (m12.x * xmin + m12.y * ymin + x1 * y2 - x2 * y1) / alphaden;
   	float beta = (m20.x * xmin + m20.y * ymin + x2 * y0 - x0 * y2) / betaden;
   	float gamma = (m01.x * xmin + m01.y * ymin + x0 * y1 - x1 * y0) / gammaden;

   	float dxgamma = m01.x / gammaden;
    float dxalpha = m12.x / alphaden;
    float dxbeta = m20.x / betaden;

   	float dygamma = m01.y / gammaden;
    float dyalpha = m12.y / alphaden;
    float dybeta = m20.y / betaden;

   	for (int y = ymin; y <= ymax; y++) {
       	float alpharow = alpha, gammarow = gamma, betarow = beta;
       	for (int x = xmin; x <= xmax; x++) {
           	if (alpha > 0 && beta > 0 && gamma > 0) {
               	uint32_t color = FR_BlendColor(c0, c1, c2, alpha, beta, gamma);
               	FR_DrawPoint(pixels, canvas_w, canvas_h, x, y, color);
           	}
           	gamma += dxgamma;
           	alpha += dxalpha;
           	beta += dxbeta;
       	}
       	gamma = gammarow + dygamma;
       	alpha =  alpharow + dyalpha;
       	beta = betarow + dybeta;
   	}
}

void FR_DrawTriangle3DVC(uint32_t* pixels, float* depth_buffer, uint16_t canvas_w, uint16_t canvas_h,
                         float x0, float y0, float z0, float w0,
                         float x1, float y1, float z1, float w1,
                         float x2, float y2, float z2, float w2,
                         uint32_t c0, uint32_t c1, uint32_t c2
                         ) {
    int xmin = floor(fmin(fmin(x0, x1), x2));
    int ymin = floor(fmin(fmin(y0, y1), y2));
    int xmax = ceil(fmax(fmax(x0, x1), x2));
    int ymax = ceil(fmax(fmax(y0, y1), y2));

	vec2 m01 = {
    	y0 - y1,
    	x1 - x0
	};
	vec2 m12 = {
    	y1 - y2,
    	x2 - x1
	};
	vec2 m20 = {
    	y2 - y0,
    	x0 - x2
	};

   	float alphaden = (m12.x * x0 + m12.y * y0 + x1 * y2 - x2 * y1);
   	float betaden = (m20.x * x1 + m20.y * y1 + x2 * y0 - x0 * y2);
   	float gammaden = (m01.x * x2 + m01.y * y2 + x0 * y1 - x1 * y0);

   	if (alphaden == 0.0f) return;

   	float alpha = (m12.x * xmin + m12.y * ymin + x1 * y2 - x2 * y1) / alphaden;
   	float beta = (m20.x * xmin + m20.y * ymin + x2 * y0 - x0 * y2) / betaden;
   	float gamma = (m01.x * xmin + m01.y * ymin + x0 * y1 - x1 * y0) / gammaden;

   	float dxgamma = m01.x / gammaden;
    float dxalpha = m12.x / alphaden;
    float dxbeta = m20.x / betaden;

   	float dygamma = m01.y / gammaden;
    float dyalpha = m12.y / alphaden;
    float dybeta = m20.y / betaden;

	uint8_t r0, g0, b0, a0;
	uint8_t r1, g1, b1, a1;
	uint8_t r2, g2, b2, a2;
	FR_AGBR8888ToRGBA(c0, &r0, &g0, &b0, &a0);
	FR_AGBR8888ToRGBA(c1, &r1, &g1, &b1, &a1);
	FR_AGBR8888ToRGBA(c2, &r2, &g2, &b2, &a2);

   	for (int y = ymin; y <= ymax; y++) {
       	float alpharow = alpha, gammarow = gamma, betarow = beta;
       	for (int x = xmin; x <= xmax; x++) {
           	float z = z0 * alpha + z1 * beta + z2 * gamma;
           	float depth = FR_SampleDepth(depth_buffer, canvas_w, canvas_h, x, y);
           	float r = r0/w0 * alpha + r1/w1 * beta + r2/w2 * gamma;
           	float g = g0/w0 * alpha + g1/w1 * beta + g2/w2 * gamma;
           	float b = b0/w0 * alpha + b1/w1 * beta + b2/w2 * gamma;
           	float a = a0/w0 * alpha + a1/w1 * beta + a2/w2 * gamma;
           	r /= alpha/w0 + beta/w1 + gamma/w2;
           	g /= alpha/w0 + beta/w1 + gamma/w2;
           	b /= alpha/w0 + beta/w1 + gamma/w2;
           	a /= alpha/w0 + beta/w1 + gamma/w2;
           	if (z > depth && alpha > 0 && beta > 0 && gamma > 0) {
               	uint32_t color = FR_RGBAToAGBR8888(r, g, b, a);
               	FR_DrawPoint(pixels, canvas_w, canvas_h, x, y, color);
               	FR_SetDepth(depth_buffer, canvas_w, canvas_h, x, y, z);
           	}
           	gamma += dxgamma;
           	alpha += dxalpha;
           	beta += dxbeta;
       	}
       	gamma = gammarow + dygamma;
       	alpha =  alpharow + dyalpha;
       	beta = betarow + dybeta;
   	}
}

uint32_t FR_SampleNearest(uint32_t* tex, uint16_t tex_width, uint16_t tex_height, float u, float v) {
    if (u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0) return 0;

    uint16_t x = u * tex_width;
    uint16_t y = v * tex_height;

    return tex[y * tex_width + x];
}

void FR_DrawTriangle3DUV(uint32_t* pixels, float* depth_buffer, uint16_t canvas_w, uint16_t canvas_h,
                         float x0, float y0, float z0, float w0,
                         float x1, float y1, float z1, float w1,
                         float x2, float y2, float z2, float w2,
                         float u0, float v0,
                         float u1, float v1,
                         float u2, float v2,
                         uint32_t* tex, uint16_t tex_width, uint16_t tex_height,
                         uint32_t (*sampler) (uint32_t*, uint16_t, uint16_t, float, float)
                         ) {
    int xmin = floor(fmin(fmin(x0, x1), x2));
    int ymin = floor(fmin(fmin(y0, y1), y2));
    int xmax = ceil(fmax(fmax(x0, x1), x2));
    int ymax = ceil(fmax(fmax(y0, y1), y2));

	vec2 m01 = {
    	y0 - y1,
    	x1 - x0
	};
	vec2 m12 = {
    	y1 - y2,
    	x2 - x1
	};
	vec2 m20 = {
    	y2 - y0,
    	x0 - x2
	};

   	float alphaden = (m12.x * x0 + m12.y * y0 + x1 * y2 - x2 * y1);
   	float betaden = (m20.x * x1 + m20.y * y1 + x2 * y0 - x0 * y2);
   	float gammaden = (m01.x * x2 + m01.y * y2 + x0 * y1 - x1 * y0);

   	if (alphaden == 0.0f) return;

   	float alpha = (m12.x * xmin + m12.y * ymin + x1 * y2 - x2 * y1) / alphaden;
   	float beta = (m20.x * xmin + m20.y * ymin + x2 * y0 - x0 * y2) / betaden;
   	float gamma = (m01.x * xmin + m01.y * ymin + x0 * y1 - x1 * y0) / gammaden;

   	float dxgamma = m01.x / gammaden;
    float dxalpha = m12.x / alphaden;
    float dxbeta = m20.x / betaden;

   	float dygamma = m01.y / gammaden;
    float dyalpha = m12.y / alphaden;
    float dybeta = m20.y / betaden;

   	for (int y = ymin; y <= ymax; y++) {
       	float alpharow = alpha, gammarow = gamma, betarow = beta;
       	for (int x = xmin; x <= xmax; x++) {
           	float z = z0 * alpha + z1 * beta + z2 * gamma;
           	float depth = FR_SampleDepth(depth_buffer, canvas_w, canvas_h, x, y);
           	if (z > depth && alpha > 0 && beta > 0 && gamma > 0) {
               	// Interpolate over 1/w for perspective correct mapping
               	float u = u0/w0 * alpha + u1/w1 * beta + u2/w2 * gamma;
               	float v = v0/w0 * alpha + v1/w1 * beta + v2/w2 * gamma;
               	u /= alpha/w0 + beta/w1 + gamma/w2;
               	v /= alpha/w0 + beta/w1 + gamma/w2;

               	uint32_t color = sampler(tex, tex_width, tex_height, u, v);
               	FR_DrawPoint(pixels, canvas_w, canvas_h, x, y, color);
               	FR_SetDepth(depth_buffer, canvas_w, canvas_h, x, y, z);
           	}
           	gamma += dxgamma;
           	alpha += dxalpha;
           	beta += dxbeta;
       	}
       	gamma = gammarow + dygamma;
       	alpha =  alpharow + dyalpha;
       	beta = betarow + dybeta;
   	}
}

void FR_DrawTriangleDepth(float * depth_buffer, uint16_t canvas_w, uint16_t canvas_h,
                          float x0, float y0, float z0,
                          float x1, float y1, float z1,
                          float x2, float y2, float z2
                         ) {
    int xmin = floor(fmin(fmin(x0, x1), x2));
    int ymin = floor(fmin(fmin(y0, y1), y2));
    int xmax = ceil(fmax(fmax(x0, x1), x2));
    int ymax = ceil(fmax(fmax(y0, y1), y2));

    // Don't consider off-screen points to reduce computation
    if (xmin < 0) xmin = 0;
    if (ymin < 0) ymin = 0;
    if (xmax > canvas_w - 1) xmax = canvas_w - 1;
    if (ymax > canvas_h - 1) ymax = canvas_h - 1;

    vec2 m01 = { y0 - y1, x1 - x0 };
    vec2 m12 = { y1 - y2, x2 - x1 };
    vec2 m20 = { y2 - y0, x0 - x2 };

    float alphaden = (m12.x * x0 + m12.y * y0 + x1 * y2 - x2 * y1);
    float betaden  = (m20.x * x1 + m20.y * y1 + x2 * y0 - x0 * y2);
    float gammaden = (m01.x * x2 + m01.y * y2 + x0 * y1 - x1 * y0);

    if (alphaden == 0.0f) return;

    float alpha = (m12.x * xmin + m12.y * ymin + x1 * y2 - x2 * y1) / alphaden;
    float beta  = (m20.x * xmin + m20.y * ymin + x2 * y0 - x0 * y2) / betaden;
    float gamma = (m01.x * xmin + m01.y * ymin + x0 * y1 - x1 * y0) / gammaden;

    float dxalpha = m12.x / alphaden, dyalpha = m12.y / alphaden;
    float dxbeta  = m20.x / betaden,  dybeta  = m20.y / betaden;
    float dxgamma = m01.x / gammaden, dygamma = m01.y / gammaden;

    for (int y = ymin; y <= ymax; y++) {
        float alpharow = alpha, betarow = beta, gammarow = gamma;
        for (int x = xmin; x <= xmax; x++) {
            if (alpha >= 0 && beta >= 0 && gamma >= 0) {
                float z = z0 * alpha + z1 * beta + z2 * gamma;
                float depth = FR_SampleDepth(depth_buffer, canvas_w, canvas_h, x, y);
                if (z > depth) {
                    FR_SetDepth(depth_buffer, canvas_w, canvas_h, x, y, z);
                }
            }
            alpha += dxalpha;
            beta  += dxbeta;
            gamma += dxgamma;
        }
        alpha = alpharow + dyalpha;
        beta  = betarow  + dybeta;
        gamma = gammarow + dygamma;
    }
}

void FR_DrawTriangle3DFS(uint32_t* pixels, float* depth_buffer, uint16_t canvas_w, uint16_t canvas_h,
                         float x0, float y0, float z0, float w0,
                         float x1, float y1, float z1, float w1,
                         float x2, float y2, float z2, float w2,
                         const float* var0, const float* var1, const float* var2,
                         int num_interpolants,
                         const void* uniforms,
                         uint32_t (*fs)(const void* uniforms, const float* in)
                         ) {
    int xmin = floor(fmin(fmin(x0, x1), x2));
    int ymin = floor(fmin(fmin(y0, y1), y2));
    int xmax = ceil(fmax(fmax(x0, x1), x2));
    int ymax = ceil(fmax(fmax(y0, y1), y2));

    // Don't consider off-screen points to reduce computation
    if (xmin < 0) xmin = 0;
    if (ymin < 0) ymin = 0;
    if (xmax > canvas_w - 1) xmax = canvas_w - 1;
    if (ymax > canvas_h - 1) ymax = canvas_h - 1;

	// When solving the system of linear equations for barycentric coordinates
	// You can find a solution to the equation At = p where p is the point (x - x2, y - y2)
	// (x, y) is the point that we are currently rasterizing
	// t is the vector (alpha, beta) and A is the matrix [ v0 - v2; v1 - v2 ]
	// where v0, v1, v2 are vertices of the triangle (and the differences are naturally the edges of the triangle)
	// Cramer's rule then gives that the solutions alpha and beta are det(A_i)/det(A)
	// And this denominator is precisely det(A).
	const float detA = ((x0 - x2) * (y1 - y2) - (x1 - x2) * (y0 - y2));
	// If the determinant is zero then the equation doesn't have a solution
    if (detA == 0.0f) return;

	const float invDetA = 1.0f/detA;

	// We can bring the constants outside the loop. Those are the edge vectors v0 - v2 = e0 and v1 - v2 = e1
	const float e0x = x0 - x2;
	const float e0y = y0 - y2;
	const float e1x = x1 - x2;
	const float e1y = y1 - y2;

	// So then we have the following expressions:
    // alpha = det(A_alpha)/det(A) = [ (x - x2) * e1y - (y - y2) * e1x ] * invDetA
    // beta = det(A_beta)/det(A) = [ e0x * (y - y2) - (x - x2) * e0y ] * invDetA
    // We notice that in each row, the value of the alpha only changes by 1 * e1y * invDetA
    // and beta by -1 * e0y * invDetA, so we can also bring those out of the loop.
    // This could in principle be done for the columns as well, but that means more accumulated FP error
    // So out of caution I refrain from that here.
    const float dAlpha = 1.0f * e1y * invDetA;
    const float dBeta = -1.0f * e0y * invDetA;

    const float iw0 = 1.0f / w0, iw1 = 1.0f / w1, iw2 = 1.0f / w2;

    float in[FR_MAX_INTERPOLANTS];

	float alpha; float beta; float gamma;
    for (int y = ymin; y <= ymax; y++) {
        alpha = ((xmin - x2) * e1y - (y - y2) * e1x) * invDetA;
        beta = (e0x * (y - y2) - (xmin - x2) * e0y) * invDetA;

        for (int x = xmin; x <= xmax; x++) {
            gamma = 1 - alpha - beta;
            if (alpha >= 0 && beta >= 0 && gamma >= 0) {
                float z = z0 * alpha + z1 * beta + z2 * gamma;
                float depth = FR_SampleDepth(depth_buffer, canvas_w, canvas_h, x, y);
                if (z > depth) {
                    float pa = alpha * iw0, pb = beta * iw1, pc = gamma * iw2;
                    float inv = 1.0f / (pa + pb + pc);
                    pa *= inv; pb *= inv; pc *= inv;

					// Interpolate all the vertex attributes
                    for (int k = 0; k < num_interpolants; k++)
                        in[k] = var0[k] * pa + var1[k] * pb + var2[k] * pc;

                    uint32_t color = fs(uniforms, in);
                    FR_DrawPoint(pixels, canvas_w, canvas_h, x, y, color);
                    FR_SetDepth(depth_buffer, canvas_w, canvas_h, x, y, z);
                }
            }
            alpha += dAlpha;
            beta  += dBeta;
        }
    }
}

int FR_ClipPolygon(const float *in, int nInput, float *out, int valuesPerVertex, float nx, float ny, float nz, float px, float py, float pz) {
    vec3 normal = { nx, ny, nz };
    vec3 planePoint = { px, py, pz };
	float d = -vec3dot(normal, planePoint);

	int nOutput = 0;
	for (int i = 0; i < nInput; i++) {
    	// Vertices are packed as floats like x1 y1 z1 x2 y2 z2 contiguously
    	const float *a = in + (i * valuesPerVertex);
    	// Modulo so that the edge can wrap around the input array
    	const float *b = in + ((i + 1) % nInput) * valuesPerVertex;

    	float distA = normal.x * a[0] + normal.y * a[1] + normal.z * a[2] + d;
    	float distB = normal.x * b[0] + normal.y * b[1] + normal.z * b[2] + d;

    	if (distA >= 0.0f) {
        	// Vertex a is on the "in" side of the plane so it's copied to output
			memcpy(out + nOutput * valuesPerVertex, a, valuesPerVertex * sizeof(float));
			nOutput++;
       	}

       	if ((distA >= 0.0f) != (distB >= 0.0f)) {
           	// The two vertices are on opposite sides of the plane, so we need to make new vertex
           	// (distA - distB) is not zero for the same reason so the division below is ok
           	// t is the fraction of the distance along the line between a and b where the line intersects the plane
           	float t = distA / (distA - distB);
			float *o = out + nOutput * valuesPerVertex;
			for (int k = 0; k < valuesPerVertex; k++) {
    			// Interpolate the points to find their value at point of intersection
    			o[k] = a[k] + t * (b[k] - a[k]);
			}

			nOutput++;
       	}
	}

	return nOutput;
}
