/*
 * Smartwatch Simulator
 * 
 * Autor: Nikola Bandulaja SV74/2022
 */
#define _CRT_SECURE_NO_WARNINGS
#include <GL/glew.h>
#include <GLFW/glfw3.h>

#define _USE_MATH_DEFINES
#include <cmath>
#include <algorithm>
#include <iostream>
#include <cstdlib>
#include <ctime>
#include <cstdio>
#include <chrono>
#include <thread>

#include "Util.h"

// ==================== GLOBALNE PROMENLJIVE ====================

int screenWidth = 800;
int screenHeight = 800;

const double TARGET_FPS = 75.0;
const double TARGET_FRAME_TIME = 1.0 / TARGET_FPS;

int currentScreen = 0;

time_t currentTime = time(NULL);
struct tm* localTime = localtime(&currentTime);
int currentHour = localTime->tm_hour;
int hours = localTime->tm_hour;
int minutes = localTime->tm_min;
int seconds = localTime->tm_sec;
double lastSecondTime = 0;
//int hours = 23;
//int minutes = 59;
//int seconds = 55;
//double lastSecondTime = 0;

float bpm = 70.0f;
float targetBpm = 70.0f;
float ekgOffset = 0.0f;
float ekgScale = 1.0f;
bool isRunning = false;

int batteryPercent = 100;
double lastBatteryDrain = 0;

double mouseX = 0, mouseY = 0;
bool mouseClicked = false;

unsigned int ekgTexture;
unsigned int arrowRightTexture;
unsigned int arrowLeftTexture;
unsigned int heartCursorTexture;
unsigned int studentInfoTexture;

unsigned int basicShader;
unsigned int textureShader;
unsigned int ekgShader;

unsigned int VAOquad;
unsigned int VAOekgQuad;

GLFWcursor* heartCursor = NULL;

// ==================== POMOCNE FUNKCIJE ====================

int endProgram(std::string message) {
    std::cout << message << std::endl;
    glfwTerminate();
    return -1;
}

