#include "rasteroverlay.h"

static const char* vs = R"(
#version 330 core
uniform mat4 uMvp;
uniform vec2 uTopLeft;
uniform vec2 uSize;
out vec2 vUv;
void main() {
    vec2 uv = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    vUv = uv;
    vec2 p = uTopLeft + vec2(uv.x * uSize.x, -uv.y * uSize.y);
    gl_Position = uMvp * vec4(p, 0.0, 1.0);
}
)";

static const char* fs = R"(
#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
out vec4 FragColor;
void main() { FragColor = texture(uTex, vUv); }
)";

void RasterOverlay::init() {
    initializeOpenGLFunctions();
    m_prog.addShaderFromSourceCode(QOpenGLShader::Vertex, vs);
    m_prog.addShaderFromSourceCode(QOpenGLShader::Fragment, fs);
    m_ready = m_prog.link();
    glGenVertexArrays(1, &m_vao);
}

void RasterOverlay::setImage(const RasterImage& r) {
    if (!m_ready) return;
    m_tex.reset(new QOpenGLTexture(r.image, QOpenGLTexture::DontGenerateMipMaps));
    m_tex->setMinMagFilters(QOpenGLTexture::Linear, QOpenGLTexture::Linear);
    m_tex->setWrapMode(QOpenGLTexture::ClampToEdge);
    m_extent = r.extent;
}

void RasterOverlay::clear() { m_tex.reset(); }

void RasterOverlay::draw(const QMatrix4x4& mvp, double cx, double cy) {
    if (!m_ready || !m_tex) return;
    m_prog.bind();
    m_prog.setUniformValue("uMvp", mvp);
    m_prog.setUniformValue("uTopLeft", QVector2D(float(m_extent.left() - cx),
                                                 float(m_extent.bottom() - cy)));
    m_prog.setUniformValue("uSize", QVector2D(float(m_extent.width()),
                                              float(m_extent.height())));
    glActiveTexture(GL_TEXTURE0);
    m_tex->bind();
    m_prog.setUniformValue("uTex", 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    m_tex->release();
    m_prog.release();
}
