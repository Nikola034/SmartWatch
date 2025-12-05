#version 330 core

layout(location = 0) in vec2 inPos;
layout(location = 1) in vec2 inTexCoord;

out vec2 chTexCoord;

uniform vec2 uPos;      // Pozicija centra
uniform vec2 uScale;    // Velicina (polusirina, poluvisina)
uniform float uTexScaleX;   // Skaliranje teksture po X (za EKG animaciju)
uniform float uTexOffsetX;  // Pomeraj teksture po X (za EKG animaciju)

void main()
{
    // Pozicija = centar + (originalna pozicija * skala)
    vec2 scaledPos = inPos * uScale;
    gl_Position = vec4(scaledPos.x + uPos.x, scaledPos.y + uPos.y, 0.0, 1.0);
    
    // Teksturne koordinate sa skaliranjem i pomerajem
    chTexCoord = vec2(inTexCoord.x * uTexScaleX + uTexOffsetX, inTexCoord.y);
}
