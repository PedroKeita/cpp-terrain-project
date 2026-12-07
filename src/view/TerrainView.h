/**
 * @file TerrainView.h
 * @brief Embedded OpenGL 3.3 terrain viewport with orbit camera.
 */

#ifndef TERRAINVIEW_H
#define TERRAINVIEW_H

#include "terrain-generator/life/Decorations.h"
#include "terrain-generator/life/FirstPerson.h"
#include "terrain-generator/sandbox/MaterialSimulation.h"
#include "terrain-generator/sandbox/Sculpt.h"
#include "terrain-generator/output/TerrainMesh.h"

#include <Eigen/Core>
#include <QOpenGLBuffer>
#include <QOpenGLExtraFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QElapsedTimer>
#include <QOpenGLWidget>
#include <QSet>
#include <QTimer>
#include <QPoint>
#include <QVector2D>
#include <QVector3D>
#include <QMatrix4x4>
#include <array>
#include <memory>
#include <optional>
#include <vector>

/**
 * @class TerrainView
 * @brief Renders a heightmap with procedural texturing, ray-marched sun shadows,
 *        ambient occlusion, a sky gradient, fog and depth-tinted water.
 *
 * Orbit controls: left-drag orbits, right-drag pans, wheel zooms, double-click resets.
 * Walk mode (first person): WASD move, mouse looks, Shift runs, Space jumps,
 * E picks flowers, Esc leaves. Animals flee from the player.
 * Sculpt mode: left-drag sculpts (Shift lowers, Ctrl smooths), right-drag orbits,
 * middle-drag pans. The view only emits dabs; the owner applies them to the terrain.
 */
class TerrainView : public QOpenGLWidget, protected QOpenGLExtraFunctions {
    Q_OBJECT

public:
    explicit TerrainView(QWidget* parent = nullptr);
    ~TerrainView() override;

    /// Replaces the displayed terrain. Faces at or below seaLevel get covered by water.
    void setTerrain(const Eigen::MatrixXd& heights, double seaLevel);

    /// Replaces the flowers and animals drawn on top of the terrain.
    void setDecorations(const std::vector<terrain::DecorInstance>& instances);

    /// Sun direction around the vertical axis, in degrees.
    void setSunAzimuth(int degrees);

    bool isWalking() const { return m_walking; }
    bool isSculpting() const { return m_sculpting; }

    void setSculptTool(terrain::SculptTool tool) { m_sculptTool = tool; }
    /// While set, sculpt-mode strokes pour this material instead of sculpting (Shift removes it).
    void setMaterialBrush(std::optional<terrain::Material> material) { m_materialBrush = material; }
    /// Materials drawn on top of the terrain (sand, water, lava, ice, glass, ash, fire, steam).
    void setMaterialLayers(const terrain::MaterialSimulation::Snapshot& frame);
    void clearMaterialLayers();
    /// Wind shown as an arrow while sculpting: direction in world XY, speed 0..1 of the maximum.
    void setWindIndicator(const QVector2D& direction, float strength);
    /// Brush radius in grid cells.
    void setSculptRadius(double cells);
    bool hasTerrain() const { return m_hasMesh || m_meshDirty; }

public slots:
    /// Enters or leaves first-person walk mode (ignored until a terrain exists).
    void setWalkMode(bool walking);
    /// Returns the orbit camera to its default framing.
    void resetView();
    /// Turns sculpt mode on or off (leaves walk mode when turned on).
    void setSculptMode(bool on);

signals:
    void walkModeChanged(bool walking);
    void sculptModeChanged(bool on);
    void sculptStrokeStarted();
    void sculptDab(const terrain::SculptDab& dab);  ///< Emitted ~30 times per second while held
    void sculptStrokeFinished();
    void materialDab(terrain::Material material, double row, double col, double radius, bool remove);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void keyReleaseEvent(QKeyEvent* e) override;
    void focusOutEvent(QFocusEvent* e) override;

private:
    void uploadMesh();
    void uploadDecorations();
    void uploadMaterials();
    void fillDecorBatch(terrain::DecorKind kind);
    void walkTick();                      ///< Physics + wildlife step (walk mode timer)
    void walkLook(const QPoint& pos);     ///< Mouse-look with cursor re-centring
    void drawWalkHud();
    void drawEmptyHint();                 ///< Shown before the first terrain arrives
    void drawWindArrow();
    terrain::WalkInput walkInput() const;
    void drawDecorations(const QMatrix4x4& viewProj, const QVector3D& eye, const QVector3D& sun);
    void resetCamera();
    QMatrix4x4 viewProjection() const;
    void orbitAndPan(const QPoint& delta, bool orbit, bool pan);
    std::optional<Eigen::Vector3f> pickTerrain(const QPoint& pos) const;
    void updateBrushHover(const QPoint& pos);
    void sculptTick();                    ///< Emits one dab at the brush position
    QVector3D eyePosition() const;
    QVector3D sunDirection() const;
    void bindTerrainUniforms(QOpenGLShaderProgram& program, const QVector3D& eye, const QVector3D& sun);

