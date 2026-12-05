/**
 * @file TerrainView.h
 * @brief Embedded OpenGL 3.3 terrain viewport with orbit camera.
 */

#ifndef TERRAINVIEW_H
#define TERRAINVIEW_H

#include "TerrainMesh.h"

#include <Eigen/Core>
#include <QOpenGLBuffer>
#include <QOpenGLExtraFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLWidget>
#include <QPoint>
#include <QVector3D>
#include <memory>

/**
 * @class TerrainView
 * @brief Renders a heightmap with slope/height texturing, sun lighting, fog and water.
 *
 * Controls: left-drag orbits, right-drag pans, wheel zooms, double-click resets.
 */
class TerrainView : public QOpenGLWidget, protected QOpenGLExtraFunctions {
    Q_OBJECT

public:
    explicit TerrainView(QWidget* parent = nullptr);
    ~TerrainView() override;

    /// Replaces the displayed terrain. Faces at or below seaLevel get covered by water.
    void setTerrain(const Eigen::MatrixXd& heights, double seaLevel);

    /// Sun direction around the vertical axis, in degrees.
    void setSunAzimuth(int degrees);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    void uploadMesh();
    void resetCamera();
    QVector3D eyePosition() const;
    QVector3D sunDirection() const;

    std::unique_ptr<QOpenGLShaderProgram> m_terrainShader;
    std::unique_ptr<QOpenGLShaderProgram> m_waterShader;
    QOpenGLVertexArrayObject m_terrainVao;
    QOpenGLVertexArrayObject m_waterVao;
    QOpenGLBuffer m_terrainVbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer m_terrainEbo{QOpenGLBuffer::IndexBuffer};
    QOpenGLBuffer m_waterVbo{QOpenGLBuffer::VertexBuffer};

    terrain::TerrainMesh m_mesh;
    bool m_meshDirty = false;
    bool m_hasMesh = false;
    int m_indexCount = 0;
    float m_waterZ = 0.0f;
    bool m_showWater = false;

    // Orbit camera (Z up)
    float m_yaw = -60.0f;
    float m_pitch = 35.0f;
    float m_distance = 3.2f;
    QVector3D m_target;
    QPoint m_lastMouse;
    float m_sunAzimuth = 135.0f;
    float m_aspect = 1.0f;
};

#endif // TERRAINVIEW_H
