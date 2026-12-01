/* 
   TINY3D - font library / (c) 2010 Hermes  <www.elotrolado.net>

*/

#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>
#include <zlib.h>

#include "types.h"
#include "libfont.h"
#include "menu.h"
#include "ttf_render.h"

struct t_font_description
{
    int w, h, bh;
    
    u8 first_char;
    u8 last_char;
    
    u32 color_format;

    // all the characters, white, in one texture (black text tints them)
    SDL_Texture* atlas;
    int atlas_w, atlas_h, atlas_cols;
    u8 empty[256];  // no pixels (space): nothing to draw

    short fw[256]; // chr width
    short fy[256]; // chr y correction
};

static struct t_font_datas
{
    int number_of_fonts;
    int current_font;

    struct t_font_description fonts[8];

    int sx, sy;
	int mono;
	int extra;

    u32 color, bkcolor;

    int align; //0 = left, 1 = center, 2 = right
    int autonewline;

    float X,Y,Z;

} font_datas;

typedef struct t_special_char
{
	char value;
	short fy;
	float scale;
	png_texture* image;
} special_char;

static special_char special_chars[MAX_SPECIAL_CHARS];
static int special_char_index = 0;


special_char* GetSpecialCharFromValue(const char value)
{
	int x;
	special_char* ret = NULL;

	for (x = 0; x < special_char_index; x++)
	{
		if (special_chars[x].value == value)
			ret = &(special_chars[x]);
	}
	return ret;
}

void ResetFont()
{
    font_datas.current_font = font_datas.number_of_fonts =0;

    font_datas.color = 0xffffffff;
    font_datas.bkcolor = 0;
    font_datas.align = FONT_ALIGN_LEFT;
    font_datas.X = font_datas.Y = font_datas.Z = 0.0f;
    font_datas.autonewline = 0;

    font_datas.sx = font_datas.sy = 8;
	font_datas.mono = 0;
}

// smallest power of two >= n
static int pow2_size(int n)
{
    int p = 8;
    while (p < n) p <<= 1;
    return p;
}

/*
 * Adds a bitmap font. Its characters go in one white texture (an atlas),
 * so a string is drawn with a single SDL_RenderGeometry() call. Each slot
 * keeps a transparent column and row after it, so the edges never sample
 * the next character. (texture is no longer used: returned unchanged.)
 */
u8 * AddFontFromBitmapArray(u8 *font, u8 *texture, u8 first_char, u8 last_char, int w, int h, int bits_per_pixel, int byte_order)
{
    int n, a, b, count, best = 0;
    u8 i;
    u32 *pixels;
    struct t_font_description *fnt;

    if(font_datas.number_of_fonts >= 8) return texture;

    fnt = &font_datas.fonts[font_datas.number_of_fonts];
    fnt->w = w;
    fnt->h = h;
    fnt->bh = h;
    fnt->color_format = 1;
    fnt->first_char = first_char;
    fnt->last_char  = last_char;
    fnt->atlas = NULL;
    font_datas.align = FONT_ALIGN_LEFT;

    font_datas.color = 0xffffffff;
    font_datas.bkcolor = 0x0;

    font_datas.sx = w;
    font_datas.sy = h;

    font_datas.Z = 0.0f;

    for(n = 0; n < 256; n++) {
        fnt->fw[n] = 0; 
        fnt->fy[n] = 0;
        fnt->empty[n] = 1;
    }

    // the smallest texture that fits every slot: at most 512x1024, lowered to
    // the renderer's own maximum texture size when it's smaller (PSP: 512x512)
    SDL_RendererInfo info;
    int max_w = 512, max_h = 1024;

    if (SDL_GetRendererInfo(renderer, &info) == 0) {
        if (info.max_texture_width > 0 && info.max_texture_width < max_w) max_w = info.max_texture_width;
        if (info.max_texture_height > 0 && info.max_texture_height < max_h) max_h = info.max_texture_height;
    }

    count = last_char - first_char + 1;
    for(int tw = 64; tw <= max_w; tw <<= 1) {
        int cols = tw / (w + 1);
        if (cols < 1) continue;
        int th = pow2_size(((count + cols - 1) / cols) * (h + 1));
        if (th <= max_h && (!best || tw * th < best)) {
            best = tw * th;
            fnt->atlas_w = tw;
            fnt->atlas_h = th;
            fnt->atlas_cols = cols;
        }
    }

    // no size fits (or no memory): the font keeps its number, with nothing to draw
    pixels = best ? calloc(fnt->atlas_w * fnt->atlas_h, sizeof(u32)) : NULL;
    if (!pixels) {
        fnt->atlas = NULL;
        font_datas.number_of_fonts++;
        return texture;
    }

    for(n = first_char; n <= last_char; n++) {
        int slot = n - first_char;
        u32 *dst = pixels + (slot / fnt->atlas_cols) * (h + 1) * fnt->atlas_w + (slot % fnt->atlas_cols) * (w + 1);

        fnt->fw[n] = w;

        for(a = 0; a < h; a++) {
            for(b = 0; b < w; b++) {
                
                i = font[(b * bits_per_pixel)/8];

                if(byte_order) 
                    i= (i << ((b & (7/bits_per_pixel)) * bits_per_pixel))>> (8-bits_per_pixel);
                else
                    i >>= (b & (7/bits_per_pixel)) * bits_per_pixel;
                
                i = (i & ((1 << bits_per_pixel)-1)) * 255 / ((1 << bits_per_pixel)-1);

                if(i) {
                    dst[a * fnt->atlas_w + b] = 0xFFFFFFFF;
                    fnt->empty[n] = 0;
                }
            }
            font += (((w+7) & ~7) * bits_per_pixel) / 8;
        }
    }

    fnt->atlas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, fnt->atlas_w, fnt->atlas_h);
    if (fnt->atlas) {
        SDL_SetTextureBlendMode(fnt->atlas, SDL_BLENDMODE_BLEND);
        SDL_UpdateTexture(fnt->atlas, NULL, pixels, fnt->atlas_w * sizeof(u32));
    }
    free(pixels);

    font_datas.number_of_fonts++;

    return texture;
}

