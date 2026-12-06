/**
 * @file PaintWidget.h
 * @brief Drawing canvas with one mask per semantic brush (ridge, valley, ...).
 */

#ifndef PAINTWIDGET_H
#define PAINTWIDGET_H

#include "terrain-generator/life/Decorations.h"
#include "terrain-generator/generation/SketchLayers.h"

#include <QImage>
#include <QPoint>
#include <QWidget>
#include <array>
#include <vector>

class PaintWidget : public QWidget {
    Q_OBJECT

public:
    explicit PaintWidget(QWidget* parent = nullptr);

    /// Returns every terrain layer resampled to size x size, values in [0, 1].
    terrain::SketchLayers layers(int size) const;
    /// Flower density mask and animal stamps (positions normalised to [0, 1]).
    terrain::DecorRequest decorations(int size) const;

    bool isEmpty() const;                       ///< True when no terrain layer has been drawn
    void clear();                               ///< Erase all layers (undoable)
    void undo();                                ///< Revert the last stroke or clear
    void redo();                                ///< Re-apply the last undone action
    bool canUndo() const { return !m_undoStack.empty(); }
    bool canRedo() const { return !m_redoStack.empty(); }
    void setBrushSize(int size);                ///< Brush radius in pixels
    /// Theme colours for the empty canvas, its guide grid and hint text.
    void setCanvasColors(const QColor& paper, const QColor& grid, const QColor& hint);
    int brushSize() const { return m_brushSize; }
    void setBrush(terrain::BrushType brush);    ///< Select the active brush
    terrain::BrushType brush() const { return m_brush; }

    /// Display colour used for a brush (also used by toolbar buttons).
    static QColor brushColor(terrain::BrushType brush);

signals:
    /// Emitted when a terrain-shaping change is finished (stroke, clear, undo).
    void sketchChanged();
    /// Emitted when flowers or animals change; the terrain itself is unchanged.
    void decorChanged();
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
    static constexpr int kTerrainLayers = 4;  ///< Ridge, Valley, Plateau, Water
    static constexpr int kLayerCount = 5;     ///< Terrain layers + flowers
    using Masks = std::array<QImage, kLayerCount>;

    /// Everything the user drew; one undo step.
    struct Sketch {
        Masks masks;                               ///< White strokes on black, one per layer
        std::vector<terrain::AnimalStamp> animals;
    };

    void paintStroke(const QPoint& from, const QPoint& to);
    void eraseAnimals(const QPoint& at);
    void stampAnimal(const QPoint& at);
    void rebuildDisplay();
    void drawAnimals(QPainter& p) const;
    void pushHistory();                       ///< Snapshot the sketch before a change
    void restore(std::vector<Sketch>& from, std::vector<Sketch>& to);
    void finishChange(bool terrain, bool decor);  ///< Refresh view and notify listeners
    bool isDecorBrush() const;

    Sketch m_sketch;
    std::vector<Sketch> m_undoStack;          ///< QImage is implicitly shared: snapshots are cheap
    std::vector<Sketch> m_redoStack;
    QPoint m_cursor;                          ///< Last hover position for the brush outline
    bool m_cursorVisible = false;
    bool m_empty = true;
    QColor m_paper{Qt::white};
    QColor m_gridColor{236, 239, 243};
    QColor m_hintColor{150, 158, 170};
    QImage m_display;                         ///< Composited coloured view
    QPoint m_lastPoint;
    bool m_drawing = false;
    int m_brushSize = 4;
    terrain::BrushType m_brush = terrain::BrushType::Ridge;

    PaintWidget(const PaintWidget&) = delete;
    PaintWidget& operator=(const PaintWidget&) = delete;
};

#endif // PAINTWIDGET_H
