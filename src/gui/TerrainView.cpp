/**
 * @file TerrainView.cpp
 * @brief OpenGL terrain viewport (see TerrainView.h).
 */

#include "../../include/terrain-generator/TerrainView.h"
#include "TerrainShaders.h"

#include <QMatrix4x4>
#include <QMessageBox>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace {

constexpr float kFieldOfView = 45.0f;
constexpr float kNearPlane = 0.01f;
constexpr float kFarPlane = 50.0f;
constexpr float kMinDistance = 0.4f;
constexpr float kMaxDistance = 10.0f;
constexpr float kMinPitch = 5.0f;
constexpr float kMaxPitch = 89.0f;
constexpr float kOrbitSpeed = 0.4f;     ///< Degrees per pixel
constexpr float kPanSpeed = 0.002f;     ///< World units per pixel per unit distance
constexpr float kZoomFactor = 0.0012f;  ///< Per wheel angle unit
constexpr float kSunElevation = 40.0f;  ///< Degrees above the horizon
constexpr float kWaterOffset = 0.0005f; ///< Lifts water slightly to avoid z-fighting
constexpr float kWaterMargin = 0.02f;
const QVector3D kFogLinear(0.50f, 0.62f, 0.78f);

std::unique_ptr<QOpenGLShaderProgram> buildProgram(const char* vertex, const char* fragment) {
    auto program = std::make_unique<QOpenGLShaderProgram>();
    if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, vertex) ||
        !program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragment) ||
        !program->link()) {
        qWarning("Terrain shader error: %s", qPrintable(program->log()));
        return nullptr;
    }
    return program;
}

} // namespace

TerrainView::TerrainView(QWidget* parent) : QOpenGLWidget(parent) {
    setMinimumSize(320, 240);
    setFocusPolicy(Qt::StrongFocus);
    setToolTip("Left-drag: orbit | Right-drag: pan | Wheel: zoom | Double-click: reset view");
}

TerrainView::~TerrainView() {
    // GL resources must be released with the context current
    makeCurrent();
    m_terrainVbo.destroy();
    m_terrainEbo.destroy();
    m_waterVbo.destroy();
    m_terrainVao.destroy();
    m_waterVao.destroy();
    m_terrainShader.reset();
    m_waterShader.reset();
    doneCurrent();
}

void TerrainView::setTerrain(const Eigen::MatrixXd& heights, double seaLevel) {
    m_mesh = terrain::buildTerrainMesh(heights);
    m_waterZ = static_cast<float>(seaLevel) * m_mesh.heightScale + kWaterOffset;
    m_showWater = m_mesh.minZ <= m_waterZ;
    m_meshDirty = true;
    update();
}

void TerrainView::setSunAzimuth(int degrees) {
    m_sunAzimuth = static_cast<float>(degrees);
    update();
}

void TerrainView::initializeGL() {
    initializeOpenGLFunctions();
    m_terrainShader = buildProgram(shaders::kTerrainVertex, shaders::kTerrainFragment);
    m_waterShader = buildProgram(shaders::kWaterVertex, shaders::kWaterFragment);
    if (!m_terrainShader || !m_waterShader) {
        QMessageBox::critical(this, "OpenGL error",
                              "Could not compile the terrain shaders. OpenGL 3.3 is required.");
        return;
    }

    m_terrainVao.create();
    m_terrainVbo.create();
    m_terrainEbo.create();
    m_waterVao.create();
    m_waterVbo.create();

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (m_hasMesh) m_meshDirty = true;  // context was recreated: re-upload
}

void TerrainView::uploadMesh() {
    constexpr int stride = static_cast<int>(terrain::TerrainMesh::kFloatsPerVertex * sizeof(float));

    m_terrainVao.bind();
    m_terrainVbo.bind();
    m_terrainVbo.allocate(m_mesh.vertices.data(), static_cast<int>(m_mesh.vertices.size() * sizeof(float)));
    m_terrainEbo.bind();
    m_terrainEbo.allocate(m_mesh.indices.data(), static_cast<int>(m_mesh.indices.size() * sizeof(std::uint32_t)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(3 * sizeof(float)));
    m_terrainVao.release();

    // Water: one quad covering the grid extents at sea level
    const float* last = &m_mesh.vertices[(m_mesh.vertexCount() - 1) * terrain::TerrainMesh::kFloatsPerVertex];
    const float hx = std::abs(last[0]) + kWaterMargin, hy = std::abs(last[1]) + kWaterMargin, z = m_waterZ;
    const float quad[] = {-hx, -hy, z, hx, -hy, z, hx, hy, z, -hx, -hy, z, hx, hy, z, -hx, hy, z};
    m_waterVao.bind();
    m_waterVbo.bind();
    m_waterVbo.allocate(quad, sizeof(quad));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, static_cast<int>(3 * sizeof(float)), nullptr);
    m_waterVao.release();

    m_indexCount = static_cast<int>(m_mesh.indices.size());
    m_hasMesh = true;
    m_meshDirty = false;
}

