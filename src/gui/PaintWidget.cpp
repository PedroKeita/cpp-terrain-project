/**
 * @file PaintWidget.cpp
 * @brief Layered sketch canvas: each brush writes into its own mask; animals are stamps.
 */

#include "../../include/terrain-generator/PaintWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QResizeEvent>
#include <QWheelEvent>
#include <algorithm>

using terrain::BrushType;
using terrain::DecorKind;

namespace {

constexpr std::size_t kMaxHistory = 60;   ///< Undo steps kept in memory
constexpr int kGridSpacing = 40;          ///< Canvas guide grid in pixels
constexpr int kMaxBrush = 40;
constexpr int kAnimalIconPx = 22;
constexpr int kFlowerAlpha = 150;         ///< Flowers are an overlay: terrain stays visible

/// Draw order on screen. Terrain layers no longer overlap (last stroke wins).
constexpr std::array<BrushType, 5> kLayerOrder = {
    BrushType::Plateau, BrushType::Ridge, BrushType::Valley, BrushType::Water, BrushType::Flowers};

int layerIndex(BrushType b) {
    switch (b) {
    case BrushType::Ridge:   return 0;
    case BrushType::Valley:  return 1;
    case BrushType::Plateau: return 2;
    case BrushType::Water:   return 3;
    case BrushType::Flowers: return 4;
    default:                 return -1;
    }
}

QImage blankMask(const QSize& size) {
    QImage img(size, QImage::Format_RGB32);
    img.fill(Qt::black);
    return img;
}

Eigen::MatrixXd maskToMatrix(const QImage& mask, int size) {
    const QImage small = mask.scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    Eigen::MatrixXd m(size, size);
    for (int y = 0; y < size; ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(small.constScanLine(y));
        for (int x = 0; x < size; ++x) m(y, x) = qRed(line[x]) / 255.0;
    }
    return m;
}

bool maskHasInk(const QImage& mask) {
    for (int y = 0; y < mask.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(mask.constScanLine(y));
        for (int x = 0; x < mask.width(); ++x)
            if (qRed(line[x]) > 0) return true;
    }
    return false;
}

QString animalIcon(DecorKind kind) {
    static const char32_t sheep[] = {0x1F411, 0};
    static const char32_t deer[] = {0x1F98C, 0};
    return QString::fromUcs4(kind == DecorKind::Deer ? deer : sheep);
}

} // namespace

PaintWidget::PaintWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(400, 300);
    setCursor(Qt::BlankCursor);  // the brush outline replaces the arrow
    setMouseTracking(true);
}

QColor PaintWidget::brushColor(BrushType b) {
    switch (b) {
    case BrushType::Ridge:   return QColor("#a1785c");
    case BrushType::Valley:  return QColor("#29b6f6");
    case BrushType::Plateau: return QColor("#ffb74d");
    case BrushType::Water:   return QColor("#1565c0");
    case BrushType::Flowers: return QColor("#ec407a");
    case BrushType::Sheep:   return QColor("#e0e0e0");
    case BrushType::Deer:    return QColor("#8d6e63");
    case BrushType::Eraser:  break;
    }
    return QColor(Qt::white);
}

terrain::SketchLayers PaintWidget::layers(int size) const {
    const Masks& m = m_sketch.masks;
    return {maskToMatrix(m[layerIndex(BrushType::Ridge)], size),
            maskToMatrix(m[layerIndex(BrushType::Valley)], size),
            maskToMatrix(m[layerIndex(BrushType::Plateau)], size),
            maskToMatrix(m[layerIndex(BrushType::Water)], size)};
}

terrain::DecorRequest PaintWidget::decorations(int size) const {
    return {maskToMatrix(m_sketch.masks[layerIndex(BrushType::Flowers)], size), m_sketch.animals};
}

bool PaintWidget::isEmpty() const {
    for (int i = 0; i < kTerrainLayers; ++i)
        if (maskHasInk(m_sketch.masks[i])) return false;
    return true;
}

bool PaintWidget::isDecorBrush() const {
    return m_brush == BrushType::Flowers || m_brush == BrushType::Sheep || m_brush == BrushType::Deer;
}

void PaintWidget::clear() {
    if (m_empty) return;
    pushHistory();
    for (QImage& mask : m_sketch.masks) mask.fill(Qt::black);
    m_sketch.animals.clear();
    finishChange(true, true);
}

void PaintWidget::undo() { restore(m_undoStack, m_redoStack); }

void PaintWidget::redo() { restore(m_redoStack, m_undoStack); }

void PaintWidget::pushHistory() {
    m_undoStack.push_back(m_sketch);
    if (m_undoStack.size() > kMaxHistory) m_undoStack.erase(m_undoStack.begin());
    m_redoStack.clear();
}

