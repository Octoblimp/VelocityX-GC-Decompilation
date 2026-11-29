#include "common.h"
#include "render.h"

extern s32 m_texture;
FontManager g_fontManager;
extern u8 g_textcolor[8];
typedef struct { u32 v; } FontColor;
typedef struct { f32 a; f32 b; u8 rest[0xA0C]; } FontEnt;
void FontManager_Destroy(void);
void FontManager_Create(void);
u32 strlen(const char *str);
void Gfx_FontManager_Init(void);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on
#pragma dont_inline on

/* Creates the font manager by running the graphics font manager's init. */
void FontManager_Create(void) {
    Gfx_FontManager_Init();
}

/* Stub: font manager teardown; intentionally does nothing in the release build. */
void FontManager_Destroy(void) {

}

/* Resets the font manager: clears its count, the state's font field, and the active flag of all 16 font entries. */
void Gfx_FontManager_Init(void)
{
  RenderState *state = &g_state;
  FontManager *manager = &g_fontManager;
  int i;
  if ((!i) && (!i))
  {
  }
  manager->numFonts = 0;
  state->debugFont = 0;
  for (i = 0; i < 16; i++)
  {
    manager->fonts[i].active = 0;
  }

}

/* Stores the debug font id in the render state. */
void Gfx_SetDebugFont(s16 fontId) { g_state.debugFont = fontId; }

/* Drops one reference to a font slot; when the count hits zero the slot is deactivated and the manager's active-font count decremented. Returns 1 if the font is no longer in use. */
s32 Gfx_FontManager_ReleaseFont(s32 fontIndex) {
    s32 released = 0;
    Font *font = &g_fontManager.fonts[fontIndex];

    if ((s8)font->active == 0) {
        return 1;
    }
    if (--font->refs == 0) {
        font->active = 0;
        g_fontManager.numFonts -= 1;
        released = 1;
    }
    return released;
}

/* Character sets of the font textures, in glyph order, per font type and language
   (E = English, F = French, G = German): the full set, then font types 1-3. */