    std::unique_ptr<QOpenGLShaderProgram> m_terrainShader;
    std::unique_ptr<QOpenGLShaderProgram> m_waterShader;
    std::unique_ptr<QOpenGLShaderProgram> m_skyShader;
    std::unique_ptr<QOpenGLTexture> m_heightTexture;  ///< World Z per cell, sampled by shaders
    QOpenGLVertexArrayObject m_skyVao;                ///< Empty VAO for the full-screen triangle
    std::unique_ptr<QOpenGLShaderProgram> m_decorShader;
    std::unique_ptr<QOpenGLShaderProgram> m_skirtShader;
    QOpenGLVertexArrayObject m_skirtVao;              ///< Side walls of the terrain block
    QOpenGLBuffer m_skirtVbo{QOpenGLBuffer::VertexBuffer};
    int m_skirtVertices = 0;

    /// One instanced model per decoration kind (flower, sheep, deer).
    struct DecorBatch {
        QOpenGLVertexArrayObject vao;
        QOpenGLBuffer shapeVbo{QOpenGLBuffer::VertexBuffer};
        QOpenGLBuffer instanceVbo{QOpenGLBuffer::VertexBuffer};
        int shapeVertices = 0;
        int instances = 0;
        std::vector<float> pending;  ///< Instance data waiting for upload
        bool dirty = false;
    };
    static constexpr int kDecorKinds = 3;
    std::array<DecorBatch, kDecorKinds> m_decor;
    std::vector<terrain::DecorInstance> m_flowers;
    std::vector<terrain::DecorInstance> m_animals;

    // Sculpt mode
    bool m_sculpting = false;
    bool m_sculptHeld = false;
    terrain::SculptTool m_sculptTool = terrain::SculptTool::Raise;
    terrain::SculptTool m_strokeTool = terrain::SculptTool::Raise;  ///< Tool after modifiers
    double m_sculptRadius = 9.0;
    double m_flattenTarget = 0.0;  ///< Height units, taken where the stroke started
    std::optional<Eigen::Vector3f> m_brushHit;
    QTimer m_sculptTimer;
    std::optional<terrain::Material> m_materialBrush;
    QVector2D m_windDirection;
    float m_windStrength = 0.0f;
    bool m_removeMaterial = false;
    std::vector<float> m_materialTexels[2];  ///< Pending RGBA uploads: (sand water lava ice), (glass ash fire steam)
    int m_materialCols = 0, m_materialRows = 0;
    bool m_materialsDirty = false;
    std::unique_ptr<QOpenGLTexture> m_materialTextures[2];
    QElapsedTimer m_clock;  ///< Animates fire and lava

    // Walk mode
    bool m_walking = false;
    terrain::HeightField m_field;
    terrain::Walker m_walker;
    QSet<int> m_keys;
    bool m_jumpQueued = false;
    int m_flowersPicked = 0;
    QTimer m_walkTimer;
    QElapsedTimer m_walkClock;
    QOpenGLVertexArrayObject m_terrainVao;
    QOpenGLVertexArrayObject m_waterVao;
    QOpenGLBuffer m_terrainVbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer m_terrainEbo{QOpenGLBuffer::IndexBuffer};
    QOpenGLBuffer m_waterVbo{QOpenGLBuffer::VertexBuffer};

    terrain::TerrainMesh m_mesh;
    bool m_meshDirty = false;
    bool m_hasMesh = false;
    int m_indexCount = 0;
    int m_gridWidth = 0;
    int m_gridHeight = 0;
    std::vector<float> m_heightTexels;  ///< Pending heightmap upload (row 0 = top of sketch)
    float m_waterZ = 0.0f;
    bool m_showWater = false;

    // Orbit camera (Z up)
    float m_yaw = -90.0f;
    float m_pitch = 35.0f;
    float m_distance = 3.2f;
    QVector3D m_target;
    QPoint m_lastMouse;
    float m_sunAzimuth = 135.0f;
    float m_aspect = 1.0f;
};

#endif // TERRAINVIEW_H