void PaintWidget::restore(std::vector<Sketch>& from, std::vector<Sketch>& to) {
    if (from.empty() || m_drawing) return;
    to.push_back(m_sketch);
    Sketch snapshot = from.back();
    from.pop_back();
    // Snapshots may predate a resize: bring them to the current canvas size
    for (QImage& mask : snapshot.masks)
        if (mask.size() != size()) mask = mask.scaled(size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_sketch = snapshot;
    finishChange(true, true);
}

void PaintWidget::finishChange(bool terrain, bool decor) {
    m_empty = isEmpty() && !maskHasInk(m_sketch.masks[layerIndex(BrushType::Flowers)]) &&
              m_sketch.animals.empty();
    rebuildDisplay();
    update();
    emit historyChanged(canUndo(), canRedo());
    if (terrain) emit sketchChanged();
    if (decor) emit decorChanged();
}

void PaintWidget::setCanvasColors(const QColor& paper, const QColor& grid, const QColor& hint) {
    m_paper = paper;
    m_gridColor = grid;
    m_hintColor = hint;
    rebuildDisplay();
    update();
}

void PaintWidget::setBrushSize(int size) {
    m_brushSize = size;
    update();
}

void PaintWidget::setBrush(BrushType brush) {
    m_brush = brush;
    update();
}

void PaintWidget::resizeEvent(QResizeEvent* e) {
    for (QImage& mask : m_sketch.masks) {
        QImage resized = blankMask(e->size());
        if (!mask.isNull()) {
            QPainter p(&resized);
            p.drawImage(resized.rect(), mask.scaled(e->size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        }
        mask = resized;
    }
    rebuildDisplay();
    QWidget::resizeEvent(e);
}

void PaintWidget::rebuildDisplay() {
    if (m_sketch.masks[0].isNull()) return;
    m_display = QImage(m_sketch.masks[0].size(), QImage::Format_RGB32);
    m_display.fill(m_paper);
    {
        QPainter grid(&m_display);
        grid.setPen(m_gridColor);
        for (int x = kGridSpacing; x < m_display.width(); x += kGridSpacing)
            grid.drawLine(x, 0, x, m_display.height());
        for (int y = kGridSpacing; y < m_display.height(); y += kGridSpacing)
            grid.drawLine(0, y, m_display.width(), y);
    }

    // Alpha-blend each layer colour using its mask value as coverage
    for (BrushType b : kLayerOrder) {
        const QImage& mask = m_sketch.masks[layerIndex(b)];
        const QColor c = brushColor(b);
        const int maxAlpha = b == BrushType::Flowers ? kFlowerAlpha : 255;
        for (int y = 0; y < m_display.height(); ++y) {
            const auto* src = reinterpret_cast<const QRgb*>(mask.constScanLine(y));
            auto* dst = reinterpret_cast<QRgb*>(m_display.scanLine(y));
            for (int x = 0; x < m_display.width(); ++x) {
                const int a = qRed(src[x]) * maxAlpha / 255;
                if (a == 0) continue;
                auto mix = [a](int from, int to) { return (from * (255 - a) + to * a) / 255; };
                dst[x] = qRgb(mix(qRed(dst[x]), c.red()),
                              mix(qGreen(dst[x]), c.green()),
                              mix(qBlue(dst[x]), c.blue()));
            }
        }
    }
}

void PaintWidget::paintStroke(const QPoint& from, const QPoint& to) {
    const QPen pen(Qt::white, m_brushSize * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    auto stroke = [&](QImage& target, const QColor& color) {
        QPainter p(&target);
        p.setRenderHint(QPainter::Antialiasing, true);
        QPen coloured = pen;
        coloured.setColor(color);
        p.setPen(coloured);
        if (from == to) {
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawEllipse(to, m_brushSize, m_brushSize);
        } else {
            p.drawLine(from, to);
        }
    };

    Masks& masks = m_sketch.masks;
    if (m_brush == BrushType::Eraser) {
        for (QImage& mask : masks) stroke(mask, Qt::black);
        eraseAnimals(to);
        rebuildDisplay();
    } else if (m_brush == BrushType::Flowers) {
        stroke(masks[layerIndex(BrushType::Flowers)], Qt::white);
        rebuildDisplay();  // flowers are translucent: composite properly
    } else {
        // Last stroke wins: painting a terrain brush removes the other terrain
        // layers underneath, so the canvas and the 3D terrain agree.
        const int active = layerIndex(m_brush);
        for (int i = 0; i < kTerrainLayers; ++i)
            if (i != active) stroke(masks[i], Qt::black);
        stroke(masks[active], Qt::white);
        stroke(m_display, brushColor(m_brush));  // fast incremental preview
    }
    update();
}

void PaintWidget::eraseAnimals(const QPoint& at) {
    auto& animals = m_sketch.animals;
    const double r = m_brushSize + kAnimalIconPx / 2.0;
    animals.erase(std::remove_if(animals.begin(), animals.end(),
                                 [&](const terrain::AnimalStamp& a) {
                                     const double dx = a.u * width() - at.x(), dy = a.v * height() - at.y();
                                     return dx * dx + dy * dy <= r * r;
                                 }),
                  animals.end());
}

void PaintWidget::stampAnimal(const QPoint& at) {
    const DecorKind kind = m_brush == BrushType::Deer ? DecorKind::Deer : DecorKind::Sheep;
    m_sketch.animals.push_back({kind, std::clamp(at.x() / static_cast<double>(width()), 0.0, 1.0),
                                std::clamp(at.y() / static_cast<double>(height()), 0.0, 1.0)});
}

void PaintWidget::drawAnimals(QPainter& p) const {
    QFont f = font();
    f.setPixelSize(kAnimalIconPx);
    p.setFont(f);
    p.setPen(m_hintColor);
    for (const terrain::AnimalStamp& a : m_sketch.animals) {
        const QPointF c(a.u * width(), a.v * height());
        p.drawText(QRectF(c.x() - kAnimalIconPx, c.y() - kAnimalIconPx, 2 * kAnimalIconPx, 2 * kAnimalIconPx),
                   Qt::AlignCenter, animalIcon(a.kind));
    }
}

void PaintWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.drawImage(0, 0, m_display);
    p.setRenderHint(QPainter::Antialiasing, true);
    drawAnimals(p);

    if (m_empty && !m_drawing) {
        p.setPen(m_hintColor);
        QFont f = font();
        f.setPixelSize(14);  // the style sheet sizes fonts in pixels: pointSize() would be -1
        p.setFont(f);
        p.drawText(rect(), Qt::AlignCenter,
                   "Draw ridges, rivers, plateaus and lakes, then add flowers and animals\n"
                   "1-8: brushes   [ ]: size   Ctrl+Z / Ctrl+Y: undo / redo");
    }
    if (!m_cursorVisible) return;
    if (m_brush == BrushType::Sheep || m_brush == BrushType::Deer) {
        p.setOpacity(0.6);
        QFont f = font();
        f.setPixelSize(kAnimalIconPx);
        p.setFont(f);
        p.drawText(QRectF(m_cursor.x() - kAnimalIconPx, m_cursor.y() - kAnimalIconPx, 2 * kAnimalIconPx,
                          2 * kAnimalIconPx), Qt::AlignCenter,
                   animalIcon(m_brush == BrushType::Deer ? DecorKind::Deer : DecorKind::Sheep));
        return;
    }
    const QColor c = m_brush == BrushType::Eraser ? m_hintColor : brushColor(m_brush);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 200), 3));
    p.drawEllipse(QPointF(m_cursor), m_brushSize, m_brushSize);
    p.setPen(QPen(c, 1.5, m_brush == BrushType::Eraser ? Qt::DashLine : Qt::SolidLine));
    p.drawEllipse(QPointF(m_cursor), m_brushSize, m_brushSize);
}

