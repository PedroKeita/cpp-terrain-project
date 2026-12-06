/**
 * @file Theme.h
 * @brief Dark and light colour palettes and the application style sheet built from them.
 */

#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QString>

namespace ui {

struct Theme {
    bool dark = true;
    QColor window;      ///< Application background
    QColor surface;     ///< Bars and cards
    QColor surfaceAlt;  ///< Hover, inputs, grooves
    QColor border;
    QColor text;
    QColor textMuted;
    QColor accent;
    QColor accentSoft;  ///< Selected tool background
    QColor danger;
    QColor canvasPaper; ///< Sketch background
    QColor canvasGrid;
    QColor canvasHint;
};

Theme darkTheme();
Theme lightTheme();

/// Qt style sheet for the whole window.
QString styleSheet(const Theme& theme);

} // namespace ui

#endif // THEME_H
