// The example under "Loading fonts for Raylib" in docs/API_REFERENCE.md, word for
// word; tests/standalone/test_adapter_raylib.c runs it.

// The font at `path` for text drawn at `size`.
static Font load_font(const char *path, int size)
{
    float scale = IsWindowState(FLAG_WINDOW_HIGHDPI) ? GetWindowScaleDPI().x : 1.0f;
    int px = (int)((float)size * scale + 0.5f);     // what `size` is on this display
    Font font = LoadFontEx(path, px, NULL, 0);
    Font twice = LoadFontEx(path, 2 * px, NULL, 0); // for the widths of the letters
    for (int i = 0; i < font.glyphCount && i < twice.glyphCount; i++) {
        font.glyphs[i].advanceX = (twice.glyphs[i].advanceX + 1) / 2;
    }
    UnloadFont(twice);
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    return font;
}