char g_lettersE[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?abcdefghijklmnopqrstuvwxyz;:+-*/=%\"()&#'";
static char g_lettersNoLowerCaseE[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?;:+-*/=%\"()&#'";
static char g_lettersNoNumE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?abcdefghijklmnopqrstuvwxyz;:+-*/=%\"()&#'";
static char g_lettersNoLowerCaseNoNumsE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?:-'/%\";+=()&#";
static char g_lettersF[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?abcdefghijklmnopqrstuvwxyz;:+-*/=%\"()&#'      \311\351\310\350\312\352\324\364\260";
static char g_lettersNoLowerCaseF[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.'!?;:+-*/=%\311\310,\"()&#'";
static char g_lettersNoNumF[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?abcdefghijklmnopqrstuvwxyz;:+-*/=%\"()&#'";
static char g_lettersNoLowerCaseNoNumsF[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?:-'/%\"\311\312\307\310\324\302\300;+=()&#";
static char g_lettersG[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?abcdefghijklmnopqrstuvwxyz;:+-*/=%\"()&#'      \304\344\326\366\334\374\337";
static char g_lettersNoLowerCaseG[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.'!?;:+-*/=%\304\326\334\337,\"()&#'";
static char g_lettersNoNumG[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?abcdefghijklmnopqrstuvwxyz;:+-*/=%\"()&#'";
static char g_lettersNoLowerCaseNoNumsG[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!?:-'/%\"\304\326\334\337;+=()&#";
/* Per-glyph pixel widths of a proportional font; nothing in this build uses them. */
u8 g_letterWidth[100] = {
    0x12, 0x0D, 0x12, 0x11, 0x12, 0x12, 0x11, 0x11, 0x11, 0x11, 0x13, 0x12, 0x14, 0x13, 0x10, 0x11, 0x13, 0x14, 0x08, 0x10, 0x13, 0x0F, 0x18, 0x14, 0x13, 0x13, 0x13, 0x13, 0x11, 0x12, 0x13, 0x12, 0x17, 0x13, 0x13, 0x13, 0x06, 0x08, 0x08, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x0C, 0x0F, 0x10, 0x08, 0x0A, 0x0F, 0x08, 0x16, 0x0F, 0x10, 0x10, 0x0F, 0x0D, 0x0E, 0x0D, 0x0F, 0x0F, 0x14, 0x0E, 0x0F, 0x0F, 0x08, 0x08, 0x10, 0x0F, 0x0F, 0x14, 0x12, 0x18, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10
};
extern s32 g_gameLanguage;
/* Registers a font for a texture (reusing a matching one, bumping its refs) and builds its per-character UV glyph table; returns the font index. */
s32 Gfx_FontManager_AddFont(u16 texture, u32 type, f32 charWidth, f32 charHeight, f32 spaceWidth)
{
  u32 fontIdx;
  s32 i;
  u32 isNew;
  Font *font;
  u32 k;
  f32 texHeight;
  f32 dv;
  f32 u;
  f32 v;
  f32 du;
  Texture *tex;
  fontIdx = -1;
  isNew = 1;
  for (i = 0; i < 16; i++)
  {
    if (g_fontManager.fonts[i].active && (g_fontManager.fonts[i].texture == texture))
    {
      if ((g_fontManager.fonts[i].height == charHeight) && (g_fontManager.fonts[i].width == charWidth) && (g_fontManager.fonts[i].type == type))
      {
        g_fontManager.fonts[i].refs++;
        return i;
      }
      fontIdx = i;
      isNew = 0;
      g_fontManager.fonts[i].refs++;
    }
    else if (isNew && !g_fontManager.fonts[i].active && (fontIdx == -1))
    {
      fontIdx = i;
    }
  }

  tex = (Texture *) m_texture;
  tex += texture;
  texHeight = tex->height;
  font = &g_fontManager.fonts[fontIdx];
  font->texture = texture;
  font->height = charHeight;
  font->width = charWidth;
  font->type = type;
  font->active = 1;
  if (isNew)
  {
    font->refs = 1;
  }
  switch (font->type)
  {
    case 1:
      switch (g_gameLanguage)
      {
        case 0:
        case 2:
        default:
          font->charset = g_lettersNoLowerCaseE;
          break;
        case 1:
          font->charset = g_lettersNoLowerCaseF;
          break;
        case 3:
          font->charset = g_lettersNoLowerCaseG;
          break;
      }
      break;
    case 2:
      switch (g_gameLanguage)
      {
        case 0:
        case 2:
        default:
          font->charset = g_lettersNoNumE;
          break;
        case 1:
          font->charset = g_lettersNoNumF;
          break;
        case 3:
          font->charset = g_lettersNoNumG;
          break;
      }
      break;
    case 3:
      switch (g_gameLanguage)
      {
        case 0:
        case 2:
        default:
          font->charset = g_lettersNoLowerCaseNoNumsE;
          break;
        case 1:
          font->charset = g_lettersNoLowerCaseNoNumsF;
          break;
        case 3:
          font->charset = g_lettersNoLowerCaseNoNumsG;
          break;
      }
      break;
    default:
      switch (g_gameLanguage)
      {
        case 0:
        case 2:
        default:
          font->charset = g_lettersE;
          break;
        case 1:
          font->charset = g_lettersF;
          break;
        case 3:
          font->charset = g_lettersG;
          break;
      }
      break;
  }

  font->numChars = strlen(font->charset);
  for (k = 0; k < 0x80; k++)
  {
    font->glyphs[k].width = 0;
  }

  du = charWidth / texHeight;
  u = 0.0f;
  v = 1.0f;
  dv = charHeight / texHeight;
  font->glyphs[' '].width = (s32) spaceWidth;
  for (k = 0; k < font->numChars; k++)
  {
    font->glyphs[(u8) font->charset[k]].width = (u8) spaceWidth;
    font->glyphs[(u8) font->charset[k]].u0 = u;
    font->glyphs[(u8) font->charset[k]].v0 = v;
    font->glyphs[(u8) font->charset[k]].u1 = u + (spaceWidth / texHeight);
    font->glyphs[(u8) font->charset[k]].v1 = v - dv;
    u += du;
    if ((u + du) > 1.0f)
    {
      u = 0.0f;
      v -= dv;
    }
  }

  if (isNew)
  {
    g_fontManager.numFonts++;
  }
  return fontIdx;
}

/* Sets a glyph's width and spacing in a font and recomputes its right UV edge from the width relative to the texture height. */
void Gfx_FontManager_SetCharacterSpacing(s32 fontIdx, u8 ch, f32 width, f32 spacing) {
    Font *font = &g_fontManager.fonts[fontIdx];
    f32 texHeight;
    texHeight = (*(Texture **)&m_texture)[font->texture].height;
    font->glyphs[ch].width = width;
    font->glyphs[ch].spacing = spacing;
    width /= texHeight;
    font->glyphs[ch].u1 = font->glyphs[ch].u0 + width;
}

Gfx2DQuad *Gfx_Add2DRectangle(void);
/* Draws string `text` as one 2D rect per glyph starting at (x, y) with extra `spacing` between glyphs; returns the font's line height. */
/* The print functions walk a font through a byte pointer: FONT(font + ch * 20)->glyphs[0] is
   glyph ch, and the type, texture and glyph width are read at their byte offsets (reading them
   as Font fields changes the generated code). */
#define FONT(p) ((Font *)(p))
#define FONTMGR_FONTS ((u32)&((FontManager *)0)->fonts)
#define FONT_TYPE ((u32)&((Font *)0)->type)
#define FONT_TEXTURE ((u32)&((Font *)0)->texture)
#define GLYPH_WIDTH ((u32)&((Font *)0)->glyphs[0].width)
u32 Gfx_FontManager_Print(const char *text, u32 fontId, s32 layer, f32 x, f32 y, f32 spacing)
{
  u32 i;
  u8 *font;
  u8 ch;
  u8 type;
  const char *p;
  Gfx2DQuad *rect;
  u8 *glyph;
  f32 glyphW;
  f32 right;
  f32 bottom;
  FontColor color;
  u32 off;
  off = fontId * sizeof(Font);
  color = *((FontColor *) g_textcolor);
  font = ((u8 *)&g_fontManager + off) + FONTMGR_FONTS;
  if ((fontId == 0) && (((u32) g_fontManager.numFonts) == 0))
  {
    return 0;
  }
  i = 0;
  while (i < strlen(text))
  {
    type = font[FONT_TYPE];
    p = text + i;
    ch = *p;
    if ((((type == 1) || (type == 3)) && (ch >= 97)) && (ch <= 122))
    {
      ch -= 32;
    }
    if (ch != 32)
    {
      glyph = font + (ch * 20);
      glyphW = (f32) FONT(glyph)->glyphs[0].width;
      bottom = y + FONT(font)->height;
      right = x + glyphW;
      rect = Gfx_Add2DRectangle();
      rect->mode = layer;
      rect->texture = *(u16 *) (font + FONT_TEXTURE);
      *(FontColor *) &rect->vtx[0].color = color;
      *(FontColor *) &rect->vtx[1].color = color;
      *(FontColor *) &rect->vtx[2].color = color;
      *(FontColor *) &rect->vtx[3].color = color;
      rect->vtx[0].u = FONT(font + (ch * 20))->glyphs[0].u0;
      rect->vtx[0].v = FONT(glyph)->glyphs[0].v0;
      rect->vtx[1].u = FONT(font + (ch * 20))->glyphs[0].u0;
      rect->vtx[1].v = FONT(font + (ch * 20))->glyphs[0].v1;
      rect->vtx[2].u = FONT(font + (ch * 20))->glyphs[0].u1;
      rect->vtx[2].v = FONT(font + (ch * 20))->glyphs[0].v1;
      rect->vtx[3].u = FONT(font + (ch * 20))->glyphs[0].u1;
      rect->vtx[3].v = FONT(font + (ch * 20))->glyphs[0].v0;
      rect->vtx[0].x = x;
      rect->vtx[0].y = y;
      rect->vtx[1].x = x;
      rect->vtx[1].y = bottom;
      rect->vtx[2].x = right;
      rect->vtx[2].y = bottom;
      rect->vtx[3].x = right;
      rect->vtx[3].y = y;
    }
    { f32 advance = (f32) font[(ch * 20) + GLYPH_WIDTH]; x += advance + spacing; }
    i++;
  }

  return (u32) g_fontManager.fonts[fontId].height;
}

void Gfx_FontManager_PrintScale(char *text, u32 fontIndex, f32 *scale, s32 layer, f32 x, f32 y, f32 spacing);
/* Word-wraps `str` into lines no wider than `width` (honouring '|' as a forced line break and left/center/right `align`), printing each line with the font manager until `maxChars` characters, or `height`, is used up. */
void Gfx_FontManager_PrintParagraph(char *str, u32 maxChars, u32 fontId, s32 color, s32 align, f32 *scale, f32 x, f32 y, f32 spacing, f32 width, f32 height, f32 lineGap) {
    u32 strLen;
    u32 pos;
    s8 more;
    u8 *font;
    f32 scaleX;
    f32 scaleY;
    f32 trailing;
    f32 centerX;
    f32 rightX;
    f32 totalHeight;
    f32 lineWidth;
    f32 widthAtSpace;
    f32 lineAdvance;
    f32 fontHeight;
    f32 charWidth;
    u32 lineLen;
    char *tail;
    char *cur;
    u32 lastSpace;
    s8 ch;
    char line[256];

    font = (u8 *)&g_fontManager + fontId * sizeof(Font) + FONTMGR_FONTS;
    pos = 0;
    more = 1;
    totalHeight = 0.0f;
    strLen = strlen(str);
    if (scale != NULL) {
        scaleX = scale[0];
    } else {
        scaleX = 1.0f;
    }
    if (scale != NULL) {
        scaleY = scale[1];
    } else {
        scaleY = 1.0f;
    }
    if (maxChars == 0) {
        return;
    }
    trailing = -spacing * scaleX;
    rightX = x + width;
    centerX = 0.5f * width + x;
    while (more) {
        lineWidth = widthAtSpace = 0.0f;
        lastSpace = (u32)-1;
        lineLen = 0;
        while (*(cur = str + pos) == ' ' && pos < strLen) {
            pos++;
        }
        for (;;) {
            ch = *cur;
            if ((font[FONT_TYPE] == 1 || font[FONT_TYPE] == 3) && ch >= 'a' && ch <= 'z') {
                ch -= 0x20;
            }
            if (ch == '|') {
                pos++;
                break;
            }
            if (ch == ' ') {
                lastSpace = lineLen;
                widthAtSpace = lineWidth;
            }
            if (lineWidth > width) {
                if (lastSpace < (u32)-1) {
                    lineWidth = widthAtSpace;
                    lineLen = lastSpace;
                }
                break;
            }
            if (pos + lineLen >= strLen) {
                break;
            }
            cur++;
            line[lineLen++] = ch;
            charWidth = (f32)font[ch * 0x14 + GLYPH_WIDTH];
            lineWidth += scaleX * (charWidth + spacing);
        }
        tail = line + lineLen;
        while (lineLen != 0 && tail[-1] == ' ') {
            tail--;
            lineLen--;
            charWidth = (f32)font[*tail * 0x14 + GLYPH_WIDTH];
            lineWidth -= scaleX * (charWidth + spacing);
        }
        if (pos + lineLen > maxChars) {
            tail = line + lineLen;
            more = 0;
            while (pos + lineLen > maxChars && lineLen != 0) {
                ch = tail[-1];
                lineLen--;
                charWidth = (f32)font[ch * 0x14 + GLYPH_WIDTH];
                lineWidth -= scaleX * (charWidth + spacing);
                *--tail = 0;
            }
        }
        lineWidth -= trailing;
        line[lineLen] = 0;
        pos += lineLen;
        switch (align) {
        case 1:
            x = centerX - 0.5f * lineWidth;
            break;
        case 2:
            x = rightX - lineWidth;
            break;
        }
        if (scale != NULL) {
            Gfx_FontManager_PrintScale(line, fontId, scale, color, x, y, spacing);
        } else {
            Gfx_FontManager_Print(line, fontId, color, x, y, spacing);
        }
        fontHeight = FONT(font)->height;
        lineAdvance = scaleY * (fontHeight + lineGap);
        totalHeight += lineAdvance;
        y += lineAdvance;
        if (lineGap + (totalHeight + fontHeight) > height) {
            more = 0;
        }
    }
}

/* Draws a string as one 2D rect per glyph at (x, y), with glyph size scaled by scale[0]/scale[1] and extra spacing between glyphs. Fonts of type 1 or 3 fold lower-case letters to upper-case. */
void Gfx_FontManager_PrintScale(char *text, u32 fontIndex, f32 *scale, s32 layer, f32 x, f32 y, f32 spacing) {
    u32 i;
    Font *font;
    u8 ch;
    u8 type;
    const char *cursor;
    Gfx2DQuad *rect;
    f32 edge[2];
    FontColor color;
    f32 z;

    font = (Font *)((u8 *)&g_fontManager + fontIndex * sizeof(Font) + 4);
    color = *(FontColor *)g_textcolor;
    i = 0;
    while (i < strlen(text)) {
        type = font->type;
        cursor = text + i;
        ch = *cursor;
        if ((type == 1 || type == 3) && ch >= 0x61 && ch <= 0x7A) {
            ch -= 0x20;
        }
        if (ch != 0x20) {
            edge[0] = ((f32)font->glyphs[ch].width * scale[0]) + x;
            edge[1] = (font->height * scale[1]) + y;
            rect = Gfx_Add2DRectangle();
            rect->mode = layer;
            rect->texture = font->texture;
            rect->vtx[0].color.packed = color.v;
            rect->vtx[1].color.packed = color.v;
            rect->vtx[2].color.packed = color.v;
            rect->vtx[3].color.packed = color.v;
            z = 0.0f;
            rect->vtx[0].u = font->glyphs[ch].u0;
            rect->vtx[0].v = font->glyphs[ch].v0;
            rect->vtx[1].u = font->glyphs[ch].u0;
            rect->vtx[1].v = font->glyphs[ch].v1;
            rect->vtx[2].u = font->glyphs[ch].u1;
            rect->vtx[2].v = font->glyphs[ch].v1;
            rect->vtx[3].u = font->glyphs[ch].u1;
            rect->vtx[3].v = font->glyphs[ch].v0;
            rect->vtx[0].x = x;
            rect->vtx[0].y = y;
            rect->vtx[1].x = x;
            rect->vtx[1].y = edge[1];
            rect->vtx[2].x = edge[0];
            rect->vtx[2].y = edge[1];
            rect->vtx[3].x = edge[0];
            rect->vtx[3].y = y;
            rect->vtx[0].z = z;
            rect->vtx[1].z = z;
            rect->vtx[2].z = z;
            rect->vtx[3].z = z;
        }
        { f32 advance = (f32)font->glyphs[ch].width; x += scale[0] * (advance + spacing); }
        i++;
    }
}

#pragma push
#pragma unsigned_char on
/* Measures a string in the given font slot: writes the total width (with letter spacing between
   glyphs) to *outWidth and the font's line height to *outHeight. Fonts of type 1 and 3 are
   upper-case only, so lower-case letters are measured as upper-case. */
void Gfx_FontManager_GetPrintRect(u8 *text, s32 fontIndex, f32 *outWidth, f32 *outHeight, f32 spacing) {
    u32 len;
    u8 *font;
    u32 width;
    u32 i;
    u8 type;
    char c;
    f32 glyphWidth;

    font = (u8 *)&g_fontManager + fontIndex * sizeof(Font) + FONTMGR_FONTS;
    width = 0;
    i = 0;
    len = strlen((const char *)text);
    while (i < len) {
        type = font[FONT_TYPE];
        c = text[i];
        i++;
        if ((type == 1 || type == 3) && (u8)c >= 0x61 && (u8)c <= 0x7A) {
            c -= 0x20;
        }
        glyphWidth = (f32)font[(u8)c * 0x14 + GLYPH_WIDTH];
        width = (u32)((f32)width + (glyphWidth + spacing));
    }
    *outWidth = (f32)(u32)((f32)width - spacing);
    *outHeight = *(f32 *)font;
}
#pragma pop
