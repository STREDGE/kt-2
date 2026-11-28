#pragma once
#include <string>
#include <vector>

#include "gl.h"
#include "math.h"

struct Mesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    int count = 0;
};

Mesh makeMesh(const std::vector<float>& posNrm, const std::vector<unsigned short>& idx);
Mesh makeBox();
Mesh makeSphere(int seg, int rings);
// Capsule hanging from the origin down to (0, -length, 0).
Mesh makeCapsule(float radius, float length, int seg = 14);
Mesh makeQuadXZ();

struct TexVert {
    float x, y, z, u, v, r, g, b, a;
};

struct TexMesh {
    GLuint vao = 0, vbo = 0;
    int count = 0;
};

GLuint createTextureRGBA(int w, int h, const unsigned char* rgba, bool nearest);
TexMesh makeTexMesh(const std::vector<TexVert>& tris);
void destroyTexMesh(TexMesh& m);

struct Point3D {
    V3 pos;
    V4 color;
    float size;
};

struct Lighting {
    V3 lightDir = normalize(V3{-0.4f, -1.0f, -0.5f});
    V3 lightColor{0.55f, 0.62f, 0.85f};
    V3 sky{0.20f, 0.24f, 0.36f};
    V3 ground{0.10f, 0.09f, 0.10f};
    V3 fogColor{0.06f, 0.07f, 0.12f};
    float fogDensity = 0.035f;
    V3 lampPos[4];
    V3 lampColor{1.0f, 0.62f, 0.28f};
    int lampCount = 0;
};

enum class Align { Left, Center, Right };

class Renderer {
public:
    bool init();
    void resize(int w, int h);
    int width() const { return w_; }
    int height() const { return h_; }

    void beginFrame();
    void setCamera(const M4& view, const M4& proj, V3 camPos);
    void setLighting(const Lighting& l) { light_ = l; }
    void setFlash(V3 f) { flash_ = f; }

    void drawMesh(const Mesh& m, const M4& model, V3 color, float emissive = 0.0f, float alpha = 1.0f);
    void drawShadow(V3 pos, float radius, float alpha);
    void drawPoints(const std::vector<Point3D>& pts, bool additive);
    void drawTexMesh(const TexMesh& m, GLuint tex);
    void drawTexBatch(const std::vector<TexVert>& tris, GLuint tex, bool additive);
    const M4& viewProj() const { return vp_; }

    // 2D overlay, pixel coordinates with origin at top-left.
    void begin2D();
    void rect(float x, float y, float w, float h, V4 c);
    void rectGrad(float x, float y, float w, float h, V4 top, V4 bottom);
    void disc(float cx, float cy, float r, V4 c);
    void image(float x, float y, float w, float h, GLuint tex, float u0, float v0, float u1, float v1, V4 c);
    float text(float x, float y, float px, const std::string& s, V4 c, Align a = Align::Left);
    float textWidth(float px, const std::string& s);
    void end2D();

    const Mesh& box() const { return box_; }
    const Mesh& sphere() const { return sphere_; }

private:
    void flush2D();
    void quad2D(float x, float y, float w, float h, float u0, float v0, float u1, float v1, V4 ct, V4 cb);

    int w_ = 1, h_ = 1;
    GLuint litProg_ = 0, shadowProg_ = 0, pointProg_ = 0, uiProg_ = 0, texProg_ = 0;
    GLint tVP_ = -1, tTex_ = -1, tCamPos_ = -1, tFogColor_ = -1, tFogDensity_ = -1;
    GLint iRgba_ = -1;
    bool curRgba_ = false;
    GLuint batchVao_ = 0, batchVbo_ = 0;
    GLint uVP_ = -1, uModel_ = -1, uColor_ = -1, uEmissive_ = -1, uAlpha_ = -1, uCamPos_ = -1, uLightDir_ = -1,
          uLightColor_ = -1, uSky_ = -1, uGround_ = -1, uFogColor_ = -1, uFogDensity_ = -1, uLampPos_ = -1,
          uLampColor_ = -1, uLampCount_ = -1, uFlash_ = -1;
    GLint sVP_ = -1, sModel_ = -1, sAlpha_ = -1;
    GLint pVP_ = -1, pScale_ = -1;
    GLint iScreen_ = -1, iTex_ = -1;
    M4 view_ = M4::identity(), proj_ = M4::identity(), vp_ = M4::identity();
    V3 camPos_;
    Lighting light_;
    V3 flash_;
    Mesh box_, sphere_, quad_;
    GLuint pointVao_ = 0, pointVbo_ = 0;
    GLuint uiVao_ = 0, uiVbo_ = 0;
    GLuint fontTex_ = 0, discTex_ = 0, curTex_ = 0;
    std::vector<float> ui_;
};