void preprocessTexture(unsigned int& texture, const char* filepath, bool repeat = true) {
    texture = loadImageToTexture(filepath);
    glBindTexture(GL_TEXTURE_2D, texture);
    glGenerateMipmap(GL_TEXTURE_2D);
    
    if (repeat) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

unsigned int createEKGTexture() {
    const int width = 256;
    const int height = 128;
    unsigned char* data = new unsigned char[width * height * 4];
    
    // Providna pozadina
    for (int i = 0; i < width * height * 4; i += 4) {
        data[i] = 0;
        data[i+1] = 0;
        data[i+2] = 0;
        data[i+3] = 0;
    }
    
    // Crtanje EKG talasa
    auto setPixel = [&](int x, int y, unsigned char r, unsigned char g, unsigned char b) {
        if (x >= 0 && x < width && y >= 0 && y < height) {
            int idx = (y * width + x) * 4;
            data[idx] = r;
            data[idx+1] = g;
            data[idx+2] = b;
            data[idx+3] = 255;
        }
    };
    
    auto drawThickLine = [&](int x, int y1, int y2) {
        int minY = std::min(y1, y2);
        int maxY = std::max(y1, y2);
        for (int y = minY; y <= maxY; y++) {
            for (int dx = -2; dx <= 2; dx++) {
                setPixel(x + dx, y, 0, 255, 0);
            }
        }
    };
    
    int baseline = height / 2;
    int lastY = baseline;
    
    for (int x = 0; x < width; x++) {
        int y = baseline;
        float t = (float)x / width;
        
        // EKG waveform segmenti
        if (t < 0.1f) {
            y = baseline;
        } else if (t < 0.15f) {
            float local = (t - 0.1f) / 0.05f;
            y = baseline - (int)(10 * sin(local * M_PI));
        } else if (t < 0.25f) {
            y = baseline;
        } else if (t < 0.30f) {
            float local = (t - 0.25f) / 0.05f;
            y = baseline + (int)(8 * sin(local * M_PI));
        } else if (t < 0.40f) {
            float local = (t - 0.30f) / 0.10f;
            if (local < 0.5f) {
                y = baseline - (int)(50 * (local * 2));
            } else {
                y = baseline - (int)(50 * (1.0f - (local - 0.5f) * 2));
            }
        } else if (t < 0.48f) {
            float local = (t - 0.40f) / 0.08f;
            y = baseline + (int)(15 * sin(local * M_PI));
        } else if (t < 0.65f) {
            float local = (t - 0.48f) / 0.17f;
            y = baseline - (int)(15 * sin(local * M_PI));
        } else {
            y = baseline;
        }
        
        drawThickLine(x, lastY, y);
        lastY = y;
    }
    
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    
    delete[] data;
    return texture;
}

unsigned int createArrowTexture(bool pointRight) {
    const int size = 64;
    unsigned char* data = new unsigned char[size * size * 4];
    
    for (int i = 0; i < size * size * 4; i += 4) {
        data[i] = 0;
        data[i+1] = 0;
        data[i+2] = 0;
        data[i+3] = 0;
    }
    
    auto setPixel = [&](int x, int y) {
        if (x >= 0 && x < size && y >= 0 && y < size) {
            int idx = (y * size + x) * 4;
            data[idx] = 255;
            data[idx+1] = 255;
            data[idx+2] = 255;
            data[idx+3] = 255;
        }
    };
    
    int cy = size / 2;
    
    for (int thickness = -3; thickness <= 3; thickness++) {
        // Telo 
        for (int x = 15; x < 50; x++) {
            setPixel(x, cy + thickness);
        }
        // Glava 
        for (int i = 0; i < 15; i++) {
            if (pointRight) {
                setPixel(49 + i, cy - i + thickness);
                setPixel(49 + i, cy + i + thickness);
            } else {
                setPixel(15 - i, cy - i + thickness);
                setPixel(15 - i, cy + i + thickness);
            }
        }
    }
    
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    
    delete[] data;
    return texture;
}

unsigned int createHeartTexture() {
    const int size = 32;
    unsigned char* data = new unsigned char[size * size * 4];
    
    for (int i = 0; i < size * size * 4; i += 4) {
        data[i] = 0;
        data[i+1] = 0;
        data[i+2] = 0;
        data[i+3] = 0;
    }
    
    int cx = size / 2;
    int cy = size / 2;
    
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (x - cx) / (float)(size/2);
            float fy = (y - cy) / (float)(size/2);
            
            // Formula za crtanje srca
            float val = pow(fx*fx + fy*fy - 0.5f, 3) - fx*fx * fy*fy*fy;
            
            if (val < 0) {
                int idx = (y * size + x) * 4;
                data[idx] = 255;
                data[idx+1] = 50;
                data[idx+2] = 80;
                data[idx+3] = 255;
            }
        }
    }
    
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    
    delete[] data;
    return texture;
}

