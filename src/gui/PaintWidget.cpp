/**
 * @file PaintWidget.cpp
 * @brief Layered sketch canvas: each brush writes into its own mask.
 */

#include "../../include/terrain-generator/PaintWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QResizeEvent>
#include <QWheelEvent>
#include <algorithm>

using terrain::BrushType;

namespace {

constexpr std::size_t kMaxHistory = 60;   ///< Undo steps kept in memory
constexpr int kGridSpacing = 40;          ///< Canvas guide grid in pixels
constexpr int kMaxBrush = 40;
const QColor kGridColor(236, 239, 243);
const QColor kHintColor(150, 158, 170);

/// Draw order on screen: lower layers first so water/valleys stay visible.
constexpr std::array<BrushType, 4> kLayerOrder = {
    BrushType::Plateau, BrushType::Ridge, BrushType::Valley, BrushType::Water};

int layerIndex(BrushType b) {
    switch (b) {
    case BrushType::Ridge:   return 0;
    case BrushType::Valley:  return 1;
    case BrushType::Plateau: return 2;
    case BrushType::Water:   return 3;
    case BrushType::Eraser:  break;
    }
    return -1;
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

} // namespace

PaintWidget::PaintWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(400, 300);
    setCursor(Qt::BlankCursor);  // the brush outline replaces the arrow
    setMouseTracking(true);
}

QColor PaintWidget::brushColor(BrushType b) {
    switch (b) {
    case BrushType::Ridge:   return QColor("#5d4037");
    case BrushType::Valley:  return QColor("#29b6f6");
    case BrushType::Plateau: return QColor("#ffb74d");
    case BrushType::Water:   return QColor("#1565c0");
    case BrushType::Eraser:  break;
    }
    return QColor(Qt::white);
}

terrain::SketchLayers PaintWidget::layers(int size) const {
    return {maskToMatrix(m_masks[layerIndex(BrushType::Ridge)], size),
            maskToMatrix(m_masks[layerIndex(BrushType::Valley)], size),
            maskToMatrix(m_masks[layerIndex(BrushType::Plateau)], size),
            maskToMatrix(m_masks[layerIndex(BrushType::Water)], size)};
}

bool PaintWidget::isEmpty() const {
    for (const QImage& mask : m_masks) {
        for (int y = 0; y < mask.height(); ++y) {
            const auto* line = reinterpret_cast<const QRgb*>(mask.constScanLine(y));
            for (int x = 0; x < mask.width(); ++x)
                if (qRed(line[x]) > 0) return false;
        }
    }
    return true;
}

void PaintWidget::clear() {
    if (m_empty) return;
    pushHistory();
    for (QImage& mask : m_masks) mask.fill(Qt::black);
    finishChange();
}

void PaintWidget::undo() { restore(m_undoStack, m_redoStack); }

void PaintWidget::redo() { restore(m_redoStack, m_undoStack); }

void PaintWidget::pushHistory() {
    m_undoStack.push_back(m_masks);
    if (m_undoStack.size() > kMaxHistory) m_undoStack.erase(m_undoStack.begin());
    m_redoStack.clear();
}

void PaintWidget::restore(std::vector<Masks>& from, std::vector<Masks>& to) {
    if (from.empty() || m_drawing) return;
    to.push_back(m_masks);
    Masks snapshot = from.back();
    from.pop_back();
    // Snapshots may predate a resize: bring them to the current canvas size
    for (QImage& mask : snapshot)
        if (mask.size() != size()) mask = mask.scaled(size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_masks = snapshot;
    finishChange();
}

void PaintWidget::finishChange() {
    m_empty = isEmpty();
    rebuildDisplay();
    update();
    emit historyChanged(canUndo(), canRedo());
    emit sketchChanged();
}

void PaintWidget::setBrushSize(int size) {
    m_brushSize = size;
    update();
}

void PaintWidget::setBrush(BrushType brush) { m_brush = brush; }

void PaintWidget::resizeEvent(QResizeEvent* e) {
    for (QImage& mask : m_masks) {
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
    if (m_masks[0].isNull()) return;
    m_display = QImage(m_masks[0].size(), QImage::Format_RGB32);
    m_display.fill(Qt::white);
    {
        QPainter grid(&m_display);
        grid.setPen(kGridColor);
        for (int x = kGridSpacing; x < m_display.width(); x += kGridSpacing)
            grid.drawLine(x, 0, x, m_display.height());
        for (int y = kGridSpacing; y < m_display.height(); y += kGridSpacing)
            grid.drawLine(0, y, m_display.width(), y);
    }

    // Alpha-blend each layer colour using its mask value as coverage
    for (BrushType b : kLayerOrder) {
        const QImage& mask = m_masks[layerIndex(b)];
        const QColor c = brushColor(b);
        for (int y = 0; y < m_display.height(); ++y) {
            const auto* src = reinterpret_cast<const QRgb*>(mask.constScanLine(y));
            auto* dst = reinterpret_cast<QRgb*>(m_display.scanLine(y));
            for (int x = 0; x < m_display.width(); ++x) {
                const int a = qRed(src[x]);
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

    if (m_brush == BrushType::Eraser) {
        for (QImage& mask : m_masks) stroke(mask, Qt::black);
        rebuildDisplay();
    } else {
        // Last stroke wins: painting a brush removes the other layers underneath,
        // so the canvas and the generated terrain agree on what is on top.
        const int active = layerIndex(m_brush);
        for (int i = 0; i < kLayerCount; ++i)
            if (i != active) stroke(m_masks[i], Qt::black);
        stroke(m_masks[active], Qt::white);
        stroke(m_display, brushColor(m_brush));  // fast incremental preview
    }
    update();
}

void PaintWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.drawImage(0, 0, m_display);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (m_empty && !m_drawing) {
        p.setPen(kHintColor);
        QFont f = font();
        f.setPointSize(f.pointSize() + 2);
        p.setFont(f);
        p.drawText(rect(), Qt::AlignCenter,
                   "Draw ridges, rivers, plateaus and lakes\n"
                   "1-5: brushes   [ ]: size   Ctrl+Z / Ctrl+Y: undo / redo");
    }
    if (m_cursorVisible) {
        const QColor c = m_brush == BrushType::Eraser ? QColor(Qt::black) : brushColor(m_brush);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, 200), 3));
        p.drawEllipse(QPointF(m_cursor), m_brushSize, m_brushSize);
        p.setPen(QPen(c, 1.5, m_brush == BrushType::Eraser ? Qt::DashLine : Qt::SolidLine));
        p.drawEllipse(QPointF(m_cursor), m_brushSize, m_brushSize);
    }
}

void PaintWidget::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    pushHistory();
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
    const int r = m_brushSize + 4;
    update(QRect(old, old).adjusted(-r, -r, r, r));
    update(QRect(m_cursor, m_cursor).adjusted(-r, -r, r, r));
}

void PaintWidget::mouseReleaseEvent(QMouseEvent* e) {
    if (!m_drawing || e->button() != Qt::LeftButton) return;
    m_drawing = false;
    finishChange();  // also restores correct layer ordering after the stroke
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