/*
u8 * AddFontFromTTF(u8 *texture, u8 first_char, u8 last_char, int w, int h, 
    void (* ttf_callback) (u8 chr, u8 * bitmap, short *w, short *h, short *y_correction))
{
    int n, a, b;
    u8 i;
    u8 *font;
    static u8 letter_bitmap[257 * 256];
    
    int bits_per_pixel = 8;
    
    if(font_datas.number_of_fonts >= 8) return texture;

    if(h < 8) h = 8;
    if(w < 8) w = 8;
    if(h > 256) h = 256;
    if(w > 256) w = 256;

    font_datas.fonts[font_datas.number_of_fonts].w = w;
    font_datas.fonts[font_datas.number_of_fonts].h = h;
    font_datas.fonts[font_datas.number_of_fonts].bh = h+4;
    font_datas.fonts[font_datas.number_of_fonts].color_format = TINY3D_TEX_FORMAT_A4R4G4B4;
    font_datas.fonts[font_datas.number_of_fonts].first_char = first_char;
    font_datas.fonts[font_datas.number_of_fonts].last_char  = last_char;
    font_datas.align = FONT_ALIGN_LEFT;

    font_datas.color = 0xffffffff;
    font_datas.bkcolor = 0x0;

    font_datas.sx = w;
    font_datas.sy = h;

    font_datas.Z = 0.0f;

    for(n = 0; n < 256; n++) {
        font_datas.fonts[font_datas.number_of_fonts].fw[n] = 0; 
        font_datas.fonts[font_datas.number_of_fonts].fy[n] = 0;
    }

       
    for(n = first_char; n <= last_char; n++) {
        
        short hh = h;

        font = letter_bitmap;

        font_datas.fonts[font_datas.number_of_fonts].fw[n] = (short) w;
		
		ttf_callback((u8) (n & 255), letter_bitmap, &font_datas.fonts[font_datas.number_of_fonts].fw[n], &hh,  &font_datas.fonts[font_datas.number_of_fonts].fy[n]);

        // letter background correction
        if((hh + font_datas.fonts[font_datas.number_of_fonts].fy[n]) > font_datas.fonts[font_datas.number_of_fonts].bh) 
            font_datas.fonts[font_datas.number_of_fonts].bh = hh + font_datas.fonts[font_datas.number_of_fonts].fy[n];

        texture = (u8 *) ((((long) texture) + 15) & ~15);

        if(n == first_char) font_datas.fonts[font_datas.number_of_fonts].rsx_text_offset = tiny3d_TextureOffset(texture);

        if(n == first_char+1) font_datas.fonts[font_datas.number_of_fonts].rsx_bytes_per_char = tiny3d_TextureOffset(texture)
            - font_datas.fonts[font_datas.number_of_fonts].rsx_text_offset;

        for(a = 0; a < h; a++) {
            for(b = 0; b < w; b++) {
                
                i = font[(b * bits_per_pixel)/8];

                i >>= (b & (7/bits_per_pixel)) * bits_per_pixel;
                
                i = (i & ((1 << bits_per_pixel)-1)) * 255 / ((1 << bits_per_pixel)-1);

                if(i) {//TINY3D_TEX_FORMAT_A4R4G4B4
                    i>>=4;
                    *((u16 *) texture) = (i<<12) | 0xfff;
                } else {
              
                    texture[0] = texture[1] = 0x0; //texture[2] = 0x0;
                    //texture[3] = 0x0; // alpha
                } 
                texture+=2;
               
            }

            font += (w * bits_per_pixel) / 8;
                
        }
    
    }

    texture = (u8 *) ((((long) texture) + 15) & ~15);

    font_datas.number_of_fonts++;

    return texture;
}
*/