const unsigned char FONT_DATA[128][7] = {
    {0,0,0,0,0,0,0}, // 0
    {0,0,0,0,0,0,0}, // 1
    {0,0,0,0,0,0,0}, // 2
    {0,0,0,0,0,0,0}, // 3
    {0,0,0,0,0,0,0}, // 4
    {0,0,0,0,0,0,0}, // 5
    {0,0,0,0,0,0,0}, // 6
    {0,0,0,0,0,0,0}, // 7
    {0,0,0,0,0,0,0}, // 8
    {0,0,0,0,0,0,0}, // 9
    {0,0,0,0,0,0,0}, // 10
    {0,0,0,0,0,0,0}, // 11
    {0,0,0,0,0,0,0}, // 12
    {0,0,0,0,0,0,0}, // 13
    {0,0,0,0,0,0,0}, // 14
    {0,0,0,0,0,0,0}, // 15
    {0,0,0,0,0,0,0}, // 16
    {0,0,0,0,0,0,0}, // 17
    {0,0,0,0,0,0,0}, // 18
    {0,0,0,0,0,0,0}, // 19
    {0,0,0,0,0,0,0}, // 20
    {0,0,0,0,0,0,0}, // 21
    {0,0,0,0,0,0,0}, // 22
    {0,0,0,0,0,0,0}, // 23
    {0,0,0,0,0,0,0}, // 24
    {0,0,0,0,0,0,0}, // 25
    {0,0,0,0,0,0,0}, // 26
    {0,0,0,0,0,0,0}, // 27
    {0,0,0,0,0,0,0}, // 28
    {0,0,0,0,0,0,0}, // 29
    {0,0,0,0,0,0,0}, // 30
    {0,0,0,0,0,0,0}, // 31
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // 32 (space)
    {0,0,0,0,0,0,0}, // 33 !
    {0,0,0,0,0,0,0}, // 34 "
    {0,0,0,0,0,0,0}, // 35 #
    {0,0,0,0,0,0,0}, // 36 $
    {0,0,0,0,0,0,0}, // 37 %
    {0,0,0,0,0,0,0}, // 38 &
    {0,0,0,0,0,0,0}, // 39 '
    {0,0,0,0,0,0,0}, // 40 (
    {0,0,0,0,0,0,0}, // 41 )
    {0,0,0,0,0,0,0}, // 42 *
    {0,0,0,0,0,0,0}, // 43 +
    {0,0,0,0,0,0,0}, // 44 ,
    {0,0,0,0,0,0,0}, // 45 -
    {0,0,0,0,0,0,0}, // 46 .
    {0x01,0x01,0x02,0x04,0x08,0x10,0x10}, // 47 /
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // 48 '0'
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // 49 '1'
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, // 50 '2'
    {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, // 51 '3'
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // 52 '4'
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // 53 '5'
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, // 54 '6'
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // 55 '7'
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // 56 '8'
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // 57 '9'
    {0,0,0,0,0,0,0}, // 58 :
    {0,0,0,0,0,0,0}, // 59 ;
    {0,0,0,0,0,0,0}, // 60 <
    {0,0,0,0,0,0,0}, // 61 =
    {0,0,0,0,0,0,0}, // 62 >
    {0,0,0,0,0,0,0}, // 63 ?
    {0,0,0,0,0,0,0}, // 64 @
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, // 65 'A'
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // 66 'B'
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, // 67 'C'
    {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}, // 68 'D'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, // 69 'E'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // 70 'F'
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, // 71 'G'
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // 72 'H'
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, // 73 'I'
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, // 74 'J'
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, // 75 'K'
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // 76 'L'
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, // 77 'M'
    {0x11,0x11,0x19,0x15,0x13,0x11,0x11}, // 78 'N'
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, // 79 'O'
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // 80 'P'
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, // 81 'Q'
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // 82 'R'
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, // 83 'S'
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // 84 'T'
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, // 85 'U'
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // 86 'V'
    {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}, // 87 'W'
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // 88 'X'
    {0x11,0x11,0x11,0x0A,0x04,0x04,0x04}, // 89 'Y'
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // 90 'Z'
    {0,0,0,0,0,0,0}, // 91 [
    {0,0,0,0,0,0,0}, // 92 backslash
    {0,0,0,0,0,0,0}, // 93 ]
    {0,0,0,0,0,0,0}, // 94 ^
    {0,0,0,0,0,0,0}, // 95 _
    {0,0,0,0,0,0,0}, // 96 `
    {0x00,0x00,0x0E,0x01,0x0F,0x11,0x0F}, // 97 'a'
    {0x10,0x10,0x16,0x19,0x11,0x11,0x1E}, // 98 'b'
    {0x00,0x00,0x0E,0x10,0x10,0x11,0x0E}, // 99 'c'
    {0x01,0x01,0x0D,0x13,0x11,0x11,0x0F}, // 100 'd'
    {0x00,0x00,0x0E,0x11,0x1F,0x10,0x0E}, // 101 'e'
    {0x06,0x09,0x08,0x1C,0x08,0x08,0x08}, // 102 'f'
    {0x00,0x00,0x0F,0x11,0x0F,0x01,0x0E}, // 103 'g'
    {0x10,0x10,0x16,0x19,0x11,0x11,0x11}, // 104 'h'
    {0x04,0x00,0x0C,0x04,0x04,0x04,0x0E}, // 105 'i'
    {0x02,0x00,0x06,0x02,0x02,0x12,0x0C}, // 106 'j'
    {0x10,0x10,0x12,0x14,0x18,0x14,0x12}, // 107 'k'
    {0x0C,0x04,0x04,0x04,0x04,0x04,0x0E}, // 108 'l'
    {0x00,0x00,0x1A,0x15,0x15,0x11,0x11}, // 109 'm'
    {0x00,0x00,0x16,0x19,0x11,0x11,0x11}, // 110 'n'
    {0x00,0x00,0x0E,0x11,0x11,0x11,0x0E}, // 111 'o'
    {0x00,0x00,0x1E,0x11,0x1E,0x10,0x10}, // 112 'p'
    {0x00,0x00,0x0D,0x13,0x0F,0x01,0x01}, // 113 'q'
    {0x00,0x00,0x16,0x19,0x10,0x10,0x10}, // 114 'r'
    {0x00,0x00,0x0E,0x10,0x0E,0x01,0x1E}, // 115 's'
    {0x08,0x08,0x1C,0x08,0x08,0x09,0x06}, // 116 't'
    {0x00,0x00,0x11,0x11,0x11,0x13,0x0D}, // 117 'u'
    {0x00,0x00,0x11,0x11,0x11,0x0A,0x04}, // 118 'v'
    {0x00,0x00,0x11,0x11,0x15,0x15,0x0A}, // 119 'w'
    {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11}, // 120 'x'
    {0x00,0x00,0x11,0x11,0x0F,0x01,0x0E}, // 121 'y'
    {0x00,0x00,0x1F,0x02,0x04,0x08,0x1F}, // 122 'z'
    {0,0,0,0,0,0,0}, // 123 {
    {0,0,0,0,0,0,0}, // 124 |
    {0,0,0,0,0,0,0}, // 125 }
    {0,0,0,0,0,0,0}, // 126 ~
    {0,0,0,0,0,0,0}, // 127
};

unsigned int createStudentInfoTexture() {
    const int width = 256;
    const int height = 64;
    unsigned char* data = new unsigned char[width * height * 4];

    // Poluprovidna tamna pozadina
    for (int i = 0; i < width * height * 4; i += 4) {
        data[i] = 30;
        data[i + 1] = 30;    
        data[i + 2] = 50;    
        data[i + 3] = 180;   
    }

    auto setPixel = [&](int x, int y, unsigned char r, unsigned char g, unsigned char b) {
        if (x >= 0 && x < width && y >= 0 && y < height) {
            int idx = (y * width + x) * 4;
            data[idx] = r;
            data[idx + 1] = g;
            data[idx + 2] = b;
            data[idx + 3] = 255;
        }
        };

    auto drawChar = [&](char c, int startX, int startY, int scale,
        unsigned char r, unsigned char g, unsigned char b) -> int {
            unsigned char idx = (unsigned char)c;
            if (idx >= 128) return 6 * scale;

            for (int row = 0; row < 7; row++) {
                unsigned char rowData = FONT_DATA[idx][row];
                for (int col = 0; col < 5; col++) {
                    if (rowData & (0x10 >> col)) {
                        for (int sy = 0; sy < scale; sy++) {
                            for (int sx = 0; sx < scale; sx++) {
                                setPixel(startX + col * scale + sx,
                                    startY - row * scale - sy, r, g, b);
                            }
                        }
                    }
                }
            }
            return 6 * scale;
        };

    auto drawString = [&](const char* str, int startX, int startY, int scale,
        unsigned char r, unsigned char g, unsigned char b) {
            int x = startX;
            while (*str) {
                x += drawChar(*str, x, startY, scale, r, g, b);
                str++;
            }
        };

    int scale = 2;
    drawString("Nikola Bandulaja", 10, 50, scale, 255, 255, 255);  
    drawString("SV74/2022", 55, 22, scale, 200, 200, 220);         

    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    delete[] data;
    return texture;
}


unsigned int createDigitTexture(const char* digitStr) {
    const int charWidth = 30;
    const int charHeight = 50;
    int len = strlen(digitStr);
    int width = charWidth * len;
    int height = charHeight;
    
    unsigned char* data = new unsigned char[width * height * 4];
    
    for (int i = 0; i < width * height * 4; i += 4) {
        data[i] = 0;
        data[i+1] = 0;
        data[i+2] = 0;
        data[i+3] = 0;
    }
    
    // 7-segmentni stil za cifre
    auto setPixel = [&](int x, int y, unsigned char r, unsigned char g, unsigned char b) {
        if (x >= 0 && x < width && y >= 0 && y < height) {
            int idx = (y * width + x) * 4;
            data[idx] = r;
            data[idx+1] = g;
            data[idx+2] = b;
            data[idx+3] = 255;
        }
    };
    
    // Definicija segmenata za svaku cifru (7 segmenata: top, top-left, top-right, middle, bottom-left, bottom-right, bottom)
    const bool segments[12][7] = {
        {1,1,1,0,1,1,1}, // 0
        {0,0,1,0,0,1,0}, // 1
        {1,0,1,1,1,0,1}, // 2
        {1,0,1,1,0,1,1}, // 3
        {0,1,1,1,0,1,0}, // 4
        {1,1,0,1,0,1,1}, // 5
        {1,1,0,1,1,1,1}, // 6
        {1,0,1,0,0,1,0}, // 7
        {1,1,1,1,1,1,1}, // 8
        {1,1,1,1,0,1,1}, // 9
        {0,0,0,0,0,0,0}, // : 
        {0,0,0,0,0,0,0}, // space
    };
    
    auto drawSegment = [&](int offsetX, int seg) {
        int thick = 4;
        int margin = 3;
        int segW = charWidth - 2 * margin;
        int segH = (charHeight - 3 * margin) / 2;
        
        switch(seg) {
            case 0: // top
                for (int t = 0; t < thick; t++)
                    for (int x = margin; x < margin + segW; x++)
                        setPixel(offsetX + x, height - margin - t, 200, 230, 255);
                break;
            case 1: // top-left
                for (int t = 0; t < thick; t++)
                    for (int y = height/2 + margin/2; y < height - margin; y++)
                        setPixel(offsetX + margin + t, y, 200, 230, 255);
                break;
            case 2: // top-right
                for (int t = 0; t < thick; t++)
                    for (int y = height/2 + margin/2; y < height - margin; y++)
                        setPixel(offsetX + charWidth - margin - t, y, 200, 230, 255);
                break;
            case 3: // middle
                for (int t = 0; t < thick; t++)
                    for (int x = margin; x < margin + segW; x++)
                        setPixel(offsetX + x, height/2 + t - thick/2, 200, 230, 255);
                break;
            case 4: // bottom-left
                for (int t = 0; t < thick; t++)
                    for (int y = margin; y < height/2 - margin/2; y++)
                        setPixel(offsetX + margin + t, y, 200, 230, 255);
                break;
            case 5: // bottom-right
                for (int t = 0; t < thick; t++)
                    for (int y = margin; y < height/2 - margin/2; y++)
                        setPixel(offsetX + charWidth - margin - t, y, 200, 230, 255);
                break;
            case 6: // bottom
                for (int t = 0; t < thick; t++)
                    for (int x = margin; x < margin + segW; x++)
                        setPixel(offsetX + x, margin + t, 200, 230, 255);
                break;
        }
    };
    
    auto drawColon = [&](int offsetX) {
        int dotSize = 4;
        int cx = offsetX + charWidth / 2;
        for (int dy = -dotSize/2; dy <= dotSize/2; dy++) {
            for (int dx = -dotSize/2; dx <= dotSize/2; dx++) {
                setPixel(cx + dx, height * 3/4 + dy, 200, 230, 255);
                setPixel(cx + dx, height * 1/4 + dy, 200, 230, 255);
            }
        }
    };
    
    for (int i = 0; i < len; i++) {
        char c = digitStr[i];
        int offsetX = i * charWidth;
        
        if (c == ':') {
            drawColon(offsetX);
        } else if (c >= '0' && c <= '9') {
            int digit = c - '0';
            for (int s = 0; s < 7; s++) {
                if (segments[digit][s]) {
                    drawSegment(offsetX, s);
                }
            }
        }
    }
    
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    
    delete[] data;
    return texture;
}

void formQuadVAO(unsigned int& VAO) {
    // Formiranje VAO za quad sa pozicijom i teksturnim koordinatama
    float vertices[] = {
        // Pozicija (x, y)    Tekstura (s, t)
        -1.0f,  1.0f,         0.0f, 1.0f,   // Gore levo
        -1.0f, -1.0f,         0.0f, 0.0f,   // Dole levo
         1.0f, -1.0f,         1.0f, 0.0f,   // Dole desno
         1.0f,  1.0f,         1.0f, 1.0f,   // Gore desno
    };
    
    unsigned int indices[] = {
        0, 1, 2,
        0, 2, 3
    };
    
    unsigned int VBO, EBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);
    
    glBindVertexArray(VAO);
    
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    glBindVertexArray(0);
}

