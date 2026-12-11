// SPDX-License-Identifier: LGPL-3.0-only
#include "render/OverlayRenderer.h"

#include "config/Configs.h"

namespace minihud::render {

bool BaseOverlayRenderer::isEnabled() const { return config::Generic::OVERLAYS_RENDERING_TOGGLE.getBooleanValue(); }

nlohmann::json BaseOverlayRenderer::toJson() const {
    return {
        {"line_width",     mLineWidth    },
        {"render_through", mRenderThrough},
    };
}

void BaseOverlayRenderer::fromJson(nlohmann::json const& obj) {
    if (!obj.is_object()) return;
    mLineWidth     = obj.value("line_width", 1.f);
    mRenderThrough = obj.value("render_through", false);
}

} // namespace minihud::render