void PaintWidget::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    pushHistory();
    if (m_brush == BrushType::Sheep || m_brush == BrushType::Deer) {
        stampAnimal(e->pos());
        finishChange(false, true);
        return;
    }
    m_lastPoint = e->pos();
    m_drawing = true;
    paintStroke(m_lastPoint, m_lastPoint);
}

void PaintWidget::mouseMoveEvent(QMouseEvent* e) {
    const QPoint old = m_cursor;
    m_cursor = e->pos();
    m_cursorVisible = true;
    if (m_drawing) {
        paintStroke(m_lastPoint, e->pos());
        m_lastPoint = e->pos();
        return;  // paintStroke already repaints
    }
    const int r = std::max(m_brushSize, kAnimalIconPx) + 4;
    update(QRect(old, old).adjusted(-r, -r, r, r));
    update(QRect(m_cursor, m_cursor).adjusted(-r, -r, r, r));
}

void PaintWidget::mouseReleaseEvent(QMouseEvent* e) {
    if (!m_drawing || e->button() != Qt::LeftButton) return;
    m_drawing = false;
    const bool eraser = m_brush == BrushType::Eraser;
    finishChange(!isDecorBrush() || eraser, isDecorBrush() || eraser);
}

void PaintWidget::wheelEvent(QWheelEvent* e) {
    if (!(e->modifiers() & Qt::ControlModifier)) {
        QWidget::wheelEvent(e);
        return;
    }
    const int step = e->angleDelta().y() > 0 ? 1 : -1;
    const int next = std::clamp(m_brushSize + step * std::max(1, m_brushSize / 8), 1, kMaxBrush);
    emit brushSizeRequested(next);
    update();
    e->accept();
}

void PaintWidget::leaveEvent(QEvent* e) {
    m_cursorVisible = false;
    update();
    QWidget::leaveEvent(e);
}
