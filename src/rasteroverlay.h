#pragma once
#include <QMatrix4x4>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <memory>
#include "rasterimage.h"

class RasterOverlay : protected QOpenGLFunctions_3_3_Core {
public:
    void init();
    void setImage(const RasterImage& r);
    void clear();
    void draw(const QMatrix4x4& mvp, double cx, double cy);
private:
    QOpenGLShaderProgram m_prog;
    std::unique_ptr<QOpenGLTexture> m_tex;
    GLuint m_vao = 0;
    QRectF m_extent;
    bool m_ready = false;
};
