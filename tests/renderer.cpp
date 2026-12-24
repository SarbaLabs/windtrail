// SPDX-License-Identifier: GPL-3.0-or-later
#include "renderer.h"

#include "core/rendertarget.h"
#include "core/renderviewport.h"
#include "opengl/eglcontext.h"
#include "opengl/egldisplay.h"
#include "opengl/glframebuffer.h"

#include <QGuiApplication>
#include <QtMath>

using namespace KWin;

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    auto display = EglDisplay::create(eglGetPlatformDisplayEXT(EGL_PLATFORM_SURFACELESS_MESA, nullptr, nullptr), nullptr);
    if (!display) {
        return 77;
    }
    auto context = EglContext::create(display.get(), nullptr, nullptr);
    if (!context) {
        return 77;
    }
    qInfo() << context->renderer();
    // Measure the logical region requested by one static 4K diagonal.
    const auto diagonal = WindTrail::smoothPath({{0, 0}, {1920, 1080}, {3840, 2160}}, 4);
    const auto dirty = RibbonRenderer::damageFor(diagonal, 1) & Rect(0, 0, 3840, 2160);
    int area = 0;
    for (const Rect &rect : dirty.rects()) {
        area += rect.width() * rect.height();
    }
    qInfo("Diagonal damage: %.2f%% of a 3840 x 2160 output", 100.0 * area / (3840 * 2160));
    if (area <= 0 || area > 3840 * 2160 / 8) {
        qFatal("Excessive repaint area for a diagonal stroke");
    }
    const QSize size(1400, 480);
    auto texture = GLTexture::allocate(GL_RGBA8, size);
    if (!texture) {
        qFatal("No test texture");
    }
    GLFramebuffer fbo(texture.get());
    GLFramebuffer::pushFramebuffer(&fbo);
    RenderTarget target(&fbo);
    const RenderViewport viewport(Rect(QPoint(), size), 1, target, {});
    RibbonRenderer renderer;
    WindTrail::Settings settings;
    settings.color = QColor(61, 174, 233);
    const auto layers = WindTrail::layers(settings);
    const Region full(viewport.deviceRect());
    const auto read = [&] {
        QImage image(size, QImage::Format_RGBA8888_Premultiplied);
        glReadPixels(0, 0, size.width(), size.height(), GL_RGBA, GL_UNSIGNED_BYTE, image.bits());
        if (const GLenum error = glGetError()) {
            qFatal("OpenGL error 0x%x", error);
        }
        return image.flipped(Qt::Vertical);
    };
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    renderer.draw(target, viewport, full, {{20, 30.5}, {1350, 30.5}}, layers, 1, 1);
    auto image = read();
    auto alpha = [&](int x, int y) { return image.pixelColor(x, y).alpha(); };
    if (alpha(20, 30) != 0 || alpha(100, 30) >= alpha(270, 30) || alpha(270, 30) >= alpha(900, 30)
        || alpha(900, 30) < 180 || alpha(900, 33) >= alpha(900, 30) || alpha(900, 37) >= alpha(900, 33)) {
        qFatal("Missing tip, color band, core or halo");
    }
    for (int x = 800; x < 1350; ++x) {
        if (alpha(x, 30) != alpha(900, 30)) {
            qFatal("Gap in line or tile seam at %d", x);
        }
    }
    renderer.draw(target, viewport, full, {{20, 80.5}, {1200, 80.5}, {900, 80.5}}, layers, 1, 1);
    image = read();
    if (alpha(1100, 80) != alpha(1100, 30)) {
        qFatal("Reversing direction amplified the stroke");
    }
    const auto path = WindTrail::smoothPath({{20, 140}, {350, 140}, {350, 340}, {690, 340}, {920, 150}, {1330, 240}}, 4);
    const auto damage = RibbonRenderer::damageFor(path, settings.thickness);
    renderer.draw(target, viewport, damage, path, layers, 1, 1);
    image = read();
    if (damage.contains(QPoint(50, 335))) {
        qFatal("A large empty corner was included in the damage");
    }
    const auto pixel = image.pixelColor(1100, 33);
    if (pixel.blue() <= pixel.green() || pixel.green() <= pixel.red()) {
        qFatal("The selected blue did not reach the color band");
    }
    for (int i = path.size() / 2; i < path.size(); ++i) {
        if (alpha(qFloor(path[i].x()), qFloor(path[i].y())) < 150) {
            qFatal("Broken curve at sample %d", i);
        }
    }
    if (argc == 2) {
        image.save(app.arguments().at(1));
    }
    glClear(GL_COLOR_BUFFER_BIT);
    const RenderViewport scaled(Rect(-400, 0, 700, 240), 2, target, {});
    renderer.draw(target, scaled, Region(900, 0, 200, 480), {{-390, 100}, {280, 100}}, layers, 1, 1);
    image = read();
    if (alpha(899, 200) || alpha(1100, 200) || alpha(1000, 200) < 180 || alpha(1000, 207) < 60) {
        qFatal("Damage, origin or output scale was ignored");
    }
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, 300, 480);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ZERO);
    renderer.draw(target, viewport, full, {{10, 430}, {1200, 430}, {1200, 390}}, layers, 1, 1);
    image = read();
    GLint box[4], dest;
    glGetIntegerv(GL_SCISSOR_BOX, box);
    glGetIntegerv(GL_BLEND_DST_RGB, &dest);
    if (!glIsEnabled(GL_BLEND) || !glIsEnabled(GL_SCISSOR_TEST) || box[2] != 300
        || dest != GL_ZERO || alpha(1100, 430)) {
        qFatal("The effect did not preserve clipping and blending");
    }
    GLFramebuffer::popFramebuffer();
}
