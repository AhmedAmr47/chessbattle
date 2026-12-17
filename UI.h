// =====================================================================
//  UI.h  -  2D drawing on top of the 3D scene: rectangles and text.
//  The text uses a small pixel font that is built into this file, so no
//  font files or extra libraries are needed. (Capital letters only.)
// =====================================================================
#pragma once
#include <string>
#include <vector>
#include <cmath>
#include <iostream>

#include <glad/glad.h>

struct UIColor
{
    float r, g, b, a;
    UIColor(float R = 1.0f, float G = 1.0f, float B = 1.0f, float A = 1.0f) : r(R), g(G), b(B), a(A) {}
};

struct FontGlyph { char ch; unsigned char rows[7]; };

static const FontGlyph FONT_GLYPHS[] = {
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
    { 'D', { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
    { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } },
    { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'I', { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { 'J', { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C } },
    { 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } },
    { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } },
    { 'N', { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 } },
    { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
    { 'Q', { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D } },
    { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
    { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
    { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11 } },
    { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
    { 'Y', { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 } },
    { 'Z', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F } },
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
    { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
    { '3', { 0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
    { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
    { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
    { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C } },
    { ',', { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08 } },
    { ':', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 } },
    { ';', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08 } },
    { '!', { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 } },
    { '?', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 } },
    { '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
    { '+', { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 } },
    { '/', { 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 } },
    { '(', { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02 } },
    { ')', { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08 } },
    { '\'', { 0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 } },
    { '"', { 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { '=', { 0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00 } },
    { '_', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F } },
    { '<', { 0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02 } },
    { '>', { 0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08 } },
    { '[', { 0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E } },
    { ']', { 0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E } },
    { '%', { 0x19, 0x1A, 0x02, 0x04, 0x08, 0x0B, 0x13 } },
    { '*', { 0x00, 0x15, 0x0E, 0x1F, 0x0E, 0x15, 0x00 } },
    { '#', { 0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A } },
};

class UI
{
public:
    bool init()
    {
        for (int i = 0; i < 128; i++)
        {
            hasGlyph[i] = false;
            for (int k = 0; k < 7; k++) rowsOf[i][k] = 0;
        }
        hasGlyph[(int)' '] = true;
        int n = (int)(sizeof(FONT_GLYPHS) / sizeof(FONT_GLYPHS[0]));
        for (int i = 0; i < n; i++)
        {
            int c = (unsigned char)FONT_GLYPHS[i].ch;
            hasGlyph[c] = true;
            for (int k = 0; k < 7; k++) rowsOf[c][k] = FONT_GLYPHS[i].rows[k];
        }

        const char* vs = R"(
#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec4 aColor;
uniform vec2 resolution;
out vec4 Color;
void main()
{
    vec2 ndc = vec2(aPos.x / resolution.x * 2.0 - 1.0, 1.0 - aPos.y / resolution.y * 2.0);
    gl_Position = vec4(ndc, 0.0, 1.0);
    Color = aColor;
}
)";
        const char* fs = R"(
#version 330 core
in vec4 Color;
out vec4 FragColor;
void main()
{
    FragColor = Color;
}
)";
        unsigned int v = compile(GL_VERTEX_SHADER, vs);
        unsigned int f = compile(GL_FRAGMENT_SHADER, fs);
        prog = glCreateProgram();
        glAttachShader(prog, v);
        glAttachShader(prog, f);
        glLinkProgram(prog);
        glDeleteShader(v);
        glDeleteShader(f);
        resLoc = glGetUniformLocation(prog, "resolution");

        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(2 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
        return true;
    }

    void shutdown()
    {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteProgram(prog);
    }

    void begin(int w, int h)
    {
        width = w;
        height = h;
        verts.clear();
    }

    void rect(float x, float y, float w, float h, const UIColor& c)
    {
        float x2 = x + w, y2 = y + h;
        push(x, y, c);  push(x2, y, c);  push(x2, y2, c);
        push(x, y, c);  push(x2, y2, c); push(x, y2, c);
    }

    // outline of a rectangle, t = line thickness
    void frame(float x, float y, float w, float h, float t, const UIColor& c)
    {
        rect(x, y, w, t, c);
        rect(x, y + h - t, w, t, c);
        rect(x, y, t, h, c);
        rect(x + w - t, y, t, h, c);
    }

    float textWidth(const std::string& s, float scale) const
    {
        if (s.empty()) return 0.0f;
        return (float)s.size() * 6.0f * scale - scale;
    }

    // (x, y) = top-left corner of the text. 'scale' = size of one font pixel on screen.
    void text(float x, float y, float scale, const std::string& s, const UIColor& c, bool shadow = true)
    {
        if (shadow)
        {
            UIColor sh(0.0f, 0.0f, 0.0f, c.a * 0.7f);
            drawString(x + scale * 0.7f, y + scale * 0.7f, scale, s, sh);
        }
        drawString(x, y, scale, s, c);
    }

    void textCentered(float cx, float y, float scale, const std::string& s, const UIColor& c, bool shadow = true)
    {
        text(cx - textWidth(s, scale) * 0.5f, y, scale, s, c, shadow);
    }

    // splits a sentence into lines of at most maxChars characters
    static std::vector<std::string> wrap(const std::string& s, int maxChars)
    {
        std::vector<std::string> lines;
        std::string line, word;
        for (size_t i = 0; i <= s.size(); i++)
        {
            char ch = (i < s.size()) ? s[i] : ' ';
            if (ch == ' ' || ch == '\n')
            {
                if (!word.empty())
                {
                    if (line.empty()) line = word;
                    else if ((int)(line.size() + 1 + word.size()) <= maxChars) line += " " + word;
                    else { lines.push_back(line); line = word; }
                    word.clear();
                }
                if (ch == '\n') { lines.push_back(line); line.clear(); }
            }
            else
                word += ch;
        }
        if (!line.empty()) lines.push_back(line);
        return lines;
    }

    // draws everything collected since begin()
    void end()
    {
        if (verts.empty()) return;
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glUseProgram(prog);
        glUniform2f(resLoc, (float)width, (float)height);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (int)(verts.size() / 6));
        glBindVertexArray(0);

        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

private:
    unsigned int prog = 0, vao = 0, vbo = 0;
    int resLoc = 0;
    int width = 1, height = 1;
    std::vector<float> verts;
    bool hasGlyph[128];
    unsigned char rowsOf[128][7];

    void push(float x, float y, const UIColor& c)
    {
        verts.push_back(x); verts.push_back(y);
        verts.push_back(c.r); verts.push_back(c.g); verts.push_back(c.b); verts.push_back(c.a);
    }

    void drawString(float x, float y, float scale, const std::string& s, const UIColor& c)
    {
        float cx = x;
        for (size_t i = 0; i < s.size(); i++)
        {
            unsigned char ch = (unsigned char)s[i];
            if (ch >= 'a' && ch <= 'z') ch = (unsigned char)(ch - 'a' + 'A');
            if (ch < 128 && hasGlyph[ch])
            {
                for (int row = 0; row < 7; row++)
                {
                    unsigned char bits = rowsOf[ch][row];
                    int col = 0;
                    while (col < 5)
                    {
                        if (bits & (1 << (4 - col)))
                        {
                            int run = 1;
                            while (col + run < 5 && (bits & (1 << (4 - (col + run))))) run++;
                            rect(cx + col * scale, y + row * scale, run * scale, scale, c);
                            col += run;
                        }
                        else
                            col++;
                    }
                }
            }
            cx += 6.0f * scale;
        }
    }

    static unsigned int compile(unsigned int type, const char* source)
    {
        unsigned int shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, NULL);
        glCompileShader(shader);
        int success;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            char infoLog[512];
            glGetShaderInfoLog(shader, 512, NULL, infoLog);
            std::cout << "UI shader error:\n" << infoLog << std::endl;
        }
        return shader;
    }
};
