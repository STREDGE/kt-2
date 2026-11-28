#include "renderer.h"

#include <cstdio>
#include <unordered_map>

#include "font.h"
#include "log.h"

namespace {

const char* kLitVS = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNrm;
uniform mat4 uVP;
uniform mat4 uModel;
out vec3 vN;
out vec3 vW;
void main() {
    vec4 w = uModel * vec4(aPos, 1.0);
    vW = w.xyz;
    vN = mat3(uModel) * aNrm;
    gl_Position = uVP * w;
}
)";

const char* kLitFS = R"(#version 300 es
precision mediump float;
in vec3 vN;
in vec3 vW;
uniform vec3 uColor;
uniform float uEmissive;
uniform float uAlpha;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uSky;
uniform vec3 uGround;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform vec3 uLampPos[4];
uniform vec3 uLampColor;
uniform int uLampCount;
uniform vec3 uFlash;
out vec4 frag;
void main() {
    vec3 n = normalize(vN);
    vec3 v = normalize(uCamPos - vW);
    float d = max(dot(n, -uLightDir), 0.0);
    vec3 lit = mix(uGround, uSky, n.y * 0.5 + 0.5) + d * uLightColor;
    for (int i = 0; i < 4; i++) {
        if (i >= uLampCount) break;
        vec3 L = uLampPos[i] - vW;
        float dist = length(L);
        float att = 1.0 / (1.0 + dist * dist * 0.12);
        lit += uLampColor * (max(dot(n, L / dist), 0.0) * 0.8 + 0.2) * att;
    }
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0);
    vec3 c = uColor * lit + rim * 0.35 * uLightColor + uColor * uEmissive + uFlash;
    float fog = 1.0 - exp(-uFogDensity * length(uCamPos - vW));
    c = mix(c, uFogColor, clamp(fog, 0.0, 1.0) * (1.0 - min(uEmissive, 1.0) * 0.6));
    frag = vec4(c, uAlpha);
}
)";

const char* kShadowVS = R"(#version 300 es
layout(location=0) in vec3 aPos;
uniform mat4 uVP;
uniform mat4 uModel;
out vec2 vP;
void main() {
    vP = aPos.xz * 2.0;
    gl_Position = uVP * uModel * vec4(aPos, 1.0);
}
)";

const char* kShadowFS = R"(#version 300 es
precision mediump float;
in vec2 vP;
uniform float uAlpha;
out vec4 frag;
void main() {
    float d = length(vP);
    float a = (1.0 - smoothstep(0.3, 1.0, d)) * uAlpha;
    frag = vec4(0.0, 0.0, 0.02, a);
}
)";

const char* kPointVS = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aCol;
layout(location=2) in float aSize;
uniform mat4 uVP;
uniform float uScale;
out vec4 vCol;
void main() {
    gl_Position = uVP * vec4(aPos, 1.0);
    gl_PointSize = max(aSize * uScale / gl_Position.w, 1.0);
    vCol = aCol;
}
)";

const char* kPointFS = R"(#version 300 es
precision mediump float;
in vec4 vCol;
out vec4 frag;
void main() {
    vec2 p = gl_PointCoord * 2.0 - 1.0;
    float a = 1.0 - dot(p, p);
    if (a <= 0.0) discard;
    frag = vec4(vCol.rgb, vCol.a * a);
}
)";

const char* kUiVS = R"(#version 300 es
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aCol;
uniform vec2 uScreen;
out vec2 vUV;
out vec4 vCol;
void main() {
    vUV = aUV;
    vCol = aCol;
    gl_Position = vec4(aPos.x / uScreen.x * 2.0 - 1.0, 1.0 - aPos.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";

const char* kUiFS = R"(#version 300 es
precision mediump float;
in vec2 vUV;
in vec4 vCol;
uniform sampler2D uTex;
uniform int uRgba;
out vec4 frag;
void main() {
    vec4 t = texture(uTex, vUV);
    frag = uRgba == 1 ? t * vCol : vec4(vCol.rgb, vCol.a * t.r);
}
)";

const char* kTexVS = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aCol;
uniform mat4 uVP;
out vec2 vUV;
out vec4 vCol;
out vec3 vW;
void main() {
    vUV = aUV;
    vCol = aCol;
    vW = aPos;
    gl_Position = uVP * vec4(aPos, 1.0);
}
)";