// ==================== CALLBACK FUNKCIJE ====================

void mouse_callback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        mouseClicked = true;
    }
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
    }
}

// ==================== FUNKCIJE ZA CRTANJE ====================

void drawQuad(unsigned int shader, unsigned int VAO, 
              float x, float y, float w, float h,
              float r, float g, float b, float a,
              unsigned int texture = 0,
              float texScaleX = 1.0f, float texOffsetX = 0.0f) {
    
    glUseProgram(shader);
    
    glUniform2f(glGetUniformLocation(shader, "uPos"), x, y);
    glUniform2f(glGetUniformLocation(shader, "uScale"), w, h);
    glUniform4f(glGetUniformLocation(shader, "uColor"), r, g, b, a);
    glUniform1i(glGetUniformLocation(shader, "uUseTexture"), texture != 0 ? 1 : 0);
    glUniform1f(glGetUniformLocation(shader, "uTexScaleX"), texScaleX);
    glUniform1f(glGetUniformLocation(shader, "uTexOffsetX"), texOffsetX);
    
    if (texture != 0) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(glGetUniformLocation(shader, "uTex"), 0);
    }
    
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

bool isPointInRect(float px, float py, float rx, float ry, float rw, float rh) {
    return px >= rx - rw && px <= rx + rw && py >= ry - rh && py <= ry + rh;
}

