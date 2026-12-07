/**
 * @file MainWindowUi.cpp
 * @brief Layout of the main window: top bar, tool rail, sketch and 3D cards, status bar, themes.
 */

#include "app/Icons.h"
#include "app/MainWindow.h"
#include "app/PaintWidget.h"
#include "app/Theme.h"
#include "app/UiConstants.h"
#include "view/TerrainView.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDial>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QSplitter>
#include <QToolButton>
#include <QVBoxLayout>

using terrain::BrushType;

namespace {

struct BrushEntry {
    BrushType type;
    const char* name;
    const char* icon;
};

const BrushEntry kTerrainBrushes[] = {{BrushType::Ridge, "Ridge", "ridge"},
                                      {BrushType::Valley, "Valley / River", "valley"},
                                      {BrushType::Plateau, "Plateau", "plateau"},
                                      {BrushType::Water, "Water", "water"},
                                      {BrushType::Eraser, "Eraser", "eraser"}};
const BrushEntry kLifeBrushes[] = {{BrushType::Flowers, "Flowers", "flowers"},
                                   {BrushType::Sheep, "Sheep", "sheep"},
                                   {BrushType::Deer, "Deer", "deer"}};

int shortcutNumber(BrushType type) { return static_cast<int>(type) + 1; } // enum order = keys 1..8

QFrame* divider(const char* name = "divider") {
    auto* line = new QFrame();
    line->setObjectName(name);
    return line;
}

QLabel* label(const QString& text, const char* name = nullptr) {
    auto* l = new QLabel(text);
    if (name) l->setObjectName(name);
    return l;
}

QSlider* slider(int min, int max, int value, int width) {
    auto* s = new QSlider(Qt::Horizontal);
    s->setRange(min, max);
    s->setValue(value);
    s->setFixedWidth(width);
    return s;
}

} // namespace

QToolButton* MainWindow::toolButton(const QString& iconName, const QString& tip) {
    auto* b = new QToolButton();
    b->setToolTip(tip);
    b->setIconSize(QSize(ui::kBarIconSize, ui::kBarIconSize));
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoRaise(true);
    themedIcons.push_back({b, iconName});
    return b;
}

void MainWindow::buildUi() {
    auto* page = new QWidget();
    page->setObjectName("page");
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(10);

    auto* body = new QHBoxLayout();
    body->setSpacing(10);
    body->addWidget(buildToolRail());

    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(buildSketchCard());
    splitter->addWidget(buildViewCard());
    splitter->setChildrenCollapsible(false);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    body->addWidget(splitter, 1);

    root->addWidget(buildTopBar());
    root->addLayout(body, 1);
    root->addWidget(buildStatusBar());
    setCentralWidget(page);
}

QWidget* MainWindow::buildTopBar() {
    auto* bar = new QFrame();
    bar->setObjectName("topBar");
    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(12, 8, 10, 8);
    row->setSpacing(6);

    logoLabel = new QLabel();
    row->addWidget(logoLabel);
    row->addWidget(label("Terrain Sketch", "appName"));
    row->addSpacing(14);
    row->addWidget(divider());
    row->addSpacing(6);

    undoButton = toolButton("undo", "Undo (Ctrl+Z)");
    redoButton = toolButton("redo", "Redo (Ctrl+Y)");
    undoButton->setEnabled(false);
    redoButton->setEnabled(false);
    connect(undoButton, &QToolButton::clicked, this, &MainWindow::undo);
    connect(redoButton, &QToolButton::clicked, this, &MainWindow::redo);
    row->addWidget(undoButton);
    row->addWidget(redoButton);
    row->addSpacing(6);
    row->addWidget(divider());
    row->addSpacing(6);

    seedLabel = label("", "muted");
    auto* seedButton = toolButton("dice", "New seed: another variation of the same sketch (N)");
    connect(seedButton, &QToolButton::clicked, this, &MainWindow::onNewSeed);
    row->addWidget(seedLabel);
    row->addWidget(seedButton);
    row->addStretch();

    livePreviewBox = new QCheckBox("Live");
    livePreviewBox->setChecked(true);
    livePreviewBox->setToolTip("Regenerate the 3D terrain automatically after each stroke");
    row->addWidget(livePreviewBox);
    row->addSpacing(6);

    themeButton = toolButton("sun", "Switch between dark and light theme");
    connect(themeButton, &QToolButton::clicked, this, [this] { applyTheme(!darkMode); });
    row->addWidget(themeButton);

    exportButton = new QPushButton("Export");
    exportButton->setToolTip("Export a heightmap (PNG/RAW/PGM 16-bit) or mesh (OBJ) at a chosen resolution");
    exportButton->setCursor(Qt::PointingHandCursor);
    themedIcons.push_back({exportButton, "export"});
    connect(exportButton, &QPushButton::clicked, this, &MainWindow::onExport);
    row->addWidget(exportButton);

    generateButton = new QPushButton("Generate");
    generateButton->setObjectName("primary");
    generateButton->setToolTip("Generate the 3D terrain now (G)");
    generateButton->setCursor(Qt::PointingHandCursor);
    connect(generateButton, &QPushButton::clicked, this, &MainWindow::onGenerateTerrain);
    row->addWidget(generateButton);
    return bar;
}