const char* kTexFS = R"(#version 300 es
precision mediump float;
in vec2 vUV;
in vec4 vCol;
in vec3 vW;
uniform sampler2D uTex;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uFogDensity;
out vec4 frag;
void main() {
    vec4 t = texture(uTex, vUV) * vCol;
    if (t.a < 0.5) discard;
    float fog = 1.0 - exp(-uFogDensity * length(uCamPos - vW));
    frag = vec4(mix(t.rgb, uFogColor, clamp(fog, 0.0, 1.0)), 1.0);
}
)";

GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char buf[2048];
        glGetShaderInfoLog(s, sizeof(buf), nullptr, buf);
        LOGE("shader compile error: %s", buf);
    }
    return s;
}

GLuint link(const char* vs, const char* fs) {
    GLuint p = glCreateProgram();
    GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char buf[2048];
        glGetProgramInfoLog(p, sizeof(buf), nullptr, buf);
        LOGE("program link error: %s", buf);
    }
    glDeleteShader(v);
    glDeleteShader(f);
    return p;
}

constexpr int kAtlas = 128;
constexpr int kCell = 8;
std::unordered_map<unsigned, int> gGlyphCell;

}  // namespace

Mesh makeMesh(const std::vector<float>& v, const std::vector<unsigned short>& idx) {
    Mesh m;
    glGenVertexArrays(1, &m.vao);
    glBindVertexArray(m.vao);
    glGenBuffers(1, &m.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(v.size() * sizeof(float)), v.data(), GL_STATIC_DRAW);
    glGenBuffers(1, &m.ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(idx.size() * sizeof(unsigned short)), idx.data(),
                 GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (void*)12);
    glBindVertexArray(0);
    m.count = int(idx.size());
    return m;
}

Mesh makeBox() {
    std::vector<float> v;
    std::vector<unsigned short> idx;
    const V3 n[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int f = 0; f < 6; ++f) {
        V3 N = n[f];
        V3 a = std::fabs(N.y) > 0.5f ? V3{1, 0, 0} : V3{0, 1, 0};
        V3 b = cross(N, a);
        unsigned short base = (unsigned short)(v.size() / 6);
        const float sx[4] = {-1, 1, 1, -1}, sy[4] = {-1, -1, 1, 1};
        for (int k = 0; k < 4; ++k) {
            V3 p = N * 0.5f + a * (0.5f * sx[k]) + b * (0.5f * sy[k]);
            v.insert(v.end(), {p.x, p.y, p.z, N.x, N.y, N.z});
        }
        // Choose winding so the face is counter-clockwise when seen from outside.
        if (dot(cross(a, b), N) > 0)
            idx.insert(idx.end(), {base, (unsigned short)(base + 1), (unsigned short)(base + 2), base,
                                   (unsigned short)(base + 2), (unsigned short)(base + 3)});
        else
            idx.insert(idx.end(), {base, (unsigned short)(base + 2), (unsigned short)(base + 1), base,
                                   (unsigned short)(base + 3), (unsigned short)(base + 2)});
    }
    return makeMesh(v, idx);
}

Mesh makeSphere(int seg, int rings) {
    std::vector<float> v;
    std::vector<unsigned short> idx;
    for (int r = 0; r <= rings; ++r) {
        float phi = PI * r / rings;
        for (int s = 0; s <= seg; ++s) {
            float th = 2 * PI * s / seg;
            V3 p{std::sin(phi) * std::cos(th), std::cos(phi), std::sin(phi) * std::sin(th)};
            v.insert(v.end(), {p.x, p.y, p.z, p.x, p.y, p.z});
        }
    }
    for (int r = 0; r < rings; ++r)
        for (int s = 0; s < seg; ++s) {
            unsigned short a = (unsigned short)(r * (seg + 1) + s), b = (unsigned short)(a + seg + 1);
            idx.insert(idx.end(), {a, (unsigned short)(a + 1), b, (unsigned short)(a + 1),
                                   (unsigned short)(b + 1), b});
        }
    return makeMesh(v, idx);
}

