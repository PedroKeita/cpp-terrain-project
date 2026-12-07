/**
 * @file TerrainView.cpp
 * @brief OpenGL terrain viewport (see TerrainView.h).
 */

#include "view/TerrainView.h"
#include "view/TerrainShaders.h"

#include <QMatrix4x4>
#include <QMessageBox>
#include <QMouseEvent>
#include <QVector2D>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace {

constexpr float kFieldOfView = 45.0f;
constexpr float kNearPlane = 0.01f;
constexpr float kWalkNearPlane = 0.002f; ///< Eye height is only a few hundredths
constexpr float kFarPlane = 50.0f;
constexpr float kMinDistance = 0.4f;
constexpr float kMaxDistance = 10.0f;
constexpr float kMinPitch = 5.0f;
constexpr float kMaxPitch = 89.0f;
constexpr float kOrbitSpeed = 0.4f;                 ///< Degrees per pixel
constexpr float kPanSpeed = 0.002f;                 ///< World units per pixel per unit distance
constexpr float kZoomFactor = 0.0012f;              ///< Per wheel angle unit
constexpr float kSunElevation = 32.0f;              ///< Degrees above the horizon
constexpr float kWaterOffset = 0.0005f;             ///< Lifts water slightly to avoid z-fighting
constexpr float kSkirtDepth = 0.08f;                ///< How far the block extends below the lowest point
const QVector3D kFogLinear(0.62f, 0.70f, 0.80f);    ///< Horizon haze (linear RGB)
const QVector3D kZenithLinear(0.22f, 0.38f, 0.66f); ///< Sky overhead (linear RGB)
constexpr int kHeightTextureUnit = 0;
constexpr int kMaterialTextureUnit = 1; ///< And the next unit for the second pack

std::unique_ptr<QOpenGLShaderProgram> buildProgram(const char* vertex, const char* fragment) {
    auto program = std::make_unique<QOpenGLShaderProgram>();
    if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, vertex) ||
        !program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragment) || !program->link()) {
        qWarning("Terrain shader error: %s", qPrintable(program->log()));
        return nullptr;
    }
    return program;
}

} // namespace

TerrainView::TerrainView(QWidget* parent) : QOpenGLWidget(parent) {
    setMinimumSize(320, 240);
    setFocusPolicy(Qt::StrongFocus);
    setToolTip("Left-drag: orbit | Right-drag: pan | Wheel: zoom | Double-click: reset view | F: walk");
    m_walkTimer.setInterval(16);
    connect(&m_walkTimer, &QTimer::timeout, this, &TerrainView::walkTick);
    m_clock.start();
    m_sculptTimer.setInterval(33);
    connect(&m_sculptTimer, &QTimer::timeout, this, &TerrainView::sculptTick);
}

TerrainView::~TerrainView() {
    // GL resources must be released with the context current
    makeCurrent();
    m_terrainVbo.destroy();
    m_terrainEbo.destroy();
    m_waterVbo.destroy();
    m_terrainVao.destroy();
    m_waterVao.destroy();
    m_skyVao.destroy();
    m_heightTexture.reset();
    for (auto& tex : m_materialTextures) tex.reset();
    m_terrainShader.reset();
    m_waterShader.reset();
    m_skyShader.reset();
    m_decorShader.reset();
    m_skirtShader.reset();
    m_skirtVbo.destroy();
    m_skirtVao.destroy();
    for (DecorBatch& batch : m_decor) {
        batch.shapeVbo.destroy();
        batch.instanceVbo.destroy();
        batch.vao.destroy();
    }
    doneCurrent();
}

void TerrainView::setTerrain(const Eigen::MatrixXd& heights, double seaLevel) {
    m_mesh = terrain::buildTerrainMesh(heights);
    m_gridWidth = static_cast<int>(heights.cols());
    m_gridHeight = static_cast<int>(heights.rows());
    m_heightTexels.resize(m_mesh.vertexCount());
    for (std::size_t i = 0; i < m_heightTexels.size(); ++i)
        m_heightTexels[i] = m_mesh.vertices[i * terrain::TerrainMesh::kFloatsPerVertex + 2];
    const float* last = &m_mesh.vertices[(m_mesh.vertexCount() - 1) * terrain::TerrainMesh::kFloatsPerVertex];
    m_field = {m_heightTexels, m_gridWidth, m_gridHeight, std::abs(last[0]), std::abs(last[1])};
    m_waterZ = static_cast<float>(seaLevel) * m_mesh.heightScale + kWaterOffset;
    m_showWater = m_mesh.minZ <= m_waterZ;
    m_meshDirty = true;
    update();
}