QWidget* MainWindow::buildToolRail() {
    auto* rail = new QFrame();
    rail->setObjectName("toolRail");
    rail->setFixedWidth(62);
    auto* col = new QVBoxLayout(rail);
    col->setContentsMargins(8, 10, 8, 10);
    col->setSpacing(4);
    brushGroup = new QButtonGroup(this);
    brushGroup->setExclusive(true);

    auto addBrush = [this](QVBoxLayout* layout, const BrushEntry& entry) {
        auto* b = new QToolButton();
        b->setObjectName("brush");
        b->setCheckable(true);
        b->setChecked(entry.type == BrushType::Ridge);
        b->setIconSize(QSize(ui::kRailIconSize, ui::kRailIconSize));
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(QString("%1  (%2)").arg(entry.name).arg(shortcutNumber(entry.type)));
        brushGroup->addButton(b, static_cast<int>(entry.type));
        brushIcons.push_back({b, entry.icon, static_cast<int>(entry.type)});
        layout->addWidget(b, 0, Qt::AlignHCenter);
    };

    auto* terrainLabel = label("LAND", "section");
    terrainLabel->setAlignment(Qt::AlignCenter);
    col->addWidget(terrainLabel);
    for (const BrushEntry& e : kTerrainBrushes) addBrush(col, e);

    col->addSpacing(6);
    col->addWidget(divider("hDivider"));
    col->addSpacing(6);

    // "Life" extras live in a collapsible group so they don't crowd the main tools
    lifeToggle = toolButton("leaf", "Life: flowers and animals");
    lifeToggle->setCheckable(true);
    lifeToggle->setIconSize(QSize(ui::kRailIconSize, ui::kRailIconSize));
    col->addWidget(lifeToggle, 0, Qt::AlignHCenter);

    lifeBox = new QWidget();
    lifeBox->setObjectName("lifeBox");
    auto* lifeCol = new QVBoxLayout(lifeBox);
    lifeCol->setContentsMargins(0, 0, 0, 0);
    lifeCol->setSpacing(4);
    for (const BrushEntry& e : kLifeBrushes) addBrush(lifeCol, e);
    lifeBox->setVisible(false);
    col->addWidget(lifeBox);
    connect(lifeToggle, &QToolButton::toggled, lifeBox, &QWidget::setVisible);

    col->addStretch();
    connect(brushGroup, &QButtonGroup::idClicked, this, &MainWindow::selectBrush);
    return rail;
}

QWidget* MainWindow::cardWithHeader(const QString& title, QWidget* content, QHBoxLayout*& headerRow) {
    auto* card = new QFrame();
    card->setObjectName("card");
    auto* col = new QVBoxLayout(card);
    col->setContentsMargins(1, 1, 1, 1);
    col->setSpacing(0);

    auto* header = new QFrame();
    header->setObjectName("cardHeader");
    header->setFixedHeight(44);
    headerRow = new QHBoxLayout(header);
    headerRow->setContentsMargins(14, 4, 8, 4);
    headerRow->setSpacing(8);
    headerRow->addWidget(label(title, "cardTitle"));
    headerRow->addStretch();

    col->addWidget(header);
    col->addWidget(content, 1);
    return card;
}

