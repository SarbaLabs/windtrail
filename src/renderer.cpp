// SPDX-License-Identifier: GPL-3.0-or-later
#include "renderer.h"

#include "core/rendertarget.h"
#include "core/renderviewport.h"
#include "opengl/glframebuffer.h"
#include "opengl/glshader.h"
#include "opengl/glshadermanager.h"
#include "opengl/gltexture.h"
#include "opengl/glvertexbuffer.h"

#include <QPolygonF>
#include <QVector4D>
#include <algorithm>
#include <cmath>

namespace KWin
{
namespace
{
// Bound GPU storage to 4 MiB even for a diagonal across several 4K displays.
// Small strokes only clear and composite their own rectangle inside this tile.
constexpr int Tile = 1024;

struct Vertex {
    QVector4D position;
    QVector2D local;
};

constexpr std::array Layout{
    GLVertexAttrib{VA_Position, 4, GL_FLOAT, offsetof(Vertex, position)},
    GLVertexAttrib{VA_TexCoord, 2, GL_FLOAT, offsetof(Vertex, local)},
};

float buildSegments(const WindTrail::Path &path, float scale, float pad, QList<Vertex> &vertices)
{
    float distance = 0;
    vertices.reserve((path.size() - 1) * 6);
    for (qsizetype i = 1; i < path.size(); ++i) {
        const QVector2D start = QVector2D(path[i - 1]) * scale;
        const QVector2D delta = QVector2D(path[i]) * scale - start;
        const float length = delta.length();
        if (length < 0.001f) {
            continue;
        }
        const QVector2D tangent = delta / length;
        const QVector2D normal(-tangent.y(), tangent.x());
        const auto vertex = [&](float x, float y) {
            const auto p = start + tangent * x + normal * y;
            return Vertex{QVector4D(p, length, distance), QVector2D(x, y)};
        };
        const auto a = vertex(-pad, -pad);
        const auto b = vertex(-pad, pad);
        const auto c = vertex(length + pad, pad);
        const auto d = vertex(length + pad, -pad);
        vertices << a << b << c << a << c << d;
        distance += length;
    }
    return distance;
}

void composite(GLTexture *texture, const RenderTarget &target, const RenderViewport &viewport,
               const Region &region, QPoint origin, float opacity)
{
    // Batch disjoint damage rectangles. Blending over an undamaged pixel
    // would accumulate the previous frame's alpha on partial repaints.
    QList<GLVertex2D> vertices;
    vertices.reserve(region.rects().size() * 6);
    const auto vertex = [origin](QPoint p) {
        return GLVertex2D{QVector2D(p), QVector2D(p - origin) / Tile};
    };
    for (const Rect &rect : region.rects()) {
        const auto a = vertex(rect.topLeft());
        const auto b = vertex(rect.bottomLeft());
        const auto c = vertex(rect.bottomRight());
        const auto d = vertex(rect.topRight());
        vertices << a << b << c << a << c << d;
    }

    ShaderBinder binder(ShaderTrait::MapTexture | ShaderTrait::TransformColorspace | ShaderTrait::Modulate);
    auto *shader = binder.shader();
    shader->setUniform(GLShader::Mat4Uniform::ModelViewProjectionMatrix, viewport.projectionMatrix());
    shader->setColorspaceUniforms(ColorDescription::sRGB, target.colorDescription(), RenderingIntent::Perceptual);
    shader->setUniform(GLShader::Vec4Uniform::ModulationConstant, QVector4D(opacity, opacity, opacity, opacity));
    texture->bind();
    auto *vbo = GLVertexBuffer::streamingBuffer();
    vbo->setVertices(vertices);
    vbo->render(GL_TRIANGLES);
    texture->unbind();
}
} // namespace

RibbonRenderer::RibbonRenderer()
{
    if (epoxy_gl_version() < 30 && !epoxy_has_gl_extension("GL_EXT_blend_minmax")) {
        qWarning("WindTrail requires OpenGL ES 3 or EXT_blend_minmax");
        return;
    }
    m_shader = ShaderManager::instance()->generateShaderFromFile(
        {}, QStringLiteral(":/windtrail/ribbon.vert"), QStringLiteral(":/windtrail/ribbon.frag"));
    m_texture = GLTexture::allocate(GL_RGBA8, QSize(Tile, Tile));
    if (m_texture) {
        m_texture->setFilter(GL_NEAREST);
        m_framebuffer = std::make_unique<GLFramebuffer>(m_texture.get());
    }
    if (!valid()) {
        qWarning("WindTrail: could not initialize the ribbon renderer");
    }
}

RibbonRenderer::~RibbonRenderer() = default;

bool RibbonRenderer::valid() const
{
    return m_shader && m_framebuffer && m_framebuffer->valid();
}

Region RibbonRenderer::damageFor(const WindTrail::Path &path, double thickness)
{
    // Group consecutive points so a long diagonal does not invalidate its
    // entire bounding box. Adjacent groups share their boundary point.
    Region damage;
    const double pad = WindTrail::Trail::padding(thickness);
    const qsizetype stride = std::max<qsizetype>(1, (path.size() + 14) / 16);
    for (qsizetype i = 0; i + 1 < path.size(); i += stride) {
        const auto end = std::min(i + stride, path.size() - 1);
        double left = path[i].x(), right = left;
        double top = path[i].y(), bottom = top;
        for (qsizetype j = i + 1; j <= end; ++j) {
            left = std::min(left, path[j].x());
            right = std::max(right, path[j].x());
            top = std::min(top, path[j].y());
            bottom = std::max(bottom, path[j].y());
        }
        damage |= RectF(QPointF(left - pad, top - pad), QPointF(right + pad, bottom + pad)).roundedOut();
    }
    return damage;
}

void RibbonRenderer::draw(const RenderTarget &target, const RenderViewport &viewport, const Region &damage,
                          const WindTrail::Path &path, const WindTrail::Layers &layers, double width, double opacity)
{
    if (!valid() || path.size() < 2 || opacity <= 0) {
        return;
    }

    const float scale = viewport.scale();
    const QVector3D radii = QVector3D(layers[0].diameter, layers[1].diameter, layers[2].diameter)
        * (0.5 * width * scale);
    const int pad = std::ceil(radii.x() * 1.25) + 1;
    const Rect bounds = RectF(QPolygonF(path).boundingRect()).scaled(scale).roundedOut().adjusted(-pad, -pad, pad, pad);
    const QPoint offset = viewport.scaledRenderRect().topLeft() - viewport.renderOffset();
    const Region visible = (damage & viewport.deviceRect()).translated(offset) & bounds;
    if (visible.isEmpty()) {
        return;
    }
    QList<Vertex> segments;
    const float length = buildSegments(path, scale, pad, segments);
    if (length <= 0) {
        return;
    }

    // KWin shares this context with the rest of the effect chain.
    const bool blend = glIsEnabled(GL_BLEND);
    const bool scissor = glIsEnabled(GL_SCISSOR_TEST);
    GLint box[4], eqRgb, eqAlpha, srcRgb, dstRgb, srcAlpha, dstAlpha;
    GLfloat clear[4];
    glGetIntegerv(GL_SCISSOR_BOX, box);
    glGetIntegerv(GL_BLEND_EQUATION_RGB, &eqRgb);
    glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &eqAlpha);
    glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
    glClearColor(0, 0, 0, 0);
    glEnable(GL_BLEND);
    const Rect area = visible.boundingRect();
    for (int y = area.top(); y < area.bottom(); y += Tile) {
        for (int x = area.left(); x < area.right(); x += Tile) {
            const Rect tile(x, y, std::min(Tile, area.right() - x), std::min(Tile, area.bottom() - y));
            const Region clip = visible & tile;
            if (clip.isEmpty()) {
                continue;
            }

            GLFramebuffer::pushFramebuffer(m_framebuffer.get());
            glEnable(GL_SCISSOR_TEST);
            glScissor(0, 0, tile.width(), tile.height());
            glClear(GL_COLOR_BUFFER_BIT);

            // Max coverage joins all capsules without piling up translucent
            // layers on the inside of a bend, at a U-turn or at a crossing.
            glBlendEquation(GL_MAX);
            {
                ShaderBinder binder(m_shader.get());
                m_shader->setUniform("origin", QVector2D(x, y));
                m_shader->setUniform("pixelToClip", 2.0f / Tile);
                m_shader->setUniform("inverseLength", 1.0f / length);
                m_shader->setUniform("radii", radii);
                m_shader->setUniform("halo", layers[0].color);
                m_shader->setUniform("body", layers[1].color);
                m_shader->setUniform("core", layers[2].color);
                auto *vbo = GLVertexBuffer::streamingBuffer();
                vbo->setAttribLayout(Layout, sizeof(Vertex));
                vbo->setData(segments.constData(), segments.size() * sizeof(Vertex));
                vbo->setVertexCount(segments.size());
                vbo->render(GL_TRIANGLES);
            }
            GLFramebuffer::popFramebuffer();
            if (scissor) {
                glScissor(box[0], box[1], box[2], box[3]);
            } else {
                glDisable(GL_SCISSOR_TEST);
            }
            glBlendEquation(GL_FUNC_ADD);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            composite(m_texture.get(), target, viewport, clip, tile.topLeft(), opacity);
        }
    }
    glScissor(box[0], box[1], box[2], box[3]);
    glClearColor(clear[0], clear[1], clear[2], clear[3]);
    glBlendEquationSeparate(eqRgb, eqAlpha);
    glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
    if (!blend) {
        glDisable(GL_BLEND);
    }
}

} // namespace KWin