void TerrainView::setDecorations(const std::vector<terrain::DecorInstance>& instances) {
    m_flowers.clear();
    m_animals.clear();
    for (const terrain::DecorInstance& d : instances)
        (d.kind == terrain::DecorKind::Flower ? m_flowers : m_animals).push_back(d);
    for (int k = 0; k < kDecorKinds; ++k) fillDecorBatch(static_cast<terrain::DecorKind>(k));
    update();
}

void TerrainView::fillDecorBatch(terrain::DecorKind kind) {
    DecorBatch& batch = m_decor[static_cast<int>(kind)];
    batch.pending.clear();
    const auto& source = kind == terrain::DecorKind::Flower ? m_flowers : m_animals;
    for (const terrain::DecorInstance& d : source) {
        if (d.kind != kind) continue;
        batch.pending.insert(batch.pending.end(), {d.x, d.y, d.z, d.yaw, d.scale, d.color[0], d.color[1], d.color[2]});
    }
    batch.dirty = true;
}

void TerrainView::uploadDecorations() {
    for (DecorBatch& batch : m_decor) {
        if (!batch.dirty) continue;
        batch.instanceVbo.bind();
        batch.instanceVbo.allocate(batch.pending.data(), static_cast<int>(batch.pending.size() * sizeof(float)));
        batch.instanceVbo.release();
        batch.instances = static_cast<int>(batch.pending.size() / 8);
        batch.dirty = false;
    }
}

void TerrainView::drawDecorations(const QMatrix4x4& viewProj, const QVector3D& eye, const QVector3D& sun) {
    m_decorShader->bind();
    m_decorShader->setUniformValue("uViewProj", viewProj);
    bindTerrainUniforms(*m_decorShader, eye, sun);
    for (DecorBatch& batch : m_decor) {
        if (batch.instances == 0) continue;
        batch.vao.bind();
        glDrawArraysInstanced(GL_TRIANGLES, 0, batch.shapeVertices, batch.instances);
        batch.vao.release();
    }
    m_decorShader->release();
}

void TerrainView::setSunAzimuth(int degrees) {
    m_sunAzimuth = static_cast<float>(degrees);
    update();
}

