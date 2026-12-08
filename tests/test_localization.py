import ast
import ctypes
import ctypes.util
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
CATALOG = ROOT / "assets/misc/lang_tr.po"


def read_po(path):
    entries = {}
    key = value = None
    field = None
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith("msgid "):
            if key is not None:
                if key in entries:
                    raise AssertionError("Duplicate msgid: " + key)
                entries[key] = value
            key, value, field = ast.literal_eval(line[6:]), "", "key"
        elif line.startswith("msgstr "):
            value, field = ast.literal_eval(line[7:]), "value"
        elif line.startswith('"'):
            if field == "key":
                key += ast.literal_eval(line)
            else:
                value += ast.literal_eval(line)
    if key is not None:
        if key in entries:
            raise AssertionError("Duplicate msgid: " + key)
        entries[key] = value
    return entries


def function_source(text, name):
    match = re.search(r"^(?:void|float) " + name + r"\([^\n]*\)\n\{", text, re.M)
    start = match.start()
    depth = 1
    end = match.end()
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


class CatalogTests(unittest.TestCase):
    def test_complete_catalog_and_printf_formats(self):
        catalog = read_po(CATALOG)
        template = read_po(ROOT / "docs/translate.po")
        self.assertEqual(set(template), set(catalog))
        self.assertIn("Language: tr\n", catalog[""])
        self.assertIn("charset=UTF-8", catalog[""])
        self.assertNotIn("#, fuzzy", CATALOG.read_text(encoding="utf-8"))
        formats = re.compile(r"%(?:\d+\$)?[-+#0 ']*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:hh|ll|[hljztL])?[diuoxXfFeEgGaAcspn%]")
        for key, value in catalog.items():
            if not key:
                continue
            with self.subTest(msgid=key):
                self.assertTrue(value)
                self.assertEqual(formats.findall(key), formats.findall(value))

    def test_mini18n_po_limits(self):
        # mini18n's PO reader has 1024-byte buffers and does not unescape strings.
        for key, value in read_po(CATALOG).items():
            if not key:
                continue
            for text in (key, value):
                with self.subTest(text=text):
                    self.assertLess(len(text.encode("utf-8")), 1024)
                    self.assertFalse(any(c in text for c in '\\"\n\r\t\0'))
        for line in CATALOG.read_bytes().splitlines():
            self.assertLess(len(line) + 1, 1024)

    def test_gettext_validation_and_source_coverage(self):
        for tool in ("msgfmt", "xgettext"):
            if not shutil.which(tool):
                self.skipTest(tool + " is required")
        with tempfile.TemporaryDirectory(prefix="apollo-i18n-") as temp:
            output = Path(temp)
            subprocess.run(["msgfmt", "--check", "--check-format", "-o", str(output / "tr.mo"), str(CATALOG)], check=True)
            pot = output / "source.pot"
            sources = sorted((ROOT / "source").glob("*.c"))
            subprocess.run(["xgettext", "--language=C", "--from-code=UTF-8", "--keyword=_", "--keyword=_i18n", "--omit-header", "--no-wrap", "-o", str(pot), *map(str, sources)], check=True)
            self.assertEqual(set(read_po(pot)) - {""}, set(read_po(CATALOG)) - {""})

    def test_font_glyphs_and_rasterization(self):
        library = os.environ.get("FREETYPE_LIBRARY") or ctypes.util.find_library("freetype")
        if not library:
            self.skipTest("Set FREETYPE_LIBRARY to a host FreeType shared library")
        ft = ctypes.CDLL(library)
        ft.FT_Init_FreeType.argtypes = [ctypes.POINTER(ctypes.c_void_p)]
        ft.FT_New_Face.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_long, ctypes.POINTER(ctypes.c_void_p)]
        ft.FT_Get_Char_Index.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        ft.FT_Get_Char_Index.restype = ctypes.c_uint
        ft.FT_Set_Pixel_Sizes.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_uint]
        ft.FT_Load_Char.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int32]
        ft.FT_Done_Face.argtypes = [ctypes.c_void_p]
        ft.FT_Done_FreeType.argtypes = [ctypes.c_void_p]
        handle, face = ctypes.c_void_p(), ctypes.c_void_p()
        self.assertEqual(ft.FT_Init_FreeType(ctypes.byref(handle)), 0)
        try:
            self.assertEqual(ft.FT_New_Face(handle, os.fsencode(ROOT / "assets/fonts/NotoSans-Regular.ttf"), 0, ctypes.byref(face)), 0)
            self.assertEqual(ft.FT_Set_Pixel_Sizes(face, 60, 48), 0)
            characters = set("ÇçĞğİıÖöŞşÜü")
            for key, value in read_po(CATALOG).items():
                if key:
                    characters.update(value)
            for char in sorted(characters):
                with self.subTest(char=char):
                    self.assertNotEqual(ft.FT_Get_Char_Index(face, ord(char)), 0)
                    self.assertEqual(ft.FT_Load_Char(face, ord(char), 4), 0)
        finally:
            if face.value:
                ft.FT_Done_Face(face)
            ft.FT_Done_FreeType(handle)


class TextTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("clang")
        if not compiler:
            raise unittest.SkipTest("A host C compiler is required")
        cls.temp = tempfile.TemporaryDirectory(prefix="apollo-text-")
        cls.addClassCleanup(cls.temp.cleanup)
        folder = Path(cls.temp.name)
        source = (ROOT / "source/libfont.c").read_text()
        functions = "\n".join(function_source(source, name) for name in ("TruncateUtf8", "FitStringToWidth", "DrawStringLocalized"))
        harness = r'''
#include <stddef.h>
#include <string.h>
static struct { int sx, sy; } font_datas = {46, 44};
static int bitmap_calls, unicode_calls, rendered_width;
const char *mini18n(const char *text) {
    return strcmp(text, "Settings") == 0 ? "Ayarlar" : text;
}
#define _(text) mini18n(text)
int WidthFromStr(const char *text) {
    int width = 0;
    for (; *text; text++)
        if (((unsigned char)*text & 0xC0) != 0x80) width += font_datas.sx;
    return width;
}
void SetFontSize(int sx, int sy) {
    font_datas.sx = sx < 8 ? 8 : sx;
    font_datas.sy = sy < 8 ? 8 : sy;
}
float DrawStringMono(float x, float y, const char *text) {
    (void)y;
    bitmap_calls++;
    return x + WidthFromStr(text);
}
float DrawString(float x, float y, const char *text) {
    (void)y;
    unicode_calls++;
    rendered_width = WidthFromStr(text);
    return x + rendered_width;
}
void reset_draw(void) { bitmap_calls = unicode_calls = rendered_width = 0; SetFontSize(46, 44); }
int bitmap_count(void) { return bitmap_calls; }
int unicode_count(void) { return unicode_calls; }
int last_width(void) { return rendered_width; }
int current_sx(void) { return font_datas.sx; }
int current_sy(void) { return font_datas.sy; }
'''
        (folder / "text.c").write_text(harness + functions, encoding="utf-8")
        binary = folder / "text.so"
        subprocess.run([compiler, "-std=c99", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC", str(folder / "text.c"), "-o", str(binary)], check=True)
        cls.lib = ctypes.CDLL(str(binary))
        cls.lib.TruncateUtf8.argtypes = [ctypes.c_char_p, ctypes.c_size_t]
        cls.lib.FitStringToWidth.argtypes = [ctypes.c_char_p, ctypes.c_int]
        cls.lib.DrawStringLocalized.argtypes = [ctypes.c_float, ctypes.c_float, ctypes.c_char_p, ctypes.c_int]
        cls.lib.DrawStringLocalized.restype = ctypes.c_float

    def test_truncation_at_every_byte_boundary(self):
        for text in ("", "ASCII text", "ÇçĞğİıÖöŞşÜü", "İçe aktar: ışık", "\x10 Kayıtlar", "Ελληνικά 日本語", "A\U0001f600B", "g\u0306"):
            data = text.encode("utf-8")
            for limit in range(len(data) + 3):
                with self.subTest(text=text, limit=limit):
                    buffer = ctypes.create_string_buffer(data)
                    self.lib.TruncateUtf8(buffer, limit)
                    self.assertEqual(buffer.value.decode("utf-8"), data[:limit].decode("utf-8", errors="ignore"))

    def test_width_clipping_empty_and_negative(self):
        self.lib.reset_draw()
        for text in ("", "A", "İğüşöç", "\x10 Kayıt", "日本語", "A\U0001f600B"):
            for width in (-100, -1, 0, 45, 46, 92, 10000):
                with self.subTest(text=text, width=width):
                    buffer = ctypes.create_string_buffer(text.encode("utf-8"))
                    self.lib.FitStringToWidth(buffer, width)
                    self.assertEqual(buffer.value.decode("utf-8"), text[:max(0, width // 46)])

    def test_translated_labels_fit_and_restore_font(self):
        self.lib.reset_draw()
        self.lib.DrawStringLocalized(0, 0, b"Settings", 100)
        self.assertEqual(self.lib.bitmap_count(), 0)
        self.assertEqual(self.lib.unicode_count(), 1)
        self.assertLessEqual(self.lib.last_width(), 100)
        self.assertEqual((self.lib.current_sx(), self.lib.current_sy()), (46, 44))

    def test_untranslated_labels_keep_bitmap_renderer(self):
        self.lib.reset_draw()
        self.lib.DrawStringLocalized(0, 0, b"Original label", 254)
        self.assertEqual(self.lib.bitmap_count(), 1)
        self.assertEqual(self.lib.unicode_count(), 0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