// ==================== FUNKCIJE ZA EKRANE ====================

void updateClock(double currentTime) {
    if (currentTime - lastSecondTime >= 1.0) {
        lastSecondTime = currentTime;
        seconds++;
        if (seconds >= 60) {
            seconds = 0;
            minutes++;
            if (minutes >= 60) {
                minutes = 0;
                hours++;
                if (hours >= 24) {
                    hours = 0;
                }
            }
        }
    }
}

void updateHeartRate(double deltaTime) {
    if (isRunning) {
        targetBpm = std::min(targetBpm + 30.0f * (float)deltaTime, 220.0f);
    } else {
        targetBpm = std::max(targetBpm - 20.0f * (float)deltaTime, 60.0f + (rand() % 20));
    }
    
    bpm += (targetBpm - bpm) * 2.0f * (float)deltaTime;
    
    float speed = bpm / 60.0f;
    ekgOffset += speed * (float)deltaTime * 0.5f;
    if (ekgOffset > 1.0f) ekgOffset -= 1.0f;
    
    float targetScale = 60.0f / bpm;
    ekgScale += (targetScale - ekgScale) * 2.0f * (float)deltaTime;
}

void updateBattery(double currentTime) {
    if (currentTime - lastBatteryDrain >= 10.0 && batteryPercent > 0) {
        lastBatteryDrain = currentTime;
        batteryPercent--;
    }
}