void SetCurrentFont(int nfont)
{
    if(nfont < 0 || nfont >= font_datas.number_of_fonts) nfont = 0;

    font_datas.current_font = nfont;
}

void SetFontSize(int sx, int sy)
{
    if(sx < 8) sx = 8;
    if(sy < 8) sy = 8;

    font_datas.sx = sx;
    font_datas.sy = sy;
}

void SetFontColor(u32 color, u32 bkcolor)
{
    font_datas.color   = color;
    font_datas.bkcolor = bkcolor;
}

void SetFontAlign(int mode)
{
    font_datas.align  = mode;
    font_datas.autonewline = 0;
}

void SetFontAutoNewLine(int width)
{
    font_datas.autonewline = width;
    font_datas.align  = FONT_ALIGN_LEFT;
}

void SetFontZ(float z)
{
    font_datas.Z  = z;
}

float GetFontX()
{
    return font_datas.X;
}

float GetFontY()
{
    return font_datas.Y;
}

void SetMonoSpace(int space)
{
	font_datas.mono = space;
}

void SetExtraSpace(int space)
{
	font_datas.extra = space;
}

void RegisterSpecialCharacter(char value, short fy, float scale, png_texture* image)
{
	// Verify special character
	if (value == 0)
		return;
	if (image->texture == NULL || image->size == 0)
		return;
	if (image->width == 0 || image->height == 0)
		return;
	
	// Verify value is not in use
	if (GetSpecialCharFromValue(value))
		return;

	// Verify room in array
	if (special_char_index < MAX_SPECIAL_CHARS)
	{
		special_chars[special_char_index].value = value;
	    special_chars[special_char_index].fy = fy;
	    special_chars[special_char_index].scale = scale;
    	special_chars[special_char_index].image = image;

		special_char_index++;
	}
}

int skip_icon(int x, int y, char c);

// Measure with the same icon callback DrawString uses: without it, button and
// tag icons count as empty control characters and centered text drifts right
int WidthFromStr(const char * str)
{
	return display_ttf_string(0, 0, str, 0, 0, font_datas.sx, font_datas.sy, &skip_icon);
}

int WidthFromStrMono(u8 * str)
{
    int w = 0;

    while(*str) {
		w += (font_datas.sx * font_datas.mono) / font_datas.fonts[font_datas.current_font].w + font_datas.extra;
		str++;
    }

    return w;
}

int DrawCharSpecial(float x, float y, float z, const special_char* schr, uint8_t draw)
{
    float dx = (float)font_datas.sx / (float)schr->image->width;
    float dy = (float)font_datas.sy / (float)schr->image->height;
    float min = (dx >  dy ? dy : dx);

	dx = (min * schr->scale * schr->image->width);
	dy = (min * schr->scale * schr->image->height);

	if (!draw)
		return (int)dx;

	if (schr->fy)
		y += (float)schr->fy;
	else
		y += ((float)font_datas.sy - dy)/2;
	
	// Load sprite texture
    DrawTexture(schr->image, x, y, z, dx, dy, 0xFFFFFF00 | RGBA_A(font_datas.color));

    return (int)dx;
}

// queued characters of one font's atlas, drawn with a single SDL_RenderGeometry() call
#define BATCH_CHARS 512

static SDL_Vertex batch_vtx[BATCH_CHARS * 4];
static int batch_idx[BATCH_CHARS * 6];
static int batch_chars = 0;
static SDL_Texture* batch_atlas = NULL;
static int batching = 0;        // inside a string: drawn at its end

