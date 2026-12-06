/**
 * @file TerrainViewSculpt.cpp
 * @brief Sculpt mode of TerrainView: brush picking, hover ring and dab emission.
 */

#include "../../include/terrain-generator/TerrainView.h"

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

void TerrainView::setMaterialLayers(const Eigen::ArrayXXf& sand, const Eigen::ArrayXXf& water,
                                    const Eigen::ArrayXXf& lava) {
    m_materialRows = static_cast<int>(sand.rows());
    m_materialCols = static_cast<int>(sand.cols());
    m_materialTexels.resize(static_cast<std::size_t>(m_materialRows) * m_materialCols * 3);
    for (int r = 0; r < m_materialRows; ++r)
        for (int c = 0; c < m_materialCols; ++c) {
            float* t = &m_materialTexels[(static_cast<std::size_t>(r) * m_materialCols + c) * 3];
            t[0] = sand(r, c);
            t[1] = water(r, c);
            t[2] = lava(r, c);
        }
    m_materialsDirty = true;
    update();
}

void TerrainView::uploadMaterials() {
    m_materialsDirty = false;
    if (m_materialRows == 0) {
        m_materialTexture.reset();
        return;
    }
    if (!m_materialTexture || m_materialTexture->width() != m_materialCols ||
        m_materialTexture->height() != m_materialRows) {
        m_materialTexture = std::make_unique<QOpenGLTexture>(QOpenGLTexture::Target2D);
        m_materialTexture->setFormat(QOpenGLTexture::RGB32F);
        m_materialTexture->setSize(m_materialCols, m_materialRows);
        m_materialTexture->allocateStorage(QOpenGLTexture::RGB, QOpenGLTexture::Float32);
        m_materialTexture->setMinMagFilters(QOpenGLTexture::Linear, QOpenGLTexture::Linear);
        m_materialTexture->setWrapMode(QOpenGLTexture::ClampToEdge);
    }
    m_materialTexture->setData(QOpenGLTexture::RGB, QOpenGLTexture::Float32, m_materialTexels.data());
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