QWidget* MainWindow::buildSketchCard() {
    QHBoxLayout* header = nullptr;
    QWidget* card = cardWithHeader("Sketch", paintWidget, header);

    brushSlider = slider(1, ui::kMaxBrushSize, ui::kDefaultBrushSize, 110);
    brushSlider->setToolTip("Brush size  ( [ and ] or Ctrl + wheel )");
    brushLabel = label("", "value");
    connect(brushSlider, &QSlider::valueChanged, this, &MainWindow::onBrushSizeChanged);
    onBrushSizeChanged(ui::kDefaultBrushSize);

    auto* sizeIcon = new QLabel();
    brushSizeIcon = sizeIcon;
    auto* clearButton = toolButton("trash", "Clear the sketch (can be undone)");
    connect(clearButton, &QToolButton::clicked, paintWidget, &PaintWidget::clear);

    header->addWidget(sizeIcon);
    header->addWidget(brushSlider);
    header->addWidget(brushLabel);
    header->addWidget(divider());
    header->addWidget(clearButton);
    return card;
}

QWidget* MainWindow::buildViewCard() {
    sculptTools = buildSculptTools();
    auto* body = new QWidget();
    auto* bodyRow = new QHBoxLayout(body);
    bodyRow->setContentsMargins(0, 0, 0, 0);
    bodyRow->setSpacing(0);
    bodyRow->addWidget(sculptTools);
    bodyRow->addWidget(terrainView, 1);
    QHBoxLayout* header = nullptr;
    QWidget* card = cardWithHeader("3D Preview", body, header);

    erosionSlider = slider(0, ui::kErosionMax, ui::kErosionDefault, 90);
    erosionSlider->setToolTip("Terrain age: more rain droplets carve deeper gullies (0 = off)");
    erosionLabel = label("", "value");
    connect(erosionSlider, &QSlider::valueChanged, this, &MainWindow::onErosionChanged);
    connect(erosionSlider, &QSlider::sliderReleased, this, &MainWindow::onSketchChanged);
    onErosionChanged(ui::kErosionDefault);

    sunSlider = slider(0, 359, ui::kDefaultSunAzimuth, 90);
    sunSlider->setToolTip("Sun direction");
    connect(sunSlider, &QSlider::valueChanged, terrainView, &TerrainView::setSunAzimuth);
    sunIcon = new QLabel();

    auto* recenter = toolButton("recenter", "Reset camera (double-click the view)");
    connect(recenter, &QToolButton::clicked, terrainView, &TerrainView::resetView);
    walkButton = toolButton("walk", "Walk in first person (F): WASD, mouse, Space, E picks flowers, Esc exits");
    walkButton->setCheckable(true);
    connect(walkButton, &QToolButton::clicked, terrainView, &TerrainView::setWalkMode);
    connect(terrainView, &TerrainView::walkModeChanged, this, [this](bool walking) {
        walkButton->setChecked(walking);
        if (walking)
            statusLabel->setText("Walking - Esc or F to return to the orbit view");
        else if (!terrainView->hasTerrain())
            statusLabel->setText("Generate a terrain first, then walk on it");
    });

    sculptButton = toolButton("sculpt", "Sculpt the 3D terrain (T): left-drag sculpts, Shift lowers, Ctrl smooths, "
                                        "right-drag orbits, middle-drag pans");
    sculptButton->setCheckable(true);
    connect(sculptButton, &QToolButton::clicked, terrainView, &TerrainView::setSculptMode);

    connect(terrainView, &TerrainView::sculptModeChanged, this, [this](bool on) {
        sculptButton->setChecked(on);
        sculptTools->setVisible(on);
        updateHistoryButtons();
        if (on)
            statusLabel->setText("Sculpting - left-drag shapes the terrain, right-drag orbits, T to stop");
        else if (!terrainView->hasTerrain())
            statusLabel->setText("Generate a terrain first, then sculpt it");
        else
            statusLabel->setText("Drag to orbit, wheel to zoom");
    });

    header->addWidget(sculptButton);
    header->addWidget(divider());
    header->addWidget(label("Erosion", "muted"));
    header->addWidget(erosionSlider);
    header->addWidget(erosionLabel);
    header->addWidget(sunIcon);
    header->addWidget(sunSlider);
    header->addWidget(divider());
    header->addWidget(recenter);
    header->addWidget(walkButton);
    return card;
}

