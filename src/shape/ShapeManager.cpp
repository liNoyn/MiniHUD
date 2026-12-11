// SPDX-License-Identifier: LGPL-3.0-only
#include "shape/ShapeManager.h"

#include <algorithm>
#include <cmath>

#include "data/DataStorage.h"
#include "render/WorldRenderer.h"

namespace minihud::shape {

ShapeManager& ShapeManager::get() {
    static ShapeManager instance;
    return instance;
}

void ShapeManager::init() {
    if (mInit) return;
    mInit = true;
    render::WorldRenderer::get().addRendererProvider([this](std::vector<render::BaseOverlayRenderer*>& out) {
        for (auto const& s : mShapes) out.push_back(s.get());
    });
    data::DataStorage::get().registerSection(
        "shapes",
        [this] { return toJson(); },
        [this](nlohmann::json const& obj) { fromJson(obj); },
        [this] { clear(); }
    );
}

ShapeBase* ShapeManager::addShape(ShapeType type) {
    auto shape = createShape(type);
    if (!shape) return nullptr;
    render::OverlayContext const ctx = render::currentOverlayContext();
    // ShapeBase.onShapeInit(): place the shape at the camera entity
    if (ctx.player) shape->initAt(ctx.entityPos);
    ShapeBase* ptr = shape.get();
    mShapes.push_back(std::move(shape));
    mSelected = ptr;
    data::DataStorage::get().markWorldDataDirty();
    return ptr;
}

void ShapeManager::removeShape(ShapeBase* shape) {
    auto it = std::find_if(mShapes.begin(), mShapes.end(), [&](auto const& s) { return s.get() == shape; });
    if (it == mShapes.end()) return;
    if (mSelected == shape) mSelected = nullptr;
    render::WorldRenderer::get().forgetRenderer(shape);
    mShapes.erase(it);
    data::DataStorage::get().markWorldDataDirty();
}

void ShapeManager::clear() {
    for (auto const& s : mShapes) render::WorldRenderer::get().forgetRenderer(s.get());
    mShapes.clear();
    mSelected = nullptr;
}

nlohmann::json ShapeManager::toJson() const {
    nlohmann::json arr = nlohmann::json::array();
    for (auto const& s : mShapes) arr.push_back(s->toJson());
    nlohmann::json obj = {{"shapes", arr}};
    for (std::size_t i = 0; i < mShapes.size(); ++i) {
        if (mShapes[i].get() == mSelected) obj["selected"] = static_cast<int>(i);
    }
    return obj;
}

void ShapeManager::fromJson(nlohmann::json const& obj) {
    clear();
    if (!obj.is_object() || !obj.contains("shapes") || !obj["shapes"].is_array()) return;
    for (auto const& o : obj["shapes"]) {
        if (!o.is_object()) continue;
        auto type = shapeTypeFromId(o.value("type", std::string()));
        if (!type) continue;
        auto shape = createShape(*type);
        if (!shape) continue;
        shape->fromJson(o);
        mShapes.push_back(std::move(shape));
    }
    int const sel = obj.value("selected", -1);
    if (sel >= 0 && sel < static_cast<int>(mShapes.size())) mSelected = mShapes[static_cast<std::size_t>(sel)].get();
}

} // namespace minihud::shape
