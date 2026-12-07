/**
 * @file Icons.cpp
 * @brief Icon set drawn for this app; stroke-based so it tints cleanly in both themes.
 */

#include "app/Icons.h"

#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

namespace ui {
namespace {

const QHash<QString, QString>& iconPaths() {
    static const QHash<QString, QString> paths = {
        {"ridge", R"(<path d="M2.5 20 9 8l4 6.5 2.5-4L21.5 20Z"/><path d="m7.4 11 1.6 1.5 1.4-1.3"/>)"},
        {"valley",
         R"(<path d="M2 7c2.5-2 4.5-2 7 0s4.5 2 7 0 3.5-1.5 6 0"/><path d="M2 12c2.5-2 4.5-2 7 0s4.5 2 7 0 3.5-1.5 6 0"/><path d="M2 17c2.5-2 4.5-2 7 0s4.5 2 7 0 3.5-1.5 6 0"/>)"},
        {"plateau", R"(<path d="M2 20h20"/><path d="M4 20 7.5 9h9L20 20"/><path d="M7.5 9h9"/>)"},
        {"water",
         R"(<path d="M12 2.8s6.5 6.8 6.5 11.4a6.5 6.5 0 0 1-13 0C5.5 9.6 12 2.8 12 2.8z"/><path d="M9 15a3 3 0 0 0 3 3"/>)"},
        {"eraser",
         R"(<path d="m7 20-4-4a2 2 0 0 1 0-2.8l9.6-9.6a2 2 0 0 1 2.8 0l5.4 5.4a2 2 0 0 1 0 2.8L13 20Z"/><path d="M21 20H7"/><path d="m5.5 11.5 6.5 6.5"/>)"},
        {"flowers",
         R"(<circle cx="12" cy="8.5" r="2"/><path d="M12 6.5a2.2 2.2 0 1 1 0-4.3 2.2 2.2 0 1 1 0 4.3M14 8.5a2.2 2.2 0 1 1 4.2 0 2.2 2.2 0 1 1-4.2 0M12 10.5a2.2 2.2 0 1 1 0 4.3 2.2 2.2 0 1 1 0-4.3M10 8.5a2.2 2.2 0 1 1-4.2 0 2.2 2.2 0 1 1 4.2 0"/><path d="M12 14.8V22M12 19c-1.5-2-3.5-2.4-5-1.8 1 1.8 3 2.4 5 1.8z"/>)"},
        {"sheep",
         R"(<path d="M6.5 16a3 3 0 0 1-.6-5.9 3.4 3.4 0 0 1 6.4-1.8 3 3 0 0 1 4.6 1.6 2.6 2.6 0 0 1-.4 6.1Z"/><path d="M8 16v4M15 16v4"/><path d="M17 9.5c.5-1.6 2-2.4 3.5-1.8.6 1.5-.3 3.3-2 3.6"/>)"},
        {"deer",
         R"(<path d="M9 12h6l-.8 5.5c-.3 2-1.2 3.5-2.2 3.5s-1.9-1.5-2.2-3.5Z"/><path d="M9 12 5 5M6.5 7.7 3.5 7M5 5V2.5M15 12l4-7M17.5 7.7l3-.7M19 5V2.5"/>)"},
        {"undo", R"(<path d="M9 14 4 9l5-5"/><path d="M4 9h10.5a5.5 5.5 0 0 1 0 11H11"/>)"},
        {"redo", R"(<path d="m15 14 5-5-5-5"/><path d="M20 9H9.5a5.5 5.5 0 0 0 0 11H13"/>)"},
        {"dice",
         R"(<rect x="3.5" y="3.5" width="17" height="17" rx="3.5"/><circle cx="8.5" cy="8.5" r="1" fill="currentColor"/><circle cx="15.5" cy="15.5" r="1" fill="currentColor"/><circle cx="12" cy="12" r="1" fill="currentColor"/><circle cx="15.5" cy="8.5" r="1" fill="currentColor"/><circle cx="8.5" cy="15.5" r="1" fill="currentColor"/>)"},
        {"sun",
         R"(<circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4"/>)"},
        {"moon", R"(<path d="M20.5 13.2A8.5 8.5 0 1 1 10.8 3.5a6.6 6.6 0 0 0 9.7 9.7z"/>)"},
        {"export", R"(<path d="M12 3v12M7 10l5 5 5-5"/><path d="M4 17v2a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-2"/>)"},
        {"play", R"(<path d="M7 4.5v15l12.5-7.5z" fill="currentColor"/>)"},
        {"trash",
         R"(<path d="M3.5 6h17M9 6V4h6v2M5.5 6l1 14a1.5 1.5 0 0 0 1.5 1.5h8a1.5 1.5 0 0 0 1.5-1.5l1-14"/><path d="M10 10.5v6M14 10.5v6"/>)"},
        {"recenter",
         R"(<circle cx="12" cy="12" r="3"/><path d="M12 2.5v4M12 17.5v4M2.5 12h4M17.5 12h4"/><circle cx="12" cy="12" r="7.5"/>)"},
        {"walk",
         R"(<circle cx="13.5" cy="4" r="2"/><path d="m9 21 2.5-7 2.5 2.5V21M8 11l3-4 3.5 2.5 3 1M11 7l-.5 6.5"/>)"},
        {"leaf",
         R"(<path d="M11 20A7 7 0 0 1 4 13c0-6.5 6-9.5 16-10-1 10.5-4 17-9 17z"/><path d="M4 21c3.5-6 7.5-9 12-11"/>)"},
        {"brush", R"(<circle cx="12" cy="12" r="3.5"/><circle cx="12" cy="12" r="8.5" stroke-dasharray="2.5 2.5"/>)"},
        {"sculpt", R"(<path d="M3 20c3-1 5-4 7.5-4S15 19 21 17"/><path d="m14.5 3.5 3 3-6.5 6.5-3.5.5.5-3.5Z"/>)"},
        {"raise", R"(<path d="M3 20c3.5 0 5-6 9-6s5.5 6 9 6"/><path d="M12 11V3M8.5 6.5 12 3l3.5 3.5"/>)"},
        {"lower", R"(<path d="M3 13c3.5 0 5 6 9 6s5.5-6 9-6"/><path d="M12 3v9M8.5 8.5 12 12l3.5-3.5"/>)"},
        {"smooth",
         R"(<path d="M3 15c2-3 3-3 4.5-1S10 17 12 14s3-4 4.5-2 2.5 3 4.5 1"/><path d="M3 20h18" stroke-dasharray="2 2"/>)"},
        {"flatten",
         R"(<path d="M3 17c2 0 2.5-3 4.5-3h9c2 0 2.5 3 4.5 3"/><path d="M7.5 14h9"/><path d="M12 4v6M9.5 7.5 12 10l2.5-2.5"/>)"},
        {"sand",
         R"(<path d="M3 20c2-5 4.5-8 9-8s7 3 9 8Z"/><circle cx="12" cy="5" r=".9" fill="currentColor"/><circle cx="9" cy="8" r=".9" fill="currentColor"/><circle cx="15" cy="8" r=".9" fill="currentColor"/>)"},
        {"lava",
         R"(<path d="M12 2.5c1.5 3 4.5 4.5 4.5 8.5a4.5 4.5 0 0 1-9 0c0-1.8.8-3 1.8-4 .2 1.5 1 2.3 1.8 2.5-.5-2.5.2-5 .9-7z"/><path d="M3 21c2.5-1.5 4-1.5 6 0s4 1.5 6 0 3.5-1.5 6 0"/>)"},
        {"pause", R"(<path d="M8 5v14M16 5v14" stroke-width="3"/>)"},
        {"reset", R"(<path d="M4 12a8 8 0 1 0 2.4-5.7L4 8.5"/><path d="M4 3.5v5h5"/>)"},
        {"ice",
         R"(<path d="M12 2v20M3.3 7l17.4 10M3.3 17 20.7 7"/><path d="m9.5 3.5 2.5 2 2.5-2M9.5 20.5l2.5-2 2.5 2M4 10.5l3-.5-1-3M20 13.5l-3 .5 1 3M4 13.5l3 .5-1 3M20 10.5l-3-.5 1-3"/>)"},
        {"fire",
         R"(<path d="M12 22c4 0 7-2.8 7-7 0-4.5-3.5-7-4.5-11-2 1.5-3 3.5-3 6-1-.8-1.8-2-2-3.5C7.5 8.5 5 11.5 5 15c0 4.2 3 7 7 7z"/><path d="M12 22c-1.8 0-3-1.3-3-3 0-2 1.5-3 2-5 1.5 1 4 2.5 4 5 0 1.7-1.2 3-3 3z"/>)"},
        {"logo", R"(<path d="M2 20 9 7l4.2 6.8L16 9.5 22 20Z" fill="currentColor" stroke="none"/>)"},
    };
    return paths;
}

} // namespace

QIcon icon(const QString& name, const QColor& color, int size) {
    const auto it = iconPaths().find(name);
    if (it == iconPaths().end()) return {};
    QString body = it.value();
    body.replace("currentColor", color.name());
    const QString svg =
        QString(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" )"
                R"(stroke="%1" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">%2</svg>)")
            .arg(color.name(), body);
    QSvgRenderer renderer(svg.toUtf8());
    QIcon result;
    for (int scale : {1, 2}) { // crisp on high-DPI screens
        QPixmap pixmap(size * scale, size * scale);
        pixmap.fill(Qt::transparent);
        QPainter p(&pixmap);
        renderer.render(&p);
        p.end();
        pixmap.setDevicePixelRatio(scale);
        result.addPixmap(pixmap);
    }
    return result;
}

} // namespace ui
