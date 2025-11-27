#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>

// Pomocne funkcije za ucitavanje sejdera i tekstura
unsigned int compileShader(GLenum type, const char* source);
unsigned int createShader(const char* vsSource, const char* fsSource);
unsigned int loadImageToTexture(const char* filePath);
GLFWcursor* loadImageToCursor(const char* filePath);