void drawClockScreen(unsigned int shader, unsigned int VAO) {
    char timeStr[16];
    snprintf(timeStr, sizeof(timeStr), "%02d:%02d:%02d", hours, minutes, seconds);
    
    static unsigned int timeTexture = 0;
    static char lastTimeStr[16] = "";
    
    if (strcmp(timeStr, lastTimeStr) != 0) {
        if (timeTexture != 0) glDeleteTextures(1, &timeTexture);
        timeTexture = createDigitTexture(timeStr);
        strcpy_s(lastTimeStr, timeStr);
    }
    
    drawQuad(shader, VAO, 0.0f, 0.0f, 0.6f, 0.15f, 1.0f, 1.0f, 1.0f, 1.0f, timeTexture);
    
    float arrowSize = 0.1f;
    float arrowX = 0.8f;
    drawQuad(shader, VAO, arrowX, 0.0f, arrowSize, arrowSize, 1.0f, 1.0f, 1.0f, 1.0f, arrowRightTexture);
    
    float normMouseX = (mouseX / screenWidth) * 2 - 1;
    float normMouseY = -((mouseY / screenHeight) * 2 - 1);
    
    if (mouseClicked && isPointInRect(normMouseX, normMouseY, arrowX, 0.0f, arrowSize, arrowSize)) {
        currentScreen = 1;
    }
}

