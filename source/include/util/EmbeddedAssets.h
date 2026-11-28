#pragma once
// Shaders and the UI font are compiled into the executable (see cmake/EmbedFile.cmake), so a
// release is a single file with nothing to keep next to it. Each blob has a matching *_size.
extern "C++" {
    extern const unsigned char Embedded_circle_vert[]; extern const unsigned long Embedded_circle_vert_size;
    extern const unsigned char Embedded_circle_frag[]; extern const unsigned long Embedded_circle_frag_size;
    extern const unsigned char Embedded_rect_vert[];   extern const unsigned long Embedded_rect_vert_size;
    extern const unsigned char Embedded_rect_frag[];   extern const unsigned long Embedded_rect_frag_size;
    extern const unsigned char Embedded_font_karla[];  extern const unsigned long Embedded_font_karla_size;
}
