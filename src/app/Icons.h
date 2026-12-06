/**
 * @file Icons.h
 * @brief Small stroke icons (24x24 SVG) tinted at runtime.
 */

#ifndef ICONS_H
#define ICONS_H

#include <QColor>
#include <QIcon>
#include <QString>

namespace ui {

/// Renders the named icon in the given colour. Unknown names give an empty icon.
QIcon icon(const QString& name, const QColor& color, int size = 20);

} // namespace ui

#endif // ICONS_H