void TerrainView::initializeGL() {
    initializeOpenGLFunctions();
    m_terrainShader = buildProgram(shaders::kTerrainVertex, shaders::kTerrainFragment);
    m_waterShader = buildProgram(shaders::kWaterVertex, shaders::kWaterFragment);
    m_skyShader = buildProgram(shaders::kSkyVertex, shaders::kSkyFragment);
    m_decorShader = buildProgram(shaders::kDecorVertex, shaders::kDecorFragment);
    m_skirtShader = buildProgram(shaders::kTerrainVertex, shaders::kSkirtFragment);
    if (!m_terrainShader || !m_waterShader || !m_skyShader || !m_decorShader || !m_skirtShader) {
        QMessageBox::critical(this, "OpenGL error", "Could not compile the terrain shaders. OpenGL 3.3 is required.");
        return;
    }

    m_terrainVao.create();
    m_terrainVbo.create();
    m_terrainEbo.create();
    m_waterVao.create();
    m_waterVbo.create();
    m_skyVao.create();
    m_skirtVao.create();
    m_skirtVbo.create();
    for (int k = 0; k < kDecorKinds; ++k) {
        DecorBatch& batch = m_decor[k];
        const terrain::DecorShape shape = terrain::buildDecorShape(static_cast<terrain::DecorKind>(k));
        constexpr int stride = terrain::DecorShape::kFloatsPerVertex * sizeof(float);
        batch.vao.create();
        batch.vao.bind();
        batch.shapeVbo.create();
        batch.shapeVbo.bind();
        batch.shapeVbo.allocate(shape.vertices.data(), static_cast<int>(shape.vertices.size() * sizeof(float)));
        const int sizes[] = {3, 3, 3, 1};
        for (int a = 0, offset = 0; a < 4; offset += sizes[a], ++a) {
            glEnableVertexAttribArray(a);
            glVertexAttribPointer(a, sizes[a], GL_FLOAT, GL_FALSE, stride,
                                  reinterpret_cast<void*>(offset * sizeof(float)));
        }
        batch.instanceVbo.create();
        batch.instanceVbo.bind();
        for (int a = 4; a < 6; ++a) {
            glEnableVertexAttribArray(a);
            glVertexAttribPointer(a, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                                  reinterpret_cast<void*>(static_cast<std::size_t>(a - 4) * 4 * sizeof(float)));
            glVertexAttribDivisor(a, 1);
        }
        batch.vao.release();
        batch.shapeVertices = static_cast<int>(shape.vertexCount());
    }
    for (DecorBatch& batch : m_decor) batch.dirty = true; // instances set before the context existed

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (m_hasMesh) m_meshDirty = true; // context was recreated: re-upload
    m_materialsDirty = m_materialRows > 0;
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
    const float hx = std::abs(last[0]), hy = std::abs(last[1]), z = m_waterZ; // ends flush with the walls
    const float quad[] = {-hx, -hy, z, hx, -hy, z, hx, hy, z, -hx, -hy, z, hx, hy, z, -hx, hy, z};
    m_waterVao.bind();
    m_waterVbo.bind();
    m_waterVbo.allocate(quad, sizeof(quad));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, static_cast<int>(3 * sizeof(float)), nullptr);
    m_waterVao.release();

    // Heightmap texture: bilinear filtering gives smooth shadow and depth lookups
    m_heightTexture = std::make_unique<QOpenGLTexture>(QOpenGLTexture::Target2D);
    m_heightTexture->setFormat(QOpenGLTexture::R32F);
    m_heightTexture->setSize(m_gridWidth, m_gridHeight);
    m_heightTexture->allocateStorage(QOpenGLTexture::Red, QOpenGLTexture::Float32);
    m_heightTexture->setData(QOpenGLTexture::Red, QOpenGLTexture::Float32, m_heightTexels.data());
    m_heightTexture->setMinMagFilters(QOpenGLTexture::Linear, QOpenGLTexture::Linear);
    m_heightTexture->setWrapMode(QOpenGLTexture::ClampToEdge);

    // Side walls: the terrain reads as a solid block, water visible through the sides
    const std::vector<float> skirt = terrain::buildTerrainSkirt(
        m_mesh, m_gridWidth, m_gridHeight, m_mesh.minZ - kSkirtDepth, m_showWater ? m_waterZ : m_mesh.minZ);
    m_skirtVao.bind();
    m_skirtVbo.bind();
    m_skirtVbo.allocate(skirt.data(), static_cast<int>(skirt.size() * sizeof(float)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(3 * sizeof(float)));
    m_skirtVao.release();
    m_skirtVertices = static_cast<int>(skirt.size() / terrain::TerrainMesh::kFloatsPerVertex);

    m_indexCount = static_cast<int>(m_mesh.indices.size());
    m_hasMesh = true;
    m_meshDirty = false;
}

void TerrainView::resizeGL(int w, int h) { m_aspect = h > 0 ? static_cast<float>(w) / static_cast<float>(h) : 1.0f; }

QVector3D TerrainView::eyePosition() const {
    const float yaw = qDegreesToRadians(m_yaw), pitch = qDegreesToRadians(m_pitch);
    return m_target +
           m_distance * QVector3D(std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch));
}

QVector3D TerrainView::sunDirection() const {
    const float az = qDegreesToRadians(m_sunAzimuth), el = qDegreesToRadians(kSunElevation);
    return QVector3D(std::cos(el) * std::cos(az), std::cos(el) * std::sin(az), std::sin(el)).normalized();
}

void TerrainView::bindTerrainUniforms(QOpenGLShaderProgram& program, const QVector3D& eye, const QVector3D& sun) {
    const float* last = &m_mesh.vertices[(m_mesh.vertexCount() - 1) * terrain::TerrainMesh::kFloatsPerVertex];
    program.setUniformValue("uHeight", kHeightTextureUnit);
    program.setUniformValue("uHalf", QVector2D(std::abs(last[0]), std::abs(last[1])));
    program.setUniformValue("uGrid", QVector2D(static_cast<float>(m_gridWidth), static_cast<float>(m_gridHeight)));
    program.setUniformValue("uSunDir", sun);
    program.setUniformValue("uCamPos", eye);
    program.setUniformValue("uFogColor", kFogLinear);
    program.setUniformValue("uZenithColor", kZenithLinear);
}