// Note: SDL 2.0.18's GLES2 renderer (SDL-PS4) merges consecutive geometry draws
// of the same texture and blend mode with a wrong vertex count (fixed upstream
// in 2.0.20). Apollo creates its renderer by index, which turns SDL's command
// batching off, so draws are never merged; enabling batching would need SDL 2.0.20+.

// Draws the queued characters: before anything else is drawn, so the order stays
static void flush_chars(void)
{
    if (batch_chars)
        SDL_RenderGeometry(renderer, batch_atlas, batch_vtx, batch_chars * 4, batch_idx, batch_chars * 6);

    batch_chars = 0;
}

static void queue_char(const struct t_font_description *fnt, u8 chr, int x, int y, int dw, int dh, u32 rgba)
{
    // black when the color's RGB is 0, white otherwise (as the old black and white textures)
    u8 c = (rgba & 0xFFFFFF00) ? 0xFF : 0;
    SDL_Color color = { c, c, c, RGBA_A(rgba) };
    int slot = chr - fnt->first_char;
    float u0 = (float)((slot % fnt->atlas_cols) * (fnt->w + 1)) / fnt->atlas_w;
    float v0 = (float)((slot / fnt->atlas_cols) * (fnt->h + 1)) / fnt->atlas_h;
    float u1 = u0 + (float)fnt->w / fnt->atlas_w;
    float v1 = v0 + (float)fnt->h / fnt->atlas_h;

    if (fnt->empty[chr] || !fnt->atlas)
        return;

    if (batch_atlas != fnt->atlas || batch_chars == BATCH_CHARS)
        flush_chars();

    batch_atlas = fnt->atlas;

    SDL_Vertex *v = &batch_vtx[batch_chars * 4];
    int *i = &batch_idx[batch_chars * 6];
    int base = batch_chars * 4;

    v[0] = (SDL_Vertex) { { x, y }, color, { u0, v0 } };
    v[1] = (SDL_Vertex) { { x + dw, y }, color, { u1, v0 } };
    v[2] = (SDL_Vertex) { { x + dw, y + dh }, color, { u1, v1 } };
    v[3] = (SDL_Vertex) { { x, y + dh }, color, { u0, v1 } };

    i[0] = base; i[1] = base + 1; i[2] = base + 2;
    i[3] = base; i[4] = base + 2; i[5] = base + 3;

    batch_chars++;

    // a single character drawn on its own
    if (!batching)
        flush_chars();
}

static void draw_bkcolor(float x, float y, float w, float h)
{
    SDL_FRect rect = { .x = x, .y = y, .w = w, .h = h };

    flush_chars();
    SDL_SetRenderDrawColor(renderer, RGBA_R(font_datas.bkcolor), RGBA_G(font_datas.bkcolor), RGBA_B(font_datas.bkcolor), RGBA_A(font_datas.bkcolor));
    SDL_RenderFillRectF(renderer, &rect);
}

void DrawCharMono(float x, float y, float z, u8 chr)
{
	float dx = font_datas.sx, dy = font_datas.sy;
	float dx2 = (dx * font_datas.mono) / font_datas.fonts[font_datas.current_font].w;
	float dy2 = (float)(dy * font_datas.fonts[font_datas.current_font].bh) / (float)font_datas.fonts[font_datas.current_font].h;

	if (font_datas.number_of_fonts <= 0) return;

	if (chr < font_datas.fonts[font_datas.current_font].first_char) return;

	if (font_datas.bkcolor)
		draw_bkcolor(x, y, dx2, dy2);

	y += (float)(font_datas.fonts[font_datas.current_font].fy[chr] * font_datas.sy) / (float)(font_datas.fonts[font_datas.current_font].h);

	if (chr > font_datas.fonts[font_datas.current_font].last_char) return;

	queue_char(&font_datas.fonts[font_datas.current_font], chr, (int) x, (int) y, (int) dx, (int) dy, font_datas.color);
}

void DrawChar(float x, float y, float z, u8 chr)
{
	special_char* schr = GetSpecialCharFromValue(chr);
	if (schr)
	{
		flush_chars();
		DrawCharSpecial(x, y, z, schr, 1);
		return;
	}

	float dx = font_datas.sx, dy = font_datas.sy;
	float dx2 = (dx * font_datas.fonts[font_datas.current_font].fw[chr]) / font_datas.fonts[font_datas.current_font].w;
	float dy2 = (float)(dy * font_datas.fonts[font_datas.current_font].bh) / (float)font_datas.fonts[font_datas.current_font].h;

	if (font_datas.number_of_fonts <= 0) return;

	if (chr < font_datas.fonts[font_datas.current_font].first_char) return;

	if (font_datas.bkcolor)
		draw_bkcolor(x, y, dx2, dy2);

	y += (float)(font_datas.fonts[font_datas.current_font].fy[chr] * font_datas.sy) / (float)(font_datas.fonts[font_datas.current_font].h);

	if (chr > font_datas.fonts[font_datas.current_font].last_char) return;

	queue_char(&font_datas.fonts[font_datas.current_font], chr, (int) x, (int) y, (int) dx, (int) dy, font_datas.color);
}