void drawHeartRateScreen(unsigned int shader, unsigned int VAO) {
    float arrowSize = 0.1f;
    float leftArrowX = -0.8f;
    float rightArrowX = 0.8f;
    
    drawQuad(shader, VAO, leftArrowX, 0.0f, arrowSize, arrowSize, 1.0f, 1.0f, 1.0f, 1.0f, arrowLeftTexture);
    drawQuad(shader, VAO, rightArrowX, 0.0f, arrowSize, arrowSize, 1.0f, 1.0f, 1.0f, 1.0f, arrowRightTexture);
    
    // EKG pozadina
    drawQuad(shader, VAO, 0.0f, -0.1f, 0.5f, 0.2f, 0.1f, 0.1f, 0.15f, 1.0f);
    
    // EKG talas sa animacijom
    float numRepeats = 3.0f / ekgScale;
    drawQuad(shader, VAO, 0.0f, -0.1f, 0.48f, 0.18f, 1.0f, 1.0f, 1.0f, 1.0f, 
             ekgTexture, numRepeats, ekgOffset);
    
    // BPM prikaz
    char bpmStr[16];
    snprintf(bpmStr, sizeof(bpmStr), "%03d", (int)bpm);
    static unsigned int bpmTexture = 0;
    static int lastBpm = 0;
    
    if ((int)bpm != lastBpm) {
        if (bpmTexture != 0) glDeleteTextures(1, &bpmTexture);
        bpmTexture = createDigitTexture(bpmStr);
        lastBpm = (int)bpm;
    }
    
    drawQuad(shader, VAO, 0.0f, 0.25f, 0.2f, 0.1f, 0.0f, 1.0f, 0.4f, 1.0f, bpmTexture);
    
    if (bpm > 200) {
        drawQuad(shader, VAO, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.3f);
    }
    
    float normMouseX = (mouseX / screenWidth) * 2 - 1;
    float normMouseY = -((mouseY / screenHeight) * 2 - 1);
    
    if (mouseClicked) {
        if (isPointInRect(normMouseX, normMouseY, leftArrowX, 0.0f, arrowSize, arrowSize)) {
            currentScreen = 0;
        }
        if (isPointInRect(normMouseX, normMouseY, rightArrowX, 0.0f, arrowSize, arrowSize)) {
            currentScreen = 2;
        }
    }
}

void drawBatteryScreen(unsigned int shader, unsigned int VAO) {
    float arrowSize = 0.1f;
    float arrowX = -0.8f;
    
    drawQuad(shader, VAO, arrowX, 0.0f, arrowSize, arrowSize, 1.0f, 1.0f, 1.0f, 1.0f, arrowLeftTexture);
    
    float battW = 0.3f;
    float battH = 0.15f;
    drawQuad(shader, VAO, 0.0f, 0.0f, battW, battH, 0.8f, 0.8f, 0.8f, 1.0f);
    drawQuad(shader, VAO, 0.0f, 0.0f, battW - 0.02f, battH - 0.02f, 0.1f, 0.1f, 0.15f, 1.0f);
    
    drawQuad(shader, VAO, battW + 0.02f, 0.0f, 0.02f, 0.06f, 0.8f, 0.8f, 0.8f, 1.0f);
    
    float fillPercent = batteryPercent / 100.0f;
    float maxFillW = battW - 0.04f;
    float fillW = maxFillW * fillPercent;
    float fillX = (battW - 0.04f) - fillW; 
    
    float r, g, b;
    if (batteryPercent <= 10) {
        r = 1.0f; g = 0.2f; b = 0.2f; 
    } else if (batteryPercent <= 20) {
        r = 1.0f; g = 0.8f; b = 0.0f; 
    } else {
        r = 0.2f; g = 0.9f; b = 0.3f; 
    }
    
    if (batteryPercent > 0) {
        drawQuad(shader, VAO, fillX, 0.0f, fillW, battH - 0.04f, r, g, b, 1.0f);
    }
    
    char percStr[8];
    snprintf(percStr, sizeof(percStr), "%03d", batteryPercent);
    static unsigned int percTexture = 0;
    static int lastPerc = -1;
    
    if (batteryPercent != lastPerc) {
        if (percTexture != 0) glDeleteTextures(1, &percTexture);
        percTexture = createDigitTexture(percStr);
        lastPerc = batteryPercent;
    }
    
    drawQuad(shader, VAO, 0.0f, 0.3f, 0.15f, 0.08f, 1.0f, 1.0f, 1.0f, 1.0f, percTexture);
    
    float normMouseX = (mouseX / screenWidth) * 2 - 1;
    float normMouseY = -((mouseY / screenHeight) * 2 - 1);
    
    if (mouseClicked && isPointInRect(normMouseX, normMouseY, arrowX, 0.0f, arrowSize, arrowSize)) {
        currentScreen = 1;
    }
}