void TerrainView::paintGL() {
    // The walk HUD paints with QPainter, which changes GL state: restore ours every frame
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (!m_terrainShader || !m_waterShader || !m_skyShader) return;
    if (m_meshDirty) uploadMesh();
    if (m_materialsDirty) uploadMaterials();
    if (m_decorShader) uploadDecorations();

    const QMatrix4x4 viewProj = viewProjection();
    QVector3D eye = eyePosition();
    if (m_walking) {
        const Eigen::Vector3f e = m_walker.eye(terrain::WalkParams{});
        eye = QVector3D(e.x(), e.y(), e.z());
    }
    const QVector3D sun = sunDirection();

    // Sky: full-screen triangle behind everything
    glDisable(GL_DEPTH_TEST); // the sky sits on the far plane and would fail the depth test
    m_skyShader->bind();
    m_skyShader->setUniformValue("uInvViewProj", viewProj.inverted());
    m_skyShader->setUniformValue("uSunDir", sun);
    m_skyShader->setUniformValue("uFogColor", kFogLinear);
    m_skyShader->setUniformValue("uZenithColor", kZenithLinear);
    m_skyVao.bind();
    glDrawArrays(GL_TRIANGLES, 0, 3);
    m_skyVao.release();
    m_skyShader->release();
    glEnable(GL_DEPTH_TEST);
    if (!m_hasMesh) {
        drawEmptyHint();
        return;
    }

    m_heightTexture->bind(kHeightTextureUnit);
    m_terrainShader->bind();
    m_terrainShader->setUniformValue("uViewProj", viewProj);
    bindTerrainUniforms(*m_terrainShader, eye, sun);
    m_terrainShader->setUniformValue("uSeaZ", m_waterZ);
    m_terrainShader->setUniformValue("uMaxZ", m_mesh.maxZ);
    const bool materials = m_materialTextures[0] && m_materialTextures[1];
    m_terrainShader->setUniformValue("uMatA", kMaterialTextureUnit);
    m_terrainShader->setUniformValue("uMatB", kMaterialTextureUnit + 1);
    m_terrainShader->setUniformValue("uHasMaterials", materials ? 1.0f : 0.0f);
    m_terrainShader->setUniformValue("uTime", static_cast<float>(m_clock.elapsed() % 100000) / 1000.0f);
    if (materials) {
        m_materialTextures[0]->bind(kMaterialTextureUnit);
        m_materialTextures[1]->bind(kMaterialTextureUnit + 1);
    }
    const float brushRadius = m_sculpting && m_brushHit ? static_cast<float>(m_sculptRadius) * 2.0f * m_field.halfX /
                                                              std::max(m_gridWidth - 1, 1)
                                                        : 0.0f;
    m_terrainShader->setUniformValue("uBrush", m_brushHit ? QVector3D(m_brushHit->x(), m_brushHit->y(), brushRadius)
                                                          : QVector3D());
    m_terrainVao.bind();
    glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
    m_terrainVao.release();
    m_terrainShader->release();
    if (materials) {
        m_materialTextures[0]->release(kMaterialTextureUnit);
        m_materialTextures[1]->release(kMaterialTextureUnit + 1);
    }

    m_skirtShader->bind();
    m_skirtShader->setUniformValue("uViewProj", viewProj);
    bindTerrainUniforms(*m_skirtShader, eye, sun);
    m_skirtVao.bind();
    glDrawArrays(GL_TRIANGLES, 0, m_skirtVertices);
    m_skirtVao.release();
    m_skirtShader->release();
    drawDecorations(viewProj, eye, sun);

    if (m_showWater) {
        glEnable(GL_BLEND);
        m_waterShader->bind();
        m_waterShader->setUniformValue("uViewProj", viewProj);
        bindTerrainUniforms(*m_waterShader, eye, sun);
        m_waterVao.bind();
        glDrawArrays(GL_TRIANGLES, 0, 6);
        m_waterVao.release();
        m_waterShader->release();
        glDisable(GL_BLEND);
    }
    m_heightTexture->release(kHeightTextureUnit);
    if (m_walking)
        drawWalkHud();
    else if (m_sculpting)
        drawWindArrow();
}