void TerrainView::resizeGL(int w, int h) {
    m_aspect = h > 0 ? static_cast<float>(w) / static_cast<float>(h) : 1.0f;
}

QVector3D TerrainView::eyePosition() const {
    const float yaw = qDegreesToRadians(m_yaw), pitch = qDegreesToRadians(m_pitch);
    return m_target + m_distance * QVector3D(std::cos(pitch) * std::cos(yaw),
                                             std::cos(pitch) * std::sin(yaw),
                                             std::sin(pitch));
}

QVector3D TerrainView::sunDirection() const {
    const float az = qDegreesToRadians(m_sunAzimuth), el = qDegreesToRadians(kSunElevation);
    return QVector3D(std::cos(el) * std::cos(az), std::cos(el) * std::sin(az), std::sin(el)).normalized();
}

void TerrainView::paintGL() {
    const QVector3D clear(std::pow(kFogLinear.x(), 1 / 2.2f), std::pow(kFogLinear.y(), 1 / 2.2f),
                          std::pow(kFogLinear.z(), 1 / 2.2f));
    glClearColor(clear.x(), clear.y(), clear.z(), 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (!m_terrainShader || !m_waterShader) return;
    if (m_meshDirty) uploadMesh();
    if (!m_hasMesh) return;

    QMatrix4x4 projection, view;
    projection.perspective(kFieldOfView, m_aspect, kNearPlane, kFarPlane);
    const QVector3D eye = eyePosition();
    view.lookAt(eye, m_target, QVector3D(0, 0, 1));
    const QMatrix4x4 viewProj = projection * view;
    const QVector3D sun = sunDirection();

    m_terrainShader->bind();
    m_terrainShader->setUniformValue("uViewProj", viewProj);
    m_terrainShader->setUniformValue("uSunDir", sun);
    m_terrainShader->setUniformValue("uCamPos", eye);
    m_terrainShader->setUniformValue("uFogColor", kFogLinear);
    m_terrainShader->setUniformValue("uSeaZ", m_waterZ);
    m_terrainShader->setUniformValue("uMaxZ", m_mesh.maxZ);
    m_terrainVao.bind();
    glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
    m_terrainVao.release();
    m_terrainShader->release();

    if (!m_showWater) return;
    glEnable(GL_BLEND);
    m_waterShader->bind();
    m_waterShader->setUniformValue("uViewProj", viewProj);
    m_waterShader->setUniformValue("uSunDir", sun);
    m_waterShader->setUniformValue("uCamPos", eye);
    m_waterShader->setUniformValue("uFogColor", kFogLinear);
    m_waterVao.bind();
    glDrawArrays(GL_TRIANGLES, 0, 6);
    m_waterVao.release();
    m_waterShader->release();
    glDisable(GL_BLEND);
}

void TerrainView::resetCamera() {
    m_yaw = -90.0f;
    m_pitch = 35.0f;
    m_distance = 3.2f;
    m_target = QVector3D();
}

void TerrainView::mousePressEvent(QMouseEvent* e) { m_lastMouse = e->pos(); }

void TerrainView::mouseMoveEvent(QMouseEvent* e) {
    const QPoint delta = e->pos() - m_lastMouse;
    m_lastMouse = e->pos();

    if (e->buttons() & Qt::LeftButton) {
        m_yaw -= delta.x() * kOrbitSpeed;
        m_pitch = std::clamp(m_pitch + delta.y() * kOrbitSpeed, kMinPitch, kMaxPitch);
    } else if (e->buttons() & Qt::RightButton) {
        // Pan along the ground plane, relative to the camera heading
        const float yaw = qDegreesToRadians(m_yaw);
        const QVector3D right(-std::sin(yaw), std::cos(yaw), 0.0f);
        const QVector3D forward(-std::cos(yaw), -std::sin(yaw), 0.0f);
        const float scale = kPanSpeed * m_distance;
        m_target += (-delta.x() * right + delta.y() * forward) * scale;
    } else {
        return;
    }
    update();
}

void TerrainView::mouseDoubleClickEvent(QMouseEvent*) {
    resetCamera();
    update();
}

void TerrainView::wheelEvent(QWheelEvent* e) {
    m_distance = std::clamp(m_distance * (1.0f - e->angleDelta().y() * kZoomFactor),
                            kMinDistance, kMaxDistance);
    update();
}