namespace {
constexpr int kMaterialIdBase = 100; ///< Button ids for materials (sculpt tools use 0..3)
}

QWidget* MainWindow::buildSculptTools() {
    // Vertical palette beside the 3D view, shown in sculpt mode
    auto* box = new QFrame();
    box->setObjectName("palette");
    auto* col = new QVBoxLayout(box);
    col->setContentsMargins(6, 8, 6, 8);
    col->setSpacing(4);
    sculptGroup = new QButtonGroup(box);

    QGridLayout* grid = nullptr;
    int slot = 0;
    auto section = [&](const char* title) {
        col->addSpacing(slot == 0 && !grid ? 0 : 6);
        col->addWidget(label(title, "section"), 0, Qt::AlignHCenter);
        grid = new QGridLayout();
        grid->setSpacing(2);
        col->addLayout(grid);
        slot = 0;
    };
    auto place = [&](QWidget* w) {
        grid->addWidget(w, slot / 2, slot % 2);
        ++slot;
    };
    auto tool = [&](int id, const char* icon, const char* tip) {
        QToolButton* b = toolButton(icon, tip);
        b->setCheckable(true);
        sculptGroup->addButton(b, id);
        place(b);
    };
    auto material = [&](terrain::Material m, const char* icon, const char* tip) {
        tool(kMaterialIdBase + static_cast<int>(m), icon, tip);
    };

    section("SHAPE");
    tool(static_cast<int>(terrain::SculptTool::Raise), "raise", "Raise terrain");
    tool(static_cast<int>(terrain::SculptTool::Lower), "lower", "Dig terrain (or hold Shift)");
    tool(static_cast<int>(terrain::SculptTool::Smooth), "smooth", "Smooth terrain (or hold Ctrl)");
    tool(static_cast<int>(terrain::SculptTool::Flatten), "flatten", "Flatten to the height where the stroke starts");
    auto* clearSculpt = toolButton("trash", "Remove all sculpting (keeps the sketch)");
    connect(clearSculpt, &QToolButton::clicked, this, [this] {
        if (sculptOffset.size() == 0 || baseHeights.size() == 0) return;
        const bool pouring = materialBrushActive;
        materialBrushActive = false; // record it as an undoable sculpt step
        beginSculptStroke();
        materialBrushActive = pouring;
        sculptOffset.resize(0, 0);
        showTerrain();
        onDecorChanged();
    });
    place(clearSculpt);

    section("EARTH");
    material(terrain::Material::Sand, "sand", "Sand: piles up and slides; lava melts it into glass (Shift removes)");
    section("LIQUIDS");
    material(terrain::Material::Water, "water", "Water: runs downhill, fills holes, boils near lava (Shift removes)");
    material(terrain::Material::Lava, "lava",
             "Lava: flows slowly, cools into rock; flooded with water it explodes (Shift removes)");
    section("COLD");
    material(terrain::Material::Ice, "ice", "Ice: melts into water when heated (Shift removes)");
    section("LIFE");
    material(terrain::Material::Vegetation, "leaf", "Plants: burn when hot and spread fires (Shift clears)");
    material(terrain::Material::Fire, "fire", "Fire: burns plants into ash; water puts it out (Shift removes)");

    section("WIND");
    windDial = new QDial();
    windDial->setRange(0, 359);
    windDial->setWrapping(true);
    windDial->setNotchesVisible(true);
    windDial->setFixedSize(52, 52);
    windDial->setValue(ui::kDefaultWindAngle);
    windDial->setToolTip("Wind direction: fires run downwind and steam drifts with it");
    windSlider = new QSlider(Qt::Horizontal);
    windSlider->setRange(0, ui::kWindSteps);
    windSlider->setValue(0);
    windSlider->setFixedWidth(64);
    windSlider->setToolTip("Wind strength (0 = calm)");
    connect(windDial, &QDial::valueChanged, this, &MainWindow::onWindChanged);
    connect(windSlider, &QSlider::valueChanged, this, &MainWindow::onWindChanged);
    col->addWidget(windDial, 0, Qt::AlignHCenter);
    col->addWidget(windSlider, 0, Qt::AlignHCenter);

    col->addStretch();
    col->addWidget(divider("hDivider"));
    playButton = toolButton("play", "Play / pause the simulation (P)");
    playButton->setCheckable(true);
    connect(playButton, &QToolButton::clicked, this, [this](bool on) {
        if (on && !ensureSimulation()) {
            playButton->setChecked(false);
            return;
        }
        if (simulation) simulation->setRunning(on);
    });
    connect(playButton, &QToolButton::toggled, this, [this](bool on) {
        const ui::Theme theme = darkMode ? ui::darkTheme() : ui::lightTheme();
        playButton->setIcon(ui::icon(on ? "pause" : "play", theme.text));
    });
    auto* clearMaterials = toolButton("reset", "Remove all materials, fires and steam");
    connect(clearMaterials, &QToolButton::clicked, this, &MainWindow::stopSimulation);
    auto* controls = new QGridLayout();
    controls->setSpacing(2);
    controls->addWidget(playButton, 0, 0);
    controls->addWidget(clearMaterials, 0, 1);
    col->addLayout(controls);

    sculptGroup->button(static_cast<int>(terrain::SculptTool::Raise))->setChecked(true);
    connect(sculptGroup, &QButtonGroup::idClicked, this, [this](int id) {
        if (id >= kMaterialIdBase)
            selectMaterial(static_cast<terrain::Material>(id - kMaterialIdBase));
        else
            selectSculptTool(static_cast<terrain::SculptTool>(id));
    });
    box->setVisible(false);
    return box;
}

