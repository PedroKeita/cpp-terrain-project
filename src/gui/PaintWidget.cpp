/**
 * @file PaintWidget.cpp
 * @brief Layered sketch canvas: each brush writes into its own mask.
 */

#include "../../include/terrain-generator/PaintWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QResizeEvent>

using terrain::BrushType;

namespace {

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
    setCursor(Qt::CrossCursor);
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
    for (QImage& mask : m_masks) mask.fill(Qt::black);
    rebuildDisplay();
    update();
    emit sketchChanged();
}

void PaintWidget::setBrushSize(int size) { m_brushSize = size; }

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
        stroke(m_masks[layerIndex(m_brush)], Qt::white);
        stroke(m_display, brushColor(m_brush));  // fast incremental preview
    }
    update();
}

void PaintWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.drawImage(0, 0, m_display);
}

void PaintWidget::mousePressEvent(QMouseEvent* e) {
    m_lastPoint = e->pos();
    m_drawing = true;
    paintStroke(m_lastPoint, m_lastPoint);
}

void PaintWidget::mouseMoveEvent(QMouseEvent* e) {
    if (!m_drawing) return;
    paintStroke(m_lastPoint, e->pos());
    m_lastPoint = e->pos();
}

void PaintWidget::mouseReleaseEvent(QMouseEvent*) {
    if (!m_drawing) return;
    m_drawing = false;
    rebuildDisplay();  // restore correct layer ordering after the stroke
    update();
    emit sketchChanged();
}
