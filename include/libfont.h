/* 
   TINY3D - font library / (c) 2010 Hermes  <www.elotrolado.net>

*/

#ifndef LIBFONT_H
#define LIBFONT_H

#include <stddef.h>
#include "menu.h"

// max number of special characters

#define MAX_SPECIAL_CHARS	0x20

// initialize all datas. After you call it you don't have any font to use

void ResetFont();

// used as byte_order in AddFontFromBitmapArray()

#define BIT0_FIRST_PIXEL 0
#define BIT7_FIRST_PIXEL 1

/* add one font from one bitmap array. You can define the font range with first_char and last_char (in my sample i use two fonts that starts
at chr 32 and finish iat chr 255 and other font starts at 0 and finish at 254. fonts can have one depth of 1, 2, 4, 8 bits (used as pixel intensity)
to create smooth fonts and you can select the byte order (some fonts can use bit 7 as first pixel or bit 0) .

The characters go in one texture (an atlas). texture is not used: it's returned unchanged.
*/

u8 * AddFontFromBitmapArray(u8 *font, u8 *texture, u8 first_char, u8 last_char, int w, int h, int bits_per_pixel, int byte_order);

/* function to select the current font to use (the first is 0. if you select an undefined font, it uses font 0) */

void SetCurrentFont(int nfont);

// font are resizable: the minimun is 8 x 8 but you can use as you want. Remember the font quality depends of the original size

void SetFontSize(int sx, int sy);

// select the color and the background color for the font. if you use 0 for bkcolor background is not drawing

void SetFontColor(u32 color, u32 bkcolor);

#define FONT_ALIGN_LEFT            0
#define FONT_ALIGN_SCREEN_CENTER   1
#define FONT_ALIGN_RIGHT           2
#define FONT_ALIGN_CENTER          3

// Set the DrawString alignment (0=left,1=center,2=right). don't use '\n' or unsupported characters here

void SetFontAlign(int mode);

// compatibility with old name
#define SetFontAutocenter SetFontAutoCenter

// enable the auto new line if width is different to 0. When one word exceed the width specified, it skip to the next line

void SetFontAutoNewLine(int width);

// Z used to draw the font. Usually is 0.0f

void SetFontZ(float z);

// last X used

float GetFontX();

// last Y used

float GetFontY();

// set mono spacing (if 0 uses normal space)

void SetMonoSpace(int space);

// set spacing

void SetExtraSpace(int space);

// register special character into font

void RegisterSpecialCharacter(char value, short fy, float scale, png_texture* image);

// get width of string based on font

int WidthFromStr(const char * str);
void TruncateUtf8(char *str, size_t max_bytes);
void FitStringToWidth(char *str, int max_width);
float DrawStringLocalized(float x, float y, const char *msgid, int max_width);

// function to draw one character

void DrawChar(float x, float y, float z, u8 chr);

// function to draw one string monospaced. It return X incremented

float DrawStringMono(float x, float y, const char *str);

// function to draw one string. It return X incremented

float DrawString(float x, float y, const char *str);

// function to draw with fomat string similar to printf. It return X incremented

float DrawFormatString(float x, float y, char *format, ...);
float DrawFormatStringMono(float x, float y, char *format, ...);

#endif