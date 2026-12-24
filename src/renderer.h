// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "trail.h"
#include <memory>

namespace KWin
{

class GLFramebuffer;
class GLShader;
class GLTexture;
class Region;
class RenderTarget;
class RenderViewport;

class RibbonRenderer
{
public:
    RibbonRenderer();
    ~RibbonRenderer();
    bool valid() const;
    static Region damageFor(const WindTrail::Path &path, double thickness);
    void draw(const RenderTarget &target, const RenderViewport &viewport, const Region &damage,
              const WindTrail::Path &path, const WindTrail::Layers &layers, double width, double opacity);

private:
    std::unique_ptr<GLShader> m_shader;
    std::unique_ptr<GLTexture> m_texture;
    std::unique_ptr<GLFramebuffer> m_framebuffer;
};

} // namespace KWin