static int i_must_break_line(const char *str, float x)
{
    int xx =0;
	int dx = (font_datas.sx+font_datas.extra);
	
    while(*str) {
        if(((u8)*str) <= 32) break;
        xx += dx * font_datas.fonts[font_datas.current_font].fw[((u8)*str)] / font_datas.fonts[font_datas.current_font].w;
        str++;
    }

    if(*str && (x+xx) >= font_datas.autonewline) return 1;

    return 0;
}

float DrawStringMono(float x, float y, const char *str)
{
	float initX = x;
	int dx = font_datas.sx;
    font_datas.mono = font_datas.fonts[font_datas.current_font].w;
	
    switch (font_datas.align)
    {
    case FONT_ALIGN_SCREEN_CENTER:
        x= (SCREEN_WIDTH - WidthFromStrMono((u8 *) str)) / 2;
        break;

    case FONT_ALIGN_RIGHT:
		x -= WidthFromStrMono((u8 *) str);
        break;

    case FONT_ALIGN_CENTER:
		x -= WidthFromStrMono((u8 *) str)/2;
        break;

    default:
        break;
    }

    batching = 1;
    while (*str) {
        
        if(*str == '\n') {
            x = initX; 
            y += font_datas.sy * font_datas.fonts[font_datas.current_font].bh / font_datas.fonts[font_datas.current_font].h;
            str++;
            continue;
        } else {
            if(font_datas.autonewline && i_must_break_line(str, x)) {
                x = initX; 
                y += font_datas.sy * font_datas.fonts[font_datas.current_font].bh / font_datas.fonts[font_datas.current_font].h;
            }
        }

        DrawChar(x, y, font_datas.Z, (u8) *str);
		x += (dx * font_datas.mono) / font_datas.fonts[font_datas.current_font].w + font_datas.extra;
        str++; 
    }

    batching = 0;
    flush_chars();

    font_datas.X = x; font_datas.Y = y;

    return x;
}

int skip_icon(int x, int y, char c)
{
	special_char* schr = GetSpecialCharFromValue(c);
	if (schr)
		return DrawCharSpecial(x, y, font_datas.Z, schr, 0);

	else return 0;
}

int draw_icon(int x, int y, char c)
{
	special_char* schr = GetSpecialCharFromValue(c);
	if (schr)
		return DrawCharSpecial(x, y, font_datas.Z, schr, 1);

	else return 0;
}

float DrawString(float x, float y, const char *str)
{
    switch (font_datas.align)
    {
    case FONT_ALIGN_SCREEN_CENTER:
        x= (SCREEN_WIDTH - WidthFromStr(str)) / 2;
        break;

    case FONT_ALIGN_RIGHT:
		x -= WidthFromStr(str);
        break;

    case FONT_ALIGN_CENTER:
		x -= WidthFromStr(str)/2;
        break;

    default:
        break;
    }

	display_ttf_string((int)x +2, (int)y +2, str, 0x00000000 | (font_datas.color & 0x000000ff), 0, font_datas.sx, font_datas.sy+4, &skip_icon);

	return display_ttf_string((int)x, (int)y, str, font_datas.color, font_datas.bkcolor, font_datas.sx, font_datas.sy+4, &draw_icon);
}

float DrawFormatString(float x, float y, char *format, ...)
{
    char buff[4096];
    va_list opt;

    va_start(opt, format);
    vsprintf( (void *) buff, format, opt);
    va_end(opt);

    return DrawString(x, y, buff);
}

float DrawFormatStringMono(float x, float y, char *format, ...)
{
    char buff[4096];
    char *str = buff;
    va_list opt;

    va_start(opt, format);
    vsprintf(buff, format, opt);
    va_end(opt);

    batching = 1;
    while (*str) {
        DrawCharMono(x, y, font_datas.Z, (u8) *str);
        x += font_datas.sx;
        str++;
    }
    batching = 0;
    flush_chars();

    return x;
}
