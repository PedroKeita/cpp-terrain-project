/**
 * @file TerrainViewSculpt.cpp
 * @brief Sculpt mode of TerrainView: brush picking, hover ring and dab emission.
 */

#include "view/TerrainView.h"

#include <QVector4D>
#include <algorithm>

namespace {

// Per dab (~30 dabs per second while the button is held)
constexpr double kRaisePerDab = 0.8;     ///< Height units at the brush centre
constexpr double kSmoothPerDab = 0.5;    ///< Blend towards the local mean
constexpr double kFlattenPerDab = 0.3;   ///< Blend towards the stroke's start height
constexpr double kMinRadius = 2.0;       ///< Cells

double strengthFor(terrain::SculptTool tool) {
    switch (tool) {
    case terrain::SculptTool::Raise:
    case terrain::SculptTool::Lower:   return kRaisePerDab;
    case terrain::SculptTool::Smooth:  return kSmoothPerDab;
    case terrain::SculptTool::Flatten: return kFlattenPerDab;
    }
    return 0.0;
}

} // namespace

void TerrainView::setSculptMode(bool on) {
    if (on == m_sculpting || (on && !hasTerrain())) {
        emit sculptModeChanged(m_sculpting);
        return;
    }
    if (on && m_walking) setWalkMode(false);
    m_sculpting = on;
    m_sculptHeld = false;
    m_sculptTimer.stop();
    m_brushHit.reset();
    setMouseTracking(on);
    setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor);
    setToolTip(on ? "Left-drag: sculpt or pour | Shift: dig / remove | Ctrl: smooth | Right-drag: orbit | Middle-drag: pan"
                  : "Left-drag: orbit | Right-drag: pan | Wheel: zoom | Double-click: reset view | F: walk");
    emit sculptModeChanged(on);
    update();
}

void TerrainView::setMaterialLayers(const terrain::MaterialSimulation::Snapshot& frame) {
    m_materialRows = static_cast<int>(frame.sand.rows());
    m_materialCols = static_cast<int>(frame.sand.cols());
    const std::size_t cells = static_cast<std::size_t>(m_materialRows) * m_materialCols;
    const Eigen::ArrayXXf* packs[2][4] = {{&frame.sand, &frame.water, &frame.lava, &frame.ice},
                                          {&frame.glass, &frame.ash, &frame.fire, &frame.steam}};
    for (int t = 0; t < 2; ++t) {
        std::vector<float>& texels = m_materialTexels[t];
        texels.resize(cells * 4);
        for (int r = 0; r < m_materialRows; ++r)
            for (int c = 0; c < m_materialCols; ++c) {
                float* px = &texels[(static_cast<std::size_t>(r) * m_materialCols + c) * 4];
                for (int k = 0; k < 4; ++k) px[k] = (*packs[t][k])(r, c);
            }
    }
    m_materialsDirty = true;
    update();
}

void TerrainView::clearMaterialLayers() {
    m_materialRows = m_materialCols = 0;
    m_materialsDirty = true;
    update();
}

void TerrainView::uploadMaterials() {
    m_materialsDirty = false;
    for (int t = 0; t < 2; ++t) {
        std::unique_ptr<QOpenGLTexture>& tex = m_materialTextures[t];
        if (m_materialRows == 0) {
            tex.reset();
            continue;
        }
        if (!tex || tex->width() != m_materialCols || tex->height() != m_materialRows) {
            tex = std::make_unique<QOpenGLTexture>(QOpenGLTexture::Target2D);
            tex->setFormat(QOpenGLTexture::RGBA32F);
            tex->setSize(m_materialCols, m_materialRows);
            tex->allocateStorage(QOpenGLTexture::RGBA, QOpenGLTexture::Float32);
            tex->setMinMagFilters(QOpenGLTexture::Linear, QOpenGLTexture::Linear);
            tex->setWrapMode(QOpenGLTexture::ClampToEdge);
        }
        tex->setData(QOpenGLTexture::RGBA, QOpenGLTexture::Float32, m_materialTexels[t].data());
    }
}

void TerrainView::setSculptRadius(double cells) {
    m_sculptRadius = std::max(cells, kMinRadius);
    update();
}

std::optional<Eigen::Vector3f> TerrainView::pickTerrain(const QPoint& pos) const {
    if (!m_hasMesh || width() <= 0 || height() <= 0) return std::nullopt;
    const QMatrix4x4 inverse = viewProjection().inverted();
    const float x = 2.0f * pos.x() / width() - 1.0f;
    const float y = 1.0f - 2.0f * pos.y() / height();
    const QVector4D nearH = inverse * QVector4D(x, y, -1.0f, 1.0f);
    const QVector4D farH = inverse * QVector4D(x, y, 1.0f, 1.0f);
    const QVector3D nearP = nearH.toVector3DAffine(), farP = farH.toVector3DAffine();
    const QVector3D dir = farP - nearP;
    return terrain::raycastHeightField(m_field, {nearP.x(), nearP.y(), nearP.z()}, {dir.x(), dir.y(), dir.z()});
}

void TerrainView::updateBrushHover(const QPoint& pos) {
    m_brushHit = pickTerrain(pos);
    update();
}

void TerrainView::leaveEvent(QEvent* e) {
    if (m_sculpting && !m_sculptHeld) {
        m_brushHit.reset();
        update();
    }
    QOpenGLWidget::leaveEvent(e);
}

void TerrainView::sculptTick() {
    // The surface moves under the cursor while sculpting: pick again every dab
    m_brushHit = pickTerrain(m_lastMouse);
    if (!m_brushHit) return;
    const Eigen::Vector2d cell = terrain::worldToGrid(m_field, m_brushHit->x(), m_brushHit->y());
    if (m_materialBrush) {
        emit materialDab(*m_materialBrush, cell.y(), cell.x(), m_sculptRadius, m_removeMaterial);
        return;
    }
    terrain::SculptDab dab;
    dab.tool = m_strokeTool;
    dab.col = cell.x();
    dab.row = cell.y();
    dab.radius = m_sculptRadius;
    dab.strength = strengthFor(m_strokeTool);
    dab.target = m_flattenTarget;
    emit sculptDab(dab);
}
