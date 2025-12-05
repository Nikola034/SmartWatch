#version 330 core

in vec2 chTexCoord;
out vec4 outCol;

uniform vec4 uColor;        // RGBA boja
uniform int uUseTexture;    // Da li se koristi tekstura (1 = da, 0 = ne)
uniform sampler2D uTex;     // Tekstura

void main()
{
    if (uUseTexture == 1) {
        vec4 texColor = texture(uTex, chTexCoord);
        // Kombinovanje teksture sa bojom (omogucava tintovanje)
        outCol = texColor * uColor;
    } else {
        outCol = uColor;
    }
}
