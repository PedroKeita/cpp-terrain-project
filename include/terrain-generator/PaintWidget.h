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
#include <vector>

class PaintWidget : public QWidget {
    Q_OBJECT

public:
    explicit PaintWidget(QWidget* parent = nullptr);

    /// Returns every layer resampled to size x size, values in [0, 1].
    terrain::SketchLayers layers(int size) const;

    bool isEmpty() const;                       ///< True when nothing has been drawn
    void clear();                               ///< Erase all layers (undoable)
    void undo();                                ///< Revert the last stroke or clear
    void redo();                                ///< Re-apply the last undone action
    bool canUndo() const { return !m_undoStack.empty(); }
    bool canRedo() const { return !m_redoStack.empty(); }
    void setBrushSize(int size);                ///< Brush radius in pixels
    int brushSize() const { return m_brushSize; }
    void setBrush(terrain::BrushType brush);    ///< Select the active brush
    terrain::BrushType brush() const { return m_brush; }

    /// Display colour used for a brush (also used by toolbar buttons).
    static QColor brushColor(terrain::BrushType brush);

signals:
    /// Emitted when a stroke is finished or the canvas is cleared.
    void sketchChanged();
    /// Emitted whenever undo/redo availability may have changed.
    void historyChanged(bool canUndo, bool canRedo);
    /// Emitted when the brush size is changed from the canvas (Ctrl + wheel).
    void brushSizeRequested(int size);

protected:
    void resizeEvent(QResizeEvent* e) override;
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;
    void leaveEvent(QEvent* e) override;

private:
    static constexpr int kLayerCount = 4;  ///< Ridge, Valley, Plateau, Water
    using Masks = std::array<QImage, kLayerCount>;

    void paintStroke(const QPoint& from, const QPoint& to);
    void rebuildDisplay();
    void pushHistory();                       ///< Snapshot masks before a change
    void restore(std::vector<Masks>& from, std::vector<Masks>& to);
    void finishChange();                      ///< Refresh view and notify listeners

    Masks m_masks;                            ///< White strokes on black, one per layer
    std::vector<Masks> m_undoStack;           ///< QImage is implicitly shared: snapshots are cheap
    std::vector<Masks> m_redoStack;
    QPoint m_cursor;                          ///< Last hover position for the brush outline
    bool m_cursorVisible = false;
    bool m_empty = true;
    QImage m_display;                         ///< Composited coloured view
    QPoint m_lastPoint;
    bool m_drawing = false;
    int m_brushSize = 4;
    terrain::BrushType m_brush = terrain::BrushType::Ridge;

    PaintWidget(const PaintWidget&) = delete;
    PaintWidget& operator=(const PaintWidget&) = delete;
};

#endif // PAINTWIDGET_H