QMatrix4x4 TerrainView::viewProjection() const {
    QMatrix4x4 projection, view;
    projection.perspective(m_walking ? 70.0f : kFieldOfView, m_aspect, m_walking ? kWalkNearPlane : kNearPlane,
                           kFarPlane);
    QVector3D eye = eyePosition();
    QVector3D center = m_target;
    if (m_walking) {
        const Eigen::Vector3f e = m_walker.eye(terrain::WalkParams{});
        const Eigen::Vector3f d = m_walker.lookDirection();
        eye = QVector3D(e.x(), e.y(), e.z());
        center = eye + QVector3D(d.x(), d.y(), d.z());
    }
    view.lookAt(eye, center, QVector3D(0, 0, 1));
    return projection * view;
}

void TerrainView::resetCamera() {
    m_yaw = -90.0f;
    m_pitch = 35.0f;
    m_distance = 3.2f;
    m_target = QVector3D();
}

void TerrainView::resetView() {
    if (m_walking) return;
    resetCamera();
    update();
}

void TerrainView::mousePressEvent(QMouseEvent* e) {
    m_lastMouse = e->pos();
    if (!m_sculpting || m_walking || e->button() != Qt::LeftButton) return;
    updateBrushHover(e->pos());
    if (!m_brushHit) return;
    m_strokeTool = m_sculptTool;
    m_removeMaterial = (e->modifiers() & Qt::ShiftModifier) != 0;
    if (e->modifiers() & Qt::ShiftModifier) m_strokeTool = terrain::SculptTool::Lower;
    if (e->modifiers() & Qt::ControlModifier) m_strokeTool = terrain::SculptTool::Smooth;
    m_flattenTarget = m_brushHit->z() / std::max(m_mesh.heightScale, 1e-6f);
    m_sculptHeld = true;
    emit sculptStrokeStarted();
    sculptTick();
    m_sculptTimer.start();
}

void TerrainView::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || !m_sculptHeld) return;
    m_sculptHeld = false;
    m_sculptTimer.stop();
    emit sculptStrokeFinished();
}

void TerrainView::orbitAndPan(const QPoint& delta, bool orbit, bool pan) {
    if (orbit) {
        m_yaw -= delta.x() * kOrbitSpeed;
        m_pitch = std::clamp(m_pitch + delta.y() * kOrbitSpeed, kMinPitch, kMaxPitch);
    } else if (pan) {
        // Pan along the ground plane, relative to the camera heading
        const float yaw = qDegreesToRadians(m_yaw);
        const QVector3D right(-std::sin(yaw), std::cos(yaw), 0.0f);
        const QVector3D forward(-std::cos(yaw), -std::sin(yaw), 0.0f);
        const float scale = kPanSpeed * m_distance;
        m_target += (-delta.x() * right + delta.y() * forward) * scale;
    }
}

void TerrainView::mouseMoveEvent(QMouseEvent* e) {
    if (m_walking) {
        walkLook(e->pos());
        return;
    }
    const QPoint delta = e->pos() - m_lastMouse;
    m_lastMouse = e->pos();
    const Qt::MouseButtons b = e->buttons();

    if (m_sculpting) {
        // Left sculpts, right orbits, middle pans
        orbitAndPan(delta, b & Qt::RightButton, b & Qt::MiddleButton);
        updateBrushHover(e->pos());
    } else if (b & (Qt::LeftButton | Qt::RightButton)) {
        orbitAndPan(delta, b & Qt::LeftButton, b & Qt::RightButton);
    } else {
        return;
    }
    update();
}

void TerrainView::mouseDoubleClickEvent(QMouseEvent*) {
    if (m_walking) return;
    resetCamera();
    update();
}

void TerrainView::wheelEvent(QWheelEvent* e) {
    if (m_walking) return;
    m_distance = std::clamp(m_distance * (1.0f - e->angleDelta().y() * kZoomFactor), kMinDistance, kMaxDistance);
    update();
}