Mesh makeCapsule(float radius, float length, int seg) {
    std::vector<float> v;
    std::vector<unsigned short> idx;
    const int half = 5;
    // Rows go from the top pole down to the bottom pole; the lower hemisphere is shifted by -length.
    int rows = 0;
    for (int r = 0; r <= 2 * half + 1; ++r) {
        float phi;
        float off;
        if (r <= half) { phi = (PI * 0.5f) * r / half; off = 0.0f; }
        else { phi = PI * 0.5f + (PI * 0.5f) * (r - half - 1) / half; off = -length; }
        for (int s = 0; s <= seg; ++s) {
            float th = 2 * PI * s / seg;
            V3 n{std::sin(phi) * std::cos(th), std::cos(phi), std::sin(phi) * std::sin(th)};
            V3 p = n * radius + V3{0, off, 0};
            v.insert(v.end(), {p.x, p.y, p.z, n.x, n.y, n.z});
        }
        ++rows;
    }
    for (int r = 0; r < rows - 1; ++r)
        for (int s = 0; s < seg; ++s) {
            unsigned short a = (unsigned short)(r * (seg + 1) + s), b = (unsigned short)(a + seg + 1);
            idx.insert(idx.end(), {a, (unsigned short)(a + 1), b, (unsigned short)(a + 1),
                                   (unsigned short)(b + 1), b});
        }
    return makeMesh(v, idx);
}

Mesh makeQuadXZ() {
    std::vector<float> v = {-0.5f, 0, -0.5f, 0, 1, 0, 0.5f, 0, -0.5f, 0, 1, 0,
                            0.5f,  0, 0.5f,  0, 1, 0, -0.5f, 0, 0.5f,  0, 1, 0};
    std::vector<unsigned short> idx = {0, 2, 1, 0, 3, 2};
    return makeMesh(v, idx);
}

GLuint createTextureRGBA(int w, int h, const unsigned char* rgba, bool nearest) {
    GLuint t = 0;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    GLint f = nearest ? GL_NEAREST : GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

namespace {
void setupTexVao() {
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(TexVert), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(TexVert), (void*)12);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(TexVert), (void*)20);
}
}  // namespace

TexMesh makeTexMesh(const std::vector<TexVert>& tris) {
    TexMesh m;
    if (tris.empty()) return m;
    glGenVertexArrays(1, &m.vao);
    glBindVertexArray(m.vao);
    glGenBuffers(1, &m.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(tris.size() * sizeof(TexVert)), tris.data(), GL_STATIC_DRAW);
    setupTexVao();
    glBindVertexArray(0);
    m.count = int(tris.size());
    return m;
}

void destroyTexMesh(TexMesh& m) {
    if (m.vbo) glDeleteBuffers(1, &m.vbo);
    if (m.vao) glDeleteVertexArrays(1, &m.vao);
    m = TexMesh{};
}