QWidget* MainWindow::buildStatusBar() {
    auto* bar = new QFrame();
    bar->setObjectName("statusBar");
    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(14, 6, 14, 6);
    row->setSpacing(10);

    progressBar = new QProgressBar();
    progressBar->setRange(0, 100);
    progressBar->setTextVisible(false);
    progressBar->setFixedWidth(140);
    progressBar->setVisible(false);
    statusLabel = label("Draw something to start", "muted");

    row->addWidget(progressBar);
    row->addWidget(statusLabel);
    row->addStretch();
    row->addWidget(label("1-8 tools   [ ] size   Ctrl+Z undo   G generate   T sculpt   P play   F walk", "muted"));
    return bar;
}

void MainWindow::applyTheme(bool dark) {
    darkMode = dark;
    const ui::Theme theme = dark ? ui::darkTheme() : ui::lightTheme();
    setStyleSheet(ui::styleSheet(theme));
    paintWidget->setCanvasColors(theme.canvasPaper, theme.canvasGrid, theme.canvasHint);

    for (const auto& [button, name] : themedIcons) button->setIcon(ui::icon(name, theme.text));
    themeButton->setIcon(ui::icon(dark ? "sun" : "moon", theme.text));
    if (playButton) playButton->setIcon(ui::icon(playButton->isChecked() ? "pause" : "play", theme.text));
    for (const BrushIcon& b : brushIcons) {
        const auto type = static_cast<BrushType>(b.type);
        const bool neutral = type == BrushType::Eraser || type == BrushType::Sheep;
        b.button->setIcon(ui::icon(b.icon, neutral ? theme.text : PaintWidget::brushColor(type), ui::kRailIconSize));
    }
    logoLabel->setPixmap(ui::icon("logo", theme.accent, 22).pixmap(22, 22));
    brushSizeIcon->setPixmap(ui::icon("brush", theme.textMuted, 16).pixmap(16, 16));
    sunIcon->setPixmap(ui::icon("sun", theme.textMuted, 16).pixmap(16, 16));

    QSettings().setValue("ui/darkTheme", dark);
}