void drawCursor(unsigned int shader, unsigned int VAO) {
    float normMouseX = (mouseX / screenWidth) * 2 - 1;
    float normMouseY = -((mouseY / screenHeight) * 2 - 1);
    
    float cursorSize = 0.04f;
    drawQuad(shader, VAO, normMouseX, normMouseY, cursorSize, cursorSize, 1.0f, 1.0f, 1.0f, 1.0f, heartCursorTexture);
}

void drawStudentInfo(unsigned int shader, unsigned int VAO) {
    static unsigned int studentTexture = 0;
    if (studentTexture == 0) {
        studentTexture = createStudentInfoTexture();
    }

    float infoW = 0.20f;
    float infoH = 0.06f;
    float infoX = 0.79f;
    float infoY = 0.93f;

    drawQuad(shader, VAO, infoX, infoY, infoW, infoH, 1.0f, 1.0f, 1.0f, 1.0f, studentTexture);
}

// ==================== MAIN FUNKCIJA ====================

int main()
{
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
    screenWidth = mode->width;
    screenHeight = mode->height;

    GLFWwindow* window = glfwCreateWindow(screenWidth, screenHeight, "Smartwatch Simulator", monitor, NULL);
    if (window == NULL) return endProgram("Prozor nije uspeo da se kreira.");
    glfwMakeContextCurrent(window);
    
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
    
    glfwSetMouseButtonCallback(window, mouse_callback);
    glfwSetKeyCallback(window, key_callback);

    if (glewInit() != GLEW_OK) return endProgram("GLEW nije uspeo da se inicijalizuje.");

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    basicShader = createShader("basic.vert", "basic.frag");
    
    glUseProgram(basicShader);
    glUniform1i(glGetUniformLocation(basicShader, "uTex"), 0);

    formQuadVAO(VAOquad);

    ekgTexture = createEKGTexture();
    arrowRightTexture = createArrowTexture(true);
    arrowLeftTexture = createArrowTexture(false);
    heartCursorTexture = createHeartTexture();
    studentInfoTexture = createStudentInfoTexture();

    srand((unsigned)time(NULL));
    double lastTime = glfwGetTime();
    lastSecondTime = lastTime;
    lastBatteryDrain = lastTime;

    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);

    while (!glfwWindowShouldClose(window))
    {
        double currentTime = glfwGetTime();
        double deltaTime = currentTime - lastTime;
        
        // Frame limiter
        if (deltaTime < TARGET_FRAME_TIME) {
            double sleepTime = TARGET_FRAME_TIME - deltaTime;
            std::this_thread::sleep_for(std::chrono::microseconds((int)(sleepTime * 1000000)));
            currentTime = glfwGetTime();
            deltaTime = currentTime - lastTime;
        }
        lastTime = currentTime;

        glfwGetCursorPos(window, &mouseX, &mouseY);
        
        isRunning = (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS);

        updateClock(currentTime);
        updateHeartRate(deltaTime);
        updateBattery(currentTime);

        glClear(GL_COLOR_BUFFER_BIT);

        switch (currentScreen) {
            case 0:
                drawClockScreen(basicShader, VAOquad);
                break;
            case 1:
                drawHeartRateScreen(basicShader, VAOquad);
                break;
            case 2:
                drawBatteryScreen(basicShader, VAOquad);
                break;
        }

        drawStudentInfo(basicShader, VAOquad);
        drawCursor(basicShader, VAOquad);

        mouseClicked = false;

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteTextures(1, &ekgTexture);
    glDeleteTextures(1, &arrowRightTexture);
    glDeleteTextures(1, &arrowLeftTexture);
    glDeleteTextures(1, &heartCursorTexture);
    glDeleteTextures(1, &studentInfoTexture);
    glDeleteVertexArrays(1, &VAOquad);
    glDeleteProgram(basicShader);
    
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
