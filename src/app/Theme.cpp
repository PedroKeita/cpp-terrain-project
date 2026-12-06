/**
 * @file Theme.cpp
 * @brief Palettes and style sheet (see Theme.h).
 */

#include "app/Theme.h"

namespace ui {

Theme darkTheme() {
    Theme t;
    t.dark = true;
    t.window = QColor("#111214");
    t.surface = QColor("#1a1b1f");
    t.surfaceAlt = QColor("#26272d");
    t.border = QColor("#2d2f36");
    t.text = QColor("#e8e9ed");
    t.textMuted = QColor("#8b8f9a");
    t.accent = QColor("#4c8dff");
    t.accentSoft = QColor("#1e2b45");
    t.danger = QColor("#e5484d");
    t.canvasPaper = QColor("#1e1f24");
    t.canvasGrid = QColor("#27292f");
    t.canvasHint = QColor("#6b6f7b");
    return t;
}

Theme lightTheme() {
    Theme t;
    t.dark = false;
    t.window = QColor("#eef0f3");
    t.surface = QColor("#ffffff");
    t.surfaceAlt = QColor("#eceef2");
    t.border = QColor("#dde1e7");
    t.text = QColor("#1b1d22");
    t.textMuted = QColor("#6b7280");
    t.accent = QColor("#2f6fed");
    t.accentSoft = QColor("#e2ebfd");
    t.danger = QColor("#d93036");
    t.canvasPaper = QColor("#fbf8f1");
    t.canvasGrid = QColor("#ede7da");
    t.canvasHint = QColor("#a29c90");
    return t;
}

QString styleSheet(const Theme& t) {
    QString css = R"(
* { font-family: 'Segoe UI Variable Text', 'Segoe UI', 'Inter', sans-serif; font-size: 13px; color: @text; }
QMainWindow, #page { background: @window; }
QLabel, QCheckBox { background: transparent; }
QLabel#muted, QLabel#value { color: @muted; }
QLabel#value { min-width: 34px; }
QLabel#appName { font-size: 15px; font-weight: 600; }
QLabel#cardTitle { font-weight: 600; }
QLabel#section { color: @muted; font-size: 10px; font-weight: 600; letter-spacing: 1px; }

#topBar, #toolRail, #statusBar { background: @surface; border: 1px solid @border; border-radius: 10px; }
#card { background: @surface; border: 1px solid @border; border-radius: 10px; }
#cardHeader { background: transparent; border-bottom: 1px solid @border; }
#lifeBox { background: transparent; }
#palette { background: transparent; border-right: 1px solid @border; }
#divider { background: @border; max-width: 1px; min-width: 1px; }
#hDivider { background: @border; max-height: 1px; min-height: 1px; }

QToolButton { background: transparent; border: 1px solid transparent; border-radius: 8px; padding: 6px; }
QToolButton:hover { background: @surfaceAlt; }
QToolButton:pressed { background: @border; }
QToolButton:disabled { background: transparent; }
QToolButton:checked { background: @accentSoft; border: 1px solid @accent; }
QToolButton#brush { padding: 8px; }

QPushButton { background: @surfaceAlt; border: 1px solid @border; border-radius: 8px; padding: 7px 14px; font-weight: 500; }
QPushButton:hover { border-color: @muted; }
QPushButton:disabled { color: @muted; }
QPushButton#primary { background: @accent; border: 1px solid @accent; color: white; font-weight: 600; padding: 7px 18px; }
QPushButton#primary:hover { background: @accentHover; }
QPushButton#primary:disabled { background: @surfaceAlt; border-color: @border; color: @muted; }

QCheckBox { spacing: 8px; color: @muted; }
QCheckBox::indicator { width: 30px; height: 16px; border-radius: 8px; background: @surfaceAlt; border: 1px solid @border; }
QCheckBox::indicator:checked { background: @accent; border-color: @accent; }

QSlider { background: transparent; }
QSlider::groove:horizontal { height: 4px; background: @surfaceAlt; border-radius: 2px; }
QSlider::sub-page:horizontal { background: @accent; border-radius: 2px; }
QSlider::handle:horizontal { background: white; border: 2px solid @accent; width: 10px; height: 10px; margin: -5px 0; border-radius: 7px; }

QProgressBar { background: @surfaceAlt; border: none; border-radius: 3px; max-height: 6px; }
QProgressBar::chunk { background: @accent; border-radius: 3px; }

QSplitter::handle { background: transparent; width: 10px; }
QToolTip { background: @surface; color: @text; border: 1px solid @border; padding: 5px 8px; border-radius: 6px; }
QMenu, QInputDialog, QMessageBox, QFileDialog { background: @surface; }
QComboBox { background: @surfaceAlt; border: 1px solid @border; border-radius: 6px; padding: 4px 8px; }
)";
    const QColor hover = t.dark ? t.accent.lighter(115) : t.accent.darker(110);
    css.replace("@window", t.window.name())
        .replace("@surfaceAlt", t.surfaceAlt.name())
        .replace("@surface", t.surface.name())
        .replace("@border", t.border.name())
        .replace("@text", t.text.name())
        .replace("@muted", t.textMuted.name())
        .replace("@accentSoft", t.accentSoft.name())
        .replace("@accentHover", hover.name())
        .replace("@accent", t.accent.name());
    return css;
}

} // namespace ui