bool Renderer::init() {
    litProg_ = link(kLitVS, kLitFS);
    uVP_ = glGetUniformLocation(litProg_, "uVP");
    uModel_ = glGetUniformLocation(litProg_, "uModel");
    uColor_ = glGetUniformLocation(litProg_, "uColor");
    uEmissive_ = glGetUniformLocation(litProg_, "uEmissive");
    uAlpha_ = glGetUniformLocation(litProg_, "uAlpha");
    uCamPos_ = glGetUniformLocation(litProg_, "uCamPos");
    uLightDir_ = glGetUniformLocation(litProg_, "uLightDir");
    uLightColor_ = glGetUniformLocation(litProg_, "uLightColor");
    uSky_ = glGetUniformLocation(litProg_, "uSky");
    uGround_ = glGetUniformLocation(litProg_, "uGround");
    uFogColor_ = glGetUniformLocation(litProg_, "uFogColor");
    uFogDensity_ = glGetUniformLocation(litProg_, "uFogDensity");
    uLampPos_ = glGetUniformLocation(litProg_, "uLampPos");
    uLampColor_ = glGetUniformLocation(litProg_, "uLampColor");
    uLampCount_ = glGetUniformLocation(litProg_, "uLampCount");
    uFlash_ = glGetUniformLocation(litProg_, "uFlash");

    shadowProg_ = link(kShadowVS, kShadowFS);
    sVP_ = glGetUniformLocation(shadowProg_, "uVP");
    sModel_ = glGetUniformLocation(shadowProg_, "uModel");
    sAlpha_ = glGetUniformLocation(shadowProg_, "uAlpha");

    pointProg_ = link(kPointVS, kPointFS);
    pVP_ = glGetUniformLocation(pointProg_, "uVP");
    pScale_ = glGetUniformLocation(pointProg_, "uScale");

    uiProg_ = link(kUiVS, kUiFS);
    iScreen_ = glGetUniformLocation(uiProg_, "uScreen");
    iTex_ = glGetUniformLocation(uiProg_, "uTex");
    iRgba_ = glGetUniformLocation(uiProg_, "uRgba");

    texProg_ = link(kTexVS, kTexFS);
    tVP_ = glGetUniformLocation(texProg_, "uVP");
    tTex_ = glGetUniformLocation(texProg_, "uTex");
    tCamPos_ = glGetUniformLocation(texProg_, "uCamPos");
    tFogColor_ = glGetUniformLocation(texProg_, "uFogColor");
    tFogDensity_ = glGetUniformLocation(texProg_, "uFogDensity");
    glGenVertexArrays(1, &batchVao_);
    glBindVertexArray(batchVao_);
    glGenBuffers(1, &batchVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, batchVbo_);
    setupTexVao();
    glBindVertexArray(0);

    box_ = makeBox();
    sphere_ = makeSphere(18, 12);
    quad_ = makeQuadXZ();

    glGenVertexArrays(1, &pointVao_);
    glBindVertexArray(pointVao_);
    glGenBuffers(1, &pointVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, pointVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 32, (void*)12);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 32, (void*)28);

    glGenVertexArrays(1, &uiVao_);
    glBindVertexArray(uiVao_);
    glGenBuffers(1, &uiVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, uiVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 32, (void*)8);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 32, (void*)16);
    glBindVertexArray(0);

    // Font atlas: cell 0 is solid white (used for plain rectangles), glyph i lives in cell i + 1.
    std::vector<unsigned char> px(kAtlas * kAtlas, 0);
    for (int y = 0; y < kCell; ++y)
        for (int x = 0; x < kCell; ++x) px[y * kAtlas + x] = 255;
    gGlyphCell.clear();
    for (int g = 0; g < kGlyphCount; ++g) {
        int cell = g + 1;
        int cx = (cell % (kAtlas / kCell)) * kCell, cy = (cell / (kAtlas / kCell)) * kCell;
        for (int r = 0; r < 7; ++r)
            for (int c = 0; c < 5; ++c)
                if (kGlyphs[g].rows[r][c] == '#') px[(cy + r) * kAtlas + cx + c] = 255;
        gGlyphCell[kGlyphs[g].cp] = cell;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glGenTextures(1, &fontTex_);
    glBindTexture(GL_TEXTURE_2D, fontTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, kAtlas, kAtlas, 0, GL_RED, GL_UNSIGNED_BYTE, px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    const int D = 128;
    std::vector<unsigned char> dpx(D * D);
    for (int y = 0; y < D; ++y)
        for (int x = 0; x < D; ++x) {
            float dx = (x + 0.5f) / D * 2 - 1, dy = (y + 0.5f) / D * 2 - 1;
            float d = std::sqrt(dx * dx + dy * dy);
            dpx[y * D + x] = (unsigned char)(clampf((1.0f - d) * D * 0.5f, 0.0f, 1.0f) * 255);
        }
    glGenTextures(1, &discTex_);
    glBindTexture(GL_TEXTURE_2D, discTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, D, D, 0, GL_RED, GL_UNSIGNED_BYTE, dpx.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}

void Renderer::resize(int w, int h) {
    w_ = w > 0 ? w : 1;
    h_ = h > 0 ? h : 1;
}

void Renderer::beginFrame() {
    glViewport(0, 0, w_, h_);
    glClearColor(light_.fogColor.x, light_.fogColor.y, light_.fogColor.z, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::setCamera(const M4& view, const M4& proj, V3 camPos) {
    view_ = view;
    proj_ = proj;
    vp_ = proj * view;
    camPos_ = camPos;
}

void Renderer::drawMesh(const Mesh& m, const M4& model, V3 color, float emissive, float alpha) {
    glUseProgram(litProg_);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    if (alpha < 1.0f) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glDisable(GL_BLEND);
    }
    glUniformMatrix4fv(uVP_, 1, GL_FALSE, vp_.m);
    glUniformMatrix4fv(uModel_, 1, GL_FALSE, model.m);
    glUniform3f(uColor_, color.x, color.y, color.z);
    glUniform1f(uEmissive_, emissive);
    glUniform1f(uAlpha_, alpha);
    glUniform3f(uCamPos_, camPos_.x, camPos_.y, camPos_.z);
    glUniform3f(uLightDir_, light_.lightDir.x, light_.lightDir.y, light_.lightDir.z);
    glUniform3f(uLightColor_, light_.lightColor.x, light_.lightColor.y, light_.lightColor.z);
    glUniform3f(uSky_, light_.sky.x, light_.sky.y, light_.sky.z);
    glUniform3f(uGround_, light_.ground.x, light_.ground.y, light_.ground.z);
    glUniform3f(uFogColor_, light_.fogColor.x, light_.fogColor.y, light_.fogColor.z);
    glUniform1f(uFogDensity_, light_.fogDensity);
    glUniform3fv(uLampPos_, 4, &light_.lampPos[0].x);
    glUniform3f(uLampColor_, light_.lampColor.x, light_.lampColor.y, light_.lampColor.z);
    glUniform1i(uLampCount_, light_.lampCount);
    glUniform3f(uFlash_, flash_.x, flash_.y, flash_.z);
    glBindVertexArray(m.vao);
    glDrawElements(GL_TRIANGLES, m.count, GL_UNSIGNED_SHORT, nullptr);
}

void Renderer::drawShadow(V3 pos, float radius, float alpha) {
    glUseProgram(shadowProg_);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    M4 model = translate(V3{pos.x, 0.012f, pos.z}) * scale(V3{radius * 2, 1, radius * 1.2f});
    glUniformMatrix4fv(sVP_, 1, GL_FALSE, vp_.m);
    glUniformMatrix4fv(sModel_, 1, GL_FALSE, model.m);
    glUniform1f(sAlpha_, alpha);
    glBindVertexArray(quad_.vao);
    glDrawElements(GL_TRIANGLES, quad_.count, GL_UNSIGNED_SHORT, nullptr);
    glDepthMask(GL_TRUE);
}

void Renderer::drawPoints(const std::vector<Point3D>& pts, bool additive) {
    if (pts.empty()) return;
    glUseProgram(pointProg_);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    if (additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUniformMatrix4fv(pVP_, 1, GL_FALSE, vp_.m);
    glUniform1f(pScale_, float(h_) * 1.4f);
    glBindVertexArray(pointVao_);
    glBindBuffer(GL_ARRAY_BUFFER, pointVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(pts.size() * sizeof(Point3D)), pts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_POINTS, 0, GLsizei(pts.size()));
    glDepthMask(GL_TRUE);
}

void Renderer::drawTexMesh(const TexMesh& m, GLuint tex) {
    if (!m.count) return;
    glUseProgram(texProg_);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glUniformMatrix4fv(tVP_, 1, GL_FALSE, vp_.m);
    glUniform3f(tCamPos_, camPos_.x, camPos_.y, camPos_.z);
    glUniform3f(tFogColor_, light_.fogColor.x, light_.fogColor.y, light_.fogColor.z);
    glUniform1f(tFogDensity_, light_.fogDensity);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(tTex_, 0);
    glBindVertexArray(m.vao);
    glDrawArrays(GL_TRIANGLES, 0, m.count);
}

void Renderer::drawTexBatch(const std::vector<TexVert>& tris, GLuint tex, bool additive) {
    if (tris.empty()) return;
    glUseProgram(texProg_);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    if (additive) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
    } else {
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
    }
    glUniformMatrix4fv(tVP_, 1, GL_FALSE, vp_.m);
    glUniform3f(tCamPos_, camPos_.x, camPos_.y, camPos_.z);
    glUniform3f(tFogColor_, light_.fogColor.x, light_.fogColor.y, light_.fogColor.z);
    glUniform1f(tFogDensity_, light_.fogDensity);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(tTex_, 0);
    glBindVertexArray(batchVao_);
    glBindBuffer(GL_ARRAY_BUFFER, batchVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(tris.size() * sizeof(TexVert)), tris.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(tris.size()));
    glDepthMask(GL_TRUE);
}

void Renderer::begin2D() {
    ui_.clear();
    curTex_ = fontTex_;
    curRgba_ = false;
}

void Renderer::flush2D() {
    if (ui_.empty()) return;
    glUseProgram(uiProg_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUniform2f(iScreen_, float(w_), float(h_));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, curTex_);
    glUniform1i(iTex_, 0);
    glUniform1i(iRgba_, curRgba_ ? 1 : 0);
    glBindVertexArray(uiVao_);
    glBindBuffer(GL_ARRAY_BUFFER, uiVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(ui_.size() * sizeof(float)), ui_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(ui_.size() / 8));
    ui_.clear();
}

void Renderer::quad2D(float x, float y, float w, float h, float u0, float v0, float u1, float v1, V4 ct, V4 cb) {
    const float q[6][4] = {{x, y, u0, v0},         {x + w, y, u1, v0},     {x + w, y + h, u1, v1},
                           {x, y, u0, v0},         {x + w, y + h, u1, v1}, {x, y + h, u0, v1}};
    for (auto& p : q) {
        V4 c = p[1] > y + h * 0.5f ? cb : ct;
        ui_.insert(ui_.end(), {p[0], p[1], p[2], p[3], c.x, c.y, c.z, c.w});
    }
}

void Renderer::rect(float x, float y, float w, float h, V4 c) { rectGrad(x, y, w, h, c, c); }

void Renderer::image(float x, float y, float w, float h, GLuint tex, float u0, float v0, float u1, float v1, V4 c) {
    if (curTex_ != tex || !curRgba_) { flush2D(); curTex_ = tex; curRgba_ = true; }
    quad2D(x, y, w, h, u0, v0, u1, v1, c, c);
}

void Renderer::rectGrad(float x, float y, float w, float h, V4 top, V4 bottom) {
    if (curTex_ != fontTex_ || curRgba_) { flush2D(); curTex_ = fontTex_; curRgba_ = false; }
    float u = 4.0f / kAtlas;
    quad2D(x, y, w, h, u, u, u, u, top, bottom);
}

void Renderer::disc(float cx, float cy, float r, V4 c) {
    if (curTex_ != discTex_ || curRgba_) { flush2D(); curTex_ = discTex_; curRgba_ = false; }
    quad2D(cx - r, cy - r, 2 * r, 2 * r, 0, 0, 1, 1, c, c);
}

float Renderer::textWidth(float px, const std::string& s) {
    auto cps = decodeUtf8(s);
    float sc = px / 7.0f;
    return cps.empty() ? 0.0f : (cps.size() * 6 - 1) * sc;
}

float Renderer::text(float x, float y, float px, const std::string& s, V4 c, Align a) {
    if (curTex_ != fontTex_ || curRgba_) { flush2D(); curTex_ = fontTex_; curRgba_ = false; }
    auto cps = decodeUtf8(s);
    float sc = px / 7.0f;
    float w = cps.empty() ? 0.0f : (cps.size() * 6 - 1) * sc;
    if (a == Align::Center) x -= w * 0.5f;
    else if (a == Align::Right) x -= w;
    float cx = x;
    for (unsigned cp : cps) {
        if (cp != ' ') {
            auto it = gGlyphCell.find(cp);
            int cell = it != gGlyphCell.end() ? it->second : gGlyphCell['?'];
            int gx = (cell % (kAtlas / kCell)) * kCell, gy = (cell / (kAtlas / kCell)) * kCell;
            quad2D(cx, y, 5 * sc, 7 * sc, float(gx) / kAtlas, float(gy) / kAtlas, float(gx + 5) / kAtlas,
                   float(gy + 7) / kAtlas, c, c);
        }
        cx += 6 * sc;
    }
    return w;
}

void Renderer::end2D() { flush2D(); }
