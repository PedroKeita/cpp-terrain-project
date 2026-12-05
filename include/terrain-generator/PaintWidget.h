/**
 * @file PaintWidget.h
 * @brief Drawing canvas with one mask per semantic brush (ridge, valley, ...).
 */

#ifndef PAINTWIDGET_H
#define PAINTWIDGET_H

#include "SketchLayers.h"

#include <QImage>
#include <QPoint>
#include <QWidget>
#include <array>

class PaintWidget : public QWidget {
    Q_OBJECT

public:
    explicit PaintWidget(QWidget* parent = nullptr);

    /// Returns every layer resampled to size x size, values in [0, 1].
    terrain::SketchLayers layers(int size) const;

    bool isEmpty() const;                       ///< True when nothing has been drawn
    void clear();                               ///< Erase all layers
    void setBrushSize(int size);                ///< Brush radius in pixels
    int brushSize() const { return m_brushSize; }
    void setBrush(terrain::BrushType brush);    ///< Select the active brush
    terrain::BrushType brush() const { return m_brush; }

    /// Display colour used for a brush (also used by toolbar buttons).
    static QColor brushColor(terrain::BrushType brush);

signals:
    /// Emitted when a stroke is finished or the canvas is cleared.
    void sketchChanged();

protected:
    void resizeEvent(QResizeEvent* e) override;
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    static constexpr int kLayerCount = 4;  ///< Ridge, Valley, Plateau, Water

    void paintStroke(const QPoint& from, const QPoint& to);
    void rebuildDisplay();

    std::array<QImage, kLayerCount> m_masks;  ///< White strokes on black, one per layer
    QImage m_display;                         ///< Composited coloured view
    QPoint m_lastPoint;
    bool m_drawing = false;
    int m_brushSize = 4;
    terrain::BrushType m_brush = terrain::BrushType::Ridge;

    PaintWidget(const PaintWidget&) = delete;
    PaintWidget& operator=(const PaintWidget&) = delete;
};

#endif // PAINTWIDGET_H
